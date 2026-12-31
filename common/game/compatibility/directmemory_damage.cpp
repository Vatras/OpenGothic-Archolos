// Adapted from the damage callbacks in borsuczyna/OpenGothic-Android, touch-ui 8eb9b4a.
#include "directmemory.h"

#include <algorithm>
#include <cstdlib>

#include <Tempest/Log>
#include <bit>

#include "world/bullet.h"
#include "world/world.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"

using Damage = DamageCalculator::Damage;

auto GameScript::damageValue(Npc& attacker, Npc& victim, const Bullet* bullet, bool spell, int32_t spellId,
                             Damage& damage, CollideMask mask, bool& dontKill) -> DamageCalculator::Val {
  // Projectile damage already includes the spell level. Hooks edit a per-hit copy.
  if(bullet != nullptr)
    damage = bullet->damage();
  if(dma)
    return dma->damageValue(attacker, victim, bullet, spell, spellId, damage, mask, dontKill);
  return DamageCalculator::damageValue(attacker, victim, bullet, spell, damage, mask);
  }

bool DirectMemory::registerDamageHook(int address, const zenkit::DaedalusSymbol& fn) {
  if(fn.type() != zenkit::DaedalusDataType::FUNCTION || fn.count() != 0)
    return false;
  DamagePhase phase;
  if(address == 0x6660E0 && fn.name() == "ONDAMAGE_HOOK")
    phase = BeforeDamage;
  else if(address == 0x66E220 && fn.name() == "ONDAMAGESCRIPT_HOOK")
    phase = AfterDamage;
  else if(address == 0x681DA0 && fn.name() == "CREATEFALLDAMAGE_HOOK")
    phase = FallDamage;
  else if(address == 0x72FF60 && fn.name() == "OCNPC__CHANGEATTRIBUTE_HOOK")
    phase = ChangeAttribute;
  else
    return false;
  const auto* enabled = std::getenv("ARCHOLOS_DAMAGE_HOOKS");
  if(!enabled || std::string_view(enabled) != "1")
    return false;
  auto& hooks = damageHooks[phase];
  if(std::find(hooks.begin(), hooks.end(), fn.index()) == hooks.end())
    hooks.push_back(fn.index());
  return true;
  }

int32_t GameScript::filterLethalDamage(Npc& npc, int32_t delta) {
  return dma ? dma->filterLethalDamage(npc, delta) : delta;
  }

int32_t DirectMemory::filterLethalDamage(Npc& npc, int32_t delta) {
  if(damageHooks[ChangeAttribute].empty())
    return delta;
  const auto ptr = handles.pointerTo(npc.handlePtr());
  if(!ptr)
    return delta;
  // oCNpc::ChangeAttribute passes the attribute and signed delta on the
  // stack. The registered script can replace the latter before application.
  const auto stack = mem32.alloc(12, "attribute change");
  if(!stack)
    return delta;
  struct Release final {
    Mem32& mem;
    ptr32_t ptr;
    ~Release() { mem.free(ptr); }
    } release{mem32,stack};
  mem32.writeInt(stack + 4, ATR_HITPOINTS);
  mem32.writeInt(stack + 8, delta);
  fireDamage(ChangeAttribute, ptr, stack);
  return mem32.readInt(stack + 8);
  }

bool GameScript::prepareFallDamage(Npc& npc, float verticalSpeed) {
  return dma && dma->prepareFallDamage(npc, verticalSpeed);
  }

bool DirectMemory::prepareFallDamage(Npc& npc, float verticalSpeed) {
  if(damageHooks[FallDamage].empty())
    return false;
  // MoveAlgo reports every landing, including harmless steps. The callback
  // can kill an actor directly, so only dispatch on a damaging drop.
  const auto& guild = npc.world().script().guildVal();
  const auto id = npc.guild();
  const float height = verticalSpeed*verticalSpeed/(2.f*DynamicWorld::gravity);
  if((height-float(guild.falldown_height[id]))*float(guild.falldown_damage[id]) < 100.f)
    return true;
  // oCNpc::CreateFallDamage takes the falling NPC in ECX. The script
  // updates its protection before the damage calculator reads it.
  const auto ptr = handles.pointerTo(npc.handlePtr());
  if(ptr==0)
    return false;
  fireDamage(FallDamage, ptr, 0);
  return true;
  }

