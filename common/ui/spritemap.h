#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <utility>

namespace SpriteMap {
// Inverted world axes are valid. Suppress the cursor on invalid extents.
inline int extent(int begin, int end) {
  const int64_t delta = int64_t(end)-int64_t(begin);
  if(delta<std::numeric_limits<int>::min() || delta>std::numeric_limits<int>::max())
    return 0;
  return int(delta);
  }

inline std::pair<float,float> project(float x, float z, int left, int top, int width, int height, bool rotate) {
  const float u = std::clamp((x-float(left))/float(width),0.f,1.f);
  const float v = std::clamp((z-float(top))/float(height),0.f,1.f);
  if(rotate)
    return {1.f-v,u};
  return {u,v};
  }
}
