#pragma once

#include <bit>
#include <cstdint>

namespace Compatibility {
// Ikarus raw memory writes can populate integer buffers declared const
// in Daedalus. This does not change ordinary script assignment rules.
template<class Symbol>
void writeNumericElement(Symbol& symbol, uint16_t element, int32_t word) {
  using Type = decltype(symbol.type());
  if(element>=symbol.count() || symbol.is_member())
    return;
  if(symbol.type()==Type::INT)
    symbol.set_int(word,element);
  else if(symbol.type()==Type::FLOAT && !symbol.is_const())
    symbol.set_float(std::bit_cast<float>(word),element);
  }
}
