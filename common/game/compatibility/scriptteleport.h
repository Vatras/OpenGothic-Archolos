#pragma once

#include "physics/dynamicworld.h"
#include "world/waypoint.h"

#include <cmath>

namespace Compatibility {

// Scripted player teleports can leave the player suspended in a walking
// state above the road. Only use the cached floor if it is still there.
inline Tempest::Vec3 playerLanding(const WayPoint& wp, const DynamicWorld& physics) {
  const auto pos = wp.position();
  if(wp.underWater || wp.ladder != nullptr || wp.isFreePoint())
    return pos;
  const float drop = pos.y - wp.groundPos.y;
  if(drop <= 0.f || drop >= 200.f)
    return pos;

  const auto hit = physics.landRay(pos, 200.f);
  if(!hit.hasCol || hit.movable || std::abs(hit.v.y - wp.groundPos.y) > 2.f)
    return pos;

  // A waypoint above a river need not be marked underwater. The land ray
  // sees the riverbed, so check for water starting at the proposed floor.
  if(physics.waterRay(pos, pos.y - hit.v.y).hasCol)
    return pos;
  return Tempest::Vec3(pos.x, hit.v.y, pos.z);
  }

} // namespace Compatibility
