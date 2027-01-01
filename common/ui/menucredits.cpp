#include "menucredits.h"

#include <algorithm>
#include <Tempest/Painter>

#include "game/definitions/musicdefinitions.h"
#include "gamemusic.h"
#include "gothic.h"
#include "resources.h"
#include "utils/gthfont.h"

using namespace Tempest;

MenuCredits::MenuCredits(std::string_view text) : sections(Stxt::parse(text)) {
  }

MenuCredits::~MenuCredits() {
  resumeMusic();
  }

void MenuCredits::resumeMusic() {
  if(musicStopped) {
    GameMusic::inst().setEnabled(true);
    musicStopped = false;
    }
  }

void MenuCredits::layout(int w, int h) {
  width  = w;
  height = h;
  rows.clear();
  first  = 0;
  extent = 0;
  const float scale = std::clamp(float(h)/900.f,0.5f,3.f);
  const int margin  = w/16;
  const int area    = w-2*margin;
  const bool defaultFont = Resources::hasFile("FONT_CREDITS_DEFAULT.FNT");
  int col=0, rowHeight=0, columns=1;
  for(auto& line:sections[index].lines) {
    if(col!=0 && (line.kind!=Stxt::Kind::Text || columns!=line.columns)) {
      extent += rowHeight;
      rowHeight = col = 0;
      }
    auto& r = rows.emplace_back();
    r.line = &line;
    r.y    = extent;
    if(line.kind==Stxt::Kind::Text) {
      columns = line.columns;
      r.w = std::max(1,area/columns);
      r.x = margin+col*r.w;
      auto name = std::string_view(line.font);
      if(name.empty() && defaultFont)
        name = "FONT_CREDITS_DEFAULT.TGA";
      auto& f = Resources::font(name,Resources::FontType::Normal,scale);
      r.font = f.pixelSize()>0 ? &f : &Resources::font(scale);
      r.h = std::max(r.font->pixelSize(),r.font->textSize(r.w,line.value).h);
      rowHeight = std::max(rowHeight,r.h);
      if(++col==columns) {
        extent += rowHeight;
        rowHeight = col = 0;
        }
      }
    else if(line.kind==Stxt::Kind::Image) {
      r.img = Resources::loadTexture(line.value);
      if(r.img && r.img->w()>0 && r.img->h()>0) {
        float s = std::min({scale,float(area)/float(r.img->w()),float(h)/float(r.img->h())});
        r.w = int(float(r.img->w())*s);
        r.h = int(float(r.img->h())*s);
        r.x = (w-r.w)/2;
        extent += r.h;
        }
      }
    else if(line.kind==Stxt::Kind::Space) {
      extent += line.value=="page" ? h : int(int64_t(h)*Stxt::number(line.value,0,8192)/8192);
      }
    }
  extent += rowHeight;
  }

void MenuCredits::cue(const Stxt::Line& line) {
  if(line.kind==Stxt::Kind::Background)
    background = line.value=="clear" ? nullptr : Resources::loadTexture(line.value);
  if(line.kind==Stxt::Kind::Track)
    Gothic::inst().emitGlobalSoundWav(line.value);
  if(line.kind==Stxt::Kind::Music) {
    auto& music = GameMusic::inst();
    if(line.value.empty()) {
      // Only undo a stop issued by this document, never a user mute.
      if(music.isEnabled()) {
        musicStopped = true;
        music.stopMusic();
        }
      }
    else if(auto theme = Gothic::musicDef()[line.value]) {
      music.setMusic(*theme,GameMusic::mkTags(GameMusic::Std,GameMusic::Day));
      resumeMusic();
      }
    }
  }

bool MenuCredits::tick(uint64_t dt, int w, int h) {
  if(w<=0 || h<=0)
    return false;
  elapsed += dt;
  while(index<sections.size()) {
    if(w!=width || h!=height)
      layout(w,h);
    const auto card = sections[index].duration;
    // Scroll one screen in twelve seconds, independent of game time.
    const auto duration = card ? uint64_t(card) : uint64_t(extent+h)*12000/uint64_t(h);
    if(elapsed<duration) {
      offset = card ? (h-extent)/2 : h-int(elapsed*uint64_t(h)/12000);
      while(nextCue<rows.size() && (card || rows[nextCue].y+offset<=h)) {
        cue(*rows[nextCue].line);
        ++nextCue;
        }
      while(first<rows.size() && rows[first].y+rows[first].h+offset<0)
        ++first;
      return false;
      }
    // A long frame can skip a whole section. Carry its persistent state
    // forward without playing one-shot sounds whose section has ended.
    for(;nextCue<rows.size();++nextCue) {
      auto& line = *rows[nextCue].line;
      if(line.kind==Stxt::Kind::Background || line.kind==Stxt::Kind::Music)
        cue(line);
      }
    elapsed -= duration;
    ++index;
    nextCue = 0;
    width = 0;
    }
  return true;
  }

void MenuCredits::paint(Painter& p, int w, int h) const {
  if(background) {
    // The font is dark ink. Keep the menu paper visible under each backdrop.
    p.setBrush(Brush(*background,Color(1.f,1.f,1.f,0.28f),Painter::Alpha));
    p.drawRect(0,0,w,h,0,0,background->w(),background->h());
    }
  for(size_t i=first;i<rows.size();++i) {
    auto& r = rows[i];
    int y = r.y+offset;
    if(y>=h)
      break;
    if(r.font) {
      auto align = r.line->left ? AlignLeft : AlignHCenter;
      r.font->drawText(p,r.x,y+r.font->pixelSize(),r.w,r.h,r.line->value,align);
      }
    else if(r.img) {
      p.setBrush(*r.img);
      p.drawRect(r.x,y,r.w,r.h,0,0,r.img->w(),r.img->h());
      }
    }
  }
