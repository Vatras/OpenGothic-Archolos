#pragma once

#include <cstdint>

namespace StartPose {
template <class Layers, class Sequence>
auto started(const Layers& layers, const Sequence& seq, std::uint64_t tick) -> const typename Layers::value_type* {
  // A single-frame animation can expire before the next pose tick. The solver
  // may have started a transition or kept an older layer instead.
  if(seq.data == nullptr || seq.data->numFrames != 1)
    return nullptr;
  for(auto& layer : layers)
    if(layer.seq == &seq && layer.sAnim == tick && layer.comb == 0)
      return &layer;
  return nullptr;
  }
  } // namespace StartPose
