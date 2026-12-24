#include "game/compatibility/legostring.h"

#include <iostream>

int main() {
  using Compatibility::decodeLeGoString;
  const auto check = [](std::string_view input, std::string_view expected) {
    if(decodeLeGoString(input) == expected)
      return true;
    std::cerr << "Unexpected decoding for " << input << '\n';
    return false;
  };

  const bool ok = check("", "") && check(R"(one\_two)", "one two") && check(R"(\xA3\xb9)", "\xA3\xB9") &&
                  check(R"(\n\t\\)", "\n\t\\") && check(R"(a\0b)", std::string_view("a\0b", 3)) &&
                  check(R"(\x4G)", "x4G") && check(R"(\x4)", "x4") && check("end\\", "end\\");
  return ok && check("Ubuntu", "Ubuntu") ? 0 : 1;
  }
