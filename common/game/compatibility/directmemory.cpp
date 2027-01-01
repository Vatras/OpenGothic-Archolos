#include "directmemory.h"
#include "legocall.h"
#include "numericarray.h"
#include "playerstatus.h"
#include "protection.h"
#include "scriptteleport.h"
#include "tablemotion.h"
#include "worldtimer.h"
#include "game/gamesession.h"
#include "game/serialize.h"
#undef zError // miniz alias conflicts with Compatibility::zError

#include <zenkit/DaedalusScript.hh>
#include <Tempest/Log>

#include <cassert>
#include <charconv>
#include <cctype>
#include <cmath>

#include "world/objects/npc.h"
#include "graphics/mesh/skeleton.h"
#include "graphics/visualfx.h"
#include "world/objects/item.h"
#include "world/objects/interactive.h"
#include "world/focus.h"
#include "world/world.h"
#include "world/triggers/movetrigger.h"
#include "gothic.h"

using namespace Tempest;
using namespace Compatibility;

static uint32_t nextPot(uint32_t x) {
  x--;
  x |= x >> 1;
  x |= x >> 2;
  x |= x >> 4;
  x |= x >> 8;
  x |= x >> 16;
  x++;
  return x;
  }

static int32_t floatBitsToInt(float f) {
  int32_t i = 0;
  std::memcpy(&i, &f, sizeof(i));
  return i;
  }

static float intBitsToFloat(int32_t i) {
  float f = 0;
  std::memcpy(&f, &i, sizeof(f));
  return f;
  }

static Mem32::ptr32_t memberStride(const zenkit::DaedalusSymbol& sym) {
  return sym.type() == zenkit::DaedalusDataType::STRING ? sizeof(zString) : sizeof(int32_t);
  }

void DirectMemory::memory_instance::set_int(const zenkit::DaedalusSymbol& sym, uint16_t index, int32_t value) {
  if(sym.name()=="ZCARRAY.NUMINARRAY" && value>1024)
    Log::d("");
  ptr32_t addr = address + ptr32_t(sym.offset_as_member()) + ptr32_t(index) * memberStride(sym);
  owner.mem32.writeInt(addr, value);
  }

int32_t DirectMemory::memory_instance::get_int(const zenkit::DaedalusSymbol& sym, uint16_t index) const {
  ptr32_t addr = address + ptr32_t(sym.offset_as_member()) + ptr32_t(index) * memberStride(sym);
  int32_t v = owner.mem32.readInt(addr);
  return v;
  }

void DirectMemory::memory_instance::set_float(const zenkit::DaedalusSymbol& sym, uint16_t index, float value) {
  ptr32_t addr = address + ptr32_t(sym.offset_as_member()) + ptr32_t(index) * memberStride(sym);
  owner.mem32.writeInt(addr, *reinterpret_cast<const int32_t*>(&value));
  }

float DirectMemory::memory_instance::get_float(const zenkit::DaedalusSymbol& sym, uint16_t index) const {
  ptr32_t addr = address + ptr32_t(sym.offset_as_member()) + ptr32_t(index) * memberStride(sym);
  int32_t v = owner.mem32.readInt(addr);

  float f = 0;
  std::memcpy(&f, &v, 4);
  return f;
  }

void DirectMemory::memory_instance::set_string(const zenkit::DaedalusSymbol& sym, uint16_t index, std::string_view value) {
  ptr32_t addr = address + ptr32_t(sym.offset_as_member()) + ptr32_t(index) * memberStride(sym);
  if(auto* s = owner.mem32.deref<zString>(addr))
    owner.memAssignString(*s, value);
  }

const std::string& DirectMemory::memory_instance::get_string(const zenkit::DaedalusSymbol& sym, uint16_t index) const {
  ptr32_t addr = address + ptr32_t(sym.offset_as_member()) + ptr32_t(index) * memberStride(sym);

  if(auto zs = owner.mem32.deref<const zString>(addr)) {
    static std::string ret;
    owner.memFromString(ret, *zs);
    return ret;
    }

  Log::d("TODO: memory_instance::get_string ", sym.name());
  (void)addr;
  static std::string empty;
  return empty;
  }


DirectMemory::DirectMemory(GameScript& owner, zenkit::DaedalusVm& vm) : gameScript(owner), vm(vm), cpu(*this, mem32) {
  if(auto v = vm.find_symbol_by_name("Ikarus_Version")) {
    const int version = v->type()==zenkit::DaedalusDataType::INT ? v->get_int() : 0;
    Log::i("DMA mod detected: Ikarus v", version);
    }
  if(auto v = vm.find_symbol_by_name("LeGo_Version")) {
    const char* version = v->type()==zenkit::DaedalusDataType::STRING ? v->get_string().c_str() : "LeGo";
    Log::i("DMA mod detected: ", version);
    }

  setupFunctionTable();
  setupIkarusLoops();
  setupEngineText();
  setupEngineMemory();
  if(vm.find_symbol_by_name("TRIA_NEXT")) {
    handles.setup();
    auto* text  = vm.find_symbol_by_name("OCITEM.TEXT");
    auto* count = vm.find_symbol_by_name("OCITEM.COUNT");
    if(text && count && text->is_member() && count->is_member()) {
      // Supply the inventory strings and counts used by recipe documents.
      // Keep owned buffers outside the writable simulated object.
      handles.setSync([this,text,count,strings=std::unordered_map<std::string,zString>{}]
                      (uint8_t* raw, zenkit::DaedalusInstance& inst, bool write) mutable {
            auto* item = dynamic_cast<zenkit::IItem*>(&inst);
            if(!item || write)
              return;
        for(size_t i=0;i<zenkit::IItem::text_count;++i) {
              size_t t = text->offset_as_member() + i * sizeof(zString);
              size_t c = count->offset_as_member() + i * sizeof(int32_t);
              if(t + sizeof(zString) > InstanceHandles::SlotSize || c + sizeof(int32_t) > InstanceHandles::SlotSize)
                return;
              auto& line = item->text[i];
          auto [it,inserted] = strings.try_emplace(line,zString{});
              if(inserted && !line.empty())
                memAssignString(it->second, line);
              std::memcpy(raw + t, &it->second, sizeof(zString));
              std::memcpy(raw + c, &item->count[i], sizeof(int32_t));
              }
          });
      }
    if(vm.find_symbol_by_name("ITM_GETPTR") && vm.find_symbol_by_name("KM_PERFRAME")) {
      vm.override_function("ITM_GETPTR", [this](int32_t id) { return previewItem(id); });

      // The script writes the member array address into each ingredient
      // group's HP. Hlp_GetInstanceID and ITM_GetPtr must see the same item,
      // including after a level change clears the VM's instance bindings.
      using Type = zenkit::DaedalusDataType;
      auto* init = vm.find_symbol_by_name("INIT_ITEMGROUPS_MEAT");
      if(init && init->type()==Type::FUNCTION && init->is_const() && !init->is_external() &&
         init->rtype()==Type::VOID && init->count()==0 && vm.find_symbol_by_name("HLP_ISITEMGROUP")) {
        std::vector<zenkit::DaedalusSymbol*> groups;
        for(auto& sym : vm.symbols()) {
          if(sym.type()==Type::INSTANCE && sym.is_const() && sym.name().compare(0,5,"ITGR_")==0)
            groups.push_back(vm.find_symbol_by_index(sym.index()));
          }
        vm.override_function("INIT_ITEMGROUPS_MEAT", [this,init,groups=std::move(groups)]() {
          for(auto* sym : groups) {
            if(previewItem(int32_t(sym->index()))!=0)
              sym->set_instance(previewItems.at(sym->index()));
            }
          this->vm.unsafe_call(init);
          });
        }
      }
    setupTrialogFunctions();
    }

  // Inline ASM
  vm.override_function("ASMINT_Init",           [this]() { ASMINT_Init(); });
  vm.override_function("ASMINT_MyExternal",     [](){});
  vm.override_function("ASMINT_CallMyExternal", [this]() { ASMINT_CallMyExternal(); });

  // Pointers
  setupMemoryFunctions();
  setupNumericArrays();

  // Dynamic calls by id's
  setupDirectFunctions();

  setupWinapiFunctions();

  setupUtilityFunctions();

  // LeGo hooks
  setupHookEngine();

  setupMathFunctions();
  setupStringsFunctions();

  setupzCParserFunctions();

  setupInitFileFunctions();
  setupUiFunctions();

  // Archolos calls its blocking menu helper twice immediately before ExitSession.
  // Keep the script order, but run the UI on the main menu's clock after teardown.
  if(auto* f=vm.find_symbol_by_name("STARTMENUS");
     f && vm.find_symbol_by_name("STARTFINALBOARDSCREDITS") && vm.find_symbol_by_name("STARTCREDITS") &&
     f->type()==zenkit::DaedalusDataType::FUNCTION && f->rtype()==zenkit::DaedalusDataType::VOID &&
     f->count()==1 && vm.find_parameters_for_function(f)[0].type()==zenkit::DaedalusDataType::STRING) {
    vm.override_function(f->name(), [this,f](std::string_view name) {
      if(name=="MENU_CREDITS_MOTD" || name=="MENU_CREDITS_BASE") {
        gameScript.session().queueCredits(name);
        return;
        }
      this->vm.push_string(name);
      this->vm.unsafe_call(f);
      });
    }

  // GOG 2.0.1 journal notifications allocate transient GCPRINTS and Anim8
  // objects which depend on native zCViewText. Use the existing HUD instead.
  // B_LogEntry still performs the quest update and plays its notification sound.
  if(vm.find_symbol_by_name("KM_PERFRAME") && vm.find_symbol_by_name("GCPRINTS")) {
    for(auto name:{"PRINTS_EXT","PRINTS_EXT_QUEST"}) {
      if(auto fn=vm.find_symbol_by_name(name); fn && fn->count()==2 &&
         fn->type()==zenkit::DaedalusDataType::FUNCTION && fn->rtype()==zenkit::DaedalusDataType::VOID)
        vm.override_function(name,[](std::string_view text,int) {
          Gothic::inst().onPrint(text);
          });
      }
    }
  setupFontFunctions();
  setupNpcFunctions();
  setupWorldFunctions();

  // various
  vm.override_function("MEM_PrintStackTrace", [this](){ memPrintstacktraceImplementation(); });
  vm.override_function("MEM_SendToSpy",       [this](int cat, std::string_view msg){ return memSendToSpy(cat,msg); });
  vm.override_function("MEM_ReplaceFunc",     [this](zenkit::DaedalusFunction dest, zenkit::DaedalusFunction func){ memReplaceFunc(dest, func); });
  //
  vm.override_function("MEMINT_SetupExceptionHandler",   [](){ });
  vm.override_function("MEMINT_ReplaceSlowFunctions",    [](){ });
  //vm.override_function("MEMINT_ReplaceLoggingFunctions", [](){ });
  vm.override_function("MEM_InitStatArrs",               [](){ });
  vm.override_function("MEM_InitRepeat",                 [](){ });
  vm.override_function("MEM_GetCommandLine",             [](){ return std::string(""); });

  auto safeOverrideFunction = [&](std::string_view name, auto hook) {
    auto f = vm.find_symbol_by_name(name);
    if(f==nullptr || f->type()!=zenkit::DaedalusDataType::FUNCTION)
      return;
    vm.override_function(name, hook);
    };

  // Archolos preserves the current parser instance around MEM_GetFuncID.
  // ZenKit resolves a function argument directly, without writing the
  // original 32-bit parser's use-instance pointer during a buff initializer.
  if(auto* f=vm.find_symbol_by_name("SAVE_GETFUNCID");
     f && vm.find_symbol_by_name("KM_PERFRAME") && f->type()==zenkit::DaedalusDataType::FUNCTION &&
     f->rtype()==zenkit::DaedalusDataType::INT && f->count()==1 &&
     vm.find_parameters_for_function(f)[0].type()==zenkit::DaedalusDataType::FUNCTION)
    vm.override_function("SAVE_GETFUNCID", [](zenkit::DaedalusFunction fn) -> int32_t {
      return fn.value ? int32_t(fn.value->index()) : 0;
      });

  // Frame callbacks can queue journal notifications without a speaker.
  // LOG_SETSTATUS only queues them during dialogue. Keep its immediate HUD
  // path unchanged, and never replace a speaker supplied by the script.
  if(vm.find_symbol_by_name("KM_PERFRAME")) {
    using Type = zenkit::DaedalusDataType;
    auto bindJournal = [this,&vm](const char* name, bool status) {
      auto* fn = vm.find_symbol_by_name(name);
      if(!fn || fn->type()!=Type::FUNCTION || fn->is_external() || fn->rtype()!=Type::VOID ||
         fn->count()!=(status ? 3 : 2) || !vm.find_symbol_by_name(status ? "AI_PRINTS_EXT_QUEST" : "AI_FUNCTION_SS"))
        return;
      auto params = vm.find_parameters_for_function(fn);
      if(params[0].type()!=(status ? Type::INT : Type::STRING) || params[1].type()!=Type::STRING ||
         (status && params[2].type()!=Type::INT))
        return;
      vm.override_function(name, [this,fn,status](zenkit::DaedalusVm& machine) -> zenkit::DaedalusNakedCall {
        auto* self = machine.global_self();
        auto& world = gameScript.world();
        auto* hero = world.player();
        if(self && !self->get_instance() && hero && (!status || world.isInDialog())) {
          struct ResetSelf {
            zenkit::DaedalusSymbol& symbol;
            ~ResetSelf() { symbol.set_instance(nullptr); }
            } reset{*self};
          self->set_instance(hero->handlePtr());
          if(std::getenv("ARCHOLOS_TEST"))
            Log::i(status ? "JOURNAL status=hero" : "JOURNAL fallback=hero");
          machine.unsafe_call(fn);
          } else {
          machine.unsafe_call(fn);
          }
        return {};
        });
      };
    bindJournal("AI_LOGENTRY",false);
    bindJournal("LOG_SETSTATUS",true);
    }

  // Adapted from touch-ui 8eb9b4a. Interactive already persists its focus symbol.
  safeOverrideFunction("MOB_CHANGEFOCUSNAME", [this](std::string_view tag,std::string_view name) -> int {
                         std::string symbol(name);
                         for(char& c : symbol)
                           c = char(std::toupper(static_cast<unsigned char>(c)));
                         auto* label = this->vm.find_symbol_by_name(symbol);
                         if(!label || label->type() != zenkit::DaedalusDataType::STRING)
                           return 0;
                         auto count = gameScript.world().setMobFocusName(tag, symbol);
                         if(std::getenv("ARCHOLOS_TEST"))
                           Log::i("FOCUS tag=", tag, " symbol=", symbol, " count=", count);
                         return 1;
                       });

  safeOverrideFunction("_RENDER_INIT", []() {
    // unclear how exactly it should behave - need to find testing sample
    Log::e("not implemented call [_RENDER_INIT]");
    });
  safeOverrideFunction("PRINT_FIXPS", [](){
    // function patches asm code of zCView::PrintTimed* to fix text coloring - we can ignore it
    });

  // override for now: need to expose way-net system and provide dma-access for npc
  safeOverrideFunction("TELEPORTNPCTOWP", [this](int npcId, std::string_view wpName){
    auto wp = gameScript.world().findPoint(wpName,false);
    if(wp==nullptr) {
      Log::d("TeleportNpcToWP: invalid waypoint: ", wpName);
      return;
      }
    auto* sym = this->vm.find_symbol_by_index(uint32_t(npcId));
    if(sym==nullptr || sym->type()!=zenkit::DaedalusDataType::INSTANCE)
      return;
    auto npcRef = sym->get_instance();
    auto* data = dynamic_cast<zenkit::INpc*>(npcRef.get());
    if(data==nullptr || data->user_ptr==nullptr)
      return;
    auto& npc = *static_cast<Npc*>(data->user_ptr);
    // Teleport replaces the current walk, but keep the queued scene actions.
    npc.clearGoTo();
    npc.setPosition(npc.isPlayer() ? playerLanding(*wp, *gameScript.world().physic()) : wp->position());
    npc.setDirection(wp->direction());
    // World::findFreePoint reuses a reserved FP without a distance check.
    // After a script teleport this could send the NPC back across the map.
    if(auto fp=npc.currentWayPoint(); fp && fp!=wp && fp->isFreePoint() && !MoveAlgo::isClose(npc,*fp))
      npc.attachToPoint(nullptr);
    });
  //
  safeOverrideFunction("SETDIALOGUETOLDPROPERTY", [this](int info, int told) { gameScript.setInfoTold(info, told != 0); });
  safeOverrideFunction("LOG_MOVETOTOP", [this](std::string_view topic) { gameScript.logMoveToTop(topic); });

  // Disable some high-level functions, until basic stuff is done
  auto dummyfy = [&](std::string_view name, auto hook) {
    auto f = vm.find_symbol_by_name(name);
    if(f==nullptr || f->type()!=zenkit::DaedalusDataType::FUNCTION)
      return;
    vm.override_function(name, hook);
    };
  dummyfy("WRITENOP",    [](int,int){}); // hook-related mess
  dummyfy("MEM_SETKEYS", [](std::string_view,int,int){});
  dummyfy("INIT_QUIVERS_ALWAYS", [](){}); // requires sorted npc list
  }


void DirectMemory::bindNpcProtection() {
  using N = zenkit::INpc;
  if(protectionBound || !vm.find_symbol_by_name("KM_PERFRAME"))
    return;
  if(auto* field = vm.find_symbol_by_name("OCNPC.PROTECTION");
     field && field->is_member() && field->type()==zenkit::DaedalusDataType::INT &&
     field->count()==std::extent_v<decltype(N::protection)>) {
    vm.register_member("OCNPC.PROTECTION", &N::protection);
    protectionBound = true;
    }
  }

