#include "dialogmenu.h"
#include "safearea.h"

#include <Tempest/Painter>
#include <Tempest/Log>
#include <algorithm>
#include <cassert>

#include "utils/gthfont.h"
#include "utils/string_frm.h"
#include "world/objects/npc.h"
#include "world/objects/interactive.h"
#include "game/compatibility/boardpreview.h"
#include "world/world.h"
#include "gothic.h"
#include "inventorymenu.h"
#include "resources.h"

using namespace Tempest;

bool DialogMenu::Pipe::output(Npc &npc, std::string_view text) {
  return owner.aiOutput(npc,text);
  }

bool DialogMenu::Pipe::outputSvm(Npc &npc, std::string_view text) {
  return owner.aiOutput(npc,text);
  }

bool DialogMenu::Pipe::outputOv(Npc &npc, std::string_view text) {
  return owner.aiOutput(npc,text);
  }

bool DialogMenu::Pipe::printScr(Npc& npc, int time, std::string_view msg, int x, int y, std::string_view font) {
  return owner.aiPrintScr(npc,time,msg,x,y,font);
  }

bool DialogMenu::Pipe::close() {
  return owner.aiClose();
  }

bool DialogMenu::Pipe::isFinished() {
  return !owner.isNpcInDialog(nullptr);
  }

DialogMenu::DialogMenu(InventoryMenu &trade)
  :trade(trade), pipe(*this) {
  tex     = Resources::loadTexture("DLG_CHOICE.TGA");
  ambient = Resources::loadTexture("DLG_AMBIENT.TGA");

  setCursorShape(CursorShape::Hidden);
  setFocusPolicy(NoFocus);

  Gothic::inst().onBoardNarration.bind(this, &DialogMenu::narrateBoard);
  Gothic::inst().onSettingsChanged.bind(this,&DialogMenu::setupSettings);
  setupSettings();
  }

DialogMenu::~DialogMenu() {
  Gothic::inst().onBoardNarration.ubind(this, &DialogMenu::narrateBoard);
  Gothic::inst().onSettingsChanged.ubind(this,&DialogMenu::setupSettings);
  }

void DialogMenu::setupSettings() {
  dlgAnimation        = Gothic::settingsGetI("GAME","animatedWindows");
  showSubtitles       = Gothic::settingsGetI("GAME","subTitles");
  showSubtitlesPlayer = Gothic::settingsGetI("GAME","subTitlesPlayer");

  const float volume = Gothic::settingsSoundVolume();
  soundDevice.setGlobalVolume(volume);
  }

void DialogMenu::narrateBoard(std::string_view id) {
  auto game = Gothic::inst().gameSession();
  if(game == nullptr)
    return;

  auto sound     = game->messageSound(id, true);
  narrationSnd   = SoundEffect();
  narration.txt  = game->messageByName(id);
  narration.time = game->messageTime(id);
  if(sound && !sound->isEmpty()) {
    narrationSnd = soundDevice.load(*sound);
    narrationSnd.play();
    }
  update();
  }

