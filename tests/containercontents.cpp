#include "game/containercontents.h"

#include <string>
#include <vector>

int main() {
  using Entries = std::vector<std::string>;
  auto parse = [](std::string_view input, bool onlySkipped) {
    Entries entries;
    ContainerContents::parse(input,[&](auto name, int32_t count, auto raw) {
      if(!onlySkipped || name!=raw)
        entries.push_back(std::string(name)+"="+std::to_string(count));
      });
    return entries;
    };
  constexpr auto mixed = "ONE:2, Two:1,\tTHREE , FOUR : 3\r\n,FIVE";
  if(parse(mixed,false)!=Entries{"ONE=2","Two=1","THREE=1","FOUR=3","FIVE=1"})
    return 1;
  if(parse(mixed,true)!=Entries{"Two=1","THREE=1","FOUR=3"})
    return 2;
  if(parse(", ,:2,A:0,B:-2,C:,D:2x,E:99999999999999999,OK:5,",false)!=Entries{"OK=5"})
    return 3;
  if(!parse("",false).empty() || !parse("ONE:2,TWO:3,THREE",true).empty())
    return 4;
  return 0;
  }
