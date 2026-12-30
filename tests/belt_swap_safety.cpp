// SPDX-License-Identifier: GPL-3.0-or-later
#include <rules.hpp>
#include <stdexcept>
#include <cstdio>
using namespace d2d::d2s;
void check(bool b){if(!b)throw std::runtime_error("belt swap invariant");}
Item item(int id,const char* code,int location,int panel,int col,int slot=0){Item i;i.id=id;i.code=code;i.location=location;i.panel=panel;i.column=col;i.slot=slot;return i;}
d2d::rules::Tables tables(){
 d2d::rules::Tables t;
 t.item_info["hbl"]={};t.item_info["hbl"].type="armo";t.item_info["hbl"].kind=1;
 t.item_info["lbl"]={};t.item_info["lbl"].type="armo";t.item_info["lbl"].kind=1;
 t.item_info["hp1"]={};t.item_info["hp1"].type="hpot";t.item_info["hp1"].width=1;t.item_info["hp1"].height=1;
 t.types["armo"].body={8,0};
 return t;
}
int count_loc(const std::vector<Item>& v,int loc){return int(std::ranges::count(v,loc,&Item::location));}
int main(){
 auto t=tables();const d2d::rules::Wearer w{.cls=0,.str=99,.dex=99,.lvl=99};
 // 16 -> 8, potions in 8..15: overflow moves to inventory, none lost.
 std::vector<Item> items{item(1,"hbl",item_location::kEquipped,0,0,8)};
 for(int c=0;c<16;++c)items.push_back(item(10+c,"hp1",item_location::kBelt,0,c));
 std::optional<Item> held=item(2,"lbl",item_location::kCursor,0,0);
 check(d2d::rules::equip(t,items,held,8,w,8));
 check(held&&held->id==1); // old belt swapped out
 check(count_loc(items,item_location::kBelt)==8);
 check(count_loc(items,item_location::kStored)==8);
 check(items.size()==17);
 for(int c=0;c<8;++c)check(std::ranges::any_of(items,[&](const Item& i){return i.location==item_location::kBelt&&i.column==c;}));
 for(const auto& i:items)if(i.location==item_location::kStored)check(i.panel==item_panel::kInventory);
 // Inventory full: refuse, state untouched.
 items={item(1,"hbl",item_location::kEquipped,0,0,8)};
 for(int c=0;c<16;++c)items.push_back(item(10+c,"hp1",item_location::kBelt,0,c));
 for(int x=0;x<10;++x)for(int y=0;y<4;++y){auto f=item(100+x*4+y,"hp1",item_location::kStored,item_panel::kInventory,x);f.row=y;items.push_back(f);}
 held=item(2,"lbl",item_location::kCursor,0,0);
 check(!d2d::rules::equip(t,items,held,8,w,8));
 check(held&&held->id==2);
 check(count_loc(items,item_location::kBelt)==16);
 check(std::ranges::any_of(items,[&](const Item& i){return i.id==1&&i.location==item_location::kEquipped;}));
 // Empty smaller belt succeeds.
 items={item(1,"hbl",item_location::kEquipped,0,0,8)};
 held=item(2,"lbl",item_location::kCursor,0,0);
 check(d2d::rules::equip(t,items,held,8,w,8));
 check(items.size()==1&&items[0].id==2&&items[0].slot==8);
 std::puts("PASS: 16->8 overflow rescued to inventory, full inventory refuses, empty smaller belt equips");
}