void DialogMenu::tick(uint64_t dt) {
  if(narration.time>0 || !narrationSnd.isEmpty()) {
    auto world = Gothic::inst().world();
    if(world==nullptr || !world->script().inFinalBoards()) {
      narration    = Entry();
      narrationSnd = SoundEffect();
      update();
      } else {
      if(narration.time > 0 && narration.time <= dt)
        update();
      narration.time -= std::min(narration.time, dt);
      if(!narrationSnd.isEmpty() && narrationSnd.isFinished())
        narrationSnd = SoundEffect();
      }
    }

  const bool active = state==State::Active || state==State::AwaitScriptCalls;
  bool busy = false;
  if(active && pl && pl->world().script().hasDma()) {
    busy = !pl->isAiQueueEmpty() || (other && other!=pl && !other->isAiQueueEmpty());
    for(auto g:guests)
      busy = busy || !g->isAiQueueEmpty();
    }
  queueWaitTime = busy ? queueWaitTime+dt : 0;
  if(active && pl && other && pl->world().script().hasDma()) {
    bool blocked=current.time==0 && !isChoiceMenuActive() && trade.isOpen()==InventoryMenu::State::Closed;
    uint64_t progress=uint64_t(state);
    auto observe=[&](Npc* actor) {
      progress=progress*257u+actor->queueProgress();
      blocked=blocked && !actor->scheduledWait();
      };
    observe(pl);
    observe(other);
    for(auto g:guests)
      observe(g);
    if(dialogWatch.stalled(blocked,progress,dt,15000))
      Log::i("ARCHWATCH dialog tick=",pl->world().tickCount()," actor=",other->displayName(),
             " guests=",guests.size()," heroQueue=",uint32_t(pl->queueProgress())," actorQueue=",uint32_t(other->queueProgress()));
    } else {
    dialogWatch={};
    }
  // A guest may be waiting on the hero while the original speaker has a
  // long monologue. His queue can advance without the hero's ticket changing.
  if(active && current.time>0 && pl && other) {
    pl->noteDialogProgress();
    other->noteDialogProgress();
    for(auto g:guests)
      g->noteDialogProgress();
    }

  if(state==State::PreStart) {
    except.clear();
    dlgTrade=false;
    trade.close();
    onStart(*this->pl,*this->other);
    return;
    }

  if(remPrint>0 || choiceAnimTime>0 || current.time>0 || pscreen.size()>0)
    update();

  if(remPrint<dt) {
    for(size_t i=1;i<MAX_PRINT;++i)
      printMsg[i-1u]=printMsg[i];
    printMsg[MAX_PRINT-1]=PScreen();
    remPrint=1500;
    } else {
    remPrint-=dt;
    }

  if(isChoiceMenuActive()) {
    previewSelection();
    if(choiceAnimTime+dt>ANIM_TIME)
      choiceAnimTime = ANIM_TIME; else
      choiceAnimTime+=dt;
    } else {
    if(choiceAnimTime<dt)
      choiceAnimTime = 0; else
      choiceAnimTime-=dt;
    }

  if(current.time<=dt){
    current.time = 0;
    if(state==State::AwaitScriptCalls) {
      onDoneText();
      }
    else if(dlgTrade && !haveToWaitOutput()) {
      startTrade();
      }
    else if(choice.size()==0 && state!=State::Idle && !haveToWaitOutput() && !haveToWaitQueues()) {
      close();
      }
    } else {
    current.time-=dt;
    }

  for(size_t i=0;i<pscreen.size();){
    auto& p=pscreen[i];
    if(p.time<dt){
      pscreen.erase(pscreen.begin()+int(i));
      } else {
      p.time-=dt;
      ++i;
      }
    }

  // update();
  }

void DialogMenu::drawTextMultiline(Painter &p, int x, int y, int w, int h, std::string_view txt, bool isPl) {
  auto sz = processTextMultiline(nullptr,0,0,w,h,txt,isPl);
  y+=std::max(0, (h-sz.h)/2);
  processTextMultiline(&p,x,y,w,h,txt,isPl);
  }

Size DialogMenu::processTextMultiline(Painter* p, int x, int y, int w, int h, std::string_view txt, bool isPl) {
  const float scale = Gothic::interfaceScale(this);
  const int   pdd   = int(10*scale);

  auto fnt = Resources::font(scale);
  Size ret = {0,0};
  if(!isPl && other!=nullptr) {
    y += fnt.pixelSize();
    auto txt  = (speaker ? speaker : other)->displayName();
    auto sz   = fnt.textSize(w,txt.data());
    if(p!=nullptr)
      fnt.drawText(*p,x+(w-sz.w)/2,y,txt.data());
    h     -= int(sz.h);
    ret.w  = std::max(ret.w,sz.w);
    ret.h += sz.h;
    }

  fnt = Resources::font(isPl ? Resources::FontType::Normal : Resources::FontType::Yellow, scale);

  y     += fnt.pixelSize();
  ret.h += fnt.pixelSize();
  if(p!=nullptr) {
    fnt.drawText(*p,x+pdd, y,
                 w-2*pdd, h, txt, Tempest::AlignHCenter);
    }
  auto sz = fnt.textSize(w,txt);
  ret.w  = std::max(ret.w,sz.w);
  ret.h += sz.h;

  return ret;
  }

void DialogMenu::clear() {
  narration    = Entry();
  narrationSnd = SoundEffect();
  for(auto& i:printMsg)
    i=PScreen();
  pscreen.clear();
  }

void DialogMenu::onWorldChanged() {
  close();
  clear();
  }

bool DialogMenu::isMobsiDialog() const {
  return pl!=nullptr && other==pl && pl->interactive()!=nullptr;
  }

