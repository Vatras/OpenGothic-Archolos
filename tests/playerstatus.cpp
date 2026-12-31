#include "game/compatibility/playerstatus.h"

enum class State { Idle, Loading, Saving, Finalize, FailedLoad, FailedSave };

int main() {
  Compatibility::PlayerStatus status{true, true, false, false};
  if(!status.visible(State::Idle) || !status.visible(State::Finalize))
    return 1;
  if(status.visible(State::Loading) || status.visible(State::Saving) ||
     status.visible(State::FailedLoad) || status.visible(State::FailedSave)) {
    return 2;
    }

  bool* flags[] = {&status.hasPlayer,&status.hasView,&status.desktop,&status.finalBoards};
  for(auto flag:flags) {
    *flag = !*flag;
    if(status.visible(State::Idle) || status.visible(State::Finalize))
      return 3;
    *flag = !*flag;
    if(!status.visible(State::Idle))
      return 4;
    }
  }
