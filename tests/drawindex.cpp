#include "graphics/drawindex.h"

int main() {
  DrawIndex<unsigned> buckets;
  for(unsigned i = 0; i < 10000; ++i)
    buckets.add(i % 1000, i);
  for(unsigned key=0; key<1000; ++key) {
    const auto& ids = buckets.candidates(key);
    if(ids.size() != 10)
      return 1;
    for(size_t j = 0; j < ids.size(); ++j)
      if(ids[j] != key + j * 1000)
        return 2;
    }
  if(!buckets.candidates(1000).empty())
    return 3;

  int mesh[2] = {};
  DrawIndex<const void*> meshes;
  meshes.add(&mesh[0], 0);
  meshes.add(&mesh[1], 1);
  meshes.add(&mesh[0], 2);
  if(meshes.candidates(&mesh[0])!=std::vector<size_t>{0,2})
    return 4;
  return 0;
  }