void DialogMenu::dialogCamera(Camera& camera) {
  if(pl && other){
    auto p0 = pl   ->cameraBone();
    auto* partner = speaker && speaker!=pl ? speaker : other;
    auto p1 = partner->cameraBone();
    camera.setTarget((p0+p1)*0.5f + Vec3(0,50,0));
    p0 -= p1;

    if(pl==other) {
      // float a = pl->rotation();
      // camera.setSpin(PointF(0,a));
      } else {
      float l = p0.length();
      float a = 0;
      // onStart sets the subtitle side before the first AI_Output. Only
      // switch the shot once an actual speaker has been selected.
      if(speaker == pl) {
        a = partner->rotation()-45;
        } else {
        a = pl->rotation()+45;
        }

      camera.setDialogDistance(l);
      camera.setSpin(PointF(0,a));
      }
    }
  }

void DialogMenu::openPipe(Npc &player, Npc &npc, AiOuputPipe *&out) {
  out    = &pipe;
  pl     = &player;
  other  = &npc;
  state  = State::PreStart;
  }

void DialogMenu::addGuest(Npc& guest) {
  if(state==State::Idle || &guest==pl || &guest==other)
    return;
  if(std::find(guests.begin(),guests.end(),&guest)==guests.end())
    guests.push_back(&guest);
  guest.setOutputPipe(&pipe);
  }

bool DialogMenu::isNpcInDialog(const Npc* npc) const {
  if(state==State::Idle)
    return false;
  return npc==pl || npc==other || npc==nullptr || std::find(guests.begin(),guests.end(),npc)!=guests.end();
  }

/// the gestures of the hands of everyone in the dialog, except one who is about to speak
void DialogMenu::stopGestures(Npc* except) {
  if(pl!=nullptr && pl!=except)
    pl->stopDlgAnim();
  if(other!=nullptr && other!=except)
    other->stopDlgAnim();
  for(auto g:guests)
    if(g!=except)
      g->stopDlgAnim();
  }

bool DialogMenu::aiOutput(Npc &npc, std::string_view msg) {
  const bool guest = std::find(guests.begin(),guests.end(),&npc)!=guests.end();
  if(&npc!=pl && &npc!=other && !guest){
    Log::e("unexpected aiOutput call: ",msg.data());
    return true;
    }

  if(current.time>0)
    return false;

  auto game = Gothic::inst().gameSession();
  if(game==nullptr)
    return false;

  auto msgSound = game->messageSound(msg);
  if(msgSound==nullptr)
    return false;

  stopGestures(&npc);
  speaker = &npc;
  currentSnd      = soundDevice.load(*msgSound);
  current.txt     = game->messageByName(msg);
  current.msgTime = game->messageTime(msg);
  current.time    = current.msgTime + (dlgAnimation ? ANIM_TIME * 2 : 0);
  curentIsPl      = (pl == &npc);

  currentSnd.play();
  npc.setAiOutputBarrier(current.msgTime, false);
  npc.startFaceAnim("VISEME", 1, current.msgTime);
  update();
  return true;
  }

bool DialogMenu::aiPrintScr(Npc& npc, int time, std::string_view msg, int x, int y, std::string_view font) {
  if(current.time>0)
    return false;
  auto& f = Resources::font(font, Resources::FontType::Normal, 1.0);
  Gothic::inst().onPrintScreen(msg,x,y,time,f);
  return true;
  }

bool DialogMenu::aiClose() {
  if(current.time>0 || (pl && pl->world().script().dmaTrialogFinishPending())) {
    return false;
    }

  choice.clear();
  close();
  state=State::Idle;
  update();
  return true;
  }

bool DialogMenu::isActive() const {
  return (state!=State::Idle) || current.time>0;
  }

bool DialogMenu::hasContent() const {
  return (current.time>0 || choice.size()>0);
  }

bool DialogMenu::onStart(Npc &p, Npc &ot) {
  choice         = ot.dialogChoices(p,except,state==State::PreStart);
  state          = State::Active;
  depth          = 0;
  curentIsPl     = true;
  choiceAnimTime = 0;

  if(choice.size()>0 && choice[0].title.size()==0){
    // important dialog
    onEntry(choice[0]);
    }

  dlgSel=0;
  update();
  return true;
  }

void DialogMenu::printScreen(std::string_view msg, int x, int y, int time, const GthFont &font) {
  if(x>=0 && y>=0) {
    for(auto& sc:pscreen) {
      if(sc.x==x && sc.y==y) {
        sc.txt  = msg;
        sc.font = &font;
        sc.time = uint32_t(time*1000);
        return;
        }
      }
    }
  PScreen e;
  e.txt  = msg;
  e.font = &font;
  e.time = uint32_t(time*1000);
  e.x    = x;
  e.y    = y;
  pscreen.emplace_back(std::move(e));
  update();
  }

