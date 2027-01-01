#pragma once

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Menu STXT files mix timed cards with continuous scrolling sections.
// A tag may occupy its own line or wrap text on the same line.
namespace Stxt {
  enum class Kind { Text, Image, Space, Music, Background, Track };
  struct Line {
    Kind kind = Kind::Text;
    std::string value;
    std::string font;
    int columns = 1;
    bool left = false;
    };

  struct Section {
    int duration = 0; // milliseconds, zero means scrolling
    std::vector<Line> lines;
    };

  // The bitmap fonts in the Polish release index glyphs by CP1250 byte,
  // while the credit documents are UTF-8. Leave legacy single-byte lines intact.
  inline std::string fontBytes(std::string_view s) {
    constexpr std::u16string_view high =
      u"\u20ac\ufffd\u201a\ufffd\u201e\u2026\u2020\u2021\ufffd\u2030\u0160\u2039\u015a\u0164\u017d\u0179"
      u"\ufffd\u2018\u2019\u201c\u201d\u2022\u2013\u2014\ufffd\u2122\u0161\u203a\u015b\u0165\u017e\u017a"
      u"\u00a0\u02c7\u02d8\u0141\u00a4\u0104\u00a6\u00a7\u00a8\u00a9\u015e\u00ab\u00ac\u00ad\u00ae\u017b"
      u"\u00b0\u00b1\u02db\u0142\u00b4\u00b5\u00b6\u00b7\u00b8\u0105\u015f\u00bb\u013d\u02dd\u013e\u017c"
      u"\u0154\u00c1\u00c2\u0102\u00c4\u0139\u0106\u00c7\u010c\u00c9\u0118\u00cb\u011a\u00cd\u00ce\u010e"
      u"\u0110\u0143\u0147\u00d3\u00d4\u0150\u00d6\u00d7\u0158\u016e\u00da\u0170\u00dc\u00dd\u0162\u00df"
      u"\u0155\u00e1\u00e2\u0103\u00e4\u013a\u0107\u00e7\u010d\u00e9\u0119\u00eb\u011b\u00ed\u00ee\u010f"
      u"\u0111\u0144\u0148\u00f3\u00f4\u0151\u00f6\u00f7\u0159\u016f\u00fa\u0171\u00fc\u00fd\u0163\u02d9";
    std::string result;
    result.reserve(s.size());
    for(size_t i=0;i<s.size();++i) {
      auto a = uint8_t(s[i]);
      if(a<0x80) {
        result.push_back(s[i]);
        continue;
        }
      if(a<0xC2 || a>0xF4)
        return std::string(s);
      int count = a<0xE0 ? 1 : a<0xF0 ? 2 : 3;
      uint32_t cp = a & (0x3Fu>>count);
      for(int j=0;j<count;++j) {
        if(++i==s.size() || (uint8_t(s[i])&0xC0)!=0x80)
          return std::string(s);
        cp = cp*64 + (uint8_t(s[i])&0x3Fu);
        }
      auto ix = cp<=0xFFFF ? high.find(char16_t(cp)) : high.npos;
      if(ix!=high.npos)
        result.push_back(char(128+ix));
      else {
        // Use the nearest Latin letter when a diacritic has no glyph.
        switch(cp) {
          case 0xC0: case 0xC5: result.push_back('A'); break;
          case 0xCF: result.push_back('I'); break;
          case 0xD5: case 0xD8: result.push_back('O'); break;
          case 0xD9: result.push_back('U'); break;
          case 0x131: result.push_back('i'); break;
          default: result.push_back('?'); break;
          }
        }
      }
    return result;
    }

  inline int number(std::string_view s, int fallback, int limit) {
    if(s.empty())
      return fallback;
    int n = 0;
    auto r = std::from_chars(s.data(),s.data()+s.size(),n);
    if(r.ec!=std::errc() || r.ptr!=s.data()+s.size() || n<1 || n>limit)
      return fallback;
    return n;
    }

  inline std::vector<Section> parse(std::string_view src) {
    src = src.substr(0,src.find(char(0)));
    std::vector<Section> out;
    Section part;
    Line style;
    auto finish = [&]() {
      while(!part.lines.empty() && part.lines.back().kind==Kind::Text && part.lines.back().value.empty())
        part.lines.pop_back();
      if(!part.lines.empty())
        out.emplace_back(std::move(part));
      part = {};
      };
    auto emit = [&](Kind kind, std::string_view value) {
      auto& row = part.lines.emplace_back(style);
      row.kind  = kind;
      row.value = kind==Kind::Text ? fontBytes(value) : std::string(value);
      };
    if(src.starts_with("\xEF\xBB\xBF"))
      src.remove_prefix(3);
    while(!src.empty()) {
      auto end = src.find('\n');
      auto s   = src.substr(0,end);
      src.remove_prefix(end==src.npos ? src.size() : end+1);
      if(s.ends_with('\r'))
        s.remove_suffix(1);
      if(s.starts_with("/*"))
        continue;
      if(s.empty()) {
        if(!part.lines.empty() && part.lines.back().kind==Kind::Text)
          emit(Kind::Text,{});
        continue;
        }
      while(s.starts_with('[')) {
        auto close = s.find(']');
        if(close==s.npos)
          break;
        auto tag = s.substr(1,close-1);
        s.remove_prefix(close+1);
        bool reset = tag.ends_with('\\');
        if(reset)
          tag.remove_suffix(1);
        auto sep = tag.find('=');
        auto key = tag.substr(0,sep);
        auto val = tag.substr(sep==tag.npos ? tag.size() : sep+1);
        if(key=="card") {
          if(reset)
            finish();
          else {
            // Cues between cards belong to the following card.
            auto cue = [](const Line& l) { return l.kind==Kind::Music || l.kind==Kind::Background || l.kind==Kind::Track; };
            auto last = std::find_if_not(part.lines.rbegin(),part.lines.rend(),cue).base();
            Section next;
            next.lines.assign(last,part.lines.end());
            part.lines.erase(last,part.lines.end());
            finish();
            part = std::move(next);
            part.duration = number(val,4000,600000);
            }
          }
        else if(key=="font")
          style.font = val;
        else if(key=="format")
          style.left = val=="left";
        else if(key=="columns")
          style.columns = number(val,1,8);
        else if(key=="space")
          emit(Kind::Space,val);
        else if(key=="image")
          emit(Kind::Image,val);
        else if(key=="music")
          emit(Kind::Music,val);
        else if(key=="track")
          emit(Kind::Track,val);
        else if(key=="background")
          emit(Kind::Background,val);
        auto next = s.find('[');
        if(next!=0 && !s.empty()) {
          emit(Kind::Text,s.substr(0,next));
          s.remove_prefix(next==s.npos ? s.size() : next);
          }
        }
      if(!s.empty())
        emit(Kind::Text,s);
      }
    finish();
    return out;
    }
  }
