#pragma once

#include <zenkit/DaedalusScript.hh>

#include "game/gamescript.h"
#include "game/progresswatch.h"

#include "cpu32.h"
#include "mem32.h"
#include "instancehandles.h"

class MoveTrigger;

class DirectMemory {
  public:
    DirectMemory(GameScript& owner, zenkit::DaedalusVm& vm);

    static bool isRequired(zenkit::DaedalusScript& vm);

    auto        demangleAddress(uint32_t addr) -> std::string_view;

    //
    auto        menuMain() const -> std::string_view;

    bool        worldTimeHeld() const { return holdTime!=0; }
    bool        inFinalBoards() const;
    std::string_view finalBoardImage() const;

    // hooks
    bool        lockSpell(int32_t id) const { return lockSpellId>=0 && id==lockSpellId; }
    int         processLockSpell(Npc& player, zenkit::DaedalusSymbol* fn, int mana);
    bool        acceptEnemy(Npc& observer, Npc& candidate);
    void        eventItemTaken(Item& item);
    void        cameraChanged(uint32_t id, bool active);
    void        clearMovers();
    void        musicZoneChanged(std::string_view theme);
    int32_t     worldPointer() const { return int32_t(memGame._ZCSESSION_WORLD); }
    void        tick(uint64_t dt);
    void        eventPlayAni(Npc& npc, std::string_view ani);
    void        bindNpcProtection();
    void        archiveLeGo(Serialize& file, bool reading);
    Npc*        triaRedirect(Npc* npc);
    bool        trialogFinishPending() const;
    bool        dialogCameraEnabled() const { return observesDialogCamera && dialogCameraEntry != 0x100004C2u; }
    int32_t filterLethalDamage(Npc& npc, int32_t delta);
    bool prepareFallDamage(Npc& npc, float verticalSpeed);
    auto damageValue(Npc& attacker, Npc& victim, const Bullet* bullet, bool spell, int32_t spellId,
                     DamageCalculator::Damage& damage, CollideMask mask, bool& dontKill) -> DamageCalculator::Val;

  private:
    using ptr32_t      = Mem32::ptr32_t;
    using zCParser     = Compatibility::zCParser;
    using zCPar_Symbol = Compatibility::zCPar_Symbol;
    using zCTimer      = Compatibility::zCTimer;
    using oGame        = Compatibility::oGame;
    using zString      = Compatibility::zString;

    struct memory_instance : public zenkit::DaedalusTransientInstance {
      explicit memory_instance(DirectMemory &owner, ptr32_t address) : owner(owner), address(address) {}

      void set_int(zenkit::DaedalusSymbol const& sym, uint16_t index, std::int32_t value) override;
      std::int32_t get_int(zenkit::DaedalusSymbol const& sym, uint16_t index) const override;

      void set_float(zenkit::DaedalusSymbol const& sym, uint16_t index, float value) override;
      float get_float(zenkit::DaedalusSymbol const& sym, uint16_t index) const override;

      void set_string(zenkit::DaedalusSymbol const& sym, uint16_t index, std::string_view value) override;
      const std::string& get_string(zenkit::DaedalusSymbol const& sym, uint16_t index) const override;

      DirectMemory& owner;
      ptr32_t       address = 0;
      };

    struct ScriptVar {
      zString data = {};
      };

    GameScript&         gameScript;
    zenkit::DaedalusVm& vm;
    int32_t             holdTime = 0;
    Mem32               mem32;
    Cpu32               cpu;
    InstanceHandles     handles{mem32};
    Npc*                triaOriginal = nullptr;
    Npc*                triaCurrent = nullptr;
    bool                triaFinishing = false;
    std::function<void()> finishTrialog;
    void        setupTrialogFunctions();
    void        observeScenes(uint64_t dt);
    uint64_t    watchMs=0;
    ProgressWatch fadeWatch, eventWatch, triaWatch, sceneWatch[8];

    uint32_t    versionHint     = 504628679; // G2
    //int32_t     invMaxItems     = 9;
    zCTimer     zTimer          = {};
    oGame       memGame         = {};
    char        menuName[17]    = {};   // 16 bytes for script + null-charater, invisible to the script
    float       spawnRange      = 1000; // 10 meters, for now

    ptr32_t     oGame_Pointer   = 0;
    ptr32_t     gameman_Ptr     = 0;
    ptr32_t     zFactory_Ptr    = 0;
    ptr32_t     fontMan_Ptr     = 0;
    int32_t     lockSpellId     = -1;
    ptr32_t     lockBuffer = 0;
    uint32_t    focusedLock = uint32_t(-1), lockIndex = 0;
    uint32_t    lockSize = 0, lockBits = 0, lockCode = 0, lockKey = 0;
    zString     pickCode = {}, pickKey = {};
    void        setupLockSpell();
    ptr32_t     focusList[6]    = {};

    ptr32_t     scriptVariables = 0;
    struct ArrayCell {
      uint32_t symbol;
      uint16_t element;
      };
    std::vector<ArrayCell>                                       arrayCells;
    std::unordered_map<uint32_t, ptr32_t>                        arrayBases;
    std::unordered_map<uint32_t, std::shared_ptr<zenkit::IItem>> previewItems;
    void                                                         setupNumericArrays();
    int32_t                                                      previewItem(int32_t id);
    ptr32_t     scriptSymbols   = 0;

    void        setupFunctionTable();
    void        setupIkarusLoops();
    void        setupEngineMemory();
    void        setupEngineText();

