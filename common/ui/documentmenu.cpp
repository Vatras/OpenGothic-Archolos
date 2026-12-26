#include "documentmenu.h"
#include "safearea.h"
#include "spritemap.h"

#include <algorithm>
#include <Tempest/Log>

#include "world/objects/interactive.h"
#include "world/objects/npc.h"
#include "utils/gthfont.h"
#include "utils/keycodec.h"
#include "gothic.h"

using namespace Tempest;

DocumentMenu::DocumentMenu(const KeyCodec& key)
  :keycodec(key) {
  setFocusPolicy(NoFocus);
  cursor = Resources::loadTexture("U.TGA");
  }

void DocumentMenu::show(const DocumentMenu::Show &doc) {
  if(doc.spriteMap && !Resources::loadTexture(doc.img)) {
    closeSpriteMap();
    Log::e("Missing map texture: ",doc.img);
    return;
    }
  document = doc;
  active   = true;
  update();
  }

void DocumentMenu::closeSpriteMap() {
  if(isSpriteMap())
    close();
  }

void DocumentMenu::close() {
  if(!active)
    return;
  active=false;

  update();
  if(document.spriteMap)
    return;

  if(auto pl = Gothic::inst().player())
    pl->setInteraction(nullptr);
  }

void DocumentMenu::keyDownEvent(KeyEvent &e) {
  if(!active){
    e.ignore();
    return;
    }

  const bool mapKey = document.spriteMap && (e.key==KeyEvent::K_Return || keycodec.tr(e)==KeyCodec::Map);
  if(!mapKey && e.key!=Event::K_ESCAPE && keycodec.tr(e)!=KeyCodec::Inventory){
    e.ignore();
    return;
    }
  close();
  }

void DocumentMenu::keyUpEvent(KeyEvent&) {
  }

void DocumentMenu::paintEvent(PaintEvent &e) {
  if(!active)
    return;

  if(document.spriteMap) {
    auto tex = Resources::loadTexture(document.img);
    if(!tex)
      return;
    const auto& m = margins();
    const int size = std::min(w()-int(m.xMargin()),h()-int(m.yMargin()));
    if(size<=0)
      return;
    const int x = SafeArea::center(w(),size,m.left,m.right);
    const int y = SafeArea::center(h(),size,m.top,m.bottom);
    Painter p(e);
    p.setBrush(*tex);
    p.drawRect(x,y,size,size,0,0,tex->w(),tex->h());

    auto pl = Gothic::inst().player();
    if(document.showPlayer && pl && cursor) {
      const auto pos = pl->position();
      const auto& r = document.wbounds;
      const auto [u,v] = SpriteMap::project(pos.x,pos.z,r.x,r.y,r.w,r.h,document.rotateMap);
      p.translate(x+int(float(size)*u),y+int(float(size)*v));
      p.rotate(-pl->rotation()-(document.rotateMap ? 0.f : 90.f));
      const int arrow = std::max(12,size/45);
      p.setBrush(*cursor);
      p.drawRect(-arrow/2,-arrow/2,arrow,arrow,0,0,cursor->w(),cursor->h());
      }
    return;
    }

  const float scale = Gothic::interfaceScale(this);
  float mw = 0, mh = 0;
  for(auto& i:document.pages){
    auto back = Resources::loadTexture((i.flg&F_Backgr) ? i.img : document.img);
    if(!back)
      continue;
    mw += float(back->w())*scale;
    mh = std::max(mh,float(back->h())*scale);
    }

  float k  = std::min(1.f,float(800.f+float(document.margins.xMargin()))*scale/std::max(mw,1.f));

  int   x  = SafeArea::center(w(),int(k*mw),margins().left,margins().right);
  int   y  = SafeArea::center(h(),int(mh),margins().top,margins().bottom);
  auto  pl = Gothic::inst().player();

  Painter p(e);
  for(auto& i:document.pages) {
    const GthFont* fnt = nullptr;
    if(i.flg&F_Font)
      fnt = &Resources::font(i.font, Resources::FontType::Normal, scale); else
      fnt = &Resources::font(document.font, Resources::FontType::Normal, scale);
    if(fnt==nullptr)
      fnt = &Resources::font(scale);
    auto back = Resources::loadTexture((i.flg&F_Backgr) ? i.img : document.img);
    if(!back)
      continue;

    auto mgr = (i.flg&F_Margin) ? i.margins : document.margins;
    mgr.left   = int(float(mgr.left)  *scale);
    mgr.right  = int(float(mgr.right) *scale);
    mgr.top    = int(float(mgr.top)   *scale);
    mgr.bottom = int(float(mgr.bottom)*scale);

    const int w = int(k*scale*float(back->w()));
    const int h = int(  scale*float(back->h()));

    p.setBrush(*back);
    p.drawRect(x,y,w,h,
               0,0,back->w(),back->h());

    p.setBrush(Color(0.04f,0.04f,0.04f,1));

    fnt->drawText(p,x+mgr.left,
                  y+mgr.top+fnt->pixelSize(),
                  w - mgr.xMargin(),
                  h - mgr.yMargin(),
                  i.text, Tempest::AlignLeft);

    if(document.showPlayer && cursor!=nullptr && pl!=nullptr) {
      auto  pos = pl->position();
      float wx  = (pos.x-float(document.wbounds.x))/float(document.wbounds.w);
      float wy  = (pos.z-float(document.wbounds.y))/float(document.wbounds.h);

      p.setBrush(*cursor);
      int cx = x+int(wx*float(w));
      int cy = y+int(wy*float(h));

      p.pushState();
      p.translate(cx,cy);
      p.rotate(-pl->rotation()-90);
      p.drawRect(-cursor->w()/2,-cursor->h()/2, cursor->w(),cursor->h());
      p.popState();
      }
    x+=w;
    }
  }
