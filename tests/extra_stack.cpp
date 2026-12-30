// SPDX-License-Identifier: GPL-3.0-or-later
#include <world.hpp>
#include <cstdio>
#include <stdexcept>
using namespace d2d::game;using namespace d2d::d2s;namespace rule=d2d::rules;
#define CHECK(x) do{if(!(x))throw std::runtime_error("extra_stack line "+std::to_string(__LINE__));}while(false)
static Item item(const char* code){Item i;i.code=code;i.quality=2;i.identified=true;i.uid=123;i.location=item_location::kStored;i.panel=item_panel::kInventory;return i;}
int main(){
 rule::Tables t;
 t.item_base["jav"].stackable=true;t.item_base["jav"].max_stack=80;t.item_base["jav"].cost=10000;
 t.item_base["tbk"].stackable=true;t.item_base["tbk"].max_stack=20;t.item_base["tbk"].cost=10000;
 t.item_base["tsc"].cost=100;
 Item jav=item("jav");jav.id=1;
 CHECK(rule::total_max_stack(t,jav)==80); // no bonus
 jav.props={{254,0,60}};
 CHECK(rule::total_max_stack(t,jav)==140); // base + stat 254
 jav.props={{254,0,30},{254,0,30},{254,1,999}};
 CHECK(rule::total_max_stack(t,jav)==140); // summed, param!=0 ignored
 jav.props={{254,0,1000}};
 CHECK(rule::total_max_stack(t,jav)==511); // upper clamp
 jav.props={{254,0,-1000}};
 CHECK(rule::total_max_stack(t,jav)==1); // lower clamp
 jav.props.clear();jav.socketed_items={item("jav")};jav.socketed_items[0].props={{254,0,10}};
 CHECK(rule::total_max_stack(t,jav)==90); // socketed child's stat counts
 jav.socketed_items.clear();
 Item unknown=item("zzz");CHECK(rule::total_max_stack(t,unknown)==0);
 // Tome at base max but with +5 extra_stack must still accept scrolls up to 25.
 Item book=item("tbk");book.quantity=20;book.props={{254,0,5}};
 CHECK(rule::total_max_stack(t,book)==25);
 std::vector<Item> bag{book};
 rule::Store shop;shop.tab=0;shop.perm={"tsc"};Item scroll=item("tsc");scroll.quantity=1;shop.tabs[0]={scroll};
 Stats stats;stats.values[kGold]=1000000;
 CHECK(rule::store_fill(t,shop,0,bag,stats,4)==5);
 CHECK(bag.size()==1&&bag[0].quantity==25);
 std::puts("PASS extra_stack: stat 254 adds to max_stack, clamps 1..511, param/socket handling, tome fill honors bonus");
 return 0;
}
