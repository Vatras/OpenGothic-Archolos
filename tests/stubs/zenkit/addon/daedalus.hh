#pragma once

#include <zenkit/DaedalusScript.hh>
#include <cstdint>

namespace zenkit {
struct INpc : DaedalusInstance {
  int32_t attribute[8] = {};
  };

struct IItem : DaedalusInstance {};
}
