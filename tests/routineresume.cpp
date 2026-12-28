#include "world/routineresume.h"

#include <deque>
#include <string>

struct Entry {
  Action      act;
  int         ticket = 0;
  std::string text = {};
  };

int main() {
  std::deque<Entry> queue;
  auto repeat = [&](int count, bool enabled) {
    for(int i=0; i<count; ++i)
      RoutineResume::append(queue,Entry{AI_ContinueRoutine},enabled);
    };
  repeat(40000,true);
  if(queue.size()!=1)
    return 1;
  RoutineResume::append(queue,Entry{AI_Synchronize,17},true);
  repeat(3,true);
  RoutineResume::append(queue,Entry{AI_PlayAnim,0,"CALL 123"},true);
  repeat(2,true);
  RoutineResume::append(queue,Entry{AI_StandUp},true);
  RoutineResume::append(queue,Entry{AI_StandUp},true);
  if(queue.size()!=7 || queue[1].act!=AI_Synchronize || queue[1].ticket!=17 ||
     queue[3].act!=AI_PlayAnim || queue[3].text!="CALL 123" ||
     queue[5].act!=AI_StandUp || queue[6].act!=AI_StandUp)
    return 2;
  for(int i : {0,2,4})
    if(queue[i].act!=AI_ContinueRoutine)
      return 3;
  queue.clear();
  repeat(4,false);
  if(queue.size()!=4)
    return 4;
  return 0;
  }