// Archolos 2.0.1 uses LeGo's text archive. Give its existing reader/writer
// a temporary stream in Mem32 instead of exposing any host filesystem paths.
void DirectMemory::archiveLeGo(Serialize& file, bool reading) {
  if(!vm.find_symbol_by_name("KM_PERFRAME") || !vm.find_symbol_by_name("_PM_ARCHIVE") ||
     !vm.find_symbol_by_name("_PM_UNARCHIVE"))
    return;
  auto value = [this](const char* name) -> zenkit::DaedalusSymbol& {
    auto* s = vm.find_symbol_by_name(name);
    if(!s || s->type()!=zenkit::DaedalusDataType::INT || s->count()!=1 || s->is_member())
      throw std::runtime_error(std::string("Invalid LeGo symbol ")+name);
    return *s;
    };
  constexpr uint32_t limit=16*1024*1024;
  constexpr char entry[]="game/lego-permmem";
  if(value("_PM_VERSION").get_int()!=2)
    return;

  if(reading) {
    // Restore time relative to the world, not to the start of this process.
    if(vm.find_symbol_by_name("_TIMER_INIT") && vm.find_symbol_by_name("_TIMERGT_INIT")) {
      vm.call_function("_TIMER_INIT");
      vm.call_function("_TIMERGT_INIT");
      }
    }
  // A legacy slot contains handle numbers but no memory belonging to this VM.
  // Let LeGo rebuild empty tables as for a save with no live objects.
  const bool legacy=reading && !file.setEntry(entry);
  constexpr std::string_view emptyArchive="PermMem::v2\r\n\r\nPermMem::End\r\n";
  if(legacy)
    Log::i("LeGo: legacy save without PermMem");
  if(value("_BIN_OPEN").get_int()!=0)
    throw std::runtime_error("LeGo archive stream busy");
  auto& ptr=value("_BIN_CCNT");
  auto& cap=value("_BIN_CLEN");
  auto& cursor=value("_BIN_CRSR");
  auto& mode=value("_BIN_MODE");
  auto& opened=value("_BIN_OPEN");
  const auto oldPtr=ptr.get_int(), oldLen=cap.get_int(), oldPos=cursor.get_int(), oldMode=mode.get_int();
  auto reset = [&]() {
    const auto p=ptr32_t(ptr.get_int());
    ptr.set_int(oldPtr);
    cap.set_int(oldLen);
    cursor.set_int(oldPos);
    mode.set_int(oldMode);
    opened.set_int(0);
    if(p && p!=ptr32_t(oldPtr))
      mem32.free(p);
    };
  uint32_t size=32768;
  if(legacy)
    size=uint32_t(emptyArchive.size());
  else if(reading)
    file.read(size);
  if(size<24 || size>limit)
    throw std::runtime_error("Invalid LeGo archive size");
  const auto buffer=mem32.alloc(size,"LeGo script archive");
  if(!buffer)
    throw std::bad_alloc();
  ptr.set_int(int32_t(buffer));
  try {
    cap.set_int(int32_t(size));
    cursor.set_int(0);
    mode.set_int(reading ? 1 : 0);
    opened.set_int(1);
    if(reading) {
      auto data=mem32.derefv(buffer,size);
      if(!data)
        throw std::runtime_error("Missing LeGo archive buffer");
      if(legacy)
        std::memcpy(data,emptyArchive.data(),size);
      else
        file.readBytes(data,size);
      } else {
      vm.call_function("_PM_ARCHIVE");
      size=uint32_t(cursor.get_int());
      }
    if(size<24 || size>limit || size>uint32_t(cap.get_int()))
      throw std::runtime_error("Invalid LeGo stream length");
    auto data=static_cast<const char*>(mem32.deref(ptr32_t(ptr.get_int()),size));
    if(!data)
      throw std::runtime_error("Invalid LeGo stream pointer");
    const std::string_view text(data,size);
    if(!text.starts_with("PermMem::v2") || !text.ends_with("PermMem::End\r\n"))
      throw std::runtime_error("Incomplete LeGo archive");
    constexpr char marker[] = "game/lego-protection";
    const bool active = Compatibility::hasDefenseTimer(text);
    if(reading) {
      if(!active || file.hasMarker(marker, 1))
        bindNpcProtection();
      else
        Log::i("Legacy protection timer: save and reload after expiry to enable protection bonuses");
      vm.call_function("_PM_UNARCHIVE");
      } else {
      file.setEntry(entry);
      file.write(size);
      file.writeBytes(data,size);
      if(active && protectionBound) {
        file.setEntry(marker);
        file.write(uint8_t(1));
        }
      }
    Log::i("LeGo: ",reading ? "restored " : "saved ",size," bytes, objects=",value("_PM_DATAPOOLNUM").get_int());
    }
  catch(...) {
    reset();
    throw;
    }
  reset();
  if(reading)
    restorePersistentStrings();
  }

void DirectMemory::restorePersistentStrings() {
  auto* handle=vm.find_symbol_by_name("PERSISTENTSTRINGSHANDLE");
  auto* proto=vm.find_symbol_by_name("PERSISTENTSTRINGS@");
  auto* head=vm.find_symbol_by_name("PERSISTENTSTRINGS.MARVINACTUALHEAD");
  auto* helper=vm.find_symbol_by_name("MARVINACTUALHEAD_HELPER");
  auto* get=vm.find_symbol_by_name("GETPERSISTENTSTRINGSHANDLE");
  auto* base=vm.find_symbol_by_name("HUMHEADWITHOUTPONY");
  auto* pointers=vm.find_symbol_by_name("HANDLESPOINTER");
  auto* types=vm.find_symbol_by_name("HANDLESINSTANCE");
  if(!handle || !proto || !head || !helper || !get || !base || !pointers || !types ||
     !vm.find_symbol_by_name("_HT_GET") || !pointers->get_int() || !types->get_int())
    return;
  auto lookup=[&](int h) -> ptr32_t {
    if(h<=0 || vm.call_function<int>("_HT_GET",types->get_int(),h)!=int(proto->index()))
      return 0;
    return ptr32_t(vm.call_function<int>("_HT_GET",pointers->get_int(),h));
    };
  auto ptr=lookup(handle->get_int());
  if(!ptr) {
    // Reuse the script's allocator. A stale ID may now belong to a frame function.
    handle->set_int(0);
    ptr=lookup(vm.call_function<int>(get));
    }
  if(!ptr) {
    Log::e("LeGo: missing PersistentStrings instance");
    return;
    }
  auto data=mem_ptrtoinst(ptr);
  if(!data || !head->get_string(0,data.get()).empty())
    return;
  std::string mesh=helper->get_string();
  if(auto* hero=gameScript.world().player(); mesh.empty() && hero)
    mesh=hero->handle().compat_head_visual;
  if(mesh.empty())
    mesh=base->get_string();
  head->set_string(mesh,0,data.get());
  Log::i("LeGo: recovered persistent head ",mesh);
  }

bool DirectMemory::isRequired(zenkit::DaedalusScript& vm) {
  return
      vm.find_symbol_by_name("Ikarus_Version") != nullptr &&
      vm.find_symbol_by_name("MEM_InitAll") != nullptr &&
      vm.find_symbol_by_name("MEM_ReadInt") != nullptr &&
      vm.find_symbol_by_name("MEM_WriteInt") != nullptr &&
      vm.find_symbol_by_name("_@") != nullptr &&
      vm.find_symbol_by_name("_^") != nullptr;
  }

void DirectMemory::tick(uint64_t dt) {
  if(lifting) {
    auto* player = gameScript.world().player();
    if(!player || !player->isCasting() || !movingItem())
      finishTelekinesis();
    }

  // LeGo divides callback delays by FACTORMOTION. The timer exposed to the
  // VM has to be populated before the first FrameFunctions callback.
  zTimer.FACTORMOTION       = floatBitsToInt(1.f);
  zTimer.FRAMETIMEFLOAT     = floatBitsToInt(float(dt));
  zTimer.FRAMETIMEFLOATSECS = floatBitsToInt(float(dt)/1000.f);
  zTimer.FRAMETIME          = int32_t(dt);
  zTimer.LASTTIMER          = zTimer.TOTALTIME;
  zTimer.TOTALTIME          = int32_t(uint32_t(zTimer.TOTALTIME)+uint32_t(dt));
  zTimer.TOTALTIMEFLOAT     = floatBitsToInt(float(zTimer.TOTALTIME));
  zTimer.TOTALTIMEFLOATSECS = floatBitsToInt(float(zTimer.TOTALTIME)/1000.f);
  zTimer.MINFRAMETIME       = 1;
  zTimer.FORCEDMAXFRAMETIME = 1000;

  // LeGo checks the whole HUD before drawing overlays. Individual bars have separate settings.
  auto& engine = Gothic::inst();
  auto& scene  = gameScript.world();
  const PlayerStatus status = {scene.player() != nullptr, scene.view() != nullptr, engine.isDesktop(), gameScript.inFinalBoards()};
  memGame.SHOWPLAYERSTATUS = status.visible(engine.checkLoading());

  //TODO: propper hook-engine
  if(auto* sym = vm.find_symbol_by_name("_FF_Hook")) {
    vm.call_function(sym);
    }

  // Archolos 2.0 moved quest event dispatch out of the LeGo frame list.
  // The native plugin that normally calls this entry point is absent here.
  if(auto* frame = vm.find_symbol_by_name("KM_PERFRAME")) {
    if(frame->type()==zenkit::DaedalusDataType::FUNCTION && frame->is_const() &&
       frame->count()==0 && frame->rtype()==zenkit::DaedalusDataType::VOID)
      vm.call_function(frame);
    observeScenes(dt);
    }

  tickUi(dt);
  }

void DirectMemory::observeScenes(uint64_t dt) {
  watchMs+=dt;
  if(watchMs<500)
    return;
  dt=watchMs;
  watchMs=0;
  auto number=[this](const char* name) {
    auto* s=vm.find_symbol_by_name(name);
    return s && s->type()==zenkit::DaedalusDataType::INT && !s->is_member() && s->count()==1 ? s->get_int() : 0;
    };
  auto& world=gameScript.world();
  auto* hero=world.player();
  if(!hero)
    return;
  const auto tick=world.tickCount();
  const bool dialog=world.isInDialog();
  const int slice=number("QUESTSEVENTSMANAGER_CURRENTSLICE");
  const int count=number("QUESTSEVENTSMANAGER_LASTFUNCTIONSCOUNT");
  if(eventWatch.stalled(!dialog && count>1,(uint64_t(uint32_t(count))<<32)|uint32_t(slice),dt,30000))
    Log::i("ARCHWATCH dispatcher tick=",tick," slice=",slice," functions=",count);
  const int fade=number("FADESCREENSTATE"), alpha=number("FADESCREENCURRA");
  if(fadeWatch.stalled(!dialog && fade!=0,(uint64_t(uint32_t(fade))<<32)|uint32_t(alpha),dt,15000))
    Log::i("ARCHWATCH fade tick=",tick," state=",fade," alpha=",alpha);
  const bool advancing=dialog || hero->scheduledWait();
  if(triaWatch.stalled(!advancing && number("TRIA_RUNNING")!=0,hero->queueProgress(),dt,15000))
    Log::i("ARCHWATCH trialog tick=",tick," outside dialog, guests=",number("TRIA_CPTR"));
  static constexpr const char* scenes[]={
    "Q101_CAPTAIN_CUTSCENEENABLE","SQ116_TERRYCUTSCENEENABLE","SQ313_HUUGCUTSCENEENABLE",
    "SQ416_PARTYCUTSCENEENABLE","SQ416_RAMSEYPARTYCUTSCENEENABLE","KQ404_VLADANCUTSCENEENABLE",
    "Q602_FIRSTCUTSCENEENABLE","Q602_TRIMEGISTO_CUTSCENEENABLE"
    };
  static_assert(std::size(scenes)==std::extent_v<decltype(sceneWatch)>);
  for(size_t i=0;i<std::size(scenes);++i) {
    const auto stage=number(scenes[i]);
    // The prologue leaves stage 11 set after control returns on the beach.
    const bool active=stage>0 && (i==0 ? stage<11 : hero->isAiBusy());
    if(sceneWatch[i].stalled(active && !advancing,hero->queueProgress()*257u+uint32_t(stage),dt,45000))
      Log::i("ARCHWATCH quest tick=",tick," flag=",scenes[i]," stage=",stage," slice=",slice);
    }
  }

void DirectMemory::eventPlayAni(Npc& npc,std::string_view ani) {
  if(!ani.starts_with("CALL "))
    return;
  auto* player = gameScript.world().player();
  if(!Compatibility::invokeLeGo(vm, ani, npc.handlePtr(), player ? player->handlePtr() : nullptr))
    Log::e("Ikarus: skip ai-call: ", ani);
  }

void DirectMemory::setupFunctionTable() {
  for(auto& i:vm.symbols()) {
    if(i.type()!=zenkit::DaedalusDataType::FUNCTION)
      continue;
    if(i.address()==0)
      continue;
    symbolsByAddress.push_back(&i);
    }

  std::sort(symbolsByAddress.begin(), symbolsByAddress.end(), [](const zenkit::DaedalusSymbol* l, const zenkit::DaedalusSymbol* r){
    return l->address() < r->address();
    });
  }

void DirectMemory::setupIkarusLoops() {
  // ## Traps
  if(auto end = vm.find_symbol_by_name("END")) {
    end->set_access_trap_enable(true);
    }
  if(auto break_ = vm.find_symbol_by_name("BREAK")) {
    break_->set_access_trap_enable(true);
    }
  if(auto continue_ = vm.find_symbol_by_name("CONTINUE")) {
    continue_->set_access_trap_enable(true);
    }

  auto end       = vm.find_symbol_by_name("END");
  auto rep       = vm.find_symbol_by_name("REPEAT");
  auto whl       = vm.find_symbol_by_name("WHILE");
  auto continue_ = vm.find_symbol_by_name("CONTINUE");

  uint32_t endIdx  = (end!=nullptr       ? end->index()       : uint32_t(-1));
  uint32_t cntIdx  = (continue_!=nullptr ? continue_->index() : uint32_t(-1));
  uint32_t repAddr = (rep!=nullptr       ? rep->address()     : uint32_t(-1));
  uint32_t whlAddr = (whl!=nullptr       ? whl->address()     : uint32_t(-1));

  // auto cont = vm.find_symbol_by_name("CONTINUE");

  // ## Control-flow ##
  vm.override_function("repeat",   [this](zenkit::DaedalusVm& vm) { return repeat(vm);    });
  vm.override_function("while",    [this](zenkit::DaedalusVm& vm) { return while_(vm);    });
  vm.override_function("mem_goto", [this](zenkit::DaedalusVm& vm) { return mem_goto(vm);  });
  // Archolos reads the active MDS list in BUFF_SPEED_TICK and OCNPC_HasOverlay.
  // The list can change between two reads in the same script invocation.
  auto* names = vm.find_symbol_by_name("OCNPC.ACTIVEOVERLAYS_ARRAY");
  auto* count = vm.find_symbol_by_name("OCNPC.ACTIVEOVERLAYS_NUMINARRAY");
  auto scalar = [](const auto* s) {
    return s && s->is_member() && s->type() == zenkit::DaedalusDataType::INT && s->count() == 1;
    };
  if(vm.find_symbol_by_name("KM_PERFRAME") && scalar(names) && scalar(count)) {
    names->set_access_trap_enable(true);
    count->set_access_trap_enable(true);
    }
  vm.register_access_trap([this, names, count](zenkit::DaedalusSymbol& i) {
        if(&i == names || &i == count)
          vm.push_int(readActiveOverlays(&i == count));
        else
          loop_trap(&i);
      });

  for(auto& i:vm.symbols()) {
    if(i.type()!=zenkit::DaedalusDataType::FUNCTION)
      continue;
    }

  struct LoopDecr {
    uint32_t pc      = 0;
    uint32_t backJmp = 0;
    };

  std::vector<LoopDecr> loopStk;
  for(uint32_t i=0; i<vm.size();) {
    const auto pc = i;
    auto instr = vm.instruction_at(i);
    i += instr.size;

    if(instr.op==zenkit::DaedalusOpcode::PUSHV && instr.symbol==endIdx) {
      auto loop = loopStk.back();
      loopBacktrack[loop.pc] = i; // loop exit
      loopBacktrack[pc]      = loop.backJmp;
      loopStk.pop_back();
      }
    else if(instr.op==zenkit::DaedalusOpcode::PUSHV && instr.symbol==cntIdx) {
      if(!loopStk.empty()) {
        auto func = findSymbolByAddress(pc); (void)func;
        auto loop = loopStk.back();
        loopBacktrack[pc] = loop.pc;
        }
      }
    else if(instr.op==zenkit::DaedalusOpcode::BL && (instr.address==repAddr || instr.address==whlAddr)) {
      LoopDecr d;
      if(instr.address==whlAddr) {
        d.backJmp = traceBackExpression(vm, pc);
        d.pc      = pc;
        }
      else if(instr.address==repAddr) {
        d.pc      = pc;
        d.backJmp = pc;
        }
      loopStk.push_back(d);
      }
    }
  }

// The preview must not replace an actual item or spawn a helper NPC.
int32_t DirectMemory::previewItem(int32_t id) {
  using Type = zenkit::DaedalusDataType;
  auto* sym  = id > 0 ? vm.find_symbol_by_index(uint32_t(id)) : nullptr;
  if(!sym || sym->type() != Type::INSTANCE || !sym->is_const())
    return 0;
  auto found = previewItems.find(sym->index());
  if(found != previewItems.end())
    return int32_t(handles.pointerTo(found->second));
  auto* cls = sym;
  for(size_t depth=0; cls && cls->type()!=Type::CLASS; ++depth) {
    if(depth >= vm.symbols().size())
      return 0;
    cls = vm.find_symbol_by_index(cls->parent());
    }
  if(!cls || cls->name() != "C_ITEM")
    return 0;
  auto  item         = std::make_shared<zenkit::IItem>();
  auto  previous     = sym->get_instance();
  auto  previousGi   = vm.unsafe_get_gi();
  auto* self         = vm.find_symbol_by_name("SELF");
  auto  previousSelf = self ? self->get_instance() : nullptr;
  try {
    vm.init_instance(item, sym);
    } catch(...) {
    vm.unsafe_set_gi(previousGi);
    if(self)
      self->set_instance(previousSelf);
    sym->set_instance(previous);
    throw;
    }
  sym->set_instance(previous);
  previewItems.emplace(sym->index(), item);
  return int32_t(handles.pointerTo(item));
  }