void DialogMenu::drawMsg(Tempest::Painter& p, int offsetY) {
  for(size_t i=0;i<MAX_PRINT;++i){
    auto& sc  = printMsg[i];
    if(sc.font==nullptr)
      continue;

    auto& fnt = *sc.font;
    auto  sz  = fnt.textSize(sc.txt);
    int   x   = SafeArea::center(w(),sz.w,margins().left,margins().right);
    fnt.drawText(p, x, offsetY + int(i*2+1)*sz.h, sc.txt);
    }
  }

void DialogMenu::print(std::string_view msg) {
  if(msg.empty())
    return;

  const float scale = Gothic::interfaceScale(this);
  for(size_t i=1;i<MAX_PRINT;++i)
    printMsg[i-1u]=printMsg[i];

  remPrint=1500;
  PScreen& e=printMsg[MAX_PRINT-1];
  e.txt  = msg;
  e.font = &Resources::font(scale);
  e.time = remPrint;
  e.x    = -1;
  e.y    = -1;
  update();
  }

void DialogMenu::onDoneText() {
  if(!pl || !other)
    return;
  // A queued AI_StopProcessInfos ends this conversation after its spoken lines.
  // Looking up another important info now can run the duel outcome before combat.
  bool closing = pl->hasPendingDialogClose() || other->hasPendingDialogClose();
  for(auto guest : guests)
    closing = closing || guest->hasPendingDialogClose();
  if(closing) {
    state = State::Active;
    choice.clear();
    return;
    }
  if(pl->world().script().hasDma() && (pl->hasPendingDialogCall() || other->hasPendingDialogCall() ||
     std::any_of(guests.begin(),guests.end(),[](Npc* g) { return g->hasPendingDialogCall(); }))) {
    state = State::AwaitScriptCalls;
    choice.clear();
    return;
    }
  state = State::Active;
  choice = Gothic::inst().updateDialog(selected,*pl,*other);
  dlgSel = 0;
  if(choice.size()==0){
    if(depth>0) {
      onStart(*pl,*other);
      } else if(!haveToWaitQueues()) {
      close();
      }
    }
  }

void DialogMenu::close() {
  if(pl && pl->interactive())
    pl->interactive()->previewBoardCell(-1);
  previewedChoice = 0;
  auto prevPl  = pl;
  auto prevNpc = other;
  if(pl) {
    for(auto g:guests) {
      g->stopDlgAnim();
      if(g->haveOutputPipe(&pipe))
        g->setOutputPipe(pl->world().script().openAiOuput());
      }
    }
  guests.clear();
  speaker = nullptr;
  queueWaitTime = 0;
  dialogWatch = {};

  pl=nullptr;
  other=nullptr;
  depth=0;
  dlgTrade=false;
  current.time=0;
  choice.clear();
  state=State::Idle;
  currentSnd = SoundEffect();
  update();

  if(prevPl!=nullptr && prevPl==prevNpc){
    auto i = prevPl->interactive();
    if(i!=nullptr)
      prevPl->setInteraction(nullptr);
    }
  if(prevPl){
    prevPl->stopDlgAnim();
    }
  if(prevNpc && prevNpc!=prevPl){
    prevNpc->stopDlgAnim();
    }
  }

bool DialogMenu::haveToWaitOutput() const {
  if(pl && pl->haveOutput()){
    return true;
    }
  if(other && other->haveOutput()){
    return true;
    }
  for(auto g:guests)
    if(g->haveOutput())
      return true;
  return false;
  }

/// the limit is for a queue that never ends, so that the dialog is never stuck
bool DialogMenu::haveToWaitQueues() const {
  // _TRIA_Finish is queued on the hero. Closing an empty choice list before
  // it executes ends ZS_TALK early, even when the NPC queues are synchronized.
  if(pl!=nullptr && pl->world().script().dmaTrialogFinishPending())
    return true;
  if(queueWaitTime==0 || queueWaitTime>QUEUE_WAIT_MAX)
    return false;
  return true;
  }

bool DialogMenu::haveToShowSubtitles(bool isPl) const {
  return showSubtitles && (showSubtitlesPlayer || !isPl);
  }

