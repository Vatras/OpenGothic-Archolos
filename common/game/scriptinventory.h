#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace ScriptInventory {
  // IDs 1 and 2 select weapons. Spell shortcuts 3 through 0 use IDs 3..10.
  // An empty melee slot means fists. A spent scroll must leave no selection.
  template<class T, size_t N>
  T** restoreActive(uint8_t id, T*& melee, T*& range, T* (&spells)[N]) {
    if(id==1)
      return &melee;
    if(id==2)
      return &range;
    if(id>=3 && id<3+N && spells[id-3]!=nullptr)
      return &spells[id-3];
    return nullptr;
    }

  template<class T, size_t N>
  uint8_t activeId(T* const* active, T* const& melee, T* const& range, T* const (&spells)[N]) {
    if(active==&melee)
      return 1;
    if(active==&range)
      return 2;
    for(size_t i=0; i<N; ++i)
      if(active==&spells[i] && spells[i]!=nullptr)
        return uint8_t(3+i);
    return 255;
    }

  // Bulk transfers repeatedly read slot zero as the source inventory shrinks.
  template <class Inventory, class Store>
  int readSlot(Inventory& inventory, int slot, Store store) {
    auto* item = slot < 0 ? nullptr : inventory.itemAt(size_t(slot));
    store(item);
    return item != nullptr ? int(item->count()) : 0;
    }

  template <class Items>
  void clearNpc(Items& items, bool includeMissionItems) {
    Items kept;
    for(auto& item : items) {
      if(item->isEquipped() || (item->isMission() && !includeMissionItems))
        kept.emplace_back(std::move(item));
      }
    items = std::move(kept);
    }

  template <class Vm, class GetWorld>
  void createItems(Vm& vm, std::string_view tag, int item, int amount, GetWorld getWorld) {
    if(tag.empty() || item <= 0 || amount <= 0)
      return;
    auto* symbol = vm.find_symbol_by_index(uint32_t(item));
    using Type = decltype(symbol->type());
    // First insertion may precede the creation of a live instance.
    if(symbol == nullptr || symbol->type() != Type::INSTANCE)
      return;
    for(size_t depth = 0; symbol != nullptr && depth < vm.size(); ++depth) {
      if(symbol->type() == Type::CLASS)
        break;
      symbol = vm.find_symbol_by_index(symbol->parent());
      }
    if(symbol == nullptr || symbol->name() != "C_ITEM")
      return;
    auto& world = getWorld();
    for(uint32_t i = 0; auto* obj = world.mobsiById(i); ++i) {
      if(obj->isContainer() && obj->tag() == tag) {
        obj->inventory().addItem(size_t(item), size_t(amount), world);
        return;
        }
      }
    }
  } // namespace ScriptInventory
