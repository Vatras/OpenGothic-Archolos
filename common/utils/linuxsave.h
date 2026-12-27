#pragma once

#include "savehistory.h"

#include <sys/file.h>

namespace SaveHistory {
// Keep direct writes on Linux unless the user opts in to rotation.
class LinuxSave final {
  public:
    explicit LinuxSave(const std::string& target) : slot(target), name(slot) {
      if(std::getenv("ARCHOLOS_SAVE_HISTORY") == nullptr)
        return;
      name += ".pending-XXXXXX";
      const int fd = mkstemp(name.data());
      if(fd < 0)
        throw std::runtime_error("Cannot create staged save");
      close(fd);
      staged = true;
      }

    LinuxSave(const LinuxSave&) = delete;
    LinuxSave& operator=(const LinuxSave&) = delete;

    ~LinuxSave() {
      if(staged)
        unlink(name.c_str());
      }

    auto path() const -> const std::string& { return name; }

    void commit() {
      namespace fs = std::filesystem;
      if(!staged)
        return;
      validate(name);

      // Serialize predecessor selection through publication, even for a first save.
      struct Lock {
        int fd = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        ~Lock() { if(fd >= 0) close(fd); }
        } lock;
      if(lock.fd < 0 || flock(lock.fd, LOCK_EX) != 0)
        throw std::runtime_error("Cannot lock save directory");

      const auto entry = historyEntry(slot);
      fs::path link;
      if(!entry.empty()) {
        link = entry.parent_path() / (name + ".link");
        fs::create_hard_link(slot, link);
        }
      if(std::rename(name.c_str(), slot.c_str()) != 0) {
        if(!link.empty())
          unlink(link.c_str());
        throw std::runtime_error("Cannot commit save slot");
        }
      staged = false;
      // Only rotate after the live slot has a new inode. On publication failure
      // the previous revision is still available under its .link name.
      if(!link.empty())
        fs::rename(link, entry);
      }

  private:
    const std::string slot;
    std::string       name;
    bool              staged = false;
  };
  } // namespace SaveHistory
