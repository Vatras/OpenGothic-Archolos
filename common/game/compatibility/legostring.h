#pragma once

#include <charconv>
#include <string>
#include <string_view>

namespace Compatibility {
// LeGo STR_Escape stores script bytes (including Polish CP1250) as \xHH.
inline std::string decodeLeGoString(std::string_view text) {
  static constexpr std::string_view escapes = "0123456abtnvfr789ABCDEFGHIJKLMNO_";
  std::string                       result;
  result.reserve(text.size());
  for(size_t i=0; i<text.size(); ++i) {
    char ch = text[i];
    if(ch=='\\' && i+1<text.size()) {
      ch = text[++i];
      if(ch=='x' && i+2<text.size()) {
        unsigned value  = 0;
        auto     end    = text.data() + i + 3;
        auto     parsed = std::from_chars(end - 2, end, value, 16);
        if(parsed.ec==std::errc() && parsed.ptr==end) {
          result.push_back(char(value));
          i += 2;
          continue;
          }
        }
      if(auto idx = escapes.find(ch); idx != escapes.npos)
        ch = char(idx);
      }
    result.push_back(ch);
    }
  return result;
  }
  } // namespace Compatibility
