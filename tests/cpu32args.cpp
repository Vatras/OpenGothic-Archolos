#include "game/compatibility/cpu32.h"

// Use the production registration and dispatch templates with a small
// stand-in for the instruction stream and string storage.
class DirectMemory {};
class Mem32 {};

Cpu32::Cpu32(DirectMemory& owner, Mem32& mem32) : owner(owner), mem32(mem32) {}

void Cpu32::register_stdcall_inner(ptr32_t addr, std::function<void(Cpu32&)> fn) {
  stdcall_Overrides[addr] = std::move(fn);
  }

std::string Cpu32::popString() {
  return pop<ptr32_t>() == 200 ? "timer" : "unexpected";
  }

void Cpu32::exec(ptr32_t addr, const uint8_t*, size_t) {
  ecx = 100;
  stack = {300, 200};
  stdcall_Overrides.at(addr)(*this);
  }

int main() {
  DirectMemory owner;
  Mem32 memory;
  Cpu32 cpu(owner, memory);

  bool receiver = false;
  cpu.register_thiscall(1, [&](uint32_t self, std::string name, int32_t value) {
    receiver = self == 100 && name == "timer" && value == 300;
    return 1;
    });
  cpu.exec(1, nullptr, 0);

  bool pair = false;
  cpu.register_stdcall(2, [&](uint32_t first, int32_t second) {
    pair = first == 200 && second == 300;
    });
  cpu.exec(2, nullptr, 0);
  return receiver && pair ? 0 : 1;
  }
