// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <span>
namespace d2mini {
// Bounded sparse color accents on the already lit world, before HUD/panels.
// No full-screen RGB grid, shadow map, extra framebuffer or per-light allocation.
struct ColoredLights {
 struct Lamp{int x,y,r;std::array<std::uint8_t,3> rgb;};
 std::array<Lamp,8> lamps{};unsigned count=0;
 void add(int x,int y,int radius,std::array<std::uint8_t,3> rgb){
  if(radius<=0||*std::max_element(rgb.begin(),rgb.end())==*std::min_element(rgb.begin(),rgb.end()))return;
  radius=std::clamp(radius,8,96);
  for(unsigned i=0;i<count;++i)if(lamps[i].rgb==rgb&&std::abs(lamps[i].x-x)<radius/2&&std::abs(lamps[i].y-y)<radius/4)return;
  if(count<lamps.size())lamps[count++]={x,y,radius,rgb};
 }
 void apply(std::span<std::uint8_t> f,int width,int height)const{
  if(f.size()!=std::size_t(width)*height*4)return;
  for(unsigned i=0;i<count;++i){const auto& l=lamps[i];const int rr=l.r*l.r,scale=24*65536/rr;
   // The fixed-point attenuation is in [0,24]. Every pixel in a lamp
   // uses the same RGB contribution at a given attenuation.
   std::array<std::array<std::uint8_t,3>,25> tint;
   for(int a=0;a<=24;++a)for(int c=0;c<3;++c)tint[a][c]=std::uint8_t(l.rgb[c]*a>>8);
   const int y0=std::max(0,l.y-l.r/2),y1=std::min(height,l.y+l.r/2+1);
   for(int y=y0;y<y1;++y){
    const int yy=2*(y-l.y),base=rr-yy*yy;
    if(base<=0)continue;
    // Exact integer chord half-width: dx*dx < base (r <= 96 => span <= 95).
    int span=0;
    for(int bit=64;bit;bit>>=1){const int next=span|bit;if(next*next<base)span=next;}
    const int x0=std::max(0,l.x-span),x1=std::min(width-1,l.x+span);
    if(x0>x1)continue;
    auto* p=f.data()+(std::size_t(y)*std::size_t(width)+std::size_t(x0))*4;
    int dx=x0-l.x,d=base-dx*dx;
    for(int x=x0;x<=x1;++x,p+=4,d-=(dx<<1)+1,++dx){
     const int a=(d*scale)>>16;
     if(!a)continue;
     std::uint32_t px;std::memcpy(&px,p,4);
     if(!(px&0x00ffffffu))continue;
     const auto& add=tint[a];
     p[0]=std::uint8_t(std::min(255,int(p[0])+add[0]));
     p[1]=std::uint8_t(std::min(255,int(p[1])+add[1]));
     p[2]=std::uint8_t(std::min(255,int(p[2])+add[2]));
    }
   }
  }
 }
};
}