void DirectMemory::fireDamage(DamagePhase phase, ptr32_t victim, ptr32_t stack) {
  const auto functions = damageHooks[phase];
  if(functions.empty())
    return;
  struct Register final {
    const char*             name;
    int32_t                 value;
    zenkit::DaedalusSymbol* symbol   = nullptr;
    int32_t                 previous = 0;
    };
  Register regs[] = {{"EAX",0},{"ECX",int32_t(victim)},{"EDX",0},{"EBX",0},
                     {"ESP",int32_t(stack)},{"EBP",0},{"ESI",0},{"EDI",0}};
  auto gi = vm.unsafe_get_gi();
  auto self  = vm.global_self()->get_instance();
  auto other = vm.global_other()->get_instance();
  auto item  = vm.global_item()->get_instance();
  for(auto& r:regs) {
    auto* sym = vm.find_symbol_by_name(r.name);
    if(!sym || sym->type() != zenkit::DaedalusDataType::INT)
      continue;
    r.symbol   = sym;
    r.previous = sym->get_int();
    sym->set_int(r.value);
    }
  for(auto i:functions) {
    if(auto* sym = vm.find_symbol_by_index(i)) {
      try {
        if(phase == ChangeAttribute)
          vm.invoke_queued(sym, [] {});
        else
          vm.call_function(sym);
        } catch(const std::exception& e) {
        Tempest::Log::e("Damage hook failed ", sym->name(), ": ", e.what());
        }
      }
    }
  for(auto& r : regs)
    if(r.symbol)
      r.symbol->set_int(r.previous);
  vm.unsafe_set_gi(gi);
  vm.global_self()->set_instance(self);
  vm.global_other()->set_instance(other);
  vm.global_item()->set_instance(item);
  }

auto DirectMemory::damageValue(Npc& attacker, Npc& victim, const Bullet* bullet, bool spell, int32_t spellId,
                               Damage& damage, CollideMask mask, bool& dontKill) -> DamageCalculator::Val {
  auto calculate = [&] { return DamageCalculator::damageValue(attacker,victim,bullet,spell,damage,mask); };
  if(damageHooks[BeforeDamage].empty() && damageHooks[AfterDamage].empty())
    return calculate();
  auto* cls = vm.find_symbol_by_name("OSDAMAGEDESCRIPTOR");
  if(!cls || cls->class_size() > 4096)
    return calculate();
  const uint32_t size = std::max<uint32_t>(160, cls->class_size());
  const auto     desc = mem32.alloc(size + 32, "damage event");
  if(!desc)
    return calculate();
  struct Release final {
    Mem32&  mem;
    ptr32_t ptr;
    ~Release() { mem.free(ptr); }
    } release{mem32,desc};
  auto field = [&](const char* name, uint32_t bytes=4) -> ptr32_t {
    auto*   s = vm.find_symbol_by_name(std::string("OSDAMAGEDESCRIPTOR.") + name);
    if(!s || s->offset_as_member() > size - bytes)
      return 0;
    return desc + s->offset_as_member();
  };
  auto put = [&](const char* name, int32_t value) {
    if(auto p = field(name))
      mem32.writeInt(p, value);
  };

  const auto src = handles.pointerTo(attacker.handlePtr());
  const auto dst = handles.pointerTo(victim.handlePtr());
  if(!src || !dst)
    return calculate();
  auto* weapon = attacker.activeWeapon();
  put("DWFIELDSVALID", 0xFFFF);
  put("PVOBATTACKER", int32_t(src));
  put("PNPCATTACKER", int32_t(src));
  put("PVOBHIT", int32_t(dst));
  if(!spell && weapon)
    put("PITEMWEAPON", int32_t(handles.pointerTo(weapon->handlePtr())));
  put("NSPELLID", spell ? spellId : 0);
  put("NSPELLCAT", spell ? gameScript.spellDesc(spellId).spell_type : 0);
  put("NSPELLLEVEL", spell ? 1 : 0);
  put("ENUMODEDAMAGE", spell ? gameScript.spellDesc(spellId).damage_type : DamageCalculator::damageTypeMask(attacker));
  put("ENUMODEWEAPON", spell ? 8 : (bullet ? 4 : (weapon ? 2 : 1)));
  put("FDAMAGEMULTIPLIER", std::bit_cast<int32_t>(1.f));
  put("BDAMAGEDONTKILL", dontKill ? 1 : 0);
  const auto values = field("ARYDAMAGE", sizeof(damage.val));
  float      total  = 0;
  for(uint32_t i=0;i<zenkit::DamageType::NUM;++i) {
    const auto v = (bullet || spell) ? damage[i] : attacker.handle().damage[i];
    total += float(v);
    if(values)
      mem32.writeInt(values + 4 * i, v);
    }
  put("FDAMAGETOTAL", std::bit_cast<int32_t>(total));
  const auto stack = desc + size;
  mem32.writeInt(stack + 4, int32_t(desc));
  fireDamage(BeforeDamage, dst, stack);
  if(spell && values)
    for(uint32_t i = 0; i < zenkit::DamageType::NUM; ++i)
      damage[i] = mem32.readInt(values + 4 * i);
  auto result = calculate();
  mem32.writeInt(stack + 4, int32_t(desc));
  fireDamage(AfterDamage, dst, stack);
  if(auto p = field("BDAMAGEDONTKILL"))
    dontKill = mem32.readInt(p) != 0;
  if(std::getenv("ARCHOLOS_TEST"))
    Tempest::Log::i("DAMAGE victim=", victim.handle().id, " spell=", spellId, " hit=", int(result.hasHit),
                    " value=", result.value, " hp=", victim.handle().attribute[0]);
  return result;
  }