    auto        repeat(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        while_(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        mem_goto(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    void        loop_trap(zenkit::DaedalusSymbol* i);

    uint32_t    traceBackExpression(zenkit::DaedalusVm& vm, uint32_t pc);
    auto        findSymbolByAddress(uint32_t addr) -> const zenkit::DaedalusSymbol*;

    struct LPayload {
      zenkit::DaedalusSymbol* i   = nullptr;
      int32_t                 len = 0;
      };
    std::unordered_map<uint32_t,LPayload>      loopPayload;
    std::unordered_map<uint32_t,uint32_t>      loopBacktrack;
    std::vector<const zenkit::DaedalusSymbol*> symbolsByAddress;

    // memory mappings
    void        memoryCallback(zCParser& p, std::memory_order ord);
    void        memoryCallback(ScriptVar& v, uint32_t index, std::memory_order ord);
    void        memoryCallback(zCPar_Symbol& s, uint32_t index, std::memory_order ord);
    void        memAssignString(zString& str, std::string_view cstr);
    void        memFromString(std::string& dst, const zString& str);

    // stacktrace & logs
    void        memPrintstacktraceImplementation();
    void        memSendToSpy(int cat, std::string_view msg);
    void        memReplaceFunc(zenkit::DaedalusFunction dest, zenkit::DaedalusFunction func);

    ptr32_t     ASMINT_InternalStack = 0;
    ptr32_t     ASMINT_CallTarget    = 0;
    void        ASMINT_Init();
    void        ASMINT_CallMyExternal();

    // pointers
    void        setupMemoryFunctions();
    auto        mem_ptrtoinst(ptr32_t address) -> std::shared_ptr<zenkit::DaedalusInstance>;
    int         mem_insttoptr(int index);
    auto        _takeref(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    int         mem_readint       (int address);
    void        mem_writeint      (int address, int val);
    void        mem_copybytes     (int src, int dst, int size);
    std::string mem_readstring    (int address);
    auto        mem_readstatarr   (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        mem_writestatarr  (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    // pointers: MEM_Alloc and MEM_Free ##
    int         mem_alloc  (int amount);
    int         mem_alloc  (int amount, const char* comment);
    void        mem_free   (int address);
    int         mem_realloc(int address, int oldsz, int size);

    // mem-func
    void        setupDirectFunctions();
    int         mem_getfuncidbyoffset(int off);
    void        mem_assigninst       (int index, int ptr);

    void        directCall(zenkit::DaedalusVm& vm, zenkit::DaedalusSymbol& func);
    auto        mem_callbyid (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        mem_callbyptr(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    // ## Direct calls by id/ptr
    auto        memint_stackpushint (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    //TODO: MEMINT_StackPushString
    auto        memint_stackpushinst(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        memint_stackpushvar (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    //
    auto        memint_popstring    (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    //---
    auto        mem_popintresult   (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        mem_popstringresult(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        mem_popinstresult  (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;

    // math
    void        setupMathFunctions();
    static int  mkf(int v);
    static int  truncf(int v);
    static int  roundf(int v);
    static int  addf(int a, int b);
    static int  subf(int a, int b);
    static int  mulf(int a, int b);
    static int  divf(int a, int b);

    // strings
    void        setupStringsFunctions();
    // winapi
    void        setupWinapiFunctions();
    void        setupUtilityFunctions();
    void        setupHookEngine();
    zenkit::DaedalusSymbol*              nextEnemyHook   = nullptr;
    zenkit::DaedalusSymbol*              zoneHook        = nullptr;
    zenkit::DaedalusSymbol*              itemTaken       = nullptr;
    bool                                 dispatchingItem = false;
    bool                                 dispatchingCamera = false;
    bool                                 registerDamageHook(int address, const zenkit::DaedalusSymbol& fn);
    enum DamagePhase : uint8_t { BeforeDamage, AfterDamage, FallDamage, ChangeAttribute, PhaseCount };
    std::array<std::vector<uint32_t>, PhaseCount> damageHooks;
    void                                 fireDamage(DamagePhase phase, ptr32_t victim, ptr32_t stack);
    void        setupzCParserFunctions();
    void        setupInitFileFunctions();
    // gothic-ui
    const zenkit::DaedalusSymbol* boardActive = nullptr;
    struct BoardView {
      ptr32_t     ptr = 0;
      bool        open = false;
      std::string image;
      } boardView;
    void        setupUiFunctions();
    void        setupFontFunctions();
    void        tickUi(uint64_t dt);
    //
    bool        protectionBound = false;
    void        setupNpcFunctions();
    void        setupTableAnimations();

    std::unordered_map<ptr32_t, uint32_t> tableHandles;

    int32_t     readActiveOverlays(bool count);
    ptr32_t     overlayBuffer   = 0;
    uint32_t    overlayCapacity = 0;
    void        restorePersistentStrings();
    struct MoverSlot {
      const MoveTrigger* trigger = nullptr;
      zString            name    = {};
      };
    std::vector<MoverSlot> movers;
    ptr32_t                moverBase = 0;
    ptr32_t                findMover(std::string_view name);

    void        setupWorldFunctions();

    void        setupTelekinesis();
    Item*       movingItem();
    void        finishTelekinesis();
    std::weak_ptr<zenkit::IItem> lifted;
    zenkit::DaedalusSymbol* liftStage = nullptr;
    float       liftStep[3] = {};
    bool        lifting = false;

    bool     observesDialogCamera = false;
    uint32_t dialogCameraEntry    = 0;
  };
