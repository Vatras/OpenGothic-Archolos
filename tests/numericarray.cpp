#include "game/compatibility/numericarray.h"

#include <array>

namespace {
struct Buffer {
  enum class Type { INT, FLOAT };
  Type type() const { return kind; }
  bool is_member() const { return member; }
  bool is_const() const { return constant; }
  uint16_t count() const { return 9; }
  void set_int(int32_t value, uint16_t i) { words.at(i) = value; }
  void set_float(float value, uint16_t i) { floats.at(i) = value; }

  Type kind = Type::INT;
  bool member = false;
  bool constant = true;
  std::array<int32_t,9> words{};
  std::array<float,9> floats{};
  };
}

int main() {
  using Compatibility::writeNumericElement;
  Buffer buffer;
  writeNumericElement(buffer,4,1);
  writeNumericElement(buffer,8,2);
  writeNumericElement(buffer,9,3);
  if(buffer.words[4]!=1 || buffer.words[8]!=2 || buffer.words[0]!=0)
    return 1;
  writeNumericElement(buffer,4,0);
  buffer.member = true;
  writeNumericElement(buffer,4,1);
  if(buffer.words[4]!=0)
    return 2;
  buffer.member = false;
  buffer.kind = Buffer::Type::FLOAT;
  writeNumericElement(buffer,2,0x3f800000);
  if(buffer.floats[2]!=0.f)
    return 3;
  buffer.constant = false;
  writeNumericElement(buffer,2,0x3f800000);
  if(buffer.floats[2]!=1.f)
    return 4;
  buffer.kind = Buffer::Type::INT;
  writeNumericElement(buffer,3,-7);
  return buffer.words[3]==-7 ? 0 : 5;
  }
