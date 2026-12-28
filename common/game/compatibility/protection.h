#pragma once

#include <string_view>

namespace Compatibility {
// Older builds persisted timers even when the protection increase had failed.
// Binding the member halfway through such a timer would make expiry subtract
// a bonus the NPC never received. Keep the old behavior for that session.
inline bool hasDefenseTimer(std::string_view archive) {
  return archive.find("\r\nLCBUFF:BUFF_DEF25\r\n") != std::string_view::npos ||
         archive.find("\r\nLCBUFF:BUFF_DEF50\r\n") != std::string_view::npos;
  }
}
