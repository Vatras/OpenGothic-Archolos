#pragma once

#include <cstdint>

namespace StartPose {
template <class Pose, class Sequence>
  bool sample(Pose& pose, bool forced, const Sequence& seq, std::uint64_t tick) {
  // A one-frame transition can expire before the next animation tick.
  // The solver can also start a transition instead of the requested pose.
  return forced && seq.data != nullptr && seq.data->numFrames == 1 && pose.isInAnim(&seq) && pose.update(tick, true);
  }
  } // namespace StartPose
