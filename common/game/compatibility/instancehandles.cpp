#include "instancehandles.h"

#include <cstring>

#include <Tempest/Log>

#include <zenkit/addon/daedalus.hh>

namespace {
// Gothic 2: the tables of virtual functions, see oCNpc_vtbl and oCItem_vtbl of Ikarus
constexpr int32_t OCNPC_VTBL  = 8640292;
constexpr int32_t OCITEM_VTBL = 8636420;
}

InstanceHandles::InstanceHandles(Mem32& mem) : mem(mem) {
  }

void InstanceHandles::setup() {
  mem.setCallbackR(Mem32::Type::instanceHandle,[this](Slot& s, uint32_t i) {
    fill(s,i);
    });
  mem.setCallbackW(Mem32::Type::instanceHandle,[this](Slot& s, uint32_t i) {
    if(i >= entries.size() || !entries[i].inst)
      return;
    if(attributeOffset != 0) {
      // Mem32 refreshes the slot immediately before a partial write.
      if(auto* npc = dynamic_cast<zenkit::INpc*>(entries[i].inst.get()))
        std::memcpy(npc->attribute, s.raw + attributeOffset, sizeof(npc->attribute));
      }
    if(sync)
      sync(s.raw, *entries[i].inst, true);
    });

  entries.resize(SlotCount);
  base = mem.alloc(SlotCount*SlotSize,Mem32::Type::instanceHandle,"oCNpc, oCItem");
  }

void InstanceHandles::fill(Slot& s, uint32_t i) {
  // the rest of the object reads as zeroes
  const int32_t vtbl = (i<entries.size() && entries[i].inst!=nullptr) ? entries[i].vtbl : 0;
  std::memcpy(s.raw,&vtbl,sizeof(int32_t));
  if(i >= entries.size() || !entries[i].inst)
    return;
  if(attributeOffset != 0) {
    if(auto* npc = dynamic_cast<zenkit::INpc*>(entries[i].inst.get()))
      std::memcpy(s.raw + attributeOffset, npc->attribute, sizeof(npc->attribute));
    }
  if(sync)
    sync(s.raw, *entries[i].inst, false);
  }

void InstanceHandles::bindNpcAttributes(uint32_t offset) {
  if(offset >= sizeof(int32_t) && offset <= SlotSize - sizeof(zenkit::INpc::attribute))
    attributeOffset = offset;
  }

auto InstanceHandles::attributeAddress(const std::shared_ptr<zenkit::DaedalusInstance>& inst, uint32_t index) -> ptr32_t {
  if(attributeOffset == 0 || index >= std::extent_v<decltype(zenkit::INpc::attribute)> ||
     dynamic_cast<zenkit::INpc*>(inst.get()) == nullptr) {
    return 0;
    }
  const auto handle = pointerTo(inst);
  return handle == 0 ? 0 : handle + attributeOffset + index * uint32_t(sizeof(int32_t));
  }

auto InstanceHandles::pointerTo(const std::shared_ptr<zenkit::DaedalusInstance>& inst) -> ptr32_t {
  if(inst==nullptr || base==0)
    return 0;

  auto it = index.find(inst.get());
  if(it!=index.end())
    return base + it->second*SlotSize;

  int32_t vtbl = 0;
  if(dynamic_cast<zenkit::INpc*>(inst.get())!=nullptr)
    vtbl = OCNPC_VTBL;
  else if(dynamic_cast<zenkit::IItem*>(inst.get())!=nullptr)
    vtbl = OCITEM_VTBL;
  else
    return 0;

  const uint32_t i = takeSlot();
  if(i>=entries.size())
    return 0;
  if(entries[i].inst!=nullptr)
    index.erase(entries[i].inst.get());
  else
    ++used;
  entries[i].inst = inst;
  entries[i].vtbl = vtbl;
  index[inst.get()] = i;
  return base + i*SlotSize;
  }

/// A free slot, else a slot of an object that nobody else keeps (it is gone from the world), the oldest first, so that an
/// old pointer stays the pointer of its object as long as possible. Never replace a living object with an unrelated one.
auto InstanceHandles::takeSlot() -> uint32_t {
  for(uint32_t n=0; n<SlotCount; ++n) {
    const uint32_t i = (cursor+n) % SlotCount;
    if(entries[i].inst==nullptr || entries[i].inst.use_count()==1) {
      cursor = (i+1) % SlotCount;
      return i;
      }
    }

  Tempest::Log::e("InstanceHandles: all ",SlotCount," slots belong to living objects; cannot allocate another handle");
  return uint32_t(-1);
  }

bool InstanceHandles::contains(ptr32_t address) const {
  return base!=0 && base<=address && address<base+SlotCount*SlotSize;
  }

auto InstanceHandles::instanceAt(ptr32_t address) const -> std::shared_ptr<zenkit::DaedalusInstance> {
  if(!contains(address))
    return nullptr;
  const uint32_t i = (address-base)/SlotSize;
  return entries[i].inst;
  }