void DialogMenu::startTrade() {
  if(pl!=nullptr && other!=nullptr)
    trade.trade(*pl,*other);
  dlgTrade=false;
  }

void DialogMenu::skipPhrase() {
  if(current.time>0) {
    if(pl!=nullptr)
      pl->setAiOutputBarrier(0,false);
    if(other!=nullptr)
      other->setAiOutputBarrier(0,false);
    if(speaker && speaker!=pl && speaker!=other)
      speaker->setAiOutputBarrier(0,false);
    currentSnd   = SoundEffect();
    current.time = 1;
    }
  }

void DialogMenu::onEntry(const GameScript::DlgChoice &e) {
  if(pl && other) {
    selected = e;
    depth    = 1;
    dlgTrade = e.isTrade;
    except.push_back(e.scriptFn);
    Gothic::inst().dialogExec(e,*pl,*other);

    onDoneText();
    }
  }

void DialogMenu::paintEvent(Tempest::PaintEvent &e) {
  const float scale = Gothic::interfaceScale(this);
  const auto  area  = clientRect();

  Painter p(e);
  const uint64_t da = dlgAnimation ? ANIM_TIME : 0;
  const int      dw = std::min(area.w,int(600*scale));
  const int      dh = int(100*scale);
  const int      dx = SafeArea::center(w(),dw,margins().left,margins().right);
  const int      dy = std::max(20,margins().top);

  if(current.time>0 && trade.isOpen()==InventoryMenu::State::Closed && haveToShowSubtitles(curentIsPl)) {
    if(ambient!=nullptr) {
      int dlgW = dw;
      int dlgH = dh;

      if(current.time>current.msgTime+da) {
        float k = 1.f-float(current.time-current.msgTime-da)/float(da);
        dlgW = int(float(dlgW)*k);
        dlgH = int(float(dlgH)*k);
        }
      else if(current.time<da) {
        float k = float(current.time)/float(da);
        dlgW = int(float(dlgW)*k);
        dlgH = int(float(dlgH)*k);
        }

      p.setBrush(*ambient);
      p.drawRect(dx+(dw-dlgW)/2, dy+(dh-dlgH)/2, dlgW, dlgH,
                 0,0,ambient->w(),ambient->h());
      }

    if(current.time>da && current.time<current.msgTime+da)
      drawTextMultiline(p,dx,dy,dw,dh,current.txt,curentIsPl);
    }

  if(narration.time>0 && current.time==0 && !narration.txt.empty() && haveToShowSubtitles(true)) {
    if(ambient!=nullptr) {
      p.setBrush(*ambient);
      p.drawRect(dx, dy, dw, dh, 0, 0, ambient->w(), ambient->h());
      }
    drawTextMultiline(p, dx, dy, dw, dh, narration.txt, true);
    }

  paintChoice(e);

  for(size_t i=0;i<pscreen.size();++i){
    auto& sc   = pscreen[i];
    auto  fnt  = *sc.font;
    fnt.setScale(Gothic::interfaceScale(this));

    auto  sz   = fnt.textSize(sc.txt);

    int x = sc.x;
    int y = sc.y;
    if(x<0){
      x = SafeArea::center(w(),sz.w,margins().left,margins().right);
      } else {
      x = area.x+(area.w*x)/100;
      }
    if(y<0){
      const int baseline = fnt.pixelSize();
      y = SafeArea::position((h()-sz.h)/2-baseline,sz.h,margins().top,h()-margins().bottom)+baseline;
      } else {
      y = area.y+((area.h-sz.h)*y)/100+sz.h;
      }
    fnt.drawText(p, x, y, sc.txt);
    }
  }

