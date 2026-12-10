// SPDX-License-Identifier: GPL-3.0-or-later
#include "loot_labels.hpp"
#include <cassert>
#include <cstdio>

static void actor_coverage_is_restored() {
    assert(d2mini::actor_pixel_alpha == 255);
    {
        d2mini::ActorCoverageScope outer(true);
        assert(d2mini::actor_pixel_alpha == 254);
        {
            d2mini::ActorCoverageScope inner(false);
            assert(d2mini::actor_pixel_alpha == 255);
        }
        assert(d2mini::actor_pixel_alpha == 254);
    }
    assert(d2mini::actor_pixel_alpha == 255);
}

static void inactive_or_offscreen_labels_leave_drawing_untouched() {
    constexpr int width = 16;
    std::vector<std::uint8_t> pixels(width * 600 * 4, 20);
    const auto check = [&](std::array<int, 4> rect, float fade) {
        std::fill(pixels.begin(), pixels.end(), 20);
        {
            d2mini::LootLabelComposite blend(pixels, width, rect, fade, false);
            std::fill(pixels.begin(), pixels.end(), 200);
        }
        assert(std::all_of(pixels.begin(), pixels.end(), [](auto value) { return value == 200; }));
    };
    check({0, 0, 8, 8}, 0.f);
    check({-30, 0, -20, 8}, 1.f);
    check({0, 610, 8, 620}, 1.f);
}

static void alpha_only_edits_restore_actor_coverage() {
    constexpr int width = 16;
    std::vector<std::uint8_t> frame(width * 600 * 4, 255);
    const int actor_alpha = (3 * width + 2) * 4 + 3;
    frame[actor_alpha] = 254;
    const auto expected = frame;
    {
        d2mini::LootLabelComposite blend(frame, width, {0, 0, 8, 8}, 1.f, false);
        frame[actor_alpha] = 255;
    }
    assert(frame == expected);
}

int main(){
 alpha_only_edits_restore_actor_coverage();
 actor_coverage_is_restored();
 inactive_or_offscreen_labels_leave_drawing_untouched();
 d2mini::LootFade fade;assert(fade.step(100,false)==0);assert(fade.step(250,true)==.5f);assert(fade.step(400,true)==1);assert(fade.step(550,false)==.5f);assert(fade.step(700,false)==0);
 for(bool selected:{false,true}){
  std::vector<std::uint8_t> pixels(8*600*4,20);for(std::size_t i=3;i<pixels.size();i+=4)pixels[i]=255;
  auto* actor=pixels.data()+(3*8+3)*4;actor[0]=90;actor[1]=70;actor[2]=50;actor[3]=254;
  {const d2mini::LootLabelComposite blend(pixels,8,{0,0,8,8},1,selected);for(int y=0;y<8;++y)for(int x=0;x<8;++x)for(int c=0;c<3;++c)pixels[(y*8+x)*4+c]=255;}
  assert(actor[0]==90&&actor[1]==70&&actor[2]==50&&actor[3]==254);
  assert(selected?pixels[0]==255:pixels[0]>20&&pixels[0]<130);
 }
 std::vector<std::uint8_t> frame(16*600*4,100);{const d2mini::LootLabelComposite blend(frame,16,{-20,-30,7,6},.5f,false);frame[0]=200;}assert(frame[0]>100&&frame[0]<200);
 d2mini::LootFade from_zero;
 assert(from_zero.step(0,true)==0);
 assert(from_zero.step(150,true)==.5f);
 d2mini::LootFade wrapped;
 assert(wrapped.step(UINT32_MAX-149,true)==0);
 assert(wrapped.step(0,true)==.5f);
 assert(wrapped.step(150,true)==1);
 // Bit-exact equivalence across all RGB/alpha/fade combinations against scalar /255 reference.
 for(bool selected:{false,true})for(float fade:{0.25f,0.5f,0.75f,1.0f}){
  constexpr int w=32;
  std::vector<std::uint8_t> a(w*600*4),b;
  for(std::size_t i=0;i<a.size();++i)a[i]=std::uint8_t((i*37+11)&255);
  for(int y=0;y<24;++y)for(int x=0;x<w;++x)a[(y*w+x)*4+3]=(x+y)%3==0?254:255;
  b=a;
  const int fade_i=int(std::clamp(fade,0.f,1.f)*255);
  const int opacity=selected?255:255-fade_i*160/255;
  const int actor_opacity=opacity*(255-fade_i)/255;
  auto draw_label=[&](std::vector<std::uint8_t>& fb){
   for(int y=4;y<16;++y)for(int x=4;x<24;++x){
    auto* p=fb.data()+(y*w+x)*4;
    if((x*3+y)%4){p[0]=std::uint8_t(x*9);p[1]=std::uint8_t(y*11);p[2]=std::uint8_t((x+y)*7);p[3]=255;}
   }
  };
  {const d2mini::LootLabelComposite blend(a,w,{4,4,24,16},fade,selected);draw_label(a);}
  auto before=b;draw_label(b);
  for(int y=0;y<22;++y)for(int x=0;x<28;++x){
   auto* d=b.data()+(y*w+x)*4;const auto* s=before.data()+(y*w+x)*4;
   if(std::memcmp(d,s,4)==0)continue;
   const int alpha=s[3]==254?actor_opacity:opacity;
   for(int c=0;c<3;++c)d[c]=std::uint8_t((d[c]*alpha+s[c]*(255-alpha)+127)/255);
   d[3]=s[3];
  }
  assert(a==b);
 }
 std::puts("PASS loot combat fade: 300 ms both directions, selected label readability, exact actor preservation, faded background and clipped labels");
}
