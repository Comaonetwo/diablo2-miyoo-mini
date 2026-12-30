// SPDX-License-Identifier: GPL-3.0-or-later
#include <merc_inventory.hpp>
#include <array>
#include <cstring>
#include <stdexcept>
#include <utility>
using namespace d2d::game;
#define CHECK(x) do{if(!(x))throw std::runtime_error("merc_msg_codes test line "+std::to_string(__LINE__));}while(false)
int main(){
 // Every MercItemResult (all codes merc_can_equip()/merc_item_move() can
 // return, plus TooFar set by the world layer) maps to a non-null message.
 // Ok is the sole empty sentinel: the merc panel shows the act hint instead.
 const std::array<std::pair<MercItemResult,const char*>,10> expected{{
  {MercItemResult::Ok,""},
  {MercItemResult::NoMerc,"No mercenary hired"},
  {MercItemResult::Dead,"Resurrect your mercenary first"},
  {MercItemResult::TooFar,"Mercenary is too far away"},
  {MercItemResult::Slot,"This mercenary cannot use that item"},
  {MercItemResult::Type,"This mercenary cannot use that item"},
  {MercItemResult::Identify,"Identify the item first"},
  {MercItemResult::Level,"Mercenary level is too low"},
  {MercItemResult::Strength,"Not enough strength"},
  {MercItemResult::Dexterity,"Not enough dexterity"},
 }};
 // Enum values are contiguous from 0; every value must be covered above.
 CHECK(static_cast<int>(MercItemResult::Dexterity)==9);
 for(const auto& [code,want]:expected){
  const char* got=merc_item_message(static_cast<int>(code));
  CHECK(got!=nullptr);
  CHECK(std::strcmp(got,want)==0);
  if(code!=MercItemResult::Ok)CHECK(*got); // errors are never empty
 }
 // Out-of-range codes must not yield null/empty (unhandled) messages.
 for(int bad:{-1,10,999}){const char* got=merc_item_message(bad);CHECK(got!=nullptr&&*got);}
 return 0;
}
