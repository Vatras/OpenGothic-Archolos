#include "utils/savehistory.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>

namespace fs = std::filesystem;

static void check(bool ok, const char* message) {
  if(!ok)
    throw std::runtime_error(message);
  }

static std::string readFile(const fs::path& path) {
  std::ifstream input(path, std::ios::binary);
  check(input.is_open(), "Cannot read test file");
  input.exceptions(std::ios::badbit);
  return std::string(std::istreambuf_iterator<char>(input), {});
  }

static void makeSave(const fs::path& path, const std::string& version, std::string_view omit = {}) {
  mz_zip_archive zip = {};
  check(mz_zip_writer_init_file(&zip, "draft.zip", 0), "Cannot create test ZIP");
  bool ok = true;
  for(auto name : {"header", "game/session", "game/daedalus", "world"}) {
    if(name == omit)
      continue;
    const auto data = std::string(name) + "-" + version;
    ok              = ok && mz_zip_writer_add_mem(&zip, name, data.data(), data.size(), MZ_NO_COMPRESSION);
    }
  ok = ok && mz_zip_writer_finalize_archive(&zip);
  check(mz_zip_writer_end(&zip) && ok, "Cannot write test ZIP");
  fs::rename("draft.zip", path);
  }

static void expectRejected(const std::string& slot, const std::string& previous) {
  try {
    SaveHistory::preserve(slot, "pending");
    }
  catch(const std::runtime_error&) {
    check(readFile(slot) == previous, "Rejected save changed the live slot");
    check(!fs::exists("save-history"), "Rejected save created history");
    return;
    }
  throw std::runtime_error("Invalid staged save accepted");
  }

static void testValidation() {
  const std::string slot = "save_slot_1.sav";
  makeSave(slot, "previous");
  const auto previous = readFile(slot);
  for(auto missing : {"header", "game/session", "game/daedalus"}) {
    makeSave("pending", "new", missing);
    expectRejected(slot, previous);
    }

  makeSave("pending", "new");
  // Change a stored payload outside the required entries, leaving the ZIP directory intact.
  const auto offset = readFile("pending").find("world-new");
  check(offset != std::string::npos, "Missing stored payload");
  std::fstream file("pending", std::ios::binary | std::ios::in | std::ios::out);
  file.exceptions(std::ios::badbit | std::ios::failbit);
  file.seekp(std::streamoff(offset));
  file.put('W');
  file.close();
  expectRejected(slot, previous);

  makeSave("pending", "new");
  SaveHistory::preserve(slot, "pending");
  check(readFile(slot) == previous, "Preservation changed the live slot");
  check(readFile("save-history/save_slot_1.sav.1.bak") == previous, "Wrong backup contents");
  }

static auto backups(const std::string& slot) -> std::set<std::string> {
  std::set<std::string> contents;
  for(auto& entry : fs::directory_iterator("save-history")) {
    const auto name = entry.path().filename().string();
    if(!name.starts_with(slot + "."))
      continue;
    check(name.ends_with(".bak"), "Unexpected history file");
    check(contents.insert(readFile(entry.path())).second, "Duplicate backup");
    }
  return contents;
  }

static void testRotation(const std::string& slot, int limit) {
  makeSave("pending", "replacement");
  const auto            stamp = std::chrono::sys_days(std::chrono::year(2020) / 1 / 1);
  std::set<std::string> expected;
  std::string           oldest;
  for(int i = 1; i <= limit + 1; ++i) {
    makeSave(slot, std::to_string(i));
    // Make the second backup oldest so always replacing the first one fails.
    fs::last_write_time(slot, fs::file_time_type::clock::from_sys(stamp + std::chrono::seconds(i == 2 ? 0 : i)));
    const auto previous = readFile(slot);
    if(i == 2)
      oldest = previous;
    if(i > limit)
      expected.erase(oldest);
    expected.insert(previous);

    SaveHistory::preserve(slot, "pending");
    check(backups(slot) == expected, "Wrong versions after rotation");
    SaveHistory::preserve(slot, "pending");
    check(backups(slot) == expected, "Retry changed backup history");
    check(readFile(slot) == previous, "Rotation changed the live slot");
    }
  }

static void testStaging() {
  const std::string slot = "save_slot_5.sav";
  check(unsetenv("ARCHOLOS_SAVE_HISTORY") == 0, "Cannot disable save history");
#ifdef __APPLE__
  check(SaveHistory::useStaging(), "Mac saves must always be staged");
#else
  check(!SaveHistory::useStaging(), "Disabled history changed the Linux save path");
#endif
  check(setenv("ARCHOLOS_SAVE_HISTORY", "1", 1) == 0, "Cannot enable save history");
  check(SaveHistory::useStaging(), "Save history requires a staged file");
  const auto initial = slot + ".pending-2";
  makeSave(initial, "first");
  const auto first = readFile(initial);
  SaveHistory::commit(slot, initial);
  check(readFile(slot) == first && backups(slot).empty(), "First save created a spurious backup");
  const auto next = slot + ".pending-3";
  makeSave(next, "second");
  SaveHistory::commit(slot, next);
  check(backups(slot) == std::set<std::string>{first}, "Overwriting a slot lost the first save");
  check(!fs::equivalent(slot, "save-history/save_slot_5.sav.1.bak"), "Live slot aliases its backup");
  }

static void testCommit(bool history) {
  const std::string slot = history ? "save_slot_3.sav" : "save_slot_4.sav";
  makeSave(slot, "old");
  const auto previous = readFile(slot);
  if(history) {
    check(setenv("ARCHOLOS_SAVE_HISTORY", "1", 1) == 0, "Cannot enable save history");
    makeSave("pending", "bad", "header");
    }
  else {
    check(unsetenv("ARCHOLOS_SAVE_HISTORY") == 0, "Cannot disable save history");
    // With no validation, a missing source reaches the real rename failure.
    fs::remove("pending");
    }

  bool failed = false;
  try {
    SaveHistory::commit(slot, "pending");
    }
  catch(const std::runtime_error& e) {
    failed = true;
    if(!history)
      check(std::string_view(e.what()) == "Cannot commit save slot", "Expected rename failure");
    }
  check(failed, "Failed commit was not reported");
  check(readFile(slot) == previous, "Failed commit damaged the previous slot");
  check(backups(slot).empty(), "Failed commit created a backup");

  makeSave("pending", "new");
  const auto replacement = readFile("pending");
  SaveHistory::commit(slot, "pending");
  check(!fs::exists("pending"), "Staged file left behind after commit");
  check(readFile(slot) == replacement, "Wrong contents after commit");
  if(history)
    check(backups(slot) == std::set<std::string>{previous}, "Previous slot was not preserved");
  else
    check(backups(slot).empty(), "Backup created with history disabled");
  }

int main() {
  try {
    const auto original = fs::current_path();
    auto       dir      = (fs::temp_directory_path() / "savehistory-XXXXXX").string();
    check(mkdtemp(dir.data()) != nullptr, "Cannot create temporary directory");
    try {
      fs::current_path(dir);
      testValidation();
      testRotation("save_slot_0.sav", 12);
      testRotation("save_slot_2.sav", 3);
      testStaging();
      testCommit(false);
      testCommit(true);
      }
    catch(...) {
      fs::current_path(original);
      fs::remove_all(dir);
      throw;
      }
    fs::current_path(original);
    fs::remove_all(dir);
    }
  catch(const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
    }
  return 0;
  }
