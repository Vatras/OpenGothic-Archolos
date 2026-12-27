#pragma once

#include <miniz.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace SaveHistory {
// Read the finalized ZIP before changing either the live slot or its history.
static void validate(const std::string& path) {
  const int fd = open(path.c_str(), O_RDONLY | O_NOFOLLOW);
  if(fd < 0)
    throw std::runtime_error("Cannot reopen staged save");
  struct stat st = {};
  if(fstat(fd, &st)!=0 || !S_ISREG(st.st_mode) || st.st_size<=0) {
    close(fd);
    throw std::runtime_error("Invalid staged save file");
    }
  const size_t size = size_t(st.st_size);
  void*        data = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
  close(fd);
  if(data == MAP_FAILED)
    throw std::runtime_error("Cannot map staged save");
  mz_zip_archive zip = {};
  bool ok = mz_zip_reader_init_mem(&zip, data, size, 0) != 0;
  if(ok) {
    ok = mz_zip_reader_locate_file(&zip, "header", nullptr, 0) >= 0 &&
         mz_zip_reader_locate_file(&zip, "game/session", nullptr, 0) >= 0 &&
         mz_zip_reader_locate_file(&zip, "game/daedalus", nullptr, 0) >= 0;
    // ZIP64 only becomes necessary after 65535 entries. Earlier entries
    // still have 32-bit descriptors, rejected by miniz's whole-file validator.
    // Streaming extraction checks each decoded length and CRC independently.
    auto discard = [](void*, mz_uint64, const void*, size_t bytes) { return bytes; };
    for(mz_uint i = 0; ok && i < zip.m_total_files; ++i)
      ok = mz_zip_reader_extract_to_callback(&zip, i, discard, nullptr, 0) != 0;
    mz_zip_reader_end(&zip);
    }
  munmap(data, size);
  if(!ok)
    throw std::runtime_error("Staged save failed ZIP or CRC validation");
  }

static auto historyEntry(const std::string& slot) -> std::filesystem::path {
  namespace fs = std::filesystem;
  const auto status = fs::symlink_status(slot);
  if(!fs::exists(status))
    return {};
  if(!fs::is_regular_file(status) || fs::path(slot).has_parent_path())
    throw std::runtime_error("Invalid save slot path");

  const fs::path dir("save-history");
  fs::create_directory(dir);
  if(!fs::is_directory(fs::symlink_status(dir)))
    throw std::runtime_error("Invalid save history directory");
  const int limit = slot == "save_slot_0.sav" ? 12 : 3;
  fs::path  entry;
  auto      oldest = fs::file_time_type::max();
  for(int i=1; i<=limit; ++i) {
    auto       candidate = dir / (slot + "." + std::to_string(i) + ".bak");
    const auto kind      = fs::symlink_status(candidate);
    if(!fs::exists(kind)) {
      entry = candidate;
      break;
      }
    if(!fs::is_regular_file(kind))
      throw std::runtime_error("Invalid save history entry");
    if(fs::equivalent(slot, candidate))
      return {};
    const auto stamp = fs::last_write_time(candidate);
    if(stamp<oldest) {
      oldest = stamp;
      entry  = candidate;
      }
    }
  return entry;
  }

static void preserve(const std::string& slot, const std::string& staged) {
  namespace fs = std::filesystem;
  validate(staged);
  const auto entry = historyEntry(slot);
  if(entry.empty())
    return;
  // Slots are always replaced by rename, never written in place.
  const auto tmp = entry.parent_path() / (staged + ".link");
  fs::create_hard_link(slot, tmp);
  fs::rename(tmp, entry);
  }

static inline void commit(const std::string& slot, const std::string& staged) {
  if(std::getenv("ARCHOLOS_SAVE_HISTORY") != nullptr)
    preserve(slot, staged);
  if(std::rename(staged.c_str(), slot.c_str()) != 0)
    throw std::runtime_error("Cannot commit save slot");
  }
  } // namespace SaveHistory