// Ikarus adds four bytes per numeric element. A single 20-byte ScriptVar
// cannot hold a talent array and would alias unrelated symbols past index 4.
void DirectMemory::setupNumericArrays() {
  using Type = zenkit::DaedalusDataType;
  for(auto& sym:vm.symbols()) {
    if(sym.is_member() || sym.count() < 2 || (sym.type() != Type::INT && sym.type() != Type::FLOAT))
      continue;
    arrayBases.emplace(sym.index(), ptr32_t(arrayCells.size() * sizeof(int32_t)));
    for(uint16_t i = 0; i < sym.count(); ++i)
      arrayCells.push_back({sym.index(),i});
    // A one-past-end access must not modify the next array.
    arrayCells.push_back({uint32_t(-1),0});
    }
  if(arrayCells.empty())
    return;
  mem32.setCallbackR(Mem32::Type::numericArray, [this](int32_t& word, uint32_t i) {
                       word = 0;
                       if(i >= arrayCells.size() || arrayCells[i].symbol == uint32_t(-1))
                         return;
                       auto  cell = arrayCells[i];
                       auto* sym  = vm.find_symbol_by_index(cell.symbol);
                       word       = sym->type() == Type::FLOAT ? floatBitsToInt(sym->get_float(cell.element))
                                                               : sym->get_int(cell.element);
                     });
  mem32.setCallbackW(Mem32::Type::numericArray, [this](int32_t& word, uint32_t i) {
                       if(i >= arrayCells.size() || arrayCells[i].symbol == uint32_t(-1))
                         return;
                       auto  cell = arrayCells[i];
                       auto* sym  = vm.find_symbol_by_index(cell.symbol);
                       Compatibility::writeNumericElement(*sym,cell.element,word);
                     });
  auto base = mem32.alloc(uint32_t(arrayCells.size() * sizeof(int32_t)), Mem32::Type::numericArray);
  for(auto& entry : arrayBases)
    entry.second += base;
  }

void DirectMemory::setupEngineMemory() {
  mem32.setCallbackR(Mem32::Type::zCParser, [this](zCParser& p, uint32_t){ memoryCallback(p, std::memory_order::acquire); });
  mem32.setCallbackW(Mem32::Type::zCParser, [this](zCParser& p, uint32_t){ memoryCallback(p, std::memory_order::release); });

  mem32.setCallbackR(Mem32::Type::zCParser_variables, [this](ScriptVar& v, uint32_t id) {
    memoryCallback(v, id, std::memory_order::acquire);
    });
  mem32.setCallbackW(Mem32::Type::zCParser_variables, [this](ScriptVar& v, uint32_t id) {
    memoryCallback(v, id, std::memory_order::release);
    });
  mem32.setCallbackR(Mem32::Type::zCPar_Symbol, [this](zCPar_Symbol& p, uint32_t id) {
    memoryCallback(p, id, std::memory_order::acquire);
    });
  mem32.setCallbackW(Mem32::Type::zCPar_Symbol, [this](zCPar_Symbol& p, uint32_t id) {
    memoryCallback(p, id, std::memory_order::release);
    });

  const ptr32_t BAD_BUILTIN_PTR                = 0xBAD40000;
  const ptr32_t GothicFirstInstructionAddress  = 4198400;
  const ptr32_t MEMINT_oGame_Pointer_Address   = 11208836; //0xAB0884
  const ptr32_t MEMINT_zTimer_Address          = 10073044; //0x99B3D4
  const ptr32_t MEMINT_gameMan_Pointer_Address = 9185624;  //0x8C2958
  const ptr32_t ZFACTORY                       = 9276912;
  const ptr32_t ContentParserAddress           = 11223232;
  const ptr32_t ZFONTMAN                       = 11221460;
  const ptr32_t OCNPCFOCUS__FOCUSLIST_G2       = 11208440;

  mem32.pin(&versionHint,   GothicFirstInstructionAddress,  4, "MEMINT_ReportVersionCheck");
  mem32.pin(&oGame_Pointer, MEMINT_oGame_Pointer_Address,   4, "oGame*");
  mem32.pin(&gameman_Ptr,   MEMINT_gameMan_Pointer_Address, 4, "GameMan*");
  mem32.pin(&zTimer,        MEMINT_zTimer_Address,          sizeof(zTimer), "zTimer");
  mem32.pin(&zFactory_Ptr,  ZFACTORY,                       4, "zFactory*");
  mem32.pin(&fontMan_Ptr,   ZFONTMAN,                       4, "zCFontMan*");
  mem32.pin(ContentParserAddress, sizeof(zCParser), Mem32::Type::zCParser);
  mem32.pin(&focusList, OCNPCFOCUS__FOCUSLIST_G2, sizeof(focusList), "OCNPCFOCUS__FOCUSLIST_G2");

  // DIACAM_DISABLE patches StartDialogCam to return immediately (ret 4).
  // Observe the script's write in virtual memory and let DIACAM_ENABLE undo it.
  observesDialogCamera = vm.find_symbol_by_name("DIACAM_DISABLE") && vm.find_symbol_by_name("DIACAM_ENABLE");
  if(observesDialogCamera)
    mem32.pin(&dialogCameraEntry, 0x4B20F0, sizeof(dialogCameraEntry), "zCAICamera::StartDialogCam");

  const ptr32_t INGAME_MENU_INSTANCE = 8980576;
  mem32.pin(menuName, INGAME_MENU_INSTANCE, sizeof(menuName)-1, "MENU_NAME");
  std::strncpy(menuName, ::menuMain.data(), std::min(sizeof(menuName), ::menuMain.size()));

  const ptr32_t ZERRPTR = 9231568;
  mem32.alloc(ZERRPTR, sizeof(zError));

  const ptr32_t LODENABLED = 8596020;
  mem32.alloc(LODENABLED, 4, "LODENABLED"); // can always ignore that

  const ptr32_t AMBIENTVOBSENABLED = 9079488;
  mem32.alloc(AMBIENTVOBSENABLED, 4, "AMBIENTVOBSENABLED");

  mapWorldTimeHold(mem32, holdTime);

  if(auto p = mem32.deref<std::array<ptr32_t,6>>(OCNPCFOCUS__FOCUSLIST_G2)) {
    gameScript.focusMage();
    (*p)[5] = BAD_BUILTIN_PTR; //TODO: pick-lock spells
    }

  // Trialog: need to implement reinterpret_cast to avoid in script-exception
  const ptr32_t SPAWN_INSERTRANGE = 9153744;
  mem32.pin(&spawnRange, SPAWN_INSERTRANGE, sizeof(spawnRange), "spawnRange");

  // Storage for local variables, so script may address them thru pointers
  scriptVariables = mem32.alloc(uint32_t(vm.symbols().size() * sizeof(ScriptVar)),    Mem32::Type::zCParser_variables);
  scriptSymbols   = mem32.alloc(uint32_t(vm.symbols().size() * sizeof(zCPar_Symbol)), Mem32::Type::zCPar_Symbol);

  // Built-in data without assumed address
  oGame_Pointer = mem32.pin(&memGame, sizeof(memGame), "oGame");
  memGame._ZCSESSION_WORLD = mem32.alloc(sizeof(oWorld));
  memGame.WLDTIMER         = mapWorldTimer(mem32, gameScript.session());
  memGame.TIMESTEP         = 1; // used as boolean in anim8

  auto& mem_world = *mem32.deref<oWorld>(memGame._ZCSESSION_WORLD);
  mem_world.WAYNET       = BAD_BUILTIN_PTR; //TODO: add implement some proxy to waynet
  mem_world.VOBLIST_NPCS = 0; //BAD_BUILTIN_PTR; // zCListSort*

  gameman_Ptr = mem32.alloc(sizeof(GameMgr));
  if(auto v = vm.find_symbol_by_name("CurrSymbolTableLength")) {
    v->set_int(int(vm.symbols().size()));
    }

  fontMan_Ptr = mem32.alloc(sizeof(zCFontMan));

  // ## UI data
  memGame.HPBAR    = mem32.alloc(sizeof(oCViewStatusBar));
  memGame.MANABAR  = mem32.alloc(sizeof(oCViewStatusBar));
  memGame.FOCUSBAR = mem32.alloc(sizeof(oCViewStatusBar));

  memGame._ZCSESSION_VIEWPORT = mem32.alloc(sizeof(zCView));
  memGame.ARRAY_VIEW[0] = mem32.alloc(sizeof(zCView));

  mem32.deref<oCViewStatusBar>(memGame.HPBAR)   ->RANGE_BAR = mem32.alloc(sizeof(zCView));
  mem32.deref<oCViewStatusBar>(memGame.HPBAR)   ->VALUE_BAR = mem32.alloc(sizeof(zCView));
  mem32.deref<oCViewStatusBar>(memGame.FOCUSBAR)->RANGE_BAR = mem32.alloc(sizeof(zCView));
  mem32.deref<oCViewStatusBar>(memGame.FOCUSBAR)->VALUE_BAR = mem32.alloc(sizeof(zCView));
  mem32.deref<oCViewStatusBar>(memGame.MANABAR) ->RANGE_BAR = mem32.alloc(sizeof(zCView));
  mem32.deref<oCViewStatusBar>(memGame.MANABAR) ->VALUE_BAR = mem32.alloc(sizeof(zCView));
  }

void DirectMemory::setupEngineText() {
  // pin functions - CoM and some other mods rewriting assembly for them
  const uint32_t OCNPC__ENABLE_EQUIPBESTWEAPONS = 7626662;
  mem32.alloc(OCNPC__ENABLE_EQUIPBESTWEAPONS, 18, "OCNPC__ENABLE_EQUIPBESTWEAPONS");

  const uint32_t OCNPC__GETNEXTENEMY = 7556941;
  mem32.alloc(OCNPC__GETNEXTENEMY, 48, "OCNPC__GETNEXTENEMY");

  const uint32_t OCITEMCONTAINER__CHECKSELECTEDITEM_ISACTIVE = 7378665;
  mem32.alloc(OCITEMCONTAINER__CHECKSELECTEDITEM_ISACTIVE, 5, ".text");

  const uint32_t OCITEMCONTAINER__CHECKSELECTEDITEM_ISACTIVEP = 7378700;
  mem32.alloc(OCITEMCONTAINER__CHECKSELECTEDITEM_ISACTIVEP, 5, ".text");

  const int OCSTEALCONTAINER__CREATELIST_ISARMOR_SP18 = 7384908;
  mem32.alloc(OCSTEALCONTAINER__CREATELIST_ISARMOR_SP18, 8, ".text");

  const int OCNPCCONTAINER__CREATELIST_ISARMOR_SP18 = 7386812;
  mem32.alloc(OCNPCCONTAINER__CREATELIST_ISARMOR_SP18, 8, ".text");

  const int OCSTEALCONTAINER__CREATELIST_ISARMOR = 7384900;
  mem32.alloc(OCSTEALCONTAINER__CREATELIST_ISARMOR, 8, ".text");

  const int OCNPCCONTAINER__CREATELIST_ISARMOR = 7386805;
  mem32.alloc(OCNPCCONTAINER__CREATELIST_ISARMOR, 5, ".text");

  const int OCNPCCONTAINER__HANDLEEVENT_ISEMPTY = 7387581;
  mem32.alloc(OCNPCCONTAINER__HANDLEEVENT_ISEMPTY, 5, ".text");

  const int OCNPCINVENTORY__HANDLEEVENT_KEYWEAPONJZ = 7402077;
  mem32.alloc(OCNPCINVENTORY__HANDLEEVENT_KEYWEAPONJZ, 4, ".text");

  const int OCNPCINVENTORY__HANDLEEVENT_KEYWEAPON = 7402065;
  mem32.alloc(OCNPCINVENTORY__HANDLEEVENT_KEYWEAPON, 8, ".text");

  const int OCAIHUMAN__CHANGECAMMODEBYSITUATION_SWITCHMOBCAM = 6935573;
  mem32.alloc(OCAIHUMAN__CHANGECAMMODEBYSITUATION_SWITCHMOBCAM, 8, ".text");

  // unknown, code segment used by INIT_RESTOREMOBFIRESTATES in CoM
  const int INIT_RESTOREMOBFIRESTATES_P0 = 7482368;
  const int INIT_RESTOREMOBFIRESTATES_P1 = 7482688;
  mem32.alloc(INIT_RESTOREMOBFIRESTATES_P0, 4, ".text");
  mem32.alloc(INIT_RESTOREMOBFIRESTATES_P1, 4, ".text");
  }

zenkit::DaedalusNakedCall DirectMemory::repeat(zenkit::DaedalusVm& vm) {
  const int               len = vm.pop_int();
  zenkit::DaedalusSymbol* i   = std::get<zenkit::DaedalusSymbol*>(vm.pop_reference());

  auto rp = vm.instruction_at(vm.pc());
  if(len==0 || i==nullptr) {
    auto jmp = loopBacktrack[vm.pc()];
    vm.unsafe_jump(jmp-rp.size);
    return zenkit::DaedalusNakedCall();
    }
  // Log::i("repeat: ", i->get_int(), " < ", len);
  auto& pl = loopPayload[vm.pc()];
  pl.i   = i;
  pl.len = len;
  i->set_int(0);
  if(len>1024)
    Log::d("");
  return zenkit::DaedalusNakedCall();
  }

zenkit::DaedalusNakedCall DirectMemory::while_(zenkit::DaedalusVm& vm) {
  const int cond = vm.pop_int();
  // Log::i("while: ", cond);
  if(cond!=0) {
    return zenkit::DaedalusNakedCall();
    }
  auto rp  = vm.instruction_at(vm.pc());
  auto jmp = loopBacktrack[vm.pc()];
  vm.unsafe_jump(jmp-rp.size);
  return zenkit::DaedalusNakedCall();
  }

zenkit::DaedalusNakedCall DirectMemory::mem_goto(zenkit::DaedalusVm& vm) {
  const int idx = vm.pop_int();

  auto at   = vm.pc();
  auto func = findSymbolByAddress(at);
  if(func==nullptr) {
    Log::e("Ikarus: invalid vm state");
    return zenkit::DaedalusNakedCall();
    }

  auto     rp      = vm.instruction_at(at);
  auto     label   = vm.find_symbol_by_name("mem_label");
  uint32_t lblAddr = (label!=nullptr ? label->address() : uint32_t(-1));
  uint32_t pc      = func->address();

  for(uint32_t i=0, prev=0; i<at; ++i) {
    auto instr = vm.instruction_at(pc);
    if(instr.op==zenkit::DaedalusOpcode::BL && instr.address==lblAddr) {
      auto lId = vm.instruction_at(prev);
      if(lId.immediate==idx) {
        vm.unsafe_jump(pc + instr.size - rp.size);
        return zenkit::DaedalusNakedCall();
        }
      }
    prev = pc;
    pc += instr.size;
    }

  Log::e("Ikarus: invalid goto");
  return zenkit::DaedalusNakedCall();
  }

int32_t DirectMemory::readActiveOverlays(bool count) {
  auto  instance = vm.unsafe_get_gi();
  auto* data     = dynamic_cast<zenkit::INpc*>(instance.get());
  if(!data || !data->user_ptr)
    return 0;
  auto layers = reinterpret_cast<Npc*>(data->user_ptr)->activeOverlays();
  if(layers.empty() || layers.size() > INT32_MAX / sizeof(zString))
    return 0;
  if(count)
    return int32_t(layers.size());

  // MEM_ReadStringArray consumes this view immediately. Keep one scratch
  // block per VM, with 32-bit addresses into its own trailing string data.
  auto bytes = uint32_t(layers.size() * sizeof(zString));
  auto size  = bytes;
  for(auto& layer:layers) {
    auto len = layer.skeleton->name().size();
    if(len >= INT32_MAX - size)
      return 0;
    size += uint32_t(len + 1);
    }
  if(size>overlayCapacity) {
    // Every byte is rebuilt below. Keep the last valid buffer on failure.
    auto ptr = mem32.alloc(size, "Active overlay names");
    if(!ptr)
      return 0;
    mem32.free(overlayBuffer);
    overlayBuffer   = ptr;
    overlayCapacity = size;
    }
  auto* out = static_cast<char*>(mem32.derefv(overlayBuffer, size));
  if(!out)
    return 0;
  uint32_t header = 0;
  for(auto& layer:layers) {
    auto name = layer.skeleton->name();
    zString str = {};
    str.ptr   = overlayBuffer + bytes;
    str.len   = int32_t(name.size());
    std::memcpy(out + header, &str, sizeof(str));
    std::memcpy(out + bytes, name.data(), name.size());
    out[bytes + name.size()] = 0;
    bytes += uint32_t(name.size() + 1);
    header += sizeof(str);
    }
  return int32_t(overlayBuffer);
  }

void DirectMemory::loop_trap(zenkit::DaedalusSymbol* i) {
  auto instr = vm.instruction_at(vm.pc());
  if(instr.op != zenkit::DaedalusOpcode::PUSHV)
    return; // Ikarus keywords are always use pushv

  auto end = vm.find_symbol_by_name("END");
  if(end!=nullptr && instr.symbol==end->index()) {
    auto bt = loopBacktrack[vm.pc()];

    if(loopPayload.find(bt)==loopPayload.end()) {
      // while
      vm.unsafe_jump(bt-instr.size);
      return;
      }

    auto& pl = loopPayload[bt];
    if(pl.i==nullptr) {
      Log::e("bad loop end");
      assert(0);
      return;
      }
    const int32_t i = pl.i->get_int();
    pl.i->set_int(i+1);
    if(i+1 < pl.len) {
      const uint32_t BLsize = 5;
      vm.unsafe_jump(bt-instr.size+BLsize);
      } else {
      loopPayload.erase(bt);
      }
    return;
    }

  if(loopBacktrack.find(vm.pc())!=loopBacktrack.end()) {
    Log::e("bad loop trap");
    assert(0);
    }
  }

