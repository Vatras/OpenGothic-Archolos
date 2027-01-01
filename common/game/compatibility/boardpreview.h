#pragma once

#include <string_view>

namespace BoardPreview {
  constexpr int cell(std::string_view choice) {
    constexpr std::string_view prefix = "DIA_VLK_TICKTACKTOEGAME_PLAY_X";
    if(choice.size()!=prefix.size()+1 || !choice.starts_with(prefix))
      return -1;
    const char n = choice.back();
    return n>='0' && n<='8' ? n-'0' : -1;
    }

  template<class Play>
  void update(int& current, int next, Play play) {
    if(current==next)
      return;
    if(current>=0 && !play(current,false)) {
      // Keep the old preview during navigation. On exit the script can
      // occupy that cell, so a later selection must never reset it.
      if(next<0 || next>=9)
        current = -1;
      return;
      }
    current = -1;
    if(next>=0 && next<9 && play(next,true))
      current = next;
    }
  }
