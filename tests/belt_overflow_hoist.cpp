// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-027: hoisted `occupied` scratch vector in World::reconcile_belt must
// produce exactly the same overflow placements as a fresh vector per
// overflow, and the source must declare it once before the loop and clear()
// it before repopulating.
#include <rules.hpp>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace d2d::d2s;
void check(bool b){if(!b)throw std::runtime_error("belt overflow hoist invariant");}

Item make(int id,const char* code,int loc,int panel,int col,int row){
  Item i;i.id=id;i.code=code;i.location=loc;i.panel=panel;i.column=col;i.row=row;return i;
}
// Mirror of reconcile_belt's overflow placement, parameterized on whether
// the scratch vector is hoisted (clear) or fresh per iteration.
std::vector<std::pair<int,int>> simulate(std::vector<Item> items,int boxes,bool hoisted,
                                         std::size_t* retained_capacity){
  d2d::rules::Tables tables;
  tables.item_info["hp1"]={};tables.item_info["hp1"].width=1;tables.item_info["hp1"].height=1;
  tables.item_info["mp1"]={};tables.item_info["mp1"].width=1;tables.item_info["mp1"].height=1;
  std::vector<const Item*> occupied;
  std::vector<std::pair<int,int>> placed;
  for(std::size_t i=0;i<items.size();){
    if(items[i].location!=item_location::kBelt||items[i].column<boxes){++i;continue;}
    Item overflow=std::move(items[i]);items.erase(items.begin()+std::ptrdiff_t(i));
    if(!hoisted) occupied = std::vector<const Item*>(); // fresh allocation per overflow
    else occupied.clear(); // hoisted: reuse capacity
    for(const auto& item:items)
      if(item.location==item_location::kStored&&item.panel==item_panel::kInventory)occupied.push_back(&item);
    const auto size=d2d::rules::item_size(tables,overflow.code);
    const auto [column,row]=d2d::rules::free_spot(tables,occupied,10,4,size.first,size.second);
    check(column>=0);
    overflow.location=item_location::kStored;overflow.panel=item_panel::kInventory;
    overflow.column=column;overflow.row=row;overflow.slot=0;
    placed.emplace_back(column,row);items.push_back(std::move(overflow));
  }
  if(retained_capacity) *retained_capacity=occupied.capacity();
  return placed;
}

int main(int argc,char** argv){
  const std::vector<Item> start{
    make(1,"hp1",item_location::kStored,item_panel::kInventory,0,0),
    make(2,"hp1",item_location::kBelt,0,4,0),
    make(3,"mp1",item_location::kBelt,0,5,0),
    make(4,"hp1",item_location::kBelt,0,3,0), // below boxes: untouched
  };
  std::size_t cap=0;
  const auto hoisted=simulate(start,4,true,&cap);
  const auto fresh=simulate(start,4,false,nullptr);
  check(hoisted==fresh);                 // identical placement order
  check(hoisted.size()==2);              // both overflows placed
  check(hoisted[0]!=hoisted[1]);         // second sees first's placement
  check(cap>=2);                         // scratch capacity retained, not reset per overflow
  if(argc>=2){
    std::ifstream in(argv[1]);check(bool(in));
    const std::string src{std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
    const std::size_t fn=src.find("void World::reconcile_belt");
    check(fn!=std::string::npos);
    const std::size_t end=src.find("\n}\n",fn);check(end!=std::string::npos);
    const std::string body=src.substr(fn,end-fn);
    const std::string decl="std::vector<const d2d::d2s::Item*> occupied;";
    check(body.find(decl)!=std::string::npos);
    check(body.find(decl,body.find(decl)+1)==std::string::npos); // declared once
    const std::size_t loop=body.find("for(std::size_t i=0");
    check(loop!=std::string::npos&&body.find(decl)<loop);       // hoisted before loop
    const std::size_t clear=body.find("occupied.clear();");
    check(clear!=std::string::npos&&clear>loop);                // cleared inside loop
    check(clear<body.find("occupied.push_back"));               // before repopulating
  }
  std::puts("PASS: hoisted occupied preserves overflow placement order and is cleared per overflow");
}
