#include "graphics/mesh/startpose.h"
#include <array>

struct Data {
  unsigned numFrames;
  };

struct Sequence {
  const Data* data;
  };

struct Layer {
  const Sequence* seq;
  std::uint64_t   sAnim;
  unsigned        comb;
  };

int main() {
  const Data empty{0}, single{1}, multi{2};
  const Sequence seq{&single}, transition{&multi};
  std::array<Layer, 2> layers{{{&transition, 42, 0},{&seq, 41, 0}}};
  if(StartPose::started(layers, seq, 42))
    return 1;
  layers[1].sAnim = 42;
  if(StartPose::started(layers, seq, 42) != &layers[1])
    return 2;
  layers[1].comb = 1;
  if(StartPose::started(layers, seq, 42))
    return 3;
  const Sequence skipped[] = {{&empty},{&multi},{nullptr}};
  for(const auto& other:skipped) {
    layers[1] = {&other,42,0};
    if(StartPose::started(layers, other, 42))
      return 4;
    }
  return 0;
  }
