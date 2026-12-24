#pragma once
#include <cstdint>

// Diagnostic only. Advance with simulation time, never with wall time or while paused.
class ProgressWatch final {
  public:
    bool stalled(bool active, uint64_t progress, uint64_t dt, uint64_t limit) {
      if(!active || !tracking || key!=progress) {
        key=progress;
        tracking=active;
        elapsed=0;
        return false;
        }
      if(elapsed>=limit)
        return false;
      elapsed+=dt;
      return elapsed>=limit;
      }
  private:
    bool tracking=false;
    uint64_t key=0, elapsed=0;
  };