void DialogMenu::paintChoice(PaintEvent &e) {
  if(choice.size()==0)
    return;

  const float scale    = Gothic::interfaceScale(this);
  const auto  area     = clientRect();
  const int   padd     = int(20*scale);
  const int   dw       = std::min(area.w,int(600*scale));
  const bool  isActive = isChoiceMenuActive();

  int  dh = padd*2;
  for(size_t i=0;i<choice.size();++i){
    auto fnt = Resources::dialogFont(scale);
    Size choiceTextSize = fnt.textSize(dw-padd, choice[i].title);
    dh += choiceTextSize.h;
    }

  const int  x        = SafeArea::center(w(),dw,margins().left,margins().right);
  const int  y        = h()-dh-std::max(int(20*scale),margins().bottom);

  if(tex!=nullptr && (choiceAnimTime>0 || isActive)) {
    float k    = dlgAnimation ? (float(choiceAnimTime)/float(ANIM_TIME)) : 1.f;
    int   dlgW = int(float(dw)*k);
    int   dlgH = int(float(dh)*k);

    Painter p(e);
    p.setBrush(*tex);
    p.drawRect(x+(dw-dlgW)/2,y+(dh-dlgH)/2,dlgW,dlgH,
               0,0,tex->w(),tex->h());
    }

  if(choiceAnimTime<ANIM_TIME && dlgAnimation)
    return;

  if(!isChoiceMenuActive())
    return;

  int textHeightOffset = padd;
  Painter p(e);
  for(size_t i=0;i<choice.size();++i){
    GthFont fnt;
    if(i==dlgSel)
      fnt = Resources::font(Resources::FontType::Hi, scale); else
      fnt = Resources::dialogFont(scale);

    Size choiceTextSize = fnt.textSize(dw-padd, choice[i].title);
    fnt.drawText(p,x+padd,y+padd+textHeightOffset,dw-padd,0,choice[i].title,AlignLeft);
    textHeightOffset += choiceTextSize.h;
    }
  }

bool DialogMenu::isChoiceMenuActive() const {
  return choice.size()!=0 && current.time==0 && !haveToWaitOutput() && !haveToWaitQueues() && trade.isOpen()==InventoryMenu::State::Closed;
  }

void DialogMenu::previewSelection(bool confirming) {
  if(pl==nullptr || other==nullptr || dlgSel>=choice.size())
    return;
  auto& entry = choice[dlgSel];
  if(previewedChoice==entry.scriptFn)
    return;
  previewedChoice = entry.scriptFn;
  // Empty cells form a sparse menu. Resolve the cell from the option
  // without invoking its action or changing the board.
  auto* table = pl->interactive();
  auto& script = pl->world().script();
  if(!confirming && table && table->schemeName()=="TTT" && script.hasDma()) {
    auto* fn = script.findSymbol(size_t(entry.scriptFn));
    table->previewBoardCell(fn ? BoardPreview::cell(fn->name()) : -1);
    }
  script.previewDialogChoice(entry,*pl,*other);
  }

void DialogMenu::onSelect() {
  if(current.time>0 || haveToWaitOutput() || haveToWaitQueues()){
    return;
    }

  if(dlgSel<choice.size()) {
    // Navigation and confirmation can arrive in the same frame.
    previewSelection(true);
    previewedChoice = 0;
    if(pl && pl->interactive())
      pl->interactive()->previewBoardCell(-1);
    onEntry(choice[dlgSel]);
    choiceAnimTime = dlgAnimation ? ANIM_TIME : 0;
    }
  }

void DialogMenu::mouseDownEvent(MouseEvent &event) {
  if(state==State::Idle || trade.isOpen()!=InventoryMenu::State::Closed){
    event.ignore();
    return;
    }

  if(event.button==MouseEvent::ButtonLeft) {
    onSelect();
    }
  if(event.button==MouseEvent::ButtonRight) {
    skipPhrase();
    }
  }

void DialogMenu::mouseWheelEvent(MouseEvent &e) {
  if(state==State::Idle || trade.isOpen()!=InventoryMenu::State::Closed){
    e.ignore();
    return;
    }

  if(e.delta>0)
    dlgSel--;
  if(e.delta<0)
    dlgSel++;
  dlgSel = (dlgSel+choice.size())%std::max<size_t>(choice.size(),1);
  update();
  }

void DialogMenu::keyDownEvent(KeyEvent &e) {
  if(state==State::Idle || trade.isOpen()!=InventoryMenu::State::Closed){
    e.ignore();
    return;
    }

  if(e.key==Event::K_Return){
    onSelect();
    return;
    }
  if(e.key==Event::K_W || e.key==Event::K_S || e.key==Event::K_Up || e.key==Event::K_Down || e.key==Event::K_ESCAPE){
    if(e.key==Event::K_W || e.key==Event::K_Up){
      dlgSel--;
      }
    if(e.key==Event::K_S || e.key==Event::K_Down){
      dlgSel++;
      }
    if(e.key==Event::K_ESCAPE){
      skipPhrase();
      }
    dlgSel = (dlgSel+choice.size())%std::max<size_t>(choice.size(),1);
    update();
    return;
    }
  e.ignore();
  }

void DialogMenu::keyUpEvent(KeyEvent &event) {
  if(state==State::Idle && current.time>0){
    event.ignore();
    return;
    }
  }
