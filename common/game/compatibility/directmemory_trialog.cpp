// Trialogue adapter from borsuczyna/OpenGothic-Android, touch-ui 8eb9b4a.
#include "directmemory.h"
#include "world/objects/npc.h"
#include "world/world.h"
#include "gothic.h"
#include <algorithm>
#include <Tempest/Log>

using namespace Tempest;

auto DirectMemory::triaRedirect(Npc* npc) -> Npc* {
  if(triaCurrent==nullptr || npc==nullptr || npc!=triaOriginal)
    return npc;
  // LeGo restores the original speaker before queued commands run. Otherwise
  // a final guest in Q102 can receive the routine change and camera unlock.
  if(triaFinishing)
    return npc;
  auto* running = vm.find_symbol_by_name("TRIA_RUNNING");
  if(running==nullptr || running->get_int()==0)
    return npc;
  return triaCurrent;
  }

bool DirectMemory::trialogFinishPending() const {
  auto* running = vm.find_symbol_by_name("TRIA_RUNNING");
  return triaFinishing && running!=nullptr && running->get_int()!=0;
  }

void DirectMemory::setupTrialogFunctions() {
  auto safe = [&](std::string_view name, auto hook) {
    auto f = vm.find_symbol_by_name(name);
    if(f==nullptr || f->type()!=zenkit::DaedalusDataType::FUNCTION)
      return;
    try {
      vm.override_function(name,hook);
      }
    catch(const std::exception& e) {
      // the function of the same name is another one in this mod (Xeres' Return, Odyssee: oCNpc_RemoveFromSlot of their Ikarus
      // returns nothing, the one of CoM an int): the hook is for CoM, the function of the mod stays; the exception ended the
      // start of a new game ("loading error: external OCNPC_REMOVEFROMSLOT has illegal return type")
      Log::i("DMA: ",name," is not the function of CoM here, it is left to the scripts (",e.what(),")");
      }
    };
  if(vm.find_symbol_by_name("TRIA_NEXT")==nullptr)
    return;

  auto intVar = [this](std::string_view name) -> int {
    auto* s = vm.find_symbol_by_name(name);
    return s!=nullptr && s->type()==zenkit::DaedalusDataType::INT ? s->get_int() : 0;
    };
  auto npcAt = [this](ptr32_t ptr) -> Npc* {
    auto inst = handles.instanceAt(ptr);
    if(inst==nullptr || dynamic_cast<zenkit::INpc*>(inst.get())==nullptr || inst->user_ptr==nullptr)
      return nullptr;
    return reinterpret_cast<Npc*>(inst->user_ptr);
    };

  // the swaps of the memory are not needed
  safe("_TRIA_COPY",         [](int, int){});
  safe("_TRIA_COPYNPC",      [](int){});
  safe("_TRIA_NEXT",         [](int){});
  safe("_TRIA_UPDATEVISUAL", [](std::shared_ptr<zenkit::INpc>, int){});

  safe("TRIA_NEXT", [=,this](std::shared_ptr<zenkit::INpc> ref) {
    if(intVar("TRIA_RUNNING")==0 || ref==nullptr || ref->user_ptr==nullptr)
      return;
    auto* next = reinterpret_cast<Npc*>(ref->user_ptr);
    auto* hero = gameScript.world().player();
    auto* self = npcAt(ptr32_t(intVar("TRIA_SELF")));
    if(next==nullptr || hero==nullptr || self==nullptr || next==hero)
      return;
    if(triaOriginal!=self) {
      triaOriginal = self;
      triaCurrent  = self;
      }

    // what was said goes first (TRIA_Wait), then the next one begins
    auto* cur = triaCurrent;
    hero->aiWaitTillEnd(*cur);
    cur ->aiWaitTillEnd(*hero);
    hero->aiWaitTillEnd(*cur);
    if(next!=cur)
      next->aiWaitTillEnd(*hero);
    triaCurrent = next;
    if(next!=self)
      Gothic::inst().onDialogGuest(*next);
    });

  safe("TRIA_FINISH", [this,intVar,npcAt]() {
    auto* original = vm.find_symbol_by_name("TRIA_FINISH");
    auto* hero = gameScript.world().player();
    const bool running = intVar("TRIA_RUNNING")!=0;
    std::vector<Npc*> participants;
    auto add = [&](Npc* npc) {
      if(npc!=nullptr && npc!=hero && std::find(participants.begin(),participants.end(),npc)==participants.end())
        participants.push_back(npc);
      };
    add(triaOriginal);
    add(triaCurrent);
    add(npcAt(ptr32_t(intVar("TRIA_SELF"))));
    if(auto* pointers = vm.find_symbol_by_name("TRIA_NPCPTR")) {
      const auto count = std::clamp(intVar("TRIA_CPTR"),0,int(pointers->count()));
      for(int i=0; i<count; ++i)
        add(npcAt(ptr32_t(pointers->get_int(uint16_t(i)))));
      }

    // Run the original no-argument bytecode, deliberately bypassing this
    // override: it keeps LeGo's validation, TRIA_Wait and camera untrigger,
    // and queues _TRIA_Finish on the hero.
    vm.unsafe_call(original);
    if(!running || hero==nullptr)
      return;
    triaFinishing = true;

    // Logical speakers have separate queues here; LeGo swaps their original
    // engine object in place. Commands queued after TRIA_Finish (notably
    // Q102_ChangeRoutine and AI_StopProcessInfos) must wait for the hero's
    // queued cleanup, rather than ending ZS_TALK with TRIA_RUNNING still 1.
    for(auto* npc:participants)
      npc->aiWaitTillEnd(*hero);
    // Some scripts (e.g. SQ508) request a close before TRIA_Finish.
    // Both queues must reach the cleanup even when the close is on HERO.
    hero->deferDialogClose();
    for(auto* npc:participants)
      npc->deferDialogClose();
    Log::d("TRIA_Finish: queued completion before post-dialog commands for ",participants.size()," participants");
    });

  finishTrialog = [this,intVar,npcAt]() {
    if(auto* hero = gameScript.world().player())
      hero->aiPush(AiQueue::aiStopLookAt());
    // CoM's embedded _TRIA_Finish restores invited NPCs' AIV_INVINCIBLE.
    // The last table entry is the original SELF, which was not initialized as
    // a guest and must retain its own flag.
    if(auto* pointers = vm.find_symbol_by_name("TRIA_NPCPTR")) {
      auto* invincible = vm.find_symbol_by_name("AIV_INVINCIBLE");
      const int flag = invincible==nullptr ? -1 : invincible->get_int();
      const auto count = std::clamp(intVar("TRIA_CPTR"),1,int(pointers->count())+1)-1;
      for(int i=0; i<count; ++i) {
        if(auto* npc = npcAt(ptr32_t(pointers->get_int(uint16_t(i))))) {
          npc->aiPush(AiQueue::aiStopLookAt());
          if(npc!=triaOriginal && flag>=0 && size_t(flag)<std::size(npc->handle().aivar))
            npc->handle().aivar[flag] = 0;
          }
        }
      }
    if(auto* s = vm.find_symbol_by_name("TRIA_RUNNING"))
      s->set_int(0);
    if(auto* s = vm.find_symbol_by_name("TRIA_CPTR"))
      s->set_int(0);
    triaCurrent  = nullptr;
    triaOriginal = nullptr;
    triaFinishing = false;
    };
  safe("_TRIA_FINISH",finishTrialog);
  }
