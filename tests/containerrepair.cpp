#include "game/containerrepair.h"

#include <map>

struct Archive {
  std::map<std::string, uint8_t> entries;
  std::string                    key;

  bool setEntry(const char* prefix, const std::string& world, const char* suffix) {
    key = prefix + world + suffix;
    return entries.contains(key);
    }

  void write(uint8_t value) {
    entries[key] = value;
    }
  };

struct TestWorld {
  TestWorld& script() {
    return *this;
    }

  size_t findSymbolIndex(std::string_view name) {
    if(name == "COIN")
      return 1;
    if(name == "BOW")
      return 2;
    if(name == " KEY" || name == "KEY")
      return 3;
    return size_t(-1);
    }
  };

struct Chest {
  std::map<size_t, size_t> items = {{2, 1}};

  Chest& inventory() {
    return *this;
    }

  size_t itemCount(size_t id) const {
    return items.contains(id) ? items.at(id) : 0;
    }

  bool addItem(size_t id, size_t count, TestWorld&) {
    items[id] += count;
    return true;
    }
  };

static auto visit(Archive& archive, const std::string& name, Chest& chest, const char* flag, bool dma = true)
    -> std::optional<size_t> {
  TestWorld              world;
  ContainerRepair<Chest> repair;
  repair.begin(false, flag, dma);
  repair.defer(chest, " COIN:4, COIN:2, BOW:3, KEY:2, UNKNOWN:5");
  repair.finish();
  const auto restored = repair.load(archive, name, world);
  repair.save(archive, name);
  return restored;
  }

int main() {
  Archive archive;
  Chest   mine;
  Chest   town;
  if(visit(archive, "mine", mine, nullptr) || visit(archive, "mine", mine, "0") ||
     visit(archive, "mine", mine, "1", false)) {
    return 1;
    }
  if(mine.items != town.items || !archive.entries.empty())
    return 2;

  if(visit(archive, "mine", mine, "1") != 1 || mine.itemCount(1) != 4)
    return 3;
  if(mine.itemCount(2) != 1 || mine.items.size() != 2)
    return 4;
  if(archive.entries.at("worlds/mine/container-names-v1") != 1)
    return 5;

  // Loot the restored stack before reloading. The item count alone cannot prevent a second repair.
  mine.items.erase(1);
  if(visit(archive, "mine", mine, "1") || mine.itemCount(1) != 0)
    return 6;
  if(visit(archive, "town", town, "1") != 1 || town.itemCount(1) != 4)
    return 7;
  if(visit(archive, "mine", mine, "1") || mine.itemCount(1) != 0 || archive.entries.size() != 2)
    return 8;

  ContainerRepair<Chest> fresh;
  fresh.begin(true, "1", true);
  fresh.finish();
  fresh.save(archive, "harbor");
  return archive.entries.at("worlds/harbor/container-names-v1") == 1 ? 0 : 9;
  }
