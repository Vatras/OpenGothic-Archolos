#include "utils/assetindex.h"

struct Node {
  enum Type { DIRECTORY, FILE_NODE };
  std::string_view name;
  std::vector<Node> data = {};

  Type type() const { return data.empty() ? FILE_NODE : DIRECTORY; }
  const auto& children() const { return data; }

  const Node* child(std::string_view id) const {
    for(auto& n : data)
      if(n.name == id)
        return &n;
    return nullptr;
    }
  };

struct Assets {
  Node root;
  const Node* find(std::string_view name) const { return root.child(name); }
  };

int main() {
  Assets a{{"root",{{"a",{{"file"},{"deep"}}},{"b",{{"file"},{"c",{{"deep"}}}}},{"c"}}}};
  AssetIndex<Node> index;
  index.build(a.root);
  auto b = a.root.child("b");
  if(index.find(a, "file") != b->child("file") || index.find(a, "deep") != b->child("c")->child("deep"))
    return 1;
  if(index.find(a, "c") != a.root.child("c") || index.find(a, "missing") != nullptr)
    return 2;
  index.clear();
  Assets replacement{{"root",{{"file"}}}};
  if(index.find(replacement, "file") != replacement.root.child("file"))
    return 3;
  index.build(replacement.root);
  if(index.find(replacement, "deep") != nullptr || index.find(replacement, "file") != replacement.root.child("file"))
    return 4;
  return 0;
  }
