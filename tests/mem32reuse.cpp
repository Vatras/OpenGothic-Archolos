#include "game/compatibility/mem32.h"

#include <cstddef>
#include <type_traits>

static_assert(std::is_same_v<decltype(Compatibility::zCView::PSIZEX), int32_t>);
static_assert(std::is_same_v<decltype(Compatibility::zCView::PSIZEY), int32_t>);
static_assert(offsetof(Compatibility::zCView, PSIZEX)==92);
static_assert(offsetof(Compatibility::zCView, PSIZEY)==96);

int main() {
  Mem32 memory;
  int reads = 0;
  memory.setCallbackR(Mem32::Type::numericArray, [&](int32_t& word, uint32_t) {
    ++reads;
    word = 42;
    });

  // Simulate a mapped object pool released during a world transition.
  const auto pool = memory.alloc(64, Mem32::Type::numericArray);
  if(pool==0 || memory.readInt(pool)!=42 || reads!=1)
    return 1;
  memory.free(pool);

  // The merged free range is split again for ordinary script buffers.
  const auto first  = memory.alloc(32);
  const auto second = memory.alloc(64);
  if(first!=pool || second!=pool+32)
    return 2;
  memory.writeInt(first, 17);
  memory.writeInt(second, 23);
  if(memory.readInt(first)!=17 || memory.readInt(second)!=23 || reads!=1)
    return 3;

  memory.free(first);
  const auto mapped = memory.alloc(32, Mem32::Type::numericArray);
  if(mapped!=pool || memory.readInt(mapped)!=42 || reads!=2)
    return 4;
  memory.free(mapped);

  // Session teardown owns both kinds of lazy callback storage. LeakSanitizer
  // checks that it is released even when scripts never call free explicitly.
  int32_t borrowed = 17;
  for(int i=0; i<4; ++i) {
    Mem32 session;
    session.setCallbackR(Mem32::Type::numericArray, [](int32_t& word, uint32_t) { word = 42; });
    const auto fixed = session.pin(0x10000, 4096, Mem32::Type::numericArray);
    const auto pool2 = session.alloc(8192, Mem32::Type::numericArray);
    const auto alias = session.pin(&borrowed, sizeof(borrowed));
    if(session.readInt(fixed)!=42 || session.readInt(pool2)!=42 || session.readInt(alias)!=17)
      return 5;
    }
  return 0;
  }
