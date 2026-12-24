#pragma once

#include <charconv>
#include <cstdint>
#include <string_view>

namespace ContainerContents {
  inline std::string_view trim(std::string_view str) {
    constexpr auto ws = " \t\r\n";
    auto first = str.find_first_not_of(ws);
    if(first==std::string_view::npos)
      return {};
    return str.substr(first,str.find_last_not_of(ws)-first+1);
    }

  // ZEN stores comma-separated instance names with an optional count.
  // Keep the original name so a legacy import can identify skipped entries.
  template<class F>
  void parse(std::string_view contents, F add) {
    while(!contents.empty()) {
      auto end = contents.find(',');
      auto token = contents.substr(0,end);
      contents = end==std::string_view::npos ? std::string_view{} : contents.substr(end+1);
      auto sep = token.find(':');
      auto raw = token.substr(0,sep);
      auto name = trim(raw);
      if(name.empty())
        continue;
      int32_t count = 1;
      if(sep!=std::string_view::npos) {
        auto number = trim(token.substr(sep+1));
        if(number.empty())
          continue;
        auto last = number.data()+number.size();
        auto result = std::from_chars(number.data(),last,count);
        if(result.ec!=std::errc{} || result.ptr!=last || count<=0)
          continue;
        }
      add(name,count,raw);
      }
    }
  }