uint32_t DirectMemory::traceBackExpression(zenkit::DaedalusVm& vm, uint32_t pc) {
  /*
   NOTE: can be expression based 'while';
   while(var){}
     PUSHV @var
     BL @while

   while(i < l) {}
     PUSHV @l
     PUSHV @i
     LT
     BL

    handles by MEMINT_TraceParameter in ikarus
  */

  auto func = findSymbolByAddress(pc);
  if(func==nullptr)
    return uint32_t(-1); //error

  // if(func->name()=="LIST_END")
  //   Log::d("");

  std::vector<zenkit::DaedalusInstruction> icodes;
  for(uint32_t i=func->address(); i<pc && i<vm.size();) {
    auto instr = vm.instruction_at(i);
    i += instr.size;
    icodes.push_back(instr);
    }

  if(icodes.empty())
    return uint32_t(-1); //error

  int paramsNeeded = 1;
  int instancesNeed = 0;
  size_t at = icodes.size();
  while((paramsNeeded>0 || instancesNeed>0) && at>0) {
    --at;
    const auto instr = icodes[at];
    if(zenkit::DaedalusOpcode::ADD <= instr.op && instr.op <= zenkit::DaedalusOpcode::DIVMOVI)
      paramsNeeded += 1;
    else if(instr.op==zenkit::DaedalusOpcode::PUSHI) {
      paramsNeeded -= 1;
      }
    else if(instr.op==zenkit::DaedalusOpcode::PUSHV || instr.op==zenkit::DaedalusOpcode::PUSHVI) {
      auto* sym = vm.find_symbol_by_index(instr.symbol);
      if(sym!=nullptr && sym->is_member())
        instancesNeed = 1; // need instance to be set
      paramsNeeded -= 1;
      }
    else if(instr.op==zenkit::DaedalusOpcode::GMOVI) {
      instancesNeed = 0;
      }
    else if(instr.op==zenkit::DaedalusOpcode::BL) {
      auto sym = vm.find_symbol_by_address(instr.address);
      if(sym==nullptr)
        return uint32_t(-1); //error

      paramsNeeded += sym->count();
      if(sym->has_return())
        paramsNeeded -= 1;
      }
    else {
      // non handled
      return uint32_t(-1); //error
      }
    }

  if(paramsNeeded!=0)
    return uint32_t(-1); //error

  pc = func->address();
  for(uint32_t i=0; i<at; ++i) {
    auto instr = vm.instruction_at(pc);
    pc += instr.size;
    }

  return pc;
  }

const zenkit::DaedalusSymbol* DirectMemory::findSymbolByAddress(uint32_t addr) {
  auto fn = std::lower_bound(symbolsByAddress.begin(), symbolsByAddress.end(), addr, [](const zenkit::DaedalusSymbol* l, uint32_t r){
    return l->address()<r;
    });
  //auto id = std::distance(symbolsByAddress.begin(), fn); (void)id;
  if(fn==symbolsByAddress.end())
    return symbolsByAddress.back();
  if((*fn)->address()==addr)
    return *fn;
  if(fn==symbolsByAddress.begin())
    return nullptr;
  --fn;
  return *fn;
  }

std::string_view DirectMemory::demangleAddress(uint32_t addr){
  for(auto& i:vm.symbols()) {
    if(!i.is_const() || i.is_member())
      continue;
    if(i.type()!=zenkit::DaedalusDataType::INT)// && i.type() != zenkit::DaedalusDataType::FUNCTION)
      continue;
    if(ptr32_t(i.get_int())!=addr)
      continue;
    return i.name();
    }
  return "";
  }

std::string_view DirectMemory::menuMain() const {
  return menuName;
  }

void DirectMemory::memoryCallback(zCParser& p, std::memory_order ord) {
  if(ord==std::memory_order::acquire) {
    if(p.symtab_table.ptr==0) {
      // NOTE: initialize once
      // currSymbolTableAddress / currSymbolTableLength
      p.symtab_table.numInArray = int32_t(vm.symbols().size());
      p.symtab_table.numAlloc   = int32_t(nextPot(uint32_t(p.symtab_table.numInArray)));
      p.symtab_table.ptr        = mem32.realloc(p.symtab_table.ptr, uint32_t(p.symtab_table.numAlloc)*uint32_t(sizeof(uint32_t)));      
      auto v = mem32.deref<ptr32_t>(p.symtab_table.ptr);
      for(int32_t i=0; i<p.symtab_table.numInArray; ++i) {
        v[i] = scriptSymbols + uint32_t(i)*uint32_t(sizeof(zCPar_Symbol));
        }

      // TODO: currSortedSymbolTableAddress
      // TODO: currParserStackAddress
      }

    p.stack_stack = 0; //TODO: map insteructions into mem32?

    auto trap = vm.instruction_at(vm.pc());
    p.stack_stackptr = vm.pc() + trap.size;
    }
  else {
    auto instr = vm.instruction_at(vm.pc());

    auto src = findSymbolByAddress(vm.pc() - instr.size);
    auto dst = findSymbolByAddress(p.stack_stackptr);

    if(src!=dst || dst==nullptr) {
      if(src!=nullptr && dst!=nullptr)
        Log::e("FIXME: unsafe jump: `\"", src->name(), "\" -> \"", dst->name(), "\""); else
        Log::e("FIXME: unsafe jump!");
      return;
      }
    vm.unsafe_jump(p.stack_stackptr - instr.size);
    }
  }

void DirectMemory::memoryCallback(ScriptVar& v, uint32_t index, std::memory_order ord) {
  if(index>=vm.symbols().size()) {
    // should never happend
    Log::d("ikarus: symbol table is corrupted");
    assert(false);
    return;
    }

  auto& str = v.data;
  auto& sym = *vm.find_symbol_by_index(index);
  if(sym.is_member()) {
    Log::e("Ikarus: accessing member symbol (\"", sym.name(), "\")");
    return;
    }

  switch (sym.type()) {
    case zenkit::DaedalusDataType::FLOAT: {
      if(ord==std::memory_order::release) {
        //TODO
        Log::e("Ikarus: unable to write to mapped symbol (\"", sym.name(), "\")");
        } else {
        auto val = sym.get_float();
        str._VTBL = floatBitsToInt(val); // first 4 bytes
        Log::d("VAR: ", sym.name(), " -> ", val);
        }
      break;
      }
    case zenkit::DaedalusDataType::INT: {
      if(ord==std::memory_order::release) {
        sym.set_int(str._VTBL);
        } else {
        auto val = sym.get_int();
        str._VTBL = val; // first 4 bytes
        }
      break;
      }
    case zenkit::DaedalusDataType::STRING: {
      if(ord==std::memory_order::release) {
        //NOTE: since string is composite object, mixing reads and writes can cause bugs
        /*
        std::string dst;
        memFromString(dst, str);
        sym.set_string(dst);
        Log::d("VAR: ", sym.name(), " {", str.ptr, "} <- ", dst);
        */
        Log::e("Ikarus: unable to write to mapped symbol (\"", sym.name(), "\")");
        } else {
        auto& cstr = sym.get_string();
        memAssignString(str, cstr);
        // Log::d("VAR: ", sym.name(), " {", str.ptr, "} -> ", chr);
        }
      break;
      }
    default:
      Log::e("Ikarus: unable to map symbol (\"", sym.name(), "\") to virtual memory");
      break;
    }
  }

void DirectMemory::memoryCallback(zCPar_Symbol& s, uint32_t index, std::memory_order ord) {
  if(index>=vm.symbols().size()) {
    // should never happend
    Log::e("ikarus: symbol table is corrupted");
    assert(false);
    return;
    }

  if(ord!=std::memory_order::acquire) {
    auto& sym = *vm.find_symbol_by_index(index);
    Log::e("ikarus: write to symbol ", sym.name()," table is not implemented");
    return;
    }

  auto symBitfield = [](zenkit::DaedalusSymbol& sym) {
    int32_t flags = 0;
    if(sym.is_const())
      flags |= zenkit::DaedalusSymbolFlag::CONST;
    if(sym.has_return())
      flags |= zenkit::DaedalusSymbolFlag::RETURN;
    if(sym.is_member())
      flags |= zenkit::DaedalusSymbolFlag::MEMBER;
    if(sym.is_external())
      flags |= zenkit::DaedalusSymbolFlag::EXTERNAL;
    if(sym.is_merged())
      flags |= zenkit::DaedalusSymbolFlag::MERGED;

    int32_t bitfield = 0;
    bitfield |= (sym.count() & 0xFFF);       // 12 bits
    bitfield |= (int32_t(sym.type()) << 12); // 4 bits
    bitfield |= (flags << 16);               // 6 bits
    return bitfield;
    };

  auto symOffset = [](zenkit::DaedalusSymbol& sym) {
    if(sym.is_member()) {
      return int32_t(sym.offset_as_member());
      }
    else if(sym.type()==zenkit::DaedalusDataType::CLASS) {
      // see 'create' in LeGo
      return int32_t(sym.class_size());
      }
    else if(sym.type()==zenkit::DaedalusDataType::FUNCTION) {
      // return int32_t(sym.address());
      return int32_t(sym.rtype());
      }
     // TODO: pointer to value
    return 0;
    };

  auto symContent = [](zenkit::DaedalusSymbol& sym) {
    // A class member has an offset but no global value. PermMem reads its
    // descriptor before selecting an instance in _PM_AutoPackSymbol.
    if(sym.is_member())
      return 0;
    switch (sym.type()) {
      case zenkit::DaedalusDataType::VOID:
        return 0;
      case zenkit::DaedalusDataType::FLOAT:
        return floatBitsToInt(sym.get_float());
      case zenkit::DaedalusDataType::INT:
        return int32_t(sym.get_int());
      case zenkit::DaedalusDataType::FUNCTION:
        if(sym.is_const())
          return int32_t(sym.address());
        return int32_t(sym.get_int());
      case zenkit::DaedalusDataType::STRING:
      case zenkit::DaedalusDataType::CLASS:
      case zenkit::DaedalusDataType::PROTOTYPE:
      case zenkit::DaedalusDataType::INSTANCE:
        //TODO
        return 0;
      }
    return 0;
    };

  auto& sym = *vm.find_symbol_by_index(index);
  memAssignString(s.name, sym.name());
  s.next     = scriptSymbols + uint32_t(index+1)*uint32_t(sizeof(zCPar_Symbol)); // ???
  //---
  s.content  = symContent(sym);
  s.offset   = symOffset(sym);
  //---
  s.bitfield = symBitfield(sym);
  s.filenr   = int32_t(sym.file_index());
  s.line     = int32_t(sym.line_start());
  s.line_anz = int32_t(sym.line_count());
  s.pos_beg  = int32_t(sym.char_start());
  s.pos_anz  = int32_t(sym.char_count());
  //---
  s.parent   = scriptSymbols + uint32_t(sym.parent())*uint32_t(sizeof(zCPar_Symbol));

  // other flags are internal
  // Log::d("Ikarus: accessing symbol (\"", sym.name(), "\")");
  }

void DirectMemory::memAssignString(zString& str, std::string_view cstr) {
  if(!mem32.assignString(str, cstr))
    Log::e("DMA: could not assign script string");
  }

void DirectMemory::memFromString(std::string& dst, const zString& str) {
  if(str.len<=0) {
    dst.clear();
    return;
    }

  if(const char* chr = reinterpret_cast<const char*>(mem32.deref(str.ptr, uint32_t(str.len)))) {
    dst.resize(size_t(str.len));
    std::memcpy(dst.data(), chr, dst.size());
    }
  }


void DirectMemory::memPrintstacktraceImplementation() {
  static bool enable = true;
  if(!enable)
    return;
  Log::e("[start of stacktrace]");
  vm.print_stack_trace();
  Log::e("[end of stacktrace]");
  }

void DirectMemory::memSendToSpy(int cat, std::string_view msg) {
  Log::d("[zpy]: ", msg);
  }

void DirectMemory::memReplaceFunc(zenkit::DaedalusFunction dest, zenkit::DaedalusFunction func) {
  auto* sf  = func.value;
  auto* sd  = dest.value;
  if(!sd || !sf || sd==sf)
    return;
  // These LeGo forward declarations call themselves after MEM_ReplaceFunc.
  // Bind only the verified save/load pairs and leave unrelated overrides alone.
  if((sd->name()=="_PM_DATATOSAVEOBJECT0" && sf->name()=="_PM_DATATOSAVEOBJECT") ||
     (sd->name()=="_PM_CLASSTOINST0" && sf->name()=="_PM_CLASSTOINST")) {
    if(sd->count()!=sf->count() || sd->rtype()!=sf->rtype() || sf->is_external())
      throw std::runtime_error("Incompatible LeGo forward declaration");
    vm.override_function(sd->name(),[sf](zenkit::DaedalusVm& machine) -> zenkit::DaedalusNakedCall {
      machine.unsafe_call(sf);
      return {};
      });
    return;
    }
  if(sd->name()=="MEM_SENDTOSPY")
    return;
  if(sd->name()=="MEM_PRINTSTACKTRACE")
    return;
  Log::d("mem_replacefunc: ",sd->name()," -> ",sf->name());
  }

void DirectMemory::ASMINT_Init() {
  const int ASMINT_InternalStackSize = 1024;

  if(!ASMINT_InternalStack) {
    ASMINT_InternalStack = mem32.alloc(4 * ASMINT_InternalStackSize);
    }
  if(auto sym = vm.find_symbol_by_name("ASMINT_InternalStack")) {
    if(sym->type()==zenkit::DaedalusDataType::INT)
      sym->set_int(int32_t(ASMINT_InternalStack));
    }

  auto p = mem32.pin(&ASMINT_CallTarget, sizeof(ASMINT_CallTarget), "ASMINT_CallTarget");
  if(auto sym = vm.find_symbol_by_name("ASMINT_CallTarget")) {
    if(sym->type()==zenkit::DaedalusDataType::INT)
      sym->set_int(int32_t(p));
    }
  }

void DirectMemory::ASMINT_CallMyExternal() {
  auto mem = mem32.deref(ASMINT_CallTarget);
  auto ins = reinterpret_cast<const uint8_t*>(std::get<0>(mem));
  auto len = std::get<1>(mem);

  cpu.exec(ASMINT_CallTarget, ins, len);
  }

void DirectMemory::setupMemoryFunctions() {
  vm.override_function("MEM_GetAddress_Init",  [    ](){ });

  vm.override_function("MEM_PtrToInst",        [this](int address)           { return mem_ptrtoinst(ptr32_t(address)); });
  vm.override_function("_^",                   [this](int address)           { return mem_ptrtoinst(ptr32_t(address)); });
  vm.override_function("MEM_InstToPtr",        [this](int index)             { return mem_insttoptr(index); });
  vm.override_function("MEM_GetIntAddress",    [this](zenkit::DaedalusVm& vm){ return _takeref(vm);         });
  vm.override_function("_@",                   [this](zenkit::DaedalusVm& vm){ return _takeref(vm);         });
  vm.override_function("MEM_GetStringAddress", [this](zenkit::DaedalusVm& vm){ return _takeref(vm);         });
  vm.override_function("_@s",                  [this](zenkit::DaedalusVm& vm){ return _takeref(vm);         });
  vm.override_function("MEM_GetFloatAddress",  [this](zenkit::DaedalusVm& vm){ return _takeref(vm);         });
  vm.override_function("_@f",                  [this](zenkit::DaedalusVm& vm){ return _takeref(vm);         });

  // Ikarus masks a word to read one byte. A word can cross the end of
  // a valid string and lose its last characters in LeGo STR_Escape.
  if(vm.find_symbol_by_name("MEM_ReadByte") != nullptr)
    vm.override_function("MEM_ReadByte", [this](int address) {
                           auto* byte = static_cast<const uint8_t*>(mem32.deref(ptr32_t(address), 1));
                           return byte != nullptr ? int(*byte) : 0;
                         });
  vm.override_function("MEM_ReadInt",          [this](int address){ return mem_readint(address);                  });
  vm.override_function("MEM_WriteInt",         [this](int address, int val){ mem_writeint(address, val);          });
  vm.override_function("MEM_CopyBytes",        [this](int src, int dst, int size){ mem_copybytes(src, dst, size); });
  vm.override_function("MEM_ReadString",       [this](int sym){ return mem_readstring(sym);           });
  vm.override_function("MEM_ReadStatArr",      [this](zenkit::DaedalusVm& vm){ return mem_readstatarr(vm); });
  vm.override_function("MEM_WriteStatArr",     [this](zenkit::DaedalusVm& vm){ return mem_writestatarr(vm); });

  // ## MEM_Alloc and MEM_Free ##
  vm.override_function("MEM_Alloc",   [this](int amount )                      { return mem_alloc(amount);               });
  vm.override_function("MEM_Free",    [this](int address)                      { mem_free(address);                      });
  vm.override_function("MEM_Realloc", [this](int address, int oldsz, int size) { return mem_realloc(address,oldsz,size); });
  }

