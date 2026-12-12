// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "world_occlusion.hpp"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <span>
#if defined(__ARM_NEON) && !defined(D2MINI_DISABLE_SHADOW_NEON)
#include <arm_neon.h>
#endif
namespace d2mini {
inline void blit_shadow_scalar(std::span<std::uint8_t> out,int sw,int sh,std::span<const std::uint8_t> indices,int w,int h,int box_left,int box_top,int ax,int ay,std::span<std::uint8_t> mask,std::uint8_t id){
 if(w<=0||h<=0)return;
 const int bottom=box_top+h-1,left=ax+box_left+bottom/2,top=ay+bottom/2;
 for(int row=0;row<h;row+=2){
  const int yy=top-row/2;if(yy<0||yy>=sh)continue;
  const auto* src=indices.data()+std::size_t(h-1-row)*w;
  const int xleft=left-row/2;
  const int first=std::max(0,-xleft),end=std::min(w,sw-xleft);
  for(int x=first;x<end;++x){
   const int xx=xleft+x;if(!src[x])continue;
   auto& stamp=mask[std::size_t(yy)*sw+xx];if(stamp==id)continue;stamp=id;
   auto* p=out.data()+(std::size_t(yy)*sw+xx)*4;p[0]/=4;p[1]/=4;p[2]/=4;
  }
 }
}

inline void blit_shadow(std::span<std::uint8_t> out,int sw,int sh,std::span<const std::uint8_t> indices,int w,int h,int box_left,int box_top,int ax,int ay,std::span<std::uint8_t> mask,std::uint8_t id){
 if(w<=0||h<=0)return;
 const auto& occ=world_occlusion;
 const int vis_y0=std::max(0,occ.clip_top),vis_y1=std::min(sh,occ.clip_bottom);
 if(vis_y0>=vis_y1)return;
 const int bottom=box_top+h-1,left=ax+box_left+bottom/2,top=ay+bottom/2;
 // One source row in two projects to one screen row; clip before the pixel loop.
 const int first=std::max(0,top-vis_y1+1),last=std::min((h+1)/2,top-vis_y0+1);
 if(first>=last)return;
#if defined(__ARM_NEON) && !defined(D2MINI_DISABLE_SHADOW_NEON)
 const auto own=vdup_n_u8(id);
 const auto zero8=vdup_n_u8(0);
 const auto rgb_mask=vdupq_n_u32(0x00ffffffu);
 for(int k=first;k<last;++k){
  const int yy=top-k;
  const int xleft=left-k,x0=std::max(0,-xleft),x1=std::min(w,sw-xleft);
  if(x0>=x1)continue;
  const auto* row_src=indices.data()+std::size_t(h-1-2*k)*w;
  const std::size_t row_off=std::size_t(yy)*sw;
  occ.visible(xleft+x0,xleft+x1,yy,[&](int vis0,int vis1){
   const int sx0=vis0-xleft,sx1=vis1-xleft;
   auto* dst=out.data()+(row_off+std::size_t(vis0))*4;
   auto* stamp=mask.data()+row_off+std::size_t(vis0);
   const auto* src=row_src+sx0;
   int x=sx0;
   for(;x+8<=sx1;x+=8,src+=8,dst+=32,stamp+=8){
    const auto s=vld1_u8(src);
    if(!vget_lane_u64(vreinterpret_u64_u8(s),0))continue;
    const auto previous=vld1_u8(stamp);
    const auto active8=vmvn_u8(vorr_u8(vceq_u8(s,zero8),vceq_u8(previous,own)));
    if(!vget_lane_u64(vreinterpret_u64_u8(active8),0))continue;
    const auto active=vreinterpretq_u16_s16(vmovl_s8(vreinterpret_s8_u8(active8)));
    const auto bits=vreinterpretq_u64_u16(active);
    const std::uint64_t lo_bits=vgetq_lane_u64(bits,0),hi_bits=vgetq_lane_u64(bits,1);
    const auto darken=[&](std::uint8_t* p,uint16x4_t half){
     const auto before=vld1q_u8(p);
     const auto sel=vandq_u32(vreinterpretq_u32_s32(vmovl_s16(vreinterpret_s16_u16(half))),rgb_mask);
     vst1q_u8(p,vbslq_u8(vreinterpretq_u8_u32(sel),vshrq_n_u8(before,2),before));
    };
    if(lo_bits)darken(dst,vget_low_u16(active));
    if(hi_bits)darken(dst+16,vget_high_u16(active));
    vst1_u8(stamp,vbsl_u8(active8,own,previous));
   }
   for(;x<sx1;++x,++src,dst+=4,++stamp)if(*src&&*stamp!=id){*stamp=id;dst[0]>>=2;dst[1]>>=2;dst[2]>>=2;}
  });
 }
#else
 for(int k=first;k<last;++k){
  const int yy=top-k;
  const int xleft=left-k,x0=std::max(0,-xleft),x1=std::min(w,sw-xleft);
  if(x0>=x1)continue;
  const auto* row_src=indices.data()+std::size_t(h-1-2*k)*w;
  const std::size_t row_off=std::size_t(yy)*sw;
  occ.visible(xleft+x0,xleft+x1,yy,[&](int vis0,int vis1){
   const int sx0=vis0-xleft,sx1=vis1-xleft;
   auto* dst=out.data()+(row_off+std::size_t(vis0))*4;
   auto* stamp=mask.data()+row_off+std::size_t(vis0);
   const auto* src=row_src+sx0;
   for(int x=sx0;x<sx1;++x,++src,dst+=4,++stamp)if(*src&&*stamp!=id){*stamp=id;dst[0]>>=2;dst[1]>>=2;dst[2]>>=2;}
  });
 }
#endif
}
}
