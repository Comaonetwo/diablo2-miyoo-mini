// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "world_occlusion.hpp"
#include <palette.hpp>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <span>
#if defined(__ARM_NEON) && !defined(D2MINI_DISABLE_SPRITE_NEON)
#include <arm_neon.h>
#endif
namespace d2mini {
enum class SpriteBlend {Palette,Opaque,Add,Multiply,Quarter,Half,ThreeQuarter};
inline void blit_indexed(std::span<std::uint8_t> out,int screen_w,int screen_h,
 std::span<const std::uint8_t> indices,int w,int h,int dx,int dy,
 const d2d::palette::Palette& pal,SpriteBlend mode=SpriteBlend::Palette,int shade=256,std::uint8_t alpha=255){
 if(w<=0||h<=0||world_occlusion.hides(dx,dy,w,h))return;
 const int x0=std::max(0,-dx),x1=std::min(w,screen_w-dx),y0=std::max(0,-dy),y1=std::min(h,screen_h-dy);
 if(x0>=x1||y0>=y1)return;
 const auto* colours=pal.entries().data();
 static_assert(sizeof(d2d::palette::Rgba)==4);
 const auto packed_raw=[&](unsigned i){std::uint32_t c;std::memcpy(&c,colours+i,4);return c;};
 const auto has_zero_byte=[](std::uint32_t v){return (((v-0x01010101u)&~v)&0x80808080u)!=0;};
 // Opaque actors/monsters/objects and unshaded palette sprites: skip empty
 // 4-pixel spans in one word test, write solid 4-pixel interior runs with a
 // single 16-byte store (no destination load), and write only opaque pixels
 // on mixed silhouette edges.
 if(mode==SpriteBlend::Opaque||(mode==SpriteBlend::Palette&&shade==256)){
  const auto draw_opaque=[&]<bool ForceAlpha>(){
   const std::uint32_t alpha_bits=std::uint32_t(alpha)<<24;
   const auto put_one=[&](std::uint8_t* p,unsigned n){auto c=colours[n];if constexpr(ForceAlpha)c.a=alpha;std::memcpy(p,&c,4);};
#if defined(__ARM_NEON) && !defined(D2MINI_DISABLE_SPRITE_NEON)
   const auto rgb_mask=vdupq_n_u32(0x00ffffffu);
   const auto alpha_vec=vdupq_n_u32(alpha_bits);
#endif
   for(int y=y0;y<y1;++y)world_occlusion.visible(dx+x0,dx+x1,dy+y,[&](int left,int right){
    const auto* src=indices.data()+y*w+left-dx;auto* dst=out.data()+((dy+y)*screen_w+left)*4;
    int x=left;
    for(;x+4<=right;x+=4,src+=4,dst+=16){
     std::uint32_t idx4;std::memcpy(&idx4,src,4);
     if(!idx4)continue;
     if(!has_zero_byte(idx4)){
#if defined(__ARM_NEON) && !defined(D2MINI_DISABLE_SPRITE_NEON)
      auto colour=vdupq_n_u32(packed_raw(src[0]));
      colour=vsetq_lane_u32(packed_raw(src[1]),colour,1);
      colour=vsetq_lane_u32(packed_raw(src[2]),colour,2);
      colour=vsetq_lane_u32(packed_raw(src[3]),colour,3);
      if constexpr(ForceAlpha)colour=vorrq_u32(vandq_u32(colour,rgb_mask),alpha_vec);
      vst1q_u8(dst,vreinterpretq_u8_u32(colour));
#else
      const auto fetch=[&](unsigned i){const auto v=packed_raw(i);if constexpr(ForceAlpha)return (v&0x00ffffffu)|alpha_bits;else return v;};
      const std::uint32_t quad[4]{fetch(src[0]),fetch(src[1]),fetch(src[2]),fetch(src[3])};
      std::memcpy(dst,quad,16);
#endif
      continue;
     }
     if(const auto n=src[0])put_one(dst,n);
     if(const auto n=src[1])put_one(dst+4,n);
     if(const auto n=src[2])put_one(dst+8,n);
     if(const auto n=src[3])put_one(dst+12,n);
    }
    for(;x<right;++x,++src,dst+=4)if(const auto n=*src)put_one(dst,n);
   });
  };
  if(mode==SpriteBlend::Opaque)draw_opaque.template operator()<true>();
  else draw_opaque.template operator()<false>();
  return;
 }
#if defined(__ARM_NEON) && !defined(D2MINI_DISABLE_SPRITE_NEON)
 // Additive spell effects: four indexed pixels share one saturated RGBA
 // operation. Index zero keeps the entire destination, including its alpha.
 if(mode==SpriteBlend::Add){
  const auto rgb_mask=vdupq_n_u32(0x00ffffffu);
  const auto alpha_vec=vdupq_n_u32(std::uint32_t(alpha)<<24);
  const auto zero_vec=vdupq_n_u32(0);
  for(int y=y0;y<y1;++y)world_occlusion.visible(dx+x0,dx+x1,dy+y,[&](int left,int right){
   const auto* src=indices.data()+y*w+left-dx;auto* dst=out.data()+((dy+y)*screen_w+left)*4;
   int x=left;
   for(;x+4<=right;x+=4,src+=4,dst+=16){
    std::uint32_t idx4;std::memcpy(&idx4,src,4);
    if(!idx4)continue;
    auto colour=vdupq_n_u32(packed_raw(src[0]));
    colour=vsetq_lane_u32(packed_raw(src[1]),colour,1);colour=vsetq_lane_u32(packed_raw(src[2]),colour,2);colour=vsetq_lane_u32(packed_raw(src[3]),colour,3);
    const auto before=vld1q_u8(dst);
    auto sum=vqaddq_u8(before,vreinterpretq_u8_u32(colour));
    sum=vreinterpretq_u8_u32(vorrq_u32(vandq_u32(vreinterpretq_u32_u8(sum),rgb_mask),alpha_vec));
    if(!has_zero_byte(idx4)){vst1q_u8(dst,sum);continue;}
    auto index=vdupq_n_u32(src[0]);index=vsetq_lane_u32(src[1],index,1);index=vsetq_lane_u32(src[2],index,2);index=vsetq_lane_u32(src[3],index,3);
    const auto transparent=vreinterpretq_u8_u32(vceqq_u32(index,zero_vec));
    vst1q_u8(dst,vbslq_u8(transparent,before,sum));
   }
   for(;x<right;++x,++src,dst+=4)if(const auto n=*src){const auto c=colours[n];dst[0]=std::uint8_t(std::min(255,dst[0]+c.r));dst[1]=std::uint8_t(std::min(255,dst[1]+c.g));dst[2]=std::uint8_t(std::min(255,dst[2]+c.b));dst[3]=alpha;}
  });
  return;
 }
#endif

 const auto paint=[&](auto&& put){for(int y=y0;y<y1;++y)world_occlusion.visible(dx+x0,dx+x1,dy+y,[&](int left,int right){
   const auto* src=indices.data()+y*w+left-dx;auto* dst=out.data()+((dy+y)*screen_w+left)*4;
   int x=left;
   for(;x+4<=right;x+=4,src+=4,dst+=16){
    std::uint32_t idx4;std::memcpy(&idx4,src,4);
    if(!idx4)continue;
    if(const auto n=src[0])put(dst,colours[n]);
    if(const auto n=src[1])put(dst+4,colours[n]);
    if(const auto n=src[2])put(dst+8,colours[n]);
    if(const auto n=src[3])put(dst+12,colours[n]);
   }
   for(;x<right;++x,++src,dst+=4)if(const auto n=*src)put(dst,colours[n]);
 });};
 if(mode==SpriteBlend::Palette){
  if(shade>=0){
   const unsigned s=unsigned(shade);
   paint([&](auto* p,const auto& c){p[0]=std::uint8_t(std::min(255u,(unsigned(c.r)*s)>>8));p[1]=std::uint8_t(std::min(255u,(unsigned(c.g)*s)>>8));p[2]=std::uint8_t(std::min(255u,(unsigned(c.b)*s)>>8));p[3]=c.a;});
  }else paint([&](auto* p,const auto& c){p[0]=std::uint8_t(std::min(255,c.r*shade/256));p[1]=std::uint8_t(std::min(255,c.g*shade/256));p[2]=std::uint8_t(std::min(255,c.b*shade/256));p[3]=c.a;});
 }else if(mode==SpriteBlend::Add)paint([&](auto* p,const auto& c){p[0]=std::uint8_t(std::min(255,p[0]+c.r));p[1]=std::uint8_t(std::min(255,p[1]+c.g));p[2]=std::uint8_t(std::min(255,p[2]+c.b));p[3]=alpha;});
 else if(mode==SpriteBlend::Multiply){
  const auto mul255=[](unsigned a,unsigned b){const unsigned t=a*b;return std::uint8_t((t+(t>>8)+1)>>8);};
  paint([&](auto* p,const auto& c){p[0]=mul255(p[0],c.r);p[1]=mul255(p[1],c.g);p[2]=mul255(p[2],c.b);p[3]=alpha;});
 }else {
  const auto blend=[&]<unsigned A>(){
   paint([&](auto* p,const auto& c){p[0]=std::uint8_t((unsigned(p[0])*(4u-A)+unsigned(c.r)*A)>>2);p[1]=std::uint8_t((unsigned(p[1])*(4u-A)+unsigned(c.g)*A)>>2);p[2]=std::uint8_t((unsigned(p[2])*(4u-A)+unsigned(c.b)*A)>>2);p[3]=alpha;});
  };
  if(mode==SpriteBlend::Quarter)blend.template operator()<1>();
  else if(mode==SpriteBlend::Half)blend.template operator()<2>();
  else blend.template operator()<3>();
 }
}
}
