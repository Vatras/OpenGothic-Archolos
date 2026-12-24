#pragma once

#include <bit>
#include <charconv>
#include <cmath>
#include <memory>
#include <vector>

#include <zenkit/DaedalusVm.hh>

#include "legostring.h"

namespace Compatibility {
// Deferred AI_Function commands, adapted from touch-ui 8eb9b4a.
// Validate the whole command before changing the VM. Empty string arguments
// are significant, and a literal space inside a string is encoded as \_.
inline bool invokeLeGo(zenkit::DaedalusVm& vm, std::string_view command,
                       const std::shared_ptr<zenkit::DaedalusInstance>& speaker,
                       const std::shared_ptr<zenkit::DaedalusInstance>& player) {
  using Type     = zenkit::DaedalusDataType;
  using Instance = std::shared_ptr<zenkit::DaedalusInstance>;
  if(!speaker || !command.starts_with("CALL "))
    return false;
  command.remove_prefix(5);

  auto integer = [](std::string_view text,int32_t& result) {
    auto end = text.data() + text.size();
    auto r   = std::from_chars(text.data(), end, result);
    return r.ec == std::errc() && r.ptr == end;
  };
  auto    last = command.rfind(' ');
  int32_t id   = 0;
  if(!integer(last == command.npos ? command : command.substr(last + 1), id) || id <= 0)
    return false;
  auto* fn = vm.find_symbol_by_index(uint32_t(id));
  if(!fn || fn->type() != Type::FUNCTION || !fn->is_const() || fn->count() >= vm.symbols().size() - fn->index())
    return false;

  std::string_view format;
  if(last!=command.npos) {
    auto first = command.find(' ');
    if(first == 0 || first == last)
      return false;
    format  = command.substr(0, first);
    command = command.substr(first + 1, last - first - 1);
    }
  const auto params = vm.find_parameters_for_function(fn);
  if(params.size() != format.size() || format.find_first_not_of("INS") != format.npos)
    return false;

  struct Argument {
    std::string text;
    Instance    instance;
    int32_t     value = 0;
    float       real  = 0;
    };
  std::vector<Argument> args(format.size());
  for(size_t i=0;i<args.size();++i) {
    auto end = command.find(' ');
    if((end == command.npos) != (i + 1 == args.size()))
      return false;
    auto token = command.substr(0, end);
    if(end != command.npos)
      command.remove_prefix(end + 1);
    auto& a    = args[i];
    auto  type = params[i].type();
    if(format[i]=='S') {
      if(type != Type::STRING)
        return false;
      a.text = decodeLeGoString(token);
      continue;
      }
    if(!integer(token, a.value))
      return false;
    if(format[i]=='N') {
      if(type != Type::INSTANCE || a.value < 0)
        return false;
      if(a.value!=0) {
        auto* sym = vm.find_symbol_by_index(uint32_t(a.value));
        if(!sym || sym->type() != Type::INSTANCE)
          return false;
        a.instance = sym->get_instance();
        }
      } else if(type==Type::FLOAT) {
      // Archolos passes literal 1 and -1 to Mdl_StartFaceAni. Bit-casting
      // -1 would yield NaN. Other float arguments carry raw Daedalus bits.
      if(fn->name() == "MDL_STARTFACEANI" && (a.value == 1 || a.value == -1))
        a.real = float(a.value);
      else
        a.real = std::bit_cast<float>(a.value);
      if(!std::isfinite(a.real))
        return false;
      } else if(type!=Type::INT && type!=Type::FUNCTION) {
      return false;
      }
    }

  struct Context {
    zenkit::DaedalusVm& vm;
    Instance            self, other, item, gi;
    ~Context() {
      vm.global_self()->set_instance(self);
      vm.global_other()->set_instance(other);
      vm.global_item()->set_instance(item);
      vm.unsafe_set_gi(gi);
      }
    } context{vm,vm.global_self()->get_instance(),vm.global_other()->get_instance(), vm.global_item()->get_instance(),
             vm.unsafe_get_gi()};
  vm.global_self()->set_instance(speaker);
  vm.global_other()->set_instance(player);
  vm.global_item()->set_instance(nullptr);
  vm.unsafe_set_gi(speaker);
  auto push = [&] {
    for(size_t i=0;i<args.size();++i) {
      const auto& a = args[i];
      if(format[i] == 'S')
        vm.push_string(a.text);
      else if(format[i] == 'N')
        vm.push_instance(a.instance);
      else if(params[i].type() == Type::FLOAT)
        vm.push_float(a.real);
      else
        vm.push_int(a.value);
      }
  };
  vm.invoke_queued(fn, push);
  return true;
  }
  } // namespace Compatibility
