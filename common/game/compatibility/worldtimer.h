#pragma once

#include <cmath>
#include <limits>

#include "game/gametime.h"
#include "mem32.h"

namespace Compatibility {

// The script restores this per-session switch at startup and after loading.
inline void mapWorldTimeHold(Mem32& memory, int32_t& hold) {
  memory.pin(&hold, 11208840, sizeof(hold), "GAME_HOLDTIME_ADDRESS");
  }

// oCWorldTimer stores 250,000 floating-point ticks per hour and a separate day.
struct WorldTimer {
  float   ticks;
  int32_t day;

  static constexpr double msPerTick = 3600000.0 / 250000.0;

  static WorldTimer read(gtime now) {
    // The final few milliseconds round up to midnight at float precision.
    float value = float(double(now.timeInDay().toInt()) / msPerTick);
    if(value >= 6000000.f)
      value = std::nextafter(6000000.f, 0.f);
    return {value, int32_t(now.day())};
    }

  gtime apply(gtime now) const {
    if(day < 0 || !std::isfinite(ticks) || ticks < 0)
      return now;

    // Mem32 refreshes the whole record before partial writes. Preserve the
    // exact milliseconds when the script only changes the day.
    const auto        ms       = ticks == read(now).ticks ? double(now.timeInDay().toInt()) : double(ticks) * msPerTick;
    constexpr int64_t dayMs    = 86400000;
    const auto        daysLeft = int64_t(std::numeric_limits<int32_t>::max()) - day;
    if(ms >= double((daysLeft + 1) * dayMs))
      return now;

    gtime time(day, 0, 0);
    time.addMilis(uint64_t(ms));
    return time;
    }
  };
static_assert(sizeof(WorldTimer) == 8);

template <class Session>
Mem32::ptr32_t mapWorldTimer(Mem32& memory, Session& session) {
  memory.setCallbackR(Mem32::Type::worldTimer, [&session](WorldTimer& timer, uint32_t) { timer = WorldTimer::read(session.time()); });
  memory.setCallbackW(Mem32::Type::worldTimer, [&session](WorldTimer& timer, uint32_t) { session.setTime(timer.apply(session.time())); });
  return memory.alloc(sizeof(WorldTimer), Mem32::Type::worldTimer, "oCWorldTimer");
  }

  } // namespace Compatibility
