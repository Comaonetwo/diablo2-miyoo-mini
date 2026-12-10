// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>
namespace d2mini {
// Temporary coverage in the otherwise opaque world alpha channel: later walls
// overwrite it naturally. Reset before presenting; no extra full-frame buffer.
inline std::uint8_t actor_pixel_alpha=255;
struct ActorCoverageScope {std::uint8_t old;explicit ActorCoverageScope(bool protect):old(actor_pixel_alpha){actor_pixel_alpha=protect?254:255;}~ActorCoverageScope(){actor_pixel_alpha=old;}};
struct LootFade {
 std::uint32_t last=0;
 float value=0;
 bool started=false;
 float step(std::uint32_t now,bool active) {
  const auto dt=started ? std::min(now-last,300u) : 0u;
  started=true;
  last=now;
  const float delta=float(dt)/300.f;
  value=active ? std::min(1.f,value+delta) : std::max(0.f,value-delta);
  return value;
 }
};
// Blend only this label's small rectangle, preserving actual visible actor
// pixels, including correct wall occlusion and selected-label protection.
class LootLabelComposite {
 std::vector<std::uint8_t>& frame_;int width_,x0_,y0_,x1_,y1_,fade_,opacity_;
 std::vector<std::uint8_t>& saved_;
public:
 LootLabelComposite(std::vector<std::uint8_t>& f,int width,std::array<int,4> r,float fade,bool selected):frame_(f),width_(width),fade_(int(std::clamp(fade,0.f,1.f)*255)),opacity_(selected?255:255-fade_*160/255),saved_(scratch()){
  x0_=std::clamp(r[0]-4,0,width);x1_=std::clamp(r[2]+4,0,width);y0_=std::clamp(r[1]-4,0,600);y1_=std::clamp(r[3]+6,0,600);
  if(!fade_||x1_<=x0_||y1_<=y0_){x1_=x0_;return;}
  saved_.resize(std::size_t(x1_-x0_)*(y1_-y0_)*4);
  for(int y=y0_;y<y1_;++y)std::copy_n(f.data()+(y*width+x0_)*4,(x1_-x0_)*4,saved_.data()+std::size_t(y-y0_)*(x1_-x0_)*4);
 }
 ~LootLabelComposite() {
  const int pixels = x1_ - x0_;
  if (pixels == 0) return;
  const auto row_bytes = std::size_t(pixels) * 4;
  const unsigned opacity = unsigned(opacity_);
  const unsigned inv_opacity = 255u - opacity;
  const unsigned actor_opacity = unsigned(opacity_ * (255 - fade_) / 255);
  const unsigned inv_actor = 255u - actor_opacity;
  const bool selected_full = (opacity == 255u);
  const bool actor_zero = (actor_opacity == 0u);
  for (int y = y0_; y < y1_; ++y) {
   auto* drawn = frame_.data() + (y * width_ + x0_) * 4;
   const auto* before = saved_.data() + std::size_t(y - y0_) * row_bytes;
   if (std::memcmp(drawn, before, row_bytes) == 0) continue;
   if (selected_full && actor_zero) {
    for (int x = 0; x < pixels; ++x, drawn += 4, before += 4) {
     std::uint32_t dp, bp;
     std::memcpy(&dp, drawn, 4);
     std::memcpy(&bp, before, 4);
     if (dp == bp) continue;
     if (before[3] == 254) std::memcpy(drawn, before, 4);
     else drawn[3] = before[3];
    }
   } else if (selected_full) {
    for (int x = 0; x < pixels; ++x, drawn += 4, before += 4) {
     std::uint32_t dp, bp;
     std::memcpy(&dp, drawn, 4);
     std::memcpy(&bp, before, 4);
     if (dp == bp) continue;
     if (before[3] == 254) {
      drawn[0] = std::uint8_t((unsigned(drawn[0]) * actor_opacity + unsigned(before[0]) * inv_actor + 127u) / 255u);
      drawn[1] = std::uint8_t((unsigned(drawn[1]) * actor_opacity + unsigned(before[1]) * inv_actor + 127u) / 255u);
      drawn[2] = std::uint8_t((unsigned(drawn[2]) * actor_opacity + unsigned(before[2]) * inv_actor + 127u) / 255u);
     }
     drawn[3] = before[3];
    }
   } else {
    for (int x = 0; x < pixels; ++x, drawn += 4, before += 4) {
     std::uint32_t dp, bp;
     std::memcpy(&dp, drawn, 4);
     std::memcpy(&bp, before, 4);
     if (dp == bp) continue;
     const bool is_actor = before[3] == 254;
     const unsigned alpha = is_actor ? actor_opacity : opacity;
     const unsigned inv = is_actor ? inv_actor : inv_opacity;
     drawn[0] = std::uint8_t((unsigned(drawn[0]) * alpha + unsigned(before[0]) * inv + 127u) / 255u);
     drawn[1] = std::uint8_t((unsigned(drawn[1]) * alpha + unsigned(before[1]) * inv + 127u) / 255u);
     drawn[2] = std::uint8_t((unsigned(drawn[2]) * alpha + unsigned(before[2]) * inv + 127u) / 255u);
     drawn[3] = before[3];
    }
   }
  }
 }
 static std::vector<std::uint8_t>& scratch(){static std::vector<std::uint8_t> pixels;return pixels;}
};
}
