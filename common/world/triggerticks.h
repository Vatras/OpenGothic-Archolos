#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// The world owns the triggers. A tick may enable or disable any of them.
template<class Trigger>
class TriggerTicks final {
  public:
    void enable(Trigger& trigger) {
      if(std::find(active.begin(),active.end(),&trigger)==active.end())
        active.push_back(&trigger);
      }

    void disable(Trigger& trigger) {
      auto it = std::find(active.begin(),active.end(),&trigger);
      if(it!=active.end())
        *it = nullptr;
      }

    void tick(uint64_t dt) {
      // Keep slots stable until dispatch ends. Newly enabled triggers start
      // next frame, even if they were disabled earlier in this frame.
      const auto count = active.size();
      for(std::size_t i=0; i<count; ++i)
        if(auto* trigger = active[i])
          trigger->tick(dt);
      std::erase(active,nullptr);
      }

  private:
    std::vector<Trigger*> active;
  };
