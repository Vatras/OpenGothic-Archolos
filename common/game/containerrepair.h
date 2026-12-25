#pragma once

#include "containercontents.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

// Recover only names skipped by the old parser. Track completion per world,
// including visited worlds whose containers may have since been emptied.
template <class Object>
class ContainerRepair {
  public:
    void begin(bool startup, const char* setting, bool hasDma) {
      parsed     = startup;
      collecting = !startup && setting && std::string_view(setting) == "1" && hasDma;
      }

    void defer(Object& obj, std::string_view contents) {
      if(collecting && contents.find_first_of(" \t\r\n") != std::string_view::npos)
        pending.emplace_back(&obj, contents);
      }

    void finish() {
      collecting = false;
      }

    template <class Archive, class World>
    std::optional<size_t> load(Archive& fin, const std::string& name, World& world) {
      parsed = fin.setEntry("worlds/", name, "/container-names-v1");
      if(parsed || pending.empty()) {
        pending.clear();
        return std::nullopt;
        }
      size_t restored = 0;
      for(auto& [obj, contents]:pending) {
        ContainerContents::parse(contents, [&](auto item, int32_t count, auto raw) {
          if(raw == item || world.script().findSymbolIndex(raw) != size_t(-1))
            return;
          const auto id = world.script().findSymbolIndex(item);
          if(id == size_t(-1) || obj->inventory().itemCount(id) != 0)
            return;
          if(obj->inventory().addItem(id, size_t(count), world))
            ++restored;
          });
        }
      pending.clear();
      parsed = true;
      return restored;
      }

    template <class Archive>
    void save(Archive& fout, const std::string& name) const {
      if(parsed) {
        fout.setEntry("worlds/", name, "/container-names-v1");
        fout.write(uint8_t(1));
        }
      }

  private:
    bool                                         collecting = false;
    bool                                         parsed     = false;
    std::vector<std::pair<Object*, std::string>> pending;
  };
