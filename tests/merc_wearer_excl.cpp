// SPDX-License-Identifier: GPL-3.0-or-later
#include <merc_inventory.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;
using namespace d2d::d2s;
#define CHECK(x) do{if(!(x))throw std::runtime_error("merc_wearer_excl line "+std::to_string(__LINE__));}while(false)
int main(){
  GameData data;
  d2d::rules::Hireling h;h.id=1;h.act=1;h.version=100;h.level=1;h.exp_per_level=1;h.str=h.dex=60;
  data.rules.hirelings.push_back(h);
  Header header;header.status=0x20;header.merc_seed=123;header.merc_type=1;header.merc_exp=0;
  auto worn=[&](int slot,int str,int dex){Item x;x.code="cap";x.location=item_location::kEquipped;x.slot=slot;if(str)x.props.push_back({kStr,0,str});if(dex)x.props.push_back({kDex,0,dex});return x;};
  std::vector<Item> items{worn(body_location::kHead,50,30),worn(body_location::kTorso,10,5),worn(body_location::kRightArm,20,0)};
  // Default: every equipped slot counts (excluding=0 matches no real slot).
  auto all=merc_wearer(data,header,items);
  CHECK(all.str==140&&all.dex==95&&all.lvl==1);
  // The slot being swapped contributes nothing, other slots still count.
  auto no_head=merc_wearer(data,header,items,body_location::kHead);
  CHECK(no_head.str==90&&no_head.dex==65);
  auto no_torso=merc_wearer(data,header,items,body_location::kTorso);
  CHECK(no_torso.str==130&&no_torso.dex==90);
  auto no_weapon=merc_wearer(data,header,items,body_location::kRightArm);
  CHECK(no_weapon.str==120&&no_weapon.dex==95);
  // An unused slot excludes nothing.
  auto no_unused=merc_wearer(data,header,items,99);
  CHECK(no_unused.str==140&&no_unused.dex==95);
  // Non-equipped items never count, even when their slot matches.
  Item cursor=worn(body_location::kHead,100,100);cursor.location=item_location::kCursor;
  std::vector<Item> with_cursor=items;with_cursor.push_back(cursor);
  CHECK(merc_wearer(data,header,with_cursor).str==140);
  CHECK(merc_wearer(data,header,with_cursor,body_location::kHead).str==90);
  std::puts("PASS: merc_wearer excluding drops only the replaced slot");
}
