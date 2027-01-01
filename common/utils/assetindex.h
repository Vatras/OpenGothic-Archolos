#pragma once

#include <string_view>
#include <vector>

// The mounted VFS owns all nodes. Rebuild after mounting and clear before modifying the tree.
template <class Node>
class AssetIndex {
  public:
    void clear() {
      dirs.clear();
      }

    void build(const Node& root) {
      // Preserve ZenKit's last-in-first-out traversal and first match for duplicate names.
      std::vector<const Node*> pending{&root};
      std::vector<const Node*> next;
      while(!pending.empty()) {
        auto* dir = pending.back();
        pending.pop_back();
        next.push_back(dir);
        for(auto& child : dir->children())
          if(child.type() == decltype(child.type())::DIRECTORY)
            pending.push_back(&child);
        }
      dirs.swap(next);
      }

    template <class Vfs>
    const Node* find(const Vfs& assets, std::string_view name) const {
      if(dirs.empty())
        return assets.find(name);
      for(auto* dir : dirs)
        if(auto* entry = dir->child(name))
          return entry;
      return nullptr;
      }

  private:
    std::vector<const Node*> dirs;
  };
