#include "game/compatibility/boardpreview.h"

#include <vector>

using BoardPreview::cell;
static_assert(cell("DIA_VLK_TICKTACKTOEGAME_PLAY_X0")==0);
static_assert(cell("DIA_VLK_TICKTACKTOEGAME_PLAY_X8")==8);
static_assert(cell("DIA_VLK_TICKTACKTOEGAME_PLAY_X9")==-1);
static_assert(cell("DIA_VLK_TICKTACKTOEGAME_PLAY_X10")==-1);
static_assert(cell("DIA_VLK_TICKTACKTOEGAME_PLAY_X")==-1);
static_assert(cell("OTHER_X1")==-1);

int main() {
  int active = -1;
  std::vector<int> calls;
  auto play = [&](int n, bool show) {
    calls.push_back(show ? n+1 : -n-1);
    return n!=3;
    };
  BoardPreview::update(active,0,play);
  BoardPreview::update(active,0,play);
  BoardPreview::update(active,8,play);
  BoardPreview::update(active,-1,play);
  BoardPreview::update(active,-1,play);
  BoardPreview::update(active,3,play);
  if(active!=-1 || calls!=std::vector<int>{1,-1,9,-9,4})
    return 1;

  active = 3;
  BoardPreview::update(active,5,play);
  if(active!=3 || calls.back()!=-4)
    return 2;

  calls.clear();
  BoardPreview::update(active,-1,play);
  if(active!=-1)
    return 3;
  BoardPreview::update(active,7,play);
  BoardPreview::update(active,9,play);
  BoardPreview::update(active,10,play);
  if(active!=-1 || calls!=std::vector<int>{-4,8,-8})
    return 4;
  active = 3;
  BoardPreview::update(active,9,play);
  return active==-1 ? 0 : 5;
  }
