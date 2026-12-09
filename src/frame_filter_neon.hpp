// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#if defined(__ARM_NEON) && defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ && !defined(D2MINI_FORCE_SCALAR_FILTER)
#define D2MINI_NEON_FILTER_AVAILABLE 1
#include <arm_neon.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#if defined(__linux__) && defined(__arm__) && !defined(__aarch64__)
#include <sys/auxv.h>
#endif
namespace d2mini::frame_filter_detail {
inline bool available(){
#if defined(__linux__) && defined(__arm__) && !defined(__aarch64__)
 // Linux ARM HWCAP_NEON. Keep the scalar path on CPUs/kernels without it.
 static const bool enabled=(getauxval(AT_HWCAP)&(1ul<<12))!=0;
 return enabled;
#else
 return true;
#endif
}
// Two output pixels share each 8-lane operation; loads stay inside
// the last source row/column even for the final pair.
// Stage each 4-row output band in an L1-resident stack buffer and stream
// completed 2560-byte scanlines sequentially in forward address order so
// uncached write-combining /dev/fb0 memory receives contiguous bursts rather
// than 153,600 strided 8-byte stores across 4 scanlines.
// Keep explicit SIMD instructions inside the runtime-gated call.
template<bool Reverse>
[[gnu::noinline]] void convert(const std::uint8_t* rgba,std::uint8_t* dest,unsigned pitch){
 const auto alpha=vreinterpret_u8_u32(vdup_n_u32(0xff000000u));
 const uint8x8_t swap_rb{2,1,0,3,6,5,4,7};
 const uint16x8_t twelve=vdupq_n_u16(12);
 const uint16x8_t c0{4,4,4,4,3,3,3,3}, d0{1,1,1,1,2,2,2,2};
 const uint16x8_t c2{2,2,2,2,1,1,1,1}, d2{3,3,3,3,4,4,4,4};
 alignas(16) std::uint8_t band[4][640*4];
 const auto vertical = [&](uint16x8_t upper, uint16x8_t lower, unsigned wy_u, unsigned wy_l) -> uint8x8_t {
  const auto n = vaddq_u16(vmlaq_n_u16(vmulq_n_u16(upper,wy_u),lower,wy_l),twelve);
  // n <= 6387, so floor(n / 25) equals (n * 5243) >> 17.
  const auto low = vmovn_u32(vshrq_n_u32(vmull_n_u16(vget_low_u16(n),5243),17));
  const auto high = vmovn_u32(vshrq_n_u32(vmull_n_u16(vget_high_u16(n),5243),17));
  auto out = vorr_u8(vtbl1_u8(vmovn_u16(vcombine_u16(low,high)),swap_rb),alpha);
  if constexpr(Reverse) out=vreinterpret_u8_u32(vrev64_u32(vreinterpret_u32_u8(out)));
  return out;
 };
 for (unsigned step = 0; step < 120; ++step) {
  const unsigned row = Reverse ? (119 - step) : step;
  const auto* source = rgba + std::size_t(row) * 5 * 3200;
  for (unsigned group = 0; group < 160; ++group) {
   const auto* in0 = source + (group * 5) * 4;
   const auto* in2 = in0 + 8;
   const auto horiz = [](const std::uint8_t* base, unsigned y, uint16x8_t c, uint16x8_t d) {
    const auto* pixels = base + y * 3200;
    return vmlaq_u16(vmulq_u16(vmovl_u8(vld1_u8(pixels)), c),
                     vmovl_u8(vld1_u8(pixels+4)), d);
   };
   const unsigned x = group * 4;
   const unsigned dst_off = (Reverse ? (636 - x) : x) * 4;
   const auto emit_row = [&](unsigned Y, uint8x8_t p0, uint8x8_t p2) {
    const uint8x16_t quad = Reverse ? vcombine_u8(p2, p0) : vcombine_u8(p0, p2);
    vst1q_u8(band[Y] + dst_off, quad);
   };
   const auto a0 = horiz(in0,0,c0,d0), a1 = horiz(in0,1,c0,d0);
   const auto b0 = horiz(in2,0,c2,d2), b1 = horiz(in2,1,c2,d2);
   emit_row(0, vertical(a0,a1,4,1), vertical(b0,b1,4,1));
   const auto a2 = horiz(in0,2,c0,d0), b2 = horiz(in2,2,c2,d2);
   emit_row(1, vertical(a1,a2,3,2), vertical(b1,b2,3,2));
   const auto a3 = horiz(in0,3,c0,d0), b3 = horiz(in2,3,c2,d2);
   emit_row(2, vertical(a2,a3,2,3), vertical(b2,b3,2,3));
   emit_row(3, vertical(a3,horiz(in0,4,c0,d0),1,4), vertical(b3,horiz(in2,4,c2,d2),1,4));
  }
  if constexpr(Reverse) {
   const unsigned base_y = 476 - row * 4;
   std::memcpy(dest + std::size_t(base_y + 0) * pitch, band[3], 640 * 4);
   std::memcpy(dest + std::size_t(base_y + 1) * pitch, band[2], 640 * 4);
   std::memcpy(dest + std::size_t(base_y + 2) * pitch, band[1], 640 * 4);
   std::memcpy(dest + std::size_t(base_y + 3) * pitch, band[0], 640 * 4);
  } else {
   const unsigned base_y = row * 4;
   std::memcpy(dest + std::size_t(base_y + 0) * pitch, band[0], 640 * 4);
   std::memcpy(dest + std::size_t(base_y + 1) * pitch, band[1], 640 * 4);
   std::memcpy(dest + std::size_t(base_y + 2) * pitch, band[2], 640 * 4);
   std::memcpy(dest + std::size_t(base_y + 3) * pitch, band[3], 640 * 4);
  }
 }
}
// Exact 5:4 nearest reduction (4 output pixels per 5 source pixels), 4 pixels
// per NEON load/store with RGBA -> BGRA32 swizzle and optional 180-deg flip,
// writing destination rows and columns in strictly increasing address order.
template<bool Reverse>
[[gnu::noinline]] void convert_nearest(const std::uint8_t* rgba,std::uint8_t* dest,unsigned pitch){
 const auto alpha=vreinterpretq_u8_u32(vdupq_n_u32(0xff000000u));
 const uint8x8_t swap_rb{2,1,0,3,6,5,4,7};
 for(unsigned dy=0;dy<480;++dy){
  const unsigned y=Reverse?(479-dy):dy;
  const auto* row_src=rgba+std::size_t((y/4)*5+y%4)*3200;
  auto* line=dest+std::size_t(dy)*pitch;
  for(unsigned dg=0;dg<160;++dg){
   const unsigned group=Reverse?(159-dg):dg;
   const uint8x16_t in=vld1q_u8(row_src+std::size_t(group)*20);
   const uint8x8_t lo=vtbl1_u8(vget_low_u8(in),swap_rb);
   const uint8x8_t hi=vtbl1_u8(vget_high_u8(in),swap_rb);
   uint8x16_t out=vorrq_u8(vcombine_u8(lo,hi),alpha);
   if constexpr(Reverse){
    const uint32x4_t u=vreinterpretq_u32_u8(out);
    out=vreinterpretq_u32_u8(vcombine_u32(vrev64_u32(vget_high_u32(u)),vrev64_u32(vget_low_u32(u))));
   }
   vst1q_u8(line+std::size_t(dg)*16,out);
  }
 }
}
}
#else
#define D2MINI_NEON_FILTER_AVAILABLE 0
namespace d2mini::frame_filter_detail {inline bool available(){return false;}}
#endif
