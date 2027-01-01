#pragma once

#include "stxt.h"

#include <cstdint>

namespace Tempest { class Painter; class Texture2d; }
class GthFont;

class MenuCredits final {
  public:
    explicit MenuCredits(std::string_view text);
    ~MenuCredits();
    MenuCredits(const MenuCredits&) = delete;
    MenuCredits& operator=(const MenuCredits&) = delete;

    bool tick(uint64_t dt, int w, int h);
    void paint(Tempest::Painter& p, int w, int h) const;

  private:
    struct Row {
      const Stxt::Line*         line = nullptr;
      const GthFont*            font = nullptr;
      const Tempest::Texture2d* img  = nullptr;
      int x=0, y=0, w=0, h=0;
      };

    void layout(int w, int h);
    void resumeMusic();
    void cue(const Stxt::Line& line);

    std::vector<Stxt::Section> sections;
    std::vector<Row>           rows;
    const Tempest::Texture2d*  background = nullptr;
    size_t                     index=0, nextCue=0, first=0;
    int                        width=0, height=0, extent=0, offset=0;
    uint64_t                   elapsed=0;
    bool                       musicStopped=false;
  };
