#include "triggerscript.h"

#include <zenkit/vobs/Trigger.hh>
#include <Tempest/Log>

#include "world/objects/npc.h"
#include "world/world.h"

TriggerScript::TriggerScript(Vob* parent, World &world, const zenkit::VTriggerScript& data, Flags flags)
  :AbstractTrigger(parent,world,data,flags) {
  function = data.function;
  }

void TriggerScript::onIntersect(Npc& npc) {
  // Archolos puts some arrival points inside the return portal. The zone
  // already tracks this contact and will rearm when the player walks out.
  if(npc.landedAtPortal() && function.find("_TELEPORT_")!=std::string::npos)
    return;
  AbstractTrigger::onIntersect(npc);
  }

void TriggerScript::onTrigger(const TriggerEvent &evt) {
  AbstractTrigger::onTrigger(evt);
  try {
    if(!function.empty()) {
      auto actor = evt.actor.lock();
      if(actor && actor->user_ptr)
        world.script().useInteractive(actor,function);
      else
        world.script().getVm().call_function(function);
      }
    }
  catch(const std::exception& e){
    Tempest::Log::e("Triggerscript: \"", vobName, "\" - ", e.what());
    }
  }
