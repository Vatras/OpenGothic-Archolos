#pragma once

#include "abstracttrigger.h"

class World;

class TriggerScript : public AbstractTrigger {
  public:
    TriggerScript(Vob* parent, World& world, const zenkit::VTriggerScript& data, Flags flags);

    void onTrigger(const TriggerEvent& evt) override;
    void onIntersect(Npc& npc) override;

  private:
    std::string function;
  };
