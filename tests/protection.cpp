#include "game/compatibility/protection.h"
#include "utils/savemarker.h"

#include <string>

static bool checkMarker(const std::string& data, bool corrupt, bool expected) {
  constexpr char name[] = "game/lego-protection";
  mz_zip_archive writer = {};
  if(!mz_zip_writer_init_heap(&writer, 0, 0))
    return false;
  void* bytes = nullptr;
  size_t size = 0;
  bool ok = mz_zip_writer_add_mem(&writer, name, data.data(), data.size(), MZ_NO_COMPRESSION) &&
            mz_zip_writer_finalize_heap_archive(&writer, &bytes, &size);
  mz_zip_writer_end(&writer);

  if(ok && corrupt) {
    // Change the stored 0 to a valid-looking 1 without updating the checksum.
    constexpr auto offset = 30 + sizeof(name) - 1;
    ok = size > offset && static_cast<uint8_t*>(bytes)[offset] == 0;
    if(ok)
      static_cast<uint8_t*>(bytes)[offset] = 1;
    }
  mz_zip_archive reader = {};
  ok = ok && mz_zip_reader_init_mem(&reader, bytes, size, 0);
  if(ok) {
    ok = !SaveMarker::matches(reader, "missing", 1) && SaveMarker::matches(reader, name, 1) == expected;
    mz_zip_reader_end(&reader);
    }
  mz_free(bytes);
  return ok;
  }

int main() {
  using Compatibility::hasDefenseTimer;
  for(auto name : {"BUFF_DEF25", "BUFF_DEF50"}) {
    const auto timer = std::string("HNDL:7\r\nLCBUFF:") + name + "\r\n{\r\n}\r\n";
    if(!hasDefenseTimer(timer))
      return 1;
    }
  for(auto other : {"", "\r\nLCBUFF:BUFF_DEF250\r\n", "\r\nLCBUFF:BUFF_SPEED\r\n",
                    "\r\nTEXT=sLCBUFF:BUFF_DEF25\r\n"}) {
    if(hasDefenseTimer(other))
      return 2;
    }
  if(!checkMarker("\1", false, true) || !checkMarker("\2", false, false) ||
     !checkMarker("", false, false) || !checkMarker("\1\1", false, false) ||
     !checkMarker(std::string(1, '\0'), true, false))
    return 3;
  }
