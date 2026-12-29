#include "game/scriptinventory.h"

#include <map>
#include <memory>
#include <vector>

struct Stack {
  int  id       = 0;
  int  quantity = 0;
  bool equipped = false;
  bool mission  = false;

  int  count() const { return quantity; }
  bool isEquipped() const { return equipped; }
  bool isMission() const { return mission; }
  };

struct Bag {
  std::vector<std::unique_ptr<Stack>> items;

  Stack* itemAt(size_t slot) const {
    return slot < items.size() ? items[slot].get() : nullptr;
    }
  };

enum class Kind { CLASS, INSTANCE, PROTOTYPE };

struct Symbol {
  Kind             kind;
  std::string_view label;
  uint32_t         base;

  Kind             type() const { return kind; }
  std::string_view name() const { return label; }
  uint32_t         parent() const { return base; }
  };

struct Vm {
  const std::vector<Symbol> symbols = {
    {Kind::CLASS, "C_ITEM", 0}, {Kind::INSTANCE, "COIN", 2}, {Kind::PROTOTYPE, "MONEY", 0},
    {Kind::INSTANCE, "BOW", 0}, {Kind::CLASS, "C_NPC", 4}, {Kind::INSTANCE, "GUARD", 4},
    {Kind::INSTANCE, "CYCLE", 6},
    };

  size_t size() const { return symbols.size(); }

  const Symbol* find_symbol_by_index(uint32_t id) const {
    return id < size() ? &symbols[id] : nullptr;
    }
  };

struct TestWorld;
struct Mob {
  bool                     container = false;
  std::map<size_t, size_t> items;

  bool             isContainer() const { return container; }
  std::string_view tag() const { return "CHEST"; }
  Mob&             inventory() { return *this; }

  void addItem(size_t id, size_t count, TestWorld&) {
    items[id] += count;
    }
  };

struct TestWorld {
  Mob objects[3] = {{false, {}}, {true, {}}, {true, {}}};

  Mob* mobsiById(uint32_t index) {
    return index < 3 ? &objects[index] : nullptr;
    }
  };

int main() {
  Stack scroll{};
  Stack* melee = nullptr;
  Stack* range = nullptr;
  Stack* spells[8] = {};
  for(bool occupied : {false,true}) {
    for(auto& slot : spells)
      slot = occupied ? &scroll : nullptr;
    for(unsigned id=0; id<256; ++id) {
      auto** active = ScriptInventory::restoreActive(uint8_t(id),melee,range,spells);
      auto** expected = id==1 ? &melee : id==2 ? &range :
                        (occupied && id>=3 && id<=10 ? &spells[id-3] : nullptr);
      if(active!=expected || ScriptInventory::activeId(active,melee,range,spells)!=(expected ? id : 255u))
        return 20;
      }
    }
  for(auto& slot : spells) {
    auto** selected = &slot;
    slot = nullptr;
    if(ScriptInventory::activeId(selected,melee,range,spells)!=255)
      return 21;
    }

  Vm        vm;
  TestWorld world;
  auto create = [&](int id, int amount, std::string_view tag = "CHEST") {
    ScriptInventory::createItems(vm, tag, id, amount, [&]() -> TestWorld& { return world; });
    };

  create(1, 0);
  create(1, -3);
  create(1, 4, "");
  create(1, 4, "MISSING");
  for(int id : {-1, 0, 2, 4, 5, 6, 99})
    create(id, 4);
  for(auto& obj : world.objects)
    if(!obj.items.empty())
      return 1;

  Bag bag;
  bag.items.push_back(std::make_unique<Stack>(1, 7));
  bag.items.push_back(std::make_unique<Stack>(3, 2));
  Stack* current = bag.itemAt(0);
  auto read = [&](int slot) {
    return ScriptInventory::readSlot(bag, slot, [&](Stack* item) { current = item; });
    };
  if(read(-1) != 0 || current != nullptr || read(2) != 0 || current != nullptr)
    return 2;

  auto& target = world.objects[1].items;
  while(!bag.items.empty()) {
    const int count = read(0);
    if(current != bag.items.front().get() || count != current->quantity)
      return 3;
    create(current->id, count);
    bag.items.erase(bag.items.begin());
    size_t total = target[1] + target[3];
    for(auto& item : bag.items)
      total += size_t(item->quantity);
    if(total != 9)
      return 4;
    }
  if(read(0) != 0 || current != nullptr || target[1] != 7 || target[3] != 2)
    return 5;
  create(1, 5);
  if(target[1] != 12 || !world.objects[0].items.empty() || !world.objects[2].items.empty())
    return 6;

  bag.items.push_back(std::make_unique<Stack>(1, 3));
  bag.items.push_back(std::make_unique<Stack>(3, 1, true));
  bag.items.push_back(std::make_unique<Stack>(1, 1, false, true));
  ScriptInventory::clearNpc(bag.items, false);
  if(bag.items.size() != 2 || !bag.items[0]->isEquipped() || !bag.items[1]->isMission())
    return 7;
  ScriptInventory::clearNpc(bag.items, true);
  return bag.items.size() == 1 && bag.items[0]->isEquipped() ? 0 : 8;
  }
