#include "ui/spritemap.h"

int main() {
  using namespace SpriteMap;
  using Point = std::pair<float,float>;
  const auto left = -120000, top = -90000;
  const auto w = extent(left,-80000), h = extent(top,-130000);
  if(w!=40000 || h!=-40000 || extent(top,top)!=0)
    return 1;
  if(project(-110000,-100000,left,top,w,h,false)!=Point{.25f,.25f})
    return 2;
  if(project(-110000,-100000,left,top,w,h,true)!=Point{.75f,.25f})
    return 3;
  if(project(-140000,-150000,left,top,w,h,true)!=Point{0.f,0.f})
    return 4;
  if(project(-80000,-90000,left,top,w,h,true)!=Point{1.f,1.f})
    return 5;
  constexpr int low = std::numeric_limits<int>::min(), high = std::numeric_limits<int>::max();
  if(extent(low,high)!=0 || extent(high,low)!=0)
    return 6;
  return 0;
  }
