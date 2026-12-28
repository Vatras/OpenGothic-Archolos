#pragma once

#include <cstdint>
#include <miniz.h>

namespace SaveMarker {
// Read optional version markers independently of the current archive entry.
// A failed extraction can still fill the buffer before reporting a CRC error.
inline bool matches(mz_zip_archive& zip, const char* name, uint8_t expected) {
  mz_uint32 id = 0;
  mz_zip_archive_file_stat stat = {};
  if(!mz_zip_reader_locate_file_v2(&zip, name, nullptr, MZ_ZIP_FLAG_CASE_SENSITIVE, &id) ||
     !mz_zip_reader_file_stat(&zip, id, &stat) || stat.m_uncomp_size != 1)
    return false;
  uint8_t byte = 0;
  return mz_zip_reader_extract_to_mem(&zip, id, &byte, sizeof(byte), 0) && byte == expected;
  }
}
