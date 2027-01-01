#include "graphics/mesh/startpose.h"

struct Data {
  unsigned numFrames;
  };

struct Sequence {
  const Data* data;
  };

struct Pose {
  const Sequence* active = nullptr;
  int             calls  = 0;

  bool isInAnim(const Sequence* seq) const {
    return active == seq;
    }

  bool update(std::uint64_t tick, bool force) {
    ++calls;
    return tick == 42 && force;
    }
  };

int main() {
  const Data empty{0}, single{1}, multi{2};
  const Sequence seq{&single}, transition{&multi};
  Pose p;
  const Sequence skipped[] = {{&empty},{&multi},{nullptr}};
  for(const auto& other:skipped) {
    p.active = &other;
    if(StartPose::sample(p, true, other, 42))
      return 1;
    }
  p.active = &transition;
  if(StartPose::sample(p, true, seq, 42))
    return 2;
  p.active = &seq;
  if(StartPose::sample(p, false, seq, 42) || p.calls != 0)
    return 3;
  if(!StartPose::sample(p, true, seq, 42) || p.calls != 1)
    return 4;
  if(StartPose::sample(p, true, seq, 43) || p.calls != 2)
    return 5;
  return 0;
  }
