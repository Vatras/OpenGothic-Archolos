#pragma once

namespace DoorReset {
  // A scripted NPC can open a door without permanently unlocking it.
  // Closing it when that NPC leaves can strand a player without the key.
  template<class Object>
  bool preserve(const Object& obj) {
    return obj.isDoor() && obj.stateCount()==1 && obj.stateId()==1 &&
           obj.isLocked() && !obj.keyName().empty() && obj.pickLockCode().empty() &&
           obj.isAvailable();
    }
  }
