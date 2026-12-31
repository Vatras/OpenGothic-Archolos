#include "game/compatibility/instancehandles.h"

#include <zenkit/addon/daedalus.hh>
#include <limits>

int main() {
  Mem32           mem;
  InstanceHandles handles(mem);
  auto            hero  = std::make_shared<zenkit::INpc>();
  auto            other = std::make_shared<zenkit::INpc>();
  auto            item  = std::make_shared<zenkit::IItem>();

  handles.bindNpcAttributes(96);
  if(handles.attributeAddress(hero, 0) != 0)
    return 1;
  handles.setup();
  if(handles.attributeAddress(nullptr, 0) || handles.attributeAddress(item, 0) || handles.attributeAddress(hero, 8))
    return 2;

  const auto base = handles.attributeAddress(hero, 0);
  const auto str  = handles.attributeAddress(hero, 4);
  if(base != handles.pointerTo(hero) + 96 || str != base + 16 || handles.instanceAt(str) != hero)
    return 3;

  hero->attribute[4] = 13;
  if(mem.readInt(str) != 13)
    return 4;
  hero->attribute[4] = 19;
  hero->attribute[7] = 45;
  if(mem.readInt(str) != 19)
    return 5;
  mem.writeInt(str, 10);
  if(hero->attribute[4] != 10 || hero->attribute[7] != 45)
    return 6;

  const auto dst      = handles.attributeAddress(other, 7);
  hero->attribute[4]  = 22;
  other->attribute[0] = 100;
  mem.copyBytes(str, dst, 4);
  if(other->attribute[7] != 22 || other->attribute[0] != 100 || hero->attribute[7] != 45)
    return 7;
  hero->attribute[4] = 31;
  mem.writeInt(base - 4, 17);
  if(hero->attribute[4] != 31 || mem.readInt(str) != 31)
    return 8;

  Mem32           second;
  InstanceHandles invalid(second);
  invalid.setup();
  for(uint32_t offset : {0u, 3u, InstanceHandles::SlotSize - 1, std::numeric_limits<uint32_t>::max()}) {
    invalid.bindNpcAttributes(offset);
    if(invalid.attributeAddress(hero, 0))
      return 9;
    }
  }
