#pragma once

#include <cstddef>
#include <unordered_map>
#include <vector>

// The owning draw list only appends. Keep indices in insertion order, even after reallocation.
template <class Key>
class DrawIndex {
  public:
    void add(Key key, size_t index) {
      entries[key].push_back(index);
      }

    auto candidates(Key key) const -> const std::vector<size_t>& {
      auto it = entries.find(key);
      if(it != entries.end())
        return it->second;
      static const std::vector<size_t> empty;
      return empty;
      }

  private:
    std::unordered_map<Key, std::vector<size_t>> entries;
  };
