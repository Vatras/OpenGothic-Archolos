#pragma once

#include <string_view>

namespace TableMotion {
constexpr bool supported(std::string_view scheme) {
  return scheme == "TTT" || scheme == "ENEMYTTT" || scheme == "CUPGAME";
  }

constexpr bool allowed(std::string_view scheme, std::string_view name) {
  if(scheme=="CUPGAME") {
    if(name == "S_S1")
      return true;
    constexpr std::string_view prefix = "R_CUPGAME_RANDOM_";
    if(!name.starts_with(prefix))
      return false;
    auto suffix = name.substr(prefix.size());
    if(suffix.size() < 2 || suffix[1] < '0' || suffix[1] > '9' || suffix.substr(0, 2) < "01" ||
       suffix.substr(0, 2) > "16")
      return false;
    suffix.remove_prefix(2);
    return suffix.empty() || suffix == "_CHECK_01" || suffix == "_CHECK_02" || suffix == "_CHECK_03";
    }
  if(scheme=="TTT" || scheme=="ENEMYTTT") {
    if(name == "R_RESTARTALLPOSITION")
      return true;
    std::string_view prefix = scheme == "TTT" ? "R_PLACE_X_" : "R_PLACE_O_";
    if(!name.starts_with(prefix))
      return false;
    auto suffix = name.substr(prefix.size());
    return !suffix.empty() && suffix.front() >= '0' && suffix.front() <= '8' &&
           (suffix.size() == 1 || suffix.substr(1) == "_RESTART");
    }
  return false;
  }
  } // namespace TableMotion
