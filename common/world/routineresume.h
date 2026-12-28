#pragma once

#include <utility>
#include "game/constants.h"

namespace RoutineResume {
  // A resume has no arguments. Only the immediately preceding action can
  // make it redundant. Even a synchronization ticket separates two runs.
  template<class Queue, class Entry>
  void append(Queue& queue, Entry&& entry, bool coalesce) {
    if(coalesce && entry.act==AI_ContinueRoutine && !queue.empty() && queue.back().act==AI_ContinueRoutine)
      return;
    queue.push_back(std::forward<Entry>(entry));
    }
  }
