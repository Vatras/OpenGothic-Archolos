#pragma once

namespace NpcBounds {

// Some skeletons omit the root lift, leaving the collision center below
// the feet. Ground the box so melee sight lines no longer end in the floor.
constexpr float verticalOffset(float rootY, float minY, float maxY) {
  if(rootY == 0.f && maxY > 0.f && minY + maxY < 0.f)
    return -minY;
  return rootY;
  }

} // namespace NpcBounds
