#include "game/compatibility/mem32.h"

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
  return 0;
  }
