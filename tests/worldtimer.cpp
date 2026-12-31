#include "game/compatibility/worldtimer.h"

#include <bit>
#include <limits>

struct Session {
  gtime clock{3,21,0};
  gtime time() const { return clock; }
  void setTime(gtime t) { clock = t; }
  };

int main() {
  Session    session;
  int32_t    hold = 0;
  Mem32      memory;
  const auto addr = Compatibility::mapWorldTimer(memory, session);
  auto ticks = [&] { return std::bit_cast<float>(memory.readInt(addr)); };
  auto write = [&](float t) { memory.writeInt(addr,std::bit_cast<int32_t>(t)); };
  if(addr == 0 || ticks() != 5250000.f || memory.readInt(addr + 4) != 3)
    return 1;

  write(ticks() + 250000.f);
  if(session.time() != gtime(3, 22, 0))
    return 2;
  write(6125000.f);
  if(session.time() != gtime(4, 0, 30) || ticks() != 125000.f || memory.readInt(addr + 4) != 4)
    return 3;

  session.setTime(gtime(12, 23, 59));
  session.clock.addMilis(59999);
  if(ticks() >= 6000000.f)
    return 8;
  memory.writeInt(addr + 4, 15);
  if(session.time().toInt() != gtime(16, 0, 0).toInt() - 1)
    return 4;

  const auto last = session.time();
  write(std::numeric_limits<float>::quiet_NaN());
  write(std::numeric_limits<float>::infinity());
  write(std::numeric_limits<float>::max());
  write(-1.f);
  memory.writeInt(addr + 4, -1);
  if(session.time() != last)
    return 5;

  session.setTime(gtime(20, 8, 0));
  if(ticks() != 2000000.f || memory.readInt(addr + 4) != 20)
    return 6;
  write(6000000.f);
  if(session.time() != gtime(21, 0, 0))
    return 9;
  write(250000.f);
  write(0);
  if(session.time() != gtime(21, 0, 0))
    return 7;

  Compatibility::mapWorldTimeHold(memory, hold);
  if(memory.readInt(11208840) != 0)
    return 10;
  memory.writeInt(11208840, 1);
  write(250000.f);
  if(hold != 1 || session.time() != gtime(21, 1, 0))
    return 11;

  int32_t nextHold = 0;
  Mem32   next;
  Compatibility::mapWorldTimeHold(next, nextHold);
  if(next.readInt(11208840) != 0 || hold != 1)
    return 12;
  memory.writeInt(11208840, 0);
  if(hold != 0)
    return 13;
  }
