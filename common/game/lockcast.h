#pragma once

#include <utility>

class Interactive;

struct LockCast {
  Interactive* focus   = nullptr;
  Interactive* pending = nullptr;

  // The HUD may keep a valid target while another lock comes closer.
  template <class WorldT>
  Interactive* target(WorldT& world) const {
    return focus ? world.mobsiById(world.mobsiId(focus)) : nullptr;
    }

  template <class WorldT>
  bool commit(WorldT& world) {
    auto* requested = std::exchange(pending, nullptr);
    if(!requested)
      return false;
    auto* mob = world.mobsiById(world.mobsiId(requested));
    if(!mob || !mob->isLocked())
      return false;
    mob->setAsCracked(true);
    mob->setLockProgress(0);
    return true;
    }
  };
