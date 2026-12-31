#include "physics/npcbounds.h"

using NpcBounds::verticalOffset;

constexpr float bottom = -70.f;
constexpr float top    = 50.f;
constexpr float lift   = verticalOffset(0.f, bottom, top);
static_assert(bottom + lift == 0.f);
static_assert((bottom + top) * 0.5f + lift == 60.f);

static_assert(verticalOffset(90.f, bottom, top) == 90.f);
static_assert(verticalOffset(-5.f, bottom, top) == -5.f);
static_assert(verticalOffset(0.f, -5.f, 15.f) == 0.f);
static_assert(verticalOffset(0.f, -8.f, 8.f) == 0.f);
static_assert(verticalOffset(0.f, -8.f, -2.f) == 0.f);
static_assert(verticalOffset(0.f, 0.f, 0.f) == 0.f);

int main() {
  return 0;
  }
