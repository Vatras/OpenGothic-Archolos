#include "game/compatibility/protection.h"

#include <string>

int main() {
  using namespace Compatibility;
  constexpr uint8_t current[] = {1};
  constexpr uint8_t unknown[] = {2};
  constexpr uint8_t extra[] = {1, 0};

  for(auto name : {"BUFF_DEF25", "BUFF_DEF50"}) {
    const auto timer = std::string("HNDL:7\r\nLCBUFF:") + name + "\r\n{\r\n}\r\n";
    const bool active = hasDefenseTimer(timer);
    if(!active || canBindProtection(active, {}) || !canBindProtection(active, current))
      return 1;
    if(canBindProtection(active, unknown) || canBindProtection(active, extra))
      return 2;
    }
  for(auto other : {"", "\r\nLCBUFF:BUFF_DEF250\r\n", "\r\nLCBUFF:BUFF_SPEED\r\n",
                    "\r\nTEXT=sLCBUFF:BUFF_DEF25\r\n"}) {
    const bool active = hasDefenseTimer(other);
    if(active || !canBindProtection(active, {}))
      return 3;
    }
  }
