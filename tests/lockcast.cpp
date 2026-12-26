#include "game/lockcast.h"

class Interactive {
  public:
    bool isLocked() const { return locked; }
    void setAsCracked(bool value) { locked = !value; }
    void setLockProgress(unsigned value) { progress = value; }

  bool     locked   = true;
  unsigned progress = 4;
  };

struct TestWorld {
  Interactive first, second;
  int mobsiId(Interactive* item) const {
    return item == &first ? 0 : item == &second ? 1 : -1;
    }
  Interactive* mobsiById(int id) {
    return id == 0 ? &first : id == 1 ? &second : nullptr;
    }
  };

int main() {
  TestWorld world;
  LockCast  cast;
  if(cast.target(world) || cast.commit(world))
    return 1;
  cast.focus = &world.second;
  if(cast.target(world) != &world.second)
    return 2;
  cast.pending = cast.target(world);
  cast.focus   = &world.first;
  if(cast.target(world) != &world.first)
    return 3;

  // Serialize writes a world-local interactive ID, never a native address.
  const int saved = world.mobsiId(cast.pending);
  TestWorld restored;
  LockCast  resumed;
  resumed.pending = restored.mobsiById(saved);
  if(!resumed.commit(restored) || restored.second.locked || restored.second.progress != 0 ||
     !restored.first.locked || resumed.commit(restored)) {
    return 4;
    }
  // Cancellation leaves the original target locked and preserves partial work.
  cast.pending = nullptr;
  if(cast.commit(world) || !world.second.locked || world.second.progress != 4)
    return 5;
  cast.pending = &restored.first;
  if(cast.commit(world) || !restored.first.locked)
    return 6;
  cast.pending       = &world.first;
  world.first.locked = false;
  if(cast.commit(world))
    return 7;
  return 0;
  }
