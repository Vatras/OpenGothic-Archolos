#include "world/doorreset.h"

#include <string_view>

namespace {
  struct Object {
    bool door      = true;
    bool locked    = true;
    bool available = true;
    int  state     = 1;
    int  count     = 1;
    std::string_view key  = "KEY";
    std::string_view code = {};

    bool isDoor() const { return door; }
    bool isLocked() const { return locked; }
    bool isAvailable() const { return available; }
    int stateId() const { return state; }
    int stateCount() const { return count; }
    std::string_view keyName() const { return key; }
    std::string_view pickLockCode() const { return code; }
    };
  }

int main() {
  using DoorReset::preserve;
  if(!preserve(Object{}))
    return 1;
  if(preserve(Object{.door=false}) || preserve(Object{.locked=false}) ||
     preserve(Object{.available=false}))
    return 2;
  if(preserve(Object{.state=-1}) || preserve(Object{.state=0}) ||
     preserve(Object{.count=2}))
    return 3;
  if(preserve(Object{.key=""}) || preserve(Object{.code="LR"}) ||
     preserve(Object{.key="", .code="LR"}))
    return 4;
  return 0;
  }