auto DirectMemory::_takeref(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall {
  if(vm.top_is_reference()) {
    auto [ref, idx, context] = vm.pop_reference();
    if(auto it=arrayBases.find(ref->index()); it!=arrayBases.end()) {
      vm.push_int(idx < ref->count() ? int32_t(it->second + idx * 4u) : 0);
      return zenkit::DaedalusNakedCall();
      }
    if(ref->is_member() && idx < ref->count() && ref->name() == "C_NPC.ATTRIBUTE") {
      if(auto address = handles.attributeAddress(context, idx)) {
        vm.push_int(int32_t(address));
        return zenkit::DaedalusNakedCall();
        }
      }
    if(ref->is_member() && idx < ref->count() && dynamic_cast<zenkit::IItem*>(context.get()) &&
       (ref->name()=="C_ITEM.TEXT" || ref->name()=="C_ITEM.COUNT")) {
      auto* field  = vm.find_symbol_by_name(ref->name() == "C_ITEM.TEXT" ? "OCITEM.TEXT" : "OCITEM.COUNT");
      auto  handle = handles.pointerTo(context);
      if(field && field->is_member() && handle) {
        auto offset = field->offset_as_member() + idx * memberStride(*field);
        if(offset+memberStride(*field)<=InstanceHandles::SlotSize) {
          vm.push_int(int32_t(handle + offset));
          return zenkit::DaedalusNakedCall();
          }
        }
      }
    if(idx!=0) {
      Log::e("Ikarus: _takeref - unable take reference to array element");
      vm.push_int(int32_t(0xBAD10000));
      return zenkit::DaedalusNakedCall();
      }

    if(ref->is_member()) {
      if(auto d = dynamic_cast<memory_instance*>(context.get())) {
        const ptr32_t ptr = d->address;
        vm.push_int(int32_t(ptr + ref->offset_as_member()));
        return zenkit::DaedalusNakedCall();
        }
      Log::e("Ikarus: _takeref - unable take reference to struct element");
      vm.push_int(int32_t(0xBAD10000));
      return zenkit::DaedalusNakedCall();
      }

    const uint32_t id  = ref->index();
    const ptr32_t  ptr = scriptVariables + id*ptr32_t(sizeof(ScriptVar));
    if(false && ref->type()==zenkit::DaedalusDataType::STRING) {
      if(auto* s = mem32.deref<zString>(ptr))
        memAssignString(*s, ref->get_string(0));
      ref->set_instance(std::make_shared<memory_instance>(*this, ptr));
      }
    vm.push_int(int32_t(ptr));
    return zenkit::DaedalusNakedCall();
    }

  auto symbol = vm.pop_int();
  auto sym    = vm.find_symbol_by_index(uint32_t(symbol));
  if(sym==nullptr) {
    Log::e("Ikarus: _takeref - unable to resolve symbol");
    vm.push_int(int32_t(0xBAD10000));
    return zenkit::DaedalusNakedCall();
    }

  if(sym->type()==zenkit::DaedalusDataType::INSTANCE) {
    auto inst = sym->get_instance().get();
    if(auto d = dynamic_cast<memory_instance*>(inst)) {
      const ptr32_t ptr = d->address;
      vm.push_int(int32_t(ptr));
      return zenkit::DaedalusNakedCall();
      }
    else if(inst!=nullptr) {
      if(auto ptr = handles.pointerTo(sym->get_instance())) {
        vm.push_int(int32_t(ptr));
        return zenkit::DaedalusNakedCall();
        }
      // HACK: ScriptVar doesn't really have any backing of data
      const ptr32_t ptr = scriptVariables + inst->symbol_index()*ptr32_t(sizeof(ScriptVar));
      vm.push_int(int32_t(ptr));
      return zenkit::DaedalusNakedCall();
      }
    }

  if(sym->type()==zenkit::DaedalusDataType::STRING) {
    Log::e("Ikarus: _takeref - not a memory-instance: ", sym->name());
    vm.push_int(int32_t(0xBAD20000));
    return zenkit::DaedalusNakedCall();
    }

  Log::e("Ikarus: _takeref - not a memory-instance: ", sym->name());
  vm.push_int(int32_t(0xBAD20000));
  return zenkit::DaedalusNakedCall();
  }

std::shared_ptr<zenkit::DaedalusInstance> DirectMemory::mem_ptrtoinst(ptr32_t address) {
  if(address==0)
    Log::d("mem_ptrtoinst: address is null");
  if(handles.contains(address))
    return handles.instanceAt(address);
  if(scriptVariables<=address && address<scriptVariables + ptr32_t(vm.symbols().size())*ptr32_t(sizeof(ScriptVar))) {
    // HACK: need to be consistent with _takeref
    uint32_t sId = (address-scriptVariables)/ptr32_t(sizeof(ScriptVar));
    auto     sym = vm.find_symbol_by_index(sId);
    if(sym!=nullptr && sym->type()==zenkit::DaedalusDataType::INSTANCE)
      return sym->get_instance();
    }
  return std::make_shared<memory_instance>(*this, address);
  }

int DirectMemory::mem_insttoptr(int index) {
  auto* sym  = vm.find_symbol_by_index(uint32_t(index));
  if(sym==nullptr || sym->type() != zenkit::DaedalusDataType::INSTANCE) {
    Log::e("MEM_InstToPtr: Invalid instance: ", index);
    return 0;
    }

  const std::shared_ptr<zenkit::DaedalusInstance>& inst = sym->get_instance();
  if(inst==nullptr)
    return 0;
  if(auto mem = dynamic_cast<memory_instance*>(inst.get())) {
    return int32_t(mem->address);
    }

  if(auto ptr = handles.pointerTo(inst))
    return int32_t(ptr);
  // HACK: ScriptVar doesn't really have any backing of data
  const ptr32_t ptr = scriptVariables + inst->symbol_index()*ptr32_t(sizeof(ScriptVar));
  return int32_t(ptr);
  }

int DirectMemory::mem_readint(int address) {
  return mem32.readInt(ptr32_t(address));
  }

void DirectMemory::mem_writeint(int address, int val) {
  mem32.writeInt(uint32_t(address),val);
  }

void DirectMemory::mem_copybytes(int src, int dst, int size) {
  mem32.copyBytes(ptr32_t(src),ptr32_t(dst),ptr32_t(size));
  }

std::string DirectMemory::mem_readstring(int address) {
  if(auto s = mem32.deref<const zString>(ptr32_t(address))) {
    std::string str;
    memFromString(str, *s);
    return str;
    }
  return "";
  }

zenkit::DaedalusNakedCall DirectMemory::mem_readstatarr(zenkit::DaedalusVm& vm) {
  const int  index = vm.pop_int();
  auto [ref, idx, context] = vm.pop_reference();

  const int ret = vm.get_int(context, ref, uint16_t(idx+index));

  vm.push_int(ret);
  return zenkit::DaedalusNakedCall();
  }

auto DirectMemory::mem_writestatarr(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall {
  const int  value = vm.pop_int();
  const int  index = vm.pop_int();
  auto [ref, idx, context] = vm.pop_reference();

  vm.set_int(context, ref, uint16_t(idx+index), value);
  return zenkit::DaedalusNakedCall();
  }

int DirectMemory::mem_alloc(int amount) {
  if(amount==0) {
    Log::d("alocation zero bytes");
    return 0;
    }
  auto ptr = mem32.alloc(uint32_t(amount));
  return int32_t(ptr);
  }

int DirectMemory::mem_alloc(int amount, const char* comment) {
  if(amount==0) {
    Log::d("alocation zero bytes");
    return 0;
    }
  auto ptr = mem32.alloc(uint32_t(amount), comment);
  return int32_t(ptr);
  }

void DirectMemory::mem_free(int ptr) {
  mem32.free(Mem32::ptr32_t(ptr));
  }

int DirectMemory::mem_realloc(int address, int oldsz, int size) {
  auto ptr = mem32.realloc(Mem32::ptr32_t(address), uint32_t(size));
  return int32_t(ptr);
  }


void DirectMemory::setupDirectFunctions() {
  vm.override_function("MEM_GetFuncIdByOffset", [this](int off) { return mem_getfuncidbyoffset(off); });
  vm.override_function("MEM_AssignInst",        [this](int index, int ptr) { mem_assigninst(index, ptr); });

  vm.override_function("MEM_CallByID",          [this](zenkit::DaedalusVm& vm) { return mem_callbyid(vm);         });
  vm.override_function("MEM_CallByPtr",         [this](zenkit::DaedalusVm& vm) { return mem_callbyptr(vm);        });

  vm.override_function("memint_stackpushint",   [this](zenkit::DaedalusVm& vm) { return memint_stackpushint (vm); });
  vm.override_function("memint_stackpushinst",  [this](zenkit::DaedalusVm& vm) { return memint_stackpushinst(vm); });
  vm.override_function("memint_stackpushvar",   [this](zenkit::DaedalusVm& vm) { return memint_stackpushvar (vm); });

  vm.override_function("memint_popstring",      [this](zenkit::DaedalusVm& vm) { return memint_popstring(vm);     });

  vm.override_function("mem_popintresult",      [this](zenkit::DaedalusVm& vm) { return mem_popintresult(vm);     });
  vm.override_function("mem_popstringresult",   [this](zenkit::DaedalusVm& vm) { return mem_popstringresult(vm);  });
  vm.override_function("mem_popinstresult",     [this](zenkit::DaedalusVm& vm) { return mem_popinstresult(vm);    });
  }

int DirectMemory::mem_getfuncidbyoffset(int off) {
  if(off==0) {
    // MEM_INITALL
    return 0;
    }
  if(auto* sym=findSymbolByAddress(uint32_t(off)); sym && sym->address()==uint32_t(off))
    return int(sym->index());
  Log::e("LeGo: unknown function offset ",off);
  return -1;
  }

void DirectMemory::mem_assigninst(int index, int ptr) {
  auto* sym  = vm.find_symbol_by_index(uint32_t(index));
  if(sym==nullptr) {
    Log::e("MEM_AssignInst: Invalid instance: ",index);
    return;
    }
  sym->set_instance(std::make_shared<memory_instance>(*this, ptr32_t(ptr)));
  }

void DirectMemory::directCall(zenkit::DaedalusVm& vm, zenkit::DaedalusSymbol& func) {
  if(func.type()!=zenkit::DaedalusDataType::FUNCTION) {
    Log::e("Bad unsafe function call");
    return;
    }

  std::span<zenkit::DaedalusSymbol> params = vm.find_parameters_for_function(&func);
  if(params.size()>0)
    Log::d("");
  //vm.call_function(sym);
  //zenkit::StackGuard guard {&vm, func.rtype()};
  if(finishTrialog && func.name()=="_TRIA_FINISH")
    finishTrialog();
  else
    vm.unsafe_call(&func);
  }

zenkit::DaedalusNakedCall DirectMemory::mem_callbyid(zenkit::DaedalusVm& vm) {
  const uint32_t symbId = uint32_t(vm.pop_int());
  auto* sym = vm.find_symbol_by_index(symbId);
  if(sym==nullptr || sym->type()!=zenkit::DaedalusDataType::FUNCTION) {
    Log::e("MEM_CallByID: Provided symbol is not callable (not function, prototype or instance): ", symbId);
    return zenkit::DaedalusNakedCall();
    }
  directCall(vm, *sym);
  return zenkit::DaedalusNakedCall();
  }

zenkit::DaedalusNakedCall DirectMemory::mem_callbyptr(zenkit::DaedalusVm& vm) {
  //FIXME: map function into memory for real!
  const auto address = uint32_t(vm.pop_int());
  auto sym = vm.find_symbol_by_address(address);
  if(sym==nullptr || sym->type()!=zenkit::DaedalusDataType::FUNCTION) {
    char buf[16] = {};
    std::snprintf(buf, sizeof(buf), "%x", address);
    Log::e("MEM_CallByPtr: Provided symbol is not callable (not function, prototype or instance): 0x", buf);
    return zenkit::DaedalusNakedCall();
    }
  directCall(vm, *sym);
  return zenkit::DaedalusNakedCall();
  }

auto DirectMemory::memint_stackpushint(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall {
  return zenkit::DaedalusNakedCall();
  }

auto DirectMemory::memint_stackpushinst(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall {
  int id = vm.pop_int();
  auto sym = vm.find_symbol_by_index(uint32_t(id));
  if(sym!=nullptr && sym->type()==zenkit::DaedalusDataType::INSTANCE) {
    vm.push_instance(sym->get_instance());
    return zenkit::DaedalusNakedCall();
    }
  vm.push_instance(nullptr);
  return zenkit::DaedalusNakedCall();
  }

auto DirectMemory::memint_stackpushvar(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall {
  //NOTE: works by accident with _AI_FUNCTION_EVENT for now
  const int ptr = vm.pop_int(); (void)ptr;
  Log::d("TODO: memint_stackpushvar");
  return zenkit::DaedalusNakedCall();
  }

auto DirectMemory::memint_popstring(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall {
  return zenkit::DaedalusNakedCall();
  }

auto DirectMemory::mem_popintresult(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall {
  return zenkit::DaedalusNakedCall();
  }

auto DirectMemory::mem_popstringresult(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall {
  return zenkit::DaedalusNakedCall();
  }

auto DirectMemory::mem_popinstresult(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall {
  return zenkit::DaedalusNakedCall();
  }

void DirectMemory::setupMathFunctions() {
  // Ikarus passes the IEEE 754 bit pattern through an integer parameter.
  using Type = zenkit::DaedalusDataType;
  auto cast = [this](const char* name,Type from,Type to) {
    auto* fn=vm.find_symbol_by_name(name);
    if(!fn || fn->type()!=Type::FUNCTION || !fn->is_const() || fn->is_external() ||
       fn->count()!=1 || fn->rtype()!=to)
      return false;
    auto* arg=vm.find_symbol_by_index(fn->index()+1);
    return arg && arg->type()==from;
    };
  if(cast("CASTFROMINTF",Type::INT,Type::FLOAT))
    vm.override_function("CASTFROMINTF",[](int32_t bits) { return intBitsToFloat(bits); });
  if(cast("CASTTOINTF",Type::FLOAT,Type::INT))
    vm.override_function("CASTTOINTF",[](float value) { return floatBitsToInt(value); });
  vm.override_function("MKF",    [](int i) { return mkf(i); });
  vm.override_function("TRUNCF", [](int i) { return truncf(i); });
  vm.override_function("ROUNDF", [](int i) { return roundf(i); });
  vm.override_function("ADDF",   [](int a, int b) { return addf(a,b); });
  vm.override_function("SUBF",   [](int a, int b) { return subf(a,b); });
  vm.override_function("MULF",   [](int a, int b) { return mulf(a,b); });
  vm.override_function("DIVF",   [](int a, int b) { return divf(a,b); });
  }

int DirectMemory::mkf(int v) {
  return floatBitsToInt(float(v));
  }

int DirectMemory::truncf(int v) {
  float ret = intBitsToFloat(v);
  ret = std::truncf(ret);
  return int(ret); //floatBitsToInt(ret);
  }

int DirectMemory::roundf(int v) {
  float ret = intBitsToFloat(v);
  ret = std::roundf(ret);
  return int(ret); //floatBitsToInt(ret);
  }

int DirectMemory::addf(int ia, int ib) {
  float a = intBitsToFloat(ia);
  float b = intBitsToFloat(ib);
  return floatBitsToInt(a+b);
  }

int DirectMemory::subf(int ia, int ib) {
  float a = intBitsToFloat(ia);
  float b = intBitsToFloat(ib);
  return floatBitsToInt(a-b);
  }

int DirectMemory::mulf(int ia, int ib) {
  float a = intBitsToFloat(ia);
  float b = intBitsToFloat(ib);
  return floatBitsToInt(a*b);
  }

int DirectMemory::divf(int ia, int ib) {
  float a = intBitsToFloat(ia);
  float b = intBitsToFloat(ib);
  return floatBitsToInt(a/b);
  }

void DirectMemory::setupStringsFunctions() {
  if(vm.find_symbol_by_name("KM_PERFRAME") && vm.find_symbol_by_name("_PM_UNARCHIVE")) {
    // BR_Text and STRINT_SplitGet normally write zString fields through raw
    // addresses. OpenGothic maps VM strings read-only. Return owned copies.
    vm.override_function("BR_TEXT",[this](int n) -> std::string {
      auto& cursor=*vm.find_symbol_by_name("_BIN_CRSR");
      const auto pos=cursor.get_int();
      const auto cap=vm.find_symbol_by_name("_BIN_CLEN")->get_int();
      const auto buf=ptr32_t(vm.find_symbol_by_name("_BIN_CCNT")->get_int());
      if(n<=0 || pos<0 || cap<pos || n>cap-pos || !buf)
        return {};
      auto src=static_cast<const char*>(mem32.deref(buf+uint32_t(pos),uint32_t(n)));
      if(!src)
        return {};
      cursor.set_int(pos+n);
      return std::string(src,size_t(n));
      });
    // The script's byte comparison uses x86 instructions unavailable in
    // the VM. Compare the original bytes, including case and empty prefixes.
    if(auto* f=vm.find_symbol_by_name("STR_STARTSWITH"); f && f->count()==2 &&
       f->type()==zenkit::DaedalusDataType::FUNCTION && f->rtype()==zenkit::DaedalusDataType::INT) {
      vm.override_function("STR_STARTSWITH",[](std::string_view text,std::string_view prefix) -> int {
        return text.substr(0,prefix.size())==prefix;
        });
      }
    vm.override_function("STR_COMPARE",[](std::string_view a,std::string_view b){
      return a<b ? -1 : a>b ? 1 : 0;
      });
    vm.override_function("STR_SPLITCOUNT",[](std::string_view text,std::string_view sep){
      int count=1;
      if(!sep.empty())
        for(auto p=text.find(sep); p!=text.npos; p=text.find(sep,p+sep.size()))
          ++count;
      return count;
      });
    vm.override_function("STR_SPLIT",[](std::string_view text,std::string_view sep,int index) -> std::string {
      if(index<0 || (index>0 && sep.empty()))
        return {};
      while(index-->0) {
        auto p=text.find(sep);
        if(p==text.npos)
          return {};
        text.remove_prefix(p+sep.size());
        }
      return std::string(text.substr(0,sep.empty()?text.size():text.find(sep)));
      });
    }
  // TODO: allow writes to mapped memory
  vm.override_function("STR_SubStr", [](std::string_view str, int start, int count) -> std::string {
    if(start < 0 || (count < 0)) {
      Log::e("STR_SubStr: start and count may not be negative.");
      return "";
      };

    if(size_t(start)>str.size()) {
      Log::e("STR_SubStr: The desired start of the substring lies beyond the end of the string.");
      return "";
      };

    return std::string(str.substr(size_t(start), size_t(count)));
    });

  //NOTE: native implementation requires coherency protocol
  // const ptr32_t ZSTRING__UPPER_G2 = 4631296;
  vm.override_function("STR_Upper", [](std::string_view str){
    std::string s = std::string(str);
    for(auto& c:s)
      c = char(std::toupper(c));
    return s;
    });

  // LeGo immplementation requires 'rw' access to 'callback memory'
  vm.override_function("SB_TOSTRING", [this]() -> std::string {
    struct StringBuilder {
      ptr32_t ptr;
      int     cln;
      int     CAL;
      };
    const auto _SB_CURRENT = this->vm.find_symbol_by_name("_SB_CURRENT");
    if(_SB_CURRENT==nullptr || _SB_CURRENT->type()!=zenkit::DaedalusDataType::INT)
      return "";

    auto text = mem32.deref<StringBuilder>(ptr32_t(_SB_CURRENT->get_int()));
    if(text->cln<=0 || text->ptr==0)
      return "";
    auto cstr = reinterpret_cast<const char*>(mem32.deref(text->ptr, uint32_t(text->cln)));
    return std::string(cstr, size_t(text->cln));
    });

  const ptr32_t STR_FROMCHAR = 4198592;
  cpu.register_thiscall(STR_FROMCHAR, [this](ptr32_t self, ptr32_t pchr) {
    if(self<scriptVariables)
      return; // error

    const uint32_t id = (self - scriptVariables)/ptr32_t(sizeof(ScriptVar));
    const auto     sx = vm.find_symbol_by_index(id);
    if(sx==nullptr || sx->type()!=zenkit::DaedalusDataType::STRING)
      return;

    auto [ptr, size] = mem32.deref(pchr);
    const char* chr = reinterpret_cast<const char*>(ptr);
    if(chr==nullptr || size==0) {
      sx->set_string("");
      return;
      }
    size_t strsz = 0;
    while(chr[strsz] && strsz<size)
      ++strsz;
    sx->set_string(std::string(chr, strsz));
    });
  }

void DirectMemory::setupWinapiFunctions() {
  const ptr32_t WINAPI__LOADLIBRARY_ptr    = 8577604;
  const ptr32_t WINAPI__GETPROCADDRESS_ptr = 8577688;
  mem32.alloc(WINAPI__LOADLIBRARY_ptr,    4, "WINAPI__LOADLIBRARY*");
  mem32.alloc(WINAPI__GETPROCADDRESS_ptr, 4, "WINAPI__GETPROCADDRESS*");

  const ptr32_t WINAPI__LOADLIBRARY = mem32.alloc(4);
  mem32.writeInt(WINAPI__LOADLIBRARY_ptr, int32_t(WINAPI__LOADLIBRARY));

  const ptr32_t WINAPI__GETPROCADDRESS = mem32.alloc(4);
  mem32.writeInt(WINAPI__GETPROCADDRESS_ptr, int32_t(WINAPI__GETPROCADDRESS));

  cpu.register_stdcall(WINAPI__LOADLIBRARY, [this](ptr32_t pname) {
    auto [ptr, size] = mem32.deref(pname);
    auto name = std::string_view(reinterpret_cast<const char*>(ptr), size_t(size));
    Log::d("suppress LoadLibrary: ", name);
    return 0x1;
    });

  cpu.register_stdcall(WINAPI__GETPROCADDRESS, [this](ptr32_t module, ptr32_t pname) {
    auto [ptr, size] = mem32.deref(pname);
    auto name = std::string_view(reinterpret_cast<const char*>(ptr), size_t(size));
    Log::d("suppress GetProcAddress: ",name);
    return 0x1;
    });

  const ptr32_t GETUSERNAMEA = 8080162;
  cpu.register_stdcall(GETUSERNAMEA, [this](ptr32_t lpBuffer, ptr32_t pcbBuffer){
    std::string_view uname = "OpenGothic";

    const uint32_t max = pcbBuffer ? uint32_t(mem32.readInt(pcbBuffer)) : 0;
    if(auto ptr = reinterpret_cast<char*>(mem32.derefv(lpBuffer, max))) {
      if(max>=uname.size()) {
        std::strncpy(reinterpret_cast<char*>(ptr), "OpenGothic", max);
        ptr[uname.size()] = '\0';
        return 1;
        }
      }
    // buffer is too small
    mem32.writeInt(pcbBuffer, int32_t(uname.size()+1));
    return -1;
    });

  const ptr32_t GETLOCALTIME = 8079184;
  cpu.register_stdcall(GETLOCALTIME, [this](ptr32_t lpSystemTime) {
    struct SystemTime {
      uint16_t wYear;
      uint16_t wMonth;
      uint16_t wDayOfWeek;
      uint16_t wDay;
      uint16_t wHour;
      uint16_t wMinute;
      uint16_t wSecond;
      uint16_t wMilliseconds;
      };

    if(auto ptr = mem32.deref<SystemTime>(lpSystemTime)) {
      const auto        timePoint = std::chrono::system_clock::now();
      const std::time_t time      = std::chrono::system_clock::to_time_t(timePoint);
      const auto        t         = std::localtime(&time);
      const auto        ms        = std::chrono::time_point_cast<std::chrono::milliseconds>(timePoint);

      ptr->wYear         = uint16_t(t->tm_year + 1900);
      ptr->wMonth        = uint16_t(t->tm_mon + 1);
      ptr->wDayOfWeek    = uint16_t(t->tm_wday);
      ptr->wDay          = uint16_t(t->tm_mday);
      ptr->wHour         = uint16_t(t->tm_hour);
      ptr->wMinute       = uint16_t(t->tm_min);
      ptr->wSecond       = uint16_t(t->tm_sec);
      ptr->wMilliseconds = uint16_t(ms.time_since_epoch().count()%1000);
      }
    });
  }

void DirectMemory::setupUtilityFunctions() {
  static auto generateCrcTable = []() {
    std::array<uint32_t, 256> table;
    uint32_t polynomial = 0xEDB88320;
    for (uint32_t i = 0; i < 256; i++) {
      uint32_t c = i;
      for (size_t j = 0; j < 8; j++) {
        if(c & 1) {
          c = polynomial ^ (c >> 1);
          } else {
          c >>= 1;
          }
        }
      table[i] = c;
      }
    return table;
    };

  const ptr32_t GETBUFFERCRC32_G2 = 6265360;
  cpu.register_cdecl(GETBUFFERCRC32_G2, [this](ptr32_t buf, int bufLen, int unused) {
    if(buf==0 || bufLen<=0)
      return 0;

    const auto  ptr   = reinterpret_cast<const uint8_t*>(mem32.deref(buf,uint32_t(bufLen)));
    static auto table = generateCrcTable();

    uint32_t initial = 0;
    uint32_t c       = initial ^ 0xFFFFFFFF;
    for(int i = 0; i < bufLen; ++i) {
      c = table[(c ^ ptr[i]) & 0xFF] ^ (c >> 8);
      }
    return int32_t(c ^ 0xFFFFFFFF);
    });

  const ptr32_t QSORT_G2 = 8195951;
  cpu.register_thiscall(QSORT_G2, [](ptr32_t base, int numElt, int eltSize, ptr32_t pCmp) {
    Log::e("LeGo: TODO: QSORT_G2(...)");
    });

  const ptr32_t ZERROR__SETTARGET = 4513616;
  cpu.register_thiscall(ZERROR__SETTARGET, [](ptr32_t, int) {
    // nop
    });

  const int SYSGETTIMEPTR_G2 = 5264000;
  cpu.register_cdecl(SYSGETTIMEPTR_G2, [this](){
    return uint32_t(gameScript.tickCount());
    });
  }

void DirectMemory::cameraChanged(uint32_t id, bool active) {
  if(dispatchingCamera || id==uint32_t(-1))
    return;
  using Type = zenkit::DaedalusDataType;
  auto* enter = vm.find_symbol_by_name("ZCCSCAMERA__ONTRIGGER_HOOK");
  auto* leave = vm.find_symbol_by_name("ZCCSCAMERA__ONUNTRIGGER_HOOK");
  auto* eax   = vm.find_symbol_by_name("EAX");
  if(!eax || eax->type()!=Type::INT || eax->is_const() || eax->is_member() || eax->count()!=1)
    return;
  for(auto* f : {enter,leave})
    if(!f || f->type()!=Type::FUNCTION || f->count()!=0 || f->has_return() || !f->is_const() || f->is_external())
      return;

  // This pair compares camera identities in EAX. Use the same nonzero
  // token for both notifications without passing a native pointer.
  const auto saved = eax->get_int();
  const auto self  = vm.global_self()->get_instance();
  const auto other = vm.global_other()->get_instance();
  const auto item  = vm.global_item()->get_instance();
  const auto gi    = vm.unsafe_get_gi();
  dispatchingCamera = true;
  try {
    eax->set_int(int32_t(id+1u));
    vm.invoke_queued(active ? enter : leave, [] {});
    } catch(const std::exception& e) {
    Log::e("Camera hook failed: ", e.what());
    }
  vm.unsafe_set_gi(gi);
  vm.global_item()->set_instance(item);
  vm.global_other()->set_instance(other);
  vm.global_self()->set_instance(self);
  eax->set_int(saved);
  dispatchingCamera = false;
  }

void DirectMemory::musicZoneChanged(std::string_view theme) {
  if(!zoneHook || theme.empty() || theme.size()>4096)
    return;
  auto* edx = vm.find_symbol_by_name("EDX");
  if(!edx || edx->type()!=zenkit::DaedalusDataType::INT || edx->is_member())
    return;

  // The script reads the selected music theme as a temporary zSTRING via EDX.
  const auto self  = vm.global_self()->get_instance();
  const auto other = vm.global_other()->get_instance();
  const auto item  = vm.global_item()->get_instance();
  const auto prev  = edx->get_int();
  const auto size  = uint32_t(sizeof(zString)+theme.size()+1);
  const auto addr  = mem32.alloc(size);
  if(addr == 0)
    return;
  auto* str = static_cast<zString*>(mem32.derefv(addr, size));
  if(str==nullptr) {
    mem32.free(addr);
    return;
    }
  *str = {};
  str->ptr = addr + uint32_t(sizeof(zString));
  str->len = int32_t(theme.size());
  auto* data = reinterpret_cast<char*>(str+1);
  std::memcpy(data,theme.data(),theme.size());
  data[theme.size()] = 0;
  edx->set_int(int32_t(addr));
  try {
    vm.invoke_queued(zoneHook, [] {});
    } catch(const std::exception& e) {
    Log::e("Music zone hook failed: ", e.what());
    }
  edx->set_int(prev);
  mem32.free(addr);
  vm.global_item()->set_instance(item);
  vm.global_other()->set_instance(other);
  vm.global_self()->set_instance(self);
  }

void DirectMemory::eventItemTaken(Item& item) {
  if(!itemTaken || dispatchingItem)
    return;
  auto* unpack = vm.find_symbol_by_name("INSIDEUNPACKITEMS");
  if(unpack && unpack->get_int() != 0)
    return;

  // A conversion may remove the original stack and create its replacement.
  auto instance   = item.handlePtr();
  auto self       = vm.global_self()->get_instance();
  auto other      = vm.global_other()->get_instance();
  auto previous   = vm.global_item()->get_instance();
  auto gi         = vm.unsafe_get_gi();
  dispatchingItem = true;
  try {
    vm.invoke_queued(itemTaken, [&] { vm.push_instance(instance); });
    } catch(const std::exception& e) {
    Log::e("Inventory hook failed: ", e.what());
    }
  dispatchingItem = false;
  vm.unsafe_set_gi(gi);
  vm.global_item()->set_instance(previous);
  vm.global_other()->set_instance(other);
  vm.global_self()->set_instance(self);
  }

// NextEnemy register convention from borsuczyna/OpenGothic-Android, touch-ui 8eb9b4a.
// Scripts can reject a sensed enemy based on party membership or visibility.
bool DirectMemory::acceptEnemy(Npc& observer, Npc& candidate) {
  if(!nextEnemyHook)
    return true;

  const auto from = handles.pointerTo(observer.handlePtr());
  const auto to   = handles.pointerTo(candidate.handlePtr());
  if(!from || !to)
    return true;

  auto* ebp = vm.find_symbol_by_name("EBP");
  auto* edi = vm.find_symbol_by_name("EDI");
  auto* ecx = vm.find_symbol_by_name("ECX");
  for(auto* reg : {ebp, edi, ecx})
    if(!reg || reg->type()!=zenkit::DaedalusDataType::INT || reg->is_member() || reg->count()==0)
      return true;

  const auto oldEbp = ebp->get_int();
  const auto oldEdi = edi->get_int();
  const auto oldEcx = ecx->get_int();
  const auto self   = vm.global_self()->get_instance();
  const auto other  = vm.global_other()->get_instance();
  const auto item   = vm.global_item()->get_instance();
  const auto gi     = vm.unsafe_get_gi();
  bool accepted = true;
  try {
    ebp->set_int(int32_t(from));
    edi->set_int(int32_t(to));
    ecx->set_int(0);
    vm.invoke_queued(nextEnemyHook, [] {});
    accepted = ecx->get_int()==0;
    } catch(const std::exception& e) {
    Log::e("NextEnemy hook failed: ", e.what());
    }
  vm.unsafe_set_gi(gi);
  vm.global_item()->set_instance(item);
  vm.global_other()->set_instance(other);
  vm.global_self()->set_instance(self);
  ecx->set_int(oldEcx);
  edi->set_int(oldEdi);
  ebp->set_int(oldEbp);
  return accepted;
  }

void DirectMemory::setupHookEngine() {
  vm.override_function("HookEngineI", [this](int address, int, zenkit::DaedalusFunction function) {
    auto sym = function.value;
    if(address==0x6407C2 && sym && sym->name()=="ONZONEMUSICCHANGEDHOOK" &&
       sym->type()==zenkit::DaedalusDataType::FUNCTION && sym->count()==0) {
      zoneHook = sym;
      return;
      }
    // CoM checks player ownership and unpacking before passing the C_ITEM.
    if(address==0x70C8A8 && sym && sym->name()=="OCNPCINVENTORY__INSERT_HOOK") {
      auto* fn = vm.find_symbol_by_name("B_ONITEMTAKEN");
      if(fn && fn->type()==zenkit::DaedalusDataType::FUNCTION && fn->count()==1) {
        itemTaken = fn;
        return;
        }
      }
    if(address==0x734F4D && sym && sym->name()=="OCNPC__GETNEXTENEMY_REPLACEHOOK" &&
       sym->type()==zenkit::DaedalusDataType::FUNCTION && sym->count()==0) {
      nextEnemyHook = sym;
      return;
      }
    if(sym && registerDamageHook(address, *sym))
      return;
    auto name = sym == nullptr ? "" : sym->name().c_str();
    Log::e("not implemented call [HookEngineI] (", reinterpret_cast<void*>(uint64_t(address)),
           " -> ", name, ")");
    });

  const ptr32_t ZCCONSOLE__REGISTER = 7875296;
  cpu.register_thiscall(ZCCONSOLE__REGISTER, [](ptr32_t, ptr32_t pcmd, ptr32_t pdescr) {
    (void)pcmd;
    (void)pdescr;
    // auto sym  = func.value;
    // auto name = sym==nullptr ? "" : sym->name().c_str();
    // Log::e("not implemented call [ZCCONSOLE__REGISTER] (", prefix, " -> ", name, ")");
    });

  // PermMem
  vm.override_function("LOCALS", [this](zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall {
    auto sym = findSymbolByAddress(vm.pc());
    if(sym!=nullptr) {
      auto sx = vm.find_symbol_by_index(sym->index());
      sx->set_local_variables_enable(true);
      }
    return zenkit::DaedalusNakedCall();
    });
  vm.override_function("FINAL", []() {
    Log::e("LeGo: 'final' is not implemented");
    return 0;
    });
  }


void DirectMemory::setupzCParserFunctions() {
  // A plain LeGo scene stores a single constant callback in Cutscene.onStart.
  // Resolve only that assignment. Initializers with side effects must run in full.
  auto* start    = vm.find_symbol_by_name("CUTSCENE_START");
  auto* clsScene = vm.find_symbol_by_name("CUTSCENE");
  auto* onStart  = vm.find_symbol_by_name("CUTSCENE.ONSTART");
  auto* function = vm.find_symbol_by_name("FUNCTION");
  using Type     = zenkit::DaedalusDataType;
  if(start && start->type() == Type::FUNCTION && start->count() == 1 && start->rtype() == Type::VOID && clsScene &&
     clsScene->type() == Type::CLASS && onStart && onStart->parent() == clsScene->index() &&
     function && function->type()==Type::FUNCTION && vm.find_symbol_by_name("KM_PERFRAME")) {
    auto callback = [this,clsScene,onStart,function](int32_t id) -> zenkit::DaedalusSymbol* {
      using Op    = zenkit::DaedalusOpcode;
      auto* scene = vm.find_symbol_by_index(uint32_t(id));
      if(!scene || scene->type() != Type::INSTANCE || scene->parent() != clsScene->index() || !scene->is_const())
        return nullptr;
      uint32_t pc = scene->address();
      auto next = [&]() {
        auto inst = vm.instruction_at(pc);
        pc += inst.size;
        return inst;
      };
      auto value = next();
      if(value.op != Op::PUSHI)
        return nullptr;
      auto call = next();
      if(call.op != Op::BL || call.address != function->address())
        return nullptr;
      auto member = next();
      if(member.op != Op::PUSHV || member.symbol != onStart->index() || next().op != Op::MOVI || next().op != Op::RSR)
        return nullptr;
      auto* fn = vm.find_symbol_by_index(uint32_t(value.immediate));
      if(!fn || fn->type() != Type::FUNCTION || fn->count() != 0 || fn->rtype() != Type::VOID)
        return nullptr;
      return fn;
    };
    vm.override_function("CUTSCENE_START", [this,start,callback](int32_t id) {
                           if(auto* fn = callback(id))
                             directCall(vm, *fn);
                           else
                             vm.call_function(start, id);
                         });
    }
  const ptr32_t ZCPARSER__GETINDEX_G2 = 7943280;
  cpu.register_thiscall(ZCPARSER__GETINDEX_G2, [this](ptr32_t, std::string sym) {
    if(auto s = vm.find_symbol_by_name(sym))
      return int32_t(s->index());
    return -1;
    });

  const ptr32_t ZCPARSER__CREATEINSTANCE = 7942048;
  auto createInstance = [this](int32_t instId, int32_t address) {
    const auto ptr = ptr32_t(address);
    auto *sym = vm.find_symbol_by_index(uint32_t(instId));
    auto *cls = sym;
    if(!sym || (sym->type() != Type::INSTANCE && sym->type() != Type::PROTOTYPE))
      return 0;
    for(size_t depth=0; cls && cls->type()!=Type::CLASS; ++depth) {
      if(depth >= vm.symbols().size() || (cls->type() != Type::INSTANCE && cls->type() != Type::PROTOTYPE))
        return 0;
      cls = vm.find_symbol_by_index(cls->parent());
      }
    if(!cls || !ptr || !mem32.derefv(ptr,uint32_t(cls->class_size()))) {
      Log::e("LeGo::createInstance invalid memory or class (", instId, ")");
      return 0;
      }

    auto inst = std::make_shared<memory_instance>(*this, ptr);

    auto self = vm.find_symbol_by_name("SELF");
    auto prevSelf = self != nullptr ? self->get_instance() : nullptr;
    auto prevGi   = vm.unsafe_get_gi();
    if(self!=nullptr)
      self->set_instance(inst);

    vm.unsafe_set_gi(inst);
    auto restore = [&]() {
      vm.unsafe_set_gi(prevGi);
      if(self)
        self->set_instance(prevSelf);
    };
    try {
      vm.unsafe_call(sym);
      } catch(...) {
      restore();
      throw;
      }
    restore();
    sym->set_instance(inst);
    return address;
  };
  cpu.register_thiscall(ZCPARSER__CREATEINSTANCE, [createInstance](ptr32_t, int32_t id, ptr32_t ptr) { return createInstance(id, int32_t(ptr)); });
  // Repeated LeGo CREATE calls can reuse a stale simulated assembler stack.
  // Run the same initializer for the two-integer wrapper directly.
  if(auto* f = vm.find_symbol_by_name("ZCPARSER_CREATEINSTANCE");
     f && f->count() == 2 &&
     f->type()==zenkit::DaedalusDataType::FUNCTION && f->rtype()==zenkit::DaedalusDataType::INT) {
    auto params = vm.find_parameters_for_function(f);
    if(params.size() == 2 && params[0].type() == zenkit::DaedalusDataType::INT &&
       params[1].type() == zenkit::DaedalusDataType::INT)
      vm.override_function("ZCPARSER_CREATEINSTANCE", createInstance);
    }
  }

void DirectMemory::setupInitFileFunctions() {
  vm.override_function("MEM_GetGothOpt", [](std::string_view sec, std::string_view opt) {
    return std::string(Gothic::inst().settingsGetS(sec, opt));
    });
  vm.override_function("MEM_GetModOpt", [](std::string_view sec, std::string_view opt) {
    Log::e("TODO: mem_getmodopt(", sec, ", ", opt, ")");
    return std::string("");
    });
  vm.override_function("MEM_GothOptSectionExists", [](std::string_view sec) {
    Log::e("TODO: mem_gothoptaectionexists(", sec, ")");
    return false;
    });
  vm.override_function("MEM_GothOptExists", [](std::string_view sec, std::string_view opt) {
    if(sec=="INTERNAL" && opt=="UnionActivated") {
      // Fake Union, so ikarus won't setup crazy workarounds for unpatched G2.
      return true;
      }
    Log::e("TODO: mem_gothoptexists(", sec, ", ", opt, ")");
    return false;
    });
  vm.override_function("MEM_ModOptSectionExists", [](std::string_view sec) {
    Log::e("TODO: mem_modoptsectionexists(", sec, ")");
    return false;
    });
  vm.override_function("MEM_ModOptExists", [](std::string_view sec, std::string_view opt) {
    Log::e("TODO: mem_modoptexists(", sec, ", ", opt, ")");
    return false;
    });
  vm.override_function("MEM_SetGothOpt", [](std::string_view sec, std::string_view opt, std::string_view v) {
    Log::e("TODO: mem_setgothopt(", sec, ", ", opt, ", ", v, ")");
    });
  }

bool GameScript::inFinalBoards() const {
  return dma && dma->inFinalBoards();
  }

std::string_view GameScript::finalBoardImage() const {
  return dma ? dma->finalBoardImage() : std::string_view{};
  }

bool DirectMemory::inFinalBoards() const {
  return boardActive && boardActive->get_int()!=0;
  }

std::string_view DirectMemory::finalBoardImage() const {
  if(!boardView.open || !inFinalBoards())
    return {};
  return boardView.image;
  }

void DirectMemory::setupUiFunctions() {
  // Adapted from the final board flag and zCView lifecycle in touch-ui 8eb9b4a.
  auto* active = vm.find_symbol_by_name("ISINFINALBOARDS");
  if(active && active->type()==zenkit::DaedalusDataType::INT && !active->is_member() && active->count()>0)
    boardActive = active;
  const int ZCVIEW__DTOR = 8017856;
  cpu.register_thiscall(ZCVIEW__DTOR,[this](ptr32_t ptr) {
    if(boardView.ptr==ptr)
      boardView = {};
    });
  // https://github.com/Lehona/LeGo/blob/dev/View.d
  const int ZCVIEW__ZCVIEW     = 8017664;
  const int ZCVIEW__OPEN       = 8023040;
  const int ZCVIEW__CLOSE      = 8023600;
  const int ZCVIEW_TOP         = 8021904;
  const int ZCVIEW__SETSIZE    = 8026016;
  const int zCVIEW__MOVE       = 8025824;
  const int ZCVIEW__INSERTBACK = 8020272;
  cpu.register_thiscall(ZCVIEW__ZCVIEW, [this](ptr32_t ptr, int x1, int y1, int x2, int y2, int arg) {
    auto view = mem32.deref<zCView>(ptr);
    if(view==nullptr) {
      Log::e("LeGo: zCView__zCView - unable to resolve address");
      return;
      }

    if(boardView.ptr==ptr)
      boardView = {};
    view->VPOSX  = x1;
    view->VPOSY  = y1;
    view->VSIZEX = x2-x1;
    view->VSIZEY = y2-y1;
    });

  cpu.register_thiscall(ZCVIEW__OPEN, [this](ptr32_t ptr) {
    auto view = mem32.deref<zCView>(ptr);
    if(view==nullptr) {
      Log::e("LeGo: zCView__Open - unable to resolve address");
      return;
      }
    if(boardView.ptr==ptr)
      boardView.open = true;
    });

  cpu.register_thiscall(ZCVIEW__CLOSE, [this](ptr32_t ptr) {
    if(boardView.ptr==ptr)
      boardView.open = false;
    auto view = mem32.deref<zCView>(ptr);
    if(view==nullptr) {
      Log::e("LeGo: zCView__Close - unable to resolve address");
      return;
      }
    });

  cpu.register_thiscall(ZCVIEW_TOP, [this](ptr32_t ptr) {
    auto view = mem32.deref<zCView>(ptr);
    if(view==nullptr) {
      Log::e("LeGo: zCView__Top - unable to resolve address");
      return;
      }
    });

  cpu.register_thiscall(ZCVIEW__SETSIZE, [this](ptr32_t ptr, int x, int y) {
    auto view = mem32.deref<zCView>(ptr);
    if(view==nullptr) {
      Log::e("LeGo: zCView__SetSize - unable to resolve address");
      return;
      }

    view->VSIZEX = x;
    view->VSIZEY = y;
    });

  cpu.register_thiscall(zCVIEW__MOVE, [this](ptr32_t ptr, int x, int y) {
    auto view = mem32.deref<zCView>(ptr);
    if(view==nullptr) {
      Log::e("LeGo: zCView__Move - unable to resolve address");
      return;
      }
    view->VPOSX  = x;
    view->VPOSY  = y;
    });

  cpu.register_thiscall(ZCVIEW__INSERTBACK, [this](ptr32_t ptr, std::string img) {
    auto view = mem32.deref<zCView>(ptr);
    if(view==nullptr) {
      Log::e("LeGo: zCView__InsertBack - unable to resolve address");
      return;
      }
    // Only the full-screen slideshow uses this path. HUD views have their
    // own sizes and lifetimes. Keep the name, never a borrowed VM string.
    if(inFinalBoards() && view->VPOSX==0 && view->VPOSY==0 &&
       view->VSIZEX==8192 && view->VSIZEY==8192) {
      if(boardView.ptr!=ptr)
        boardView = {};
      boardView.ptr = ptr;
      boardView.image = std::move(img);
      }
    });

  // ## Textures
  const int ZCTEXTURE__LOAD = 6239904;
  cpu.register_stdcall(ZCTEXTURE__LOAD, [](std::string img, int flag) {
    Log::e("LeGo: zCTexture__Load: ", img);
    return 0;
    });
  }

void DirectMemory::setupFontFunctions() {
  const ptr32_t ZCFONTMAN__LOAD    = 7897808;
  const ptr32_t ZCFONTMAN__GETFONT = 7898288;
  cpu.register_thiscall(ZCFONTMAN__LOAD, [](ptr32_t ptr, std::string font) {
    Log::e("LeGo: zCFontMan__Load");
    return 1234;
    });
  cpu.register_thiscall(ZCFONTMAN__GETFONT, [](ptr32_t ptr, int handle) {
    Log::e("LeGo: zCFontMan__GetFont");
    return handle;
    });
  }

void DirectMemory::tickUi(uint64_t dt) {
  if(auto* vScreen = mem32.deref<zCView>(memGame._ZCSESSION_VIEWPORT)) {
    //TODO: report correct screen size
    vScreen->PSIZEX = 800;
    vScreen->PSIZEY = 600;
    }

  //NOTE: PRINT_EXT
  if(auto* vPrint = mem32.deref<const zCView>(memGame.ARRAY_VIEW[0])) {
    auto* vList = vPrint->TEXTLINES_NEXT!=0 ? mem32.deref<const zCList>(vPrint->TEXTLINES_NEXT) : nullptr;
    while(vList!=nullptr) {
      if(auto* textView = mem32.deref<const zCViewText>(vList->data)) {
        std::string dst; //TODO: avoid reallocations
        memFromString(dst, textView->text);
        // Log::i("zCViewText: ", dst);
        }
      vList = vList->next!=0 ? mem32.deref<const zCList>(vList->next) : 0;
      }
    }
  }

// G2A lock layout and scroll semantics adapted from touch-ui 8eb9b4a.
// Keep the original Daedalus spell in charge of mana, timing and success.
void DirectMemory::setupLockSpell() {
  using Type = zenkit::DaedalusDataType;
  auto* id    = vm.find_symbol_by_name("SPL_PICKLOCK");
  auto* cls   = vm.find_symbol_by_name("OCMOBLOCKABLE");
  auto* bits  = vm.find_symbol_by_name("OCMOBLOCKABLE.BITFIELD");
  auto* code  = vm.find_symbol_by_name("OCMOBLOCKABLE.PICKLOCKSTR");
  auto* key   = vm.find_symbol_by_name("OCMOBLOCKABLE.KEYINSTANCE");
  auto field = [](const zenkit::DaedalusSymbol* s,Type t) {
    return s && s->is_member() && s->type()==t && s->count()==1;
    };
  if(!id || id->type()!=Type::INT || !id->is_const() || !cls || cls->type()!=Type::CLASS ||
     !field(bits,Type::INT) || !field(code,Type::STRING) || !field(key,Type::STRING) ||
     !field(vm.find_symbol_by_name("OCNPC.FOCUS_VOB"),Type::INT) ||
     !field(vm.find_symbol_by_name("OCNPC.INTERACTMOB"),Type::INT))
    return;
  lockSize = uint32_t(cls->class_size());
  lockBits = uint32_t(bits->offset_as_member());
  lockCode = uint32_t(code->offset_as_member());
  lockKey  = uint32_t(key->offset_as_member());
  if(lockSize>4096 || lockSize<sizeof(zString) || lockBits<4 || lockBits>lockSize-4 ||
     lockCode<4 || lockKey<4 || lockCode>lockSize-sizeof(zString) || lockKey>lockSize-sizeof(zString))
    return;

  // MEM_GetClassDef reads the G2A virtual table and the return value
  // encoded by _GetClassDef. This is data in the script VM only.
  struct Mapping { uint32_t table, getter, type, parent; };
  static constexpr Mapping classes[] = {
    {0x83CCBC,0x719610,0xAB1598,0},         // oCMobLockable
    {0x83CB64,0x719990,0xAB18B0,0xAB1598},  // oCMobContainer
    {0x83D054,0x71A420,0xAB1518,0xAB1598},  // oCMobDoor
    };
  try {
    for(auto c:classes) {
      if(!mem32.alloc(c.table,4,"lock table") || !mem32.alloc(c.getter,6,"lock getter") ||
         !mem32.alloc(c.type,0x6C,"lock class"))
        return;
      mem32.writeInt(c.table,int32_t(c.getter));
      auto* data = reinterpret_cast<uint8_t*>(mem32.derefv(c.getter,6));
      data[0] = 0xB8;
      std::memcpy(data+1,&c.type,4);
      data[5] = 0xC3;
      mem32.writeInt(c.type+0x3C,int32_t(c.parent));
      }
    } catch(const std::bad_alloc&) {
      Log::e("DMA: lock class mapping unavailable");
      return;
      }
  lockBuffer = mem32.alloc(2*lockSize,"spell focus");
  if(!lockBuffer)
    return;
  vm.register_member("OCNPC.FOCUS_VOB", &zenkit::INpc::compat_focus_vob);
  vm.register_member("OCNPC.INTERACTMOB", &zenkit::INpc::compat_interact_mob);
  lockSpellId = id->get_int();
  }

int DirectMemory::processLockSpell(Npc& player, zenkit::DaedalusSymbol* fn, int mana) {
  auto& npc = player.handle();
  struct Reset {
    zenkit::INpc& npc;
    ~Reset() { npc.compat_focus_vob = 0; npc.compat_interact_mob = 0; }
    } reset{npc};
  npc.compat_focus_vob = 0;
  auto& cast           = player.lockCast();
  if(cast.pending)
    return SPL_SENDCAST;
  auto& world = gameScript.world();
  auto* mob   = cast.target(world);
  if(!mob || !(mob->isContainer() || mob->isDoor()))
    return vm.call_function<int>(fn,mana);

  // The script compares consecutive pointers to detect a changed target.
  // Expose only emulated addresses to the script.
  auto object = world.mobsiId(mob);
  if(object!=focusedLock) {
    focusedLock = object;
    lockIndex ^= 1;
    }
  const ptr32_t ptr = lockBuffer+lockIndex*lockSize;
  const bool locked = mob->isLocked();
  mem32.writeInt(ptr,mob->isContainer() ? 0x83CB64 : 0x83D054);
  mem32.writeInt(ptr+lockBits,int32_t((locked ? 1u : 0u) | (mob->lockProgress()<<2)));
  auto text = [this,ptr](uint32_t off,zString& str,std::string_view value) {
    if(!value.empty())
      memAssignString(str,value);
    zString s = value.empty() ? zString{} : str;
    std::memcpy(mem32.derefv(ptr+off,sizeof(s)),&s,sizeof(s));
    };
  text(lockCode,pickCode,mob->pickLockCode());
  text(lockKey,pickKey,mob->keyName());
  npc.compat_focus_vob = int32_t(ptr);
  int result = vm.call_function<int>(fn,mana);
  const uint32_t state = uint32_t(mem32.readInt(ptr+lockBits));
  if(world.mobsiById(object) != mob)
    return SPL_SENDSTOP;
  // Partial progress survives an interruption. Only commitSpell opens the
  // lock, so cancelling the cast cannot grant a free unlock.
  if(locked && (state & 1u) == 0)
    cast.pending = mob;
  else
    mob->setLockProgress(state >> 2);
  return result;
  }

void DirectMemory::setupTableAnimations() {
  using Type    = zenkit::DaedalusDataType;
  auto* current = vm.find_symbol_by_name("NPC_GETCURRENTMOB");
  auto* play    = vm.find_symbol_by_name("MOB_STARTANIMATION");
  if(!current || current->type() != Type::FUNCTION || current->is_external() || current->rtype() != Type::INT ||
     current->count() != 1 || !play || play->type() != Type::FUNCTION || play->is_external() ||
     play->rtype() != Type::INT || play->count() != 2 || !vm.find_symbol_by_name("CUPGAME_RESTARTTABLE") ||
     !vm.find_symbol_by_name("TTT_UPDATEBOARDANIMATION"))
    return;
  auto args = vm.find_parameters_for_function(play);
  if(vm.find_parameters_for_function(current)[0].type() != Type::INSTANCE || args[0].type() != Type::INT ||
     args[1].type() != Type::STRING)
    return;

  // Other scripts use these functions for wheels and gates. Keep their original bytecode.
  vm.override_function("NPC_GETCURRENTMOB",[this,current](std::shared_ptr<zenkit::INpc> ref) -> int {
    auto* npc = ref ? reinterpret_cast<Npc*>(ref->user_ptr) : nullptr;
    if(!npc)
      return 0;
    auto* mob = npc->interactive();
    if(!mob || !TableMotion::supported(mob->schemeName()))
      return vm.call_function<int>(current, ref);
    auto& world = gameScript.world();
    auto  id    = world.mobsiId(mob);
    if(!mob->isAttached(*npc) || world.mobsiById(id) != mob)
      return 0;
    for(auto& [handle, object] : tableHandles)
      if(object == id)
        return int(handle);
    // Reserve an opaque script address so ordinary VOB pointers cannot alias a table index.
    auto handle = mem32.alloc(4, "table animation");
    if(handle != 0)
      tableHandles.emplace(handle, id);
    return int(handle);
    });
  vm.override_function("MOB_STARTANIMATION",[this,play](int handle,std::string_view name) -> int {
    auto it = tableHandles.find(ptr32_t(handle));
    if(it == tableHandles.end())
      return vm.call_function<int>(play, handle, name);
    auto* mob = gameScript.world().mobsiById(it->second);
    return mob && mob->playTableAnimation(name) ? 1 : 0;
    });
  }

void DirectMemory::setupNpcFunctions() {
  if(vm.find_symbol_by_name("KM_PERFRAME")) {
    using N=zenkit::INpc;
    vm.register_member("OCNPC.BITFIELD", &N::compat_bitfield);
    setupLockSpell();

    auto address = [this](const char* name, int32_t expected) {
      auto* sym = vm.find_symbol_by_name(name);
      return sym && sym->is_const() && !sym->is_member() && sym->type()==zenkit::DaedalusDataType::INT &&
             sym->count()==1 && sym->get_int()==expected;
      };
    const ptr32_t addEffect = 7705904;
    const ptr32_t removeEffect = 7706576;
    if(address("OCNPC__ADDEFFECT",addEffect) && address("OCNPC__REMOVEEFFECT",removeEffect)) {
      auto effect = [this](ptr32_t ptr, const std::string& name, bool enabled) {
        auto inst = handles.instanceAt(ptr);
        if(!dynamic_cast<zenkit::INpc*>(inst.get()) || !inst->user_ptr || name.empty())
          return;
        auto& world = gameScript.world();
        auto* npc   = world.npcById(world.npcId(static_cast<Npc*>(inst->user_ptr)));
        if(!npc || npc->handlePtr()!=inst)
          return;
        const auto* vfx = Gothic::inst().loadVisualFx(name);
        // Only non-colliding lights that follow their owner and have a script-managed lifetime.
        if(vfx && !vfx->lightPresetName.empty() && vfx->emFXLifeSpan==0 && !vfx->emCheckCollision &&
           (vfx->emTrjMode & VisualFx::Target)!=0) {
          npc->setScriptLight(*vfx,enabled);
          }
        };
      cpu.register_thiscall(addEffect,[effect](ptr32_t ptr, std::string name, ptr32_t target) {
        if(ptr==target)
          effect(ptr,name,true);
        });
      cpu.register_thiscall(removeEffect,[effect](ptr32_t ptr, std::string name) {
        effect(ptr,name,false);
        });
      }
    if(auto* field=vm.find_symbol_by_name("OCNPC.ATTRIBUTE");
       field && field->is_member() && field->type()==zenkit::DaedalusDataType::INT &&
       field->count() == std::extent_v<decltype(N::attribute)>) {
      // ZenKit replaces the script offset with the native member offset on registration.
      handles.bindNpcAttributes(field->offset_as_member());
      vm.register_member("OCNPC.ATTRIBUTE", &N::attribute);
      }

    // GOG NPC_GetID stores its persistent ID in aivar[89]. NPC_FindByID
    // searches the current world, not the transient OpenGothic NPC index.
    if(auto* fn=vm.find_symbol_by_name("NPC_FINDBYID");
       fn && fn->type()==zenkit::DaedalusDataType::FUNCTION && fn->count()==1 &&
       fn->rtype()==zenkit::DaedalusDataType::INT && vm.find_symbol_by_name("NPCUNIQUEIDCOUNTER") &&
       vm.find_symbol_by_name("NPCLIST_FINDBYID") && vm.find_symbol_by_name("BUFF_GETNPC"))
      vm.override_function("NPC_FINDBYID", [this](int32_t id) -> int32_t {
        if(id<=0)
          return 0;
        auto& world=gameScript.world();
        for(uint32_t i=0;i<world.npcCount();++i) {
          auto* npc=world.npcById(i);
          if(npc && npc->handle().aivar[89]==id)
            return int32_t(handles.pointerTo(npc->handlePtr()));
          }
        return 0;
        });
    vm.register_member("OCNPC.BODY_VISUALNAME", &N::compat_body_visual);
    vm.register_member("OCNPC.HEAD_VISUALNAME", &N::compat_head_visual);
    vm.register_member("OCNPC._ZCVOB_HOMEWORLD", &N::compat_home_world);

    // The script removes both hand slots and equips the returned objects
    // again. Sheathing keeps their identity and avoids inventing slot pointers.
    auto npcAction = [this](const char* name, size_t count) {
      auto* fn = vm.find_symbol_by_name(name);
      using Type = zenkit::DaedalusDataType;
      if(!fn || fn->type()!=Type::FUNCTION || !fn->is_const() || fn->has_return() || fn->count()!=count)
        return false;
      for(auto& parameter:vm.find_parameters_for_function(fn))
        if(parameter.type()!=Type::INSTANCE)
          return false;
      return true;
      };
    if(npcAction("NPC_REMOVEWEAPONSFROMSLOTSANDEQUIPTHEM",1))
      vm.override_function("NPC_REMOVEWEAPONSFROMSLOTSANDEQUIPTHEM",[](std::shared_ptr<N> ref) {
        if(auto* npc=ref ? reinterpret_cast<Npc*>(ref->user_ptr) : nullptr)
          npc->closeWeapon(true);
        });
    if(npcAction("NPC_DROPUNCONSCIOUS",2))
      vm.override_function("NPC_DROPUNCONSCIOUS",[](std::shared_ptr<N> ref, std::shared_ptr<N> attacker) {
        auto* npc=ref ? reinterpret_cast<Npc*>(ref->user_ptr) : nullptr;
        if(npc)
          npc->dropUnconscious(attacker ? reinterpret_cast<Npc*>(attacker->user_ptr) : nullptr);
        });

    // Check active pose layers on the actual actor, without trialog redirection.
    if(vm.find_symbol_by_name("ANIISACTIVE"))
      vm.override_function("ANIISACTIVE",[](std::shared_ptr<N> ref, std::string_view input) -> int {
        auto npc=ref ? reinterpret_cast<Npc*>(ref->user_ptr) : nullptr;
        if(!npc)
          return 0;
        std::string name(input);
        for(auto& ch:name)
          if(ch>='a' && ch<='z')
            ch=char(ch-'a'+'A');
        return npc->isPlayingAnimation(name) ? 1 : 0;
        });
    setupTableAnimations();
    if(vm.find_symbol_by_name("NPC_STARTANIMATION"))
      vm.override_function("NPC_STARTANIMATION",[](std::shared_ptr<N> ref, std::string_view input) -> int {
        auto npc=ref ? reinterpret_cast<Npc*>(ref->user_ptr) : nullptr;
        if(!npc || input.empty())
          return 0;
        std::string name(input);
        for(auto& ch:name)
          if(ch>='a' && ch<='z')
            ch=char(ch-'a'+'A');
        if(!npc->hasAnim(name))
          return 0;
        npc->aiPush(AiQueue::aiPlayAnim(name));
        return 1;
        });
    auto* armor=vm.find_symbol_by_name("ITEM_KAT_ARMOR");
    if(armor && armor->is_const() && armor->type()==zenkit::DaedalusDataType::INT &&
       vm.find_symbol_by_name("B_UNFUCKITEMFLAGS") && vm.find_symbol_by_name("UNFUCKITEMFLAGS_HOOK"))
      vm.override_function("B_UNFUCKITEMFLAGS",[mask=armor->get_int()](std::shared_ptr<N> ref) {
        auto npc=ref ? reinterpret_cast<Npc*>(ref->user_ptr) : nullptr;
        if(npc)
          npc->normalizeArmorFlags(mask);
        });
    }

  const ptr32_t OCNPC__GETSLOTITEM = 7544720;
  cpu.register_thiscall(OCNPC__GETSLOTITEM, [](ptr32_t pHero, std::string slot) {
    Log::e("LeGo: OCNPC__GETSLOTITEM(", slot, ")");
    return 0x0;
    });

  const ptr32_t OCNPC__EQUIPWEAPON = 7577648;
  cpu.register_thiscall(OCNPC__EQUIPWEAPON, [this](ptr32_t pNpc, ptr32_t pItem) {
    // LeGo has already created the item. Never mint a replacement for a stale
    // pointer or equip a preview instance just because its class matches.
    auto actor  = handles.instanceAt(pNpc);
    auto weapon = handles.instanceAt(pItem);
    if(!dynamic_cast<zenkit::INpc*>(actor.get()) || !actor->user_ptr ||
       !dynamic_cast<zenkit::IItem*>(weapon.get()))
      return;
    auto* npc = reinterpret_cast<Npc*>(actor->user_ptr);
    auto* it  = npc->getItem(weapon->symbol_index());
    if(!it || it->handlePtr()!=weapon || !(it->mainFlag() & (ITM_CAT_NF | ITM_CAT_FF)))
      return;

    if(it->isEquipped())
      npc->unequipItem(it->clsId());
    else
      npc->useItem(it->clsId(),Item::NSLOT,true);
    });
  }

Item* DirectMemory::movingItem() {
  auto ref = lifted.lock();
  if(!ref || !ref->user_ptr)
    return nullptr;
  // A script may have removed or collected the target during an invest tick.
  Focus candidate;
  candidate.item = static_cast<Item*>(ref->user_ptr);
  auto* item = gameScript.world().validateFocus(candidate).item;
  return item && item->handlePtr()==ref ? item : nullptr;
  }

void DirectMemory::finishTelekinesis() {
  if(auto* item=movingItem())
    item->setPhysicsEnable(gameScript.world());
  lifted.reset();
  lifting = false;
  liftStage->set_int(0);
  }

void DirectMemory::setupTelekinesis() {
  using Type = zenkit::DaedalusDataType;
  auto* logic = vm.find_symbol_by_name("SPELL_LOGIC_TELEKINESIS");
  auto* stop  = vm.find_symbol_by_name("TELEKINESIS_STOP");
  auto* reset = vm.find_symbol_by_name("SPELL_TELEKINESIS_FOCUS_REMOVER");
  auto* event = vm.find_symbol_by_name("TELEKINESIS_ISTRIGGERITEM");
  auto* cost  = vm.find_symbol_by_name("STEP_TELEKINESIS");
  auto* stage = vm.find_symbol_by_name("STAGE");
  auto function = [](zenkit::DaedalusSymbol* sym, unsigned args, Type result) {
    return sym && sym->is_const() && sym->type()==Type::FUNCTION &&
           sym->count()==args && sym->rtype()==result;
    };
  if(!vm.find_symbol_by_name("KM_PERFRAME") ||
     !function(logic,1,Type::INT) || !function(stop,0,Type::VOID) ||
     !function(reset,0,Type::INT) || !function(event,1,Type::INT) ||
     !cost || cost->type()!=Type::INT || cost->is_member() ||
     !stage || stage->type()!=Type::INT || stage->is_const() || stage->is_member())
    return;
  liftStage = stage;
  // Keep the original cast and quest callbacks. Replace engine memory writes
  // with world operations, including the release on interrupted casts.
  vm.override_function("TELEKINESIS_STOP",[this]() { finishTelekinesis(); });
  vm.override_function("SPELL_TELEKINESIS_FOCUS_REMOVER",[this]() -> int {
    finishTelekinesis();
    return 0;
    });
  vm.override_function("SPELL_LOGIC_TELEKINESIS",[this,event,cost](int invested) -> int {
    auto& w = gameScript.world();
    auto* player = w.player();
    if(!player || vm.global_self()->get_instance()!=player->handlePtr())
      return SPL_SENDSTOP;
    const int price = std::max(1,cost->get_int());
    auto& mana = player->handle().attribute[ATR_MANA];
    if(!lifting) {
      auto* item = w.findFocus(*player,Focus()).item;
      if(!item || mana<price)
        return SPL_SENDSTOP;
      const auto delta = player->position()-item->position();
      const float distance = delta.length();
      if(!std::isfinite(distance) || distance<180.f || distance>10000.f)
        return SPL_SENDSTOP;
      lifted = item->handlePtr();
      // Some targets run a quest event instead of moving. It can destroy them.
      if(vm.call_function<int>(event,int(item->clsId()))!=0) {
        lifted.reset();
        return SPL_SENDCAST;
        }
      item = movingItem();
      if(!item) {
        lifted.reset();
        return SPL_SENDSTOP;
        }
      const float steps = std::floor(distance/10.f);
      liftStep[0] = delta.x/steps;
      liftStep[1] = delta.y/steps;
      liftStep[2] = delta.z/steps;
      lifting = true;
      item->setPhysicsDisable();
      if(auto* bounds=item->bBox()) {
        auto mat = item->transform();
        float bottom = 0, top = 0;
        for(unsigned i=0;i<8;++i) {
          Vec3 v(bounds[i&1].x,bounds[(i>>1)&1].y,bounds[(i>>2)&1].z);
          mat.project(v);
          if(i==0 || v.y<bottom) bottom = v.y;
          if(i==0 || v.y>top)    top = v.y;
          }
        if(std::isfinite(top-bottom)) {
          mat[3][1] += top-bottom;
          item->setObjMatrix(mat);
          }
        }
      liftStage->set_int(1);
      return SPL_NEXTLEVEL;
      }
    auto* item = movingItem();
    if(!item) {
      finishTelekinesis();
      return SPL_SENDSTOP;
      }
    if((player->position()-item->position()).length()<150.f)
      return SPL_SENDCAST;
    if(invested<=price)
      return SPL_STATUS_CANINVEST_NO_MANADEC;
    const int step = liftStage->get_int();
    if(step<1 || step==INT32_MAX)
      return SPL_SENDCAST;
    if((step-1)%10==0) {
      if(mana<price) {
        mana = 0;
        return SPL_SENDCAST;
        }
      mana -= price;
      }
    auto mat = item->transform();
    for(unsigned i=0;i<3;++i)
      mat[3][i] += liftStep[i];
    item->setObjMatrix(mat);
    liftStage->set_int(step+1);
    return SPL_STATUS_CANINVEST_NO_MANADEC;
    });
  }

void DirectMemory::clearMovers() {
  for(auto& entry : tableHandles)
    mem32.free(entry.first);
  tableHandles.clear();
  for(auto& slot:movers)
    mem32.free(slot.name.ptr);
  movers.clear();
  mem32.free(moverBase);
  moverBase = 0;
  }

DirectMemory::ptr32_t DirectMemory::findMover(std::string_view name) {
  if(name.empty())
    return 0;
  if(moverBase==0) {
    auto list = gameScript.world().namedMovers();
    if(list.empty() || list.size()>UINT32_MAX/sizeof(zCMover))
      return 0;
    moverBase = mem32.alloc(uint32_t(list.size()*sizeof(zCMover)),Mem32::Type::mover,"zCMover");
    if(moverBase==0)
      return 0;
    for(auto* trigger:list)
      movers.push_back({trigger,{}});
    }
  for(size_t i=0;i<movers.size();++i) {
    auto& slot = movers[i];
    auto  key  = slot.trigger->name();
    if(key.size()!=name.size() || !std::equal(key.begin(),key.end(),name.begin(),
         [](unsigned char a,unsigned char b){ return std::toupper(a)==std::toupper(b); }))
      continue;
    if(slot.name.ptr==0)
      memAssignString(slot.name,key);
    return moverBase+ptr32_t(i*sizeof(zCMover));
    }
  return 0;
  }

void DirectMemory::setupWorldFunctions() {
  setupTelekinesis();
  // The world owns the objects. Read live state even if the script kept the pointer.
  mem32.setCallbackR(Mem32::Type::mover,[this](zCMover& m,uint32_t index) {
    if(index>=movers.size())
      return;
    auto& slot = movers[index];
    m.vtable = 8627324;
    m.name   = slot.name;
    m.state  = slot.trigger->moverState();
    auto& matrix = slot.trigger->transform();
    for(int row=0;row<4;++row)
      for(int col=0;col<4;++col)
        m.transform[4*row+col] = matrix.at(col,row);
    });

  if(auto* f = vm.find_symbol_by_name("MORPHMESH_STARTANIMATION"); f && f->count()==2 && vm.find_symbol_by_name("KM_PERFRAME")) {
    vm.override_function("MORPHMESH_STARTANIMATION", [this](std::string_view name, std::string_view animation) {
      gameScript.world().startVobMorph(name,animation);
      });
    }

  if(auto* f = vm.find_symbol_by_name("CHANGEVOBCOLLISION"); f && f->count()==5 && vm.find_symbol_by_name("KM_PERFRAME")) {
    vm.override_function("CHANGEVOBCOLLISION", [this](std::string_view name, int, int, int collide, int show) { gameScript.world().setVobVisual(name, show != 0, collide != 0); });
    }

  // Archolos calls the Gothic II level change through Ikarus.
  const ptr32_t OCGAME__TRIGGERCHANGELEVEL = 7109360;
  cpu.register_thiscall(OCGAME__TRIGGERCHANGELEVEL, [this](ptr32_t, std::string level, std::string point) { gameScript.world().triggerChangeWorld(level, point); });

  const ptr32_t OCWORLD__SEARCHVOBBYNAME_G2 = 7865872;
  cpu.register_thiscall(OCWORLD__SEARCHVOBBYNAME_G2, [this](ptr32_t, std::string vob) -> ptr32_t {
    return findMover(vob);
    });

  const ptr32_t OCWORLD__SEARCHVOBLISTBYNAME_G2 = 7866048;
  cpu.register_thiscall(OCWORLD__SEARCHVOBLISTBYNAME_G2, [](ptr32_t pWorld, std::string vob, ptr32_t pOutArr) {
    Log::e("LeGo: OCWORLD__SEARCHVOBLISTBYNAME_G2(", vob, ")");
    });
  }
