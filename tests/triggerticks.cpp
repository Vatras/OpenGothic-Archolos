#include "world/triggerticks.h"

#include <functional>

struct Trigger {
  std::function<void()> action;
  int calls = 0;
  uint64_t elapsed = 0;

  void tick(uint64_t dt) {
    ++calls;
    elapsed += dt;
    if(action)
      action();
    }
  };

int main() {
  TriggerTicks<Trigger> ticks;
  Trigger first, middle, last;
  ticks.enable(first);
  ticks.enable(middle);
  ticks.enable(last);
  ticks.enable(last);
  first.action = [&] { ticks.disable(first); };
  last.action = [&] { ticks.disable(last); };
  ticks.tick(10);
  ticks.tick(20);
  if(first.calls!=1 || middle.elapsed!=30 || last.calls!=1)
    return 1;

  // Reallocation while dispatching must not skip or repeat a callback.
  Trigger added[64];
  ticks.enable(first);
  ticks.enable(last);
  middle.action = [&] {
    ticks.disable(first);
    ticks.disable(last);
    ticks.enable(last);
    for(auto& item:added)
      ticks.enable(item);
    ticks.disable(middle);
    };
  ticks.tick(40);
  if(first.calls!=1 || last.calls!=1 || middle.elapsed!=70)
    return 2;
  ticks.tick(80);
  if(last.elapsed!=90 || middle.elapsed!=70)
    return 3;
  for(auto& item:added)
    if(item.calls!=1 || item.elapsed!=80)
      return 4;
  return 0;
  }
