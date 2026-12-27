#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <wincrypt.h>
#include <mmsystem.h>
#include <xinput.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cmath>
#include <algorithm>
#include <string>
#include <vector>
#include "imgui.h"
#include "imgui_runtime.h"
#include "MinHook.h"
#include "event_probe.h"
#include "debug_features.h"

using Direct3DCreate9Fn = IDirect3D9* (WINAPI*)(UINT);
using CreateDeviceFn = HRESULT (STDMETHODCALLTYPE*)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD,
                                                     D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
using PresentFn = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
using SwapPresentFn = HRESULT (STDMETHODCALLTYPE*)(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD);
using EndSceneFn = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*);
using ResetFn = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
using DamageFn = bool (__thiscall*)(void*, float, void*, unsigned int);
using FsaaAvailableFn = bool (__cdecl*)(int);
using ApplyFsaaFn = unsigned (__cdecl*)(unsigned);
using ResolutionAvailableFn = bool (__cdecl*)(int, int, int, int);
using VideoOptionsInitFn = void (__cdecl*)();
using VideoDefaultsFn = void (__cdecl*)();
using ExitInEngineSequenceFn = void (__cdecl*)();
using SetGameplayModeFn = void (__thiscall*)(void*, int);
using CameraUpdateFn = void (__stdcall*)(void*, float);
using ActorPoolInitFn = void (__stdcall*)(void*);
using ActorSystemsInitFn = void (__cdecl*)();
extern "C" IMAGE_DOS_HEADER __ImageBase;

static HMODULE g_realD3D9 = nullptr;
static Direct3DCreate9Fn g_realDirect3DCreate9 = nullptr;
static CreateDeviceFn g_realCreateDevice = nullptr;
static PresentFn g_realPresent = nullptr;
static SwapPresentFn g_realSwapPresent = nullptr;
static EndSceneFn g_realEndScene = nullptr;
static ResetFn g_realReset = nullptr;
static DamageFn g_realDamage = nullptr;
static FsaaAvailableFn g_realFsaaAvailable = nullptr;
static ApplyFsaaFn g_realApplyFsaa = nullptr;
static ResolutionAvailableFn g_realResolutionAvailable = nullptr;
static VideoOptionsInitFn g_realVideoOptionsInit = nullptr;
static VideoDefaultsFn g_realVideoDefaults = nullptr;
static CameraUpdateFn g_realCameraUpdate = nullptr;
static ActorPoolInitFn g_realActorPoolInit = nullptr;
static ActorSystemsInitFn g_realActorSystemsInit = nullptr;
static IDirect3DDevice9* g_device = nullptr;
static HWND g_gameWindow = nullptr;
static WNDPROC g_originalWindowProc = nullptr;
static bool g_imguiInitialized = false;
static bool g_endSceneActive = false;
static bool g_loggedFrame = false;
static bool g_menuOpen = false;
static bool g_f1WasDown = false;
static bool g_f2WasDown = false;
static bool g_f3WasDown = false;
static bool g_f4WasDown = false;
static bool g_f5WasDown = false;
static bool g_invincible = false;
static bool g_oneHitKill = false;
static bool g_damageHookInstalled = false;
static bool g_supportedBuild = false;
static int g_nativeDisplayWidth = 0;
static int g_nativeDisplayHeight = 0;
static bool g_originalDebugStartExecutable = false;
static bool g_originalDebugStartPrepared = false;
static unsigned g_originalDebugStartFrames = 0;
static int g_debugStartSidekickOption = 2;
static bool g_debugStartBlackSuit = false;
static char g_debugStartStatus[128] = "Playground is paused pending world/location initialization research.";
static volatile LONG g_killAllCount = 0;
static DWORD g_killAllStatusUntil = 0;
static DWORD g_skipStatusUntil = 0;
static DWORD g_lastKillAllTrigger = 0;
static DWORD g_lastSkipTrigger = 0;
static bool g_skipSucceeded = false;
static bool g_autoSkipCutscenes = false;
static bool g_pauseWhenMenuOpen = false;
static bool g_menuOwnsPause = false;
static bool g_pauseTransitionSucceeded = false;
static bool g_overShoulderCamera = false;
static bool g_cameraHookInstalled = false;
static bool g_actorCapacityExtensionReady = false;
static int g_extendedActorObjectCount = 0;
static float g_cameraShoulderOffset = 1.25f;
static float g_cameraHeightOffset = 0.35f;
static float g_cameraDistanceOffset = 0.75f;
static bool g_autoSkipAttempted = false;
static DWORD g_autoSkipDetectedAt = 0;
static DWORD g_lastTransitionTrigger = 0;
static DWORD g_transitionStatusUntil = 0;
static bool g_transitionStarted = false;
static int g_transitionTargetKind = 0;
static int g_menuPage = 0;
static bool g_tabSelectionRequested = true;
static int g_selectedMenuItem = 0;
static int g_menuScroll = 0;
static bool g_keyWasDown[256]{};
static int g_selectedResourceSlot = -1;
struct TrackedSpawn {
    void* actor;
    uint32_t characterId;
};
static std::vector<TrackedSpawn> g_trackedSpawns;
static int g_spawnQuantity = 3;
static int g_selectedTrackedSpawn = -1;
static char g_spawnStatus[128] = "Select a loaded resource.";

struct MysterioMoveResearch {
    const char* name;
    const char* question;
};

static const MysterioMoveResearch kMysterioMoves[] = {
    {"attack_laser_sweep", "CONFIRMED: Mysterio's two-hand laser blast animation. Two beams originate from his hands; preserve outward-to-inward timing."},
    {"attack_laser_blast", "CONFIRMED: two beams originate from Mysterio's hands while he faces the player. Distinguish its forward aim and timing from attack_laser_sweep."},
    {"attack_energy_orb", "CONFIRMED: an aimed projectile that damages the player on hit. Which hand releases it, and what visual or gameplay event occurs on impact?"},
    {"attack_energy_scatter", "CONFIRMED: one projectile originates from Mysterio, does not spread, and follows the player."},
    {"attack_bomb_throw", "Which hand threw the bomb, what was the wind-up, and did the bomb arc, bounce, or explode immediately?"},
    {"attack_bombs", "Describe the complete bomb sequence: presentation, release timing, number of bombs, and recovery."},
    {"attack_spike_beams", "Boss spike-beam phase animation/state. The observed pink GroundToAirBeam attack itself uses attack_summon_column."},
    {"attack_pillar_storm", "CONFIRMED: pink fog telegraphs at the player's location; the player must move before the fog turns into spike beams."},
    {"attack_summon_column", "CONFIRMED: Spike Beam animation. Pink GroundToAirBeam effects rise from the ground after Mysterio appears."},
    {"final_phase_guard_spike", "CONFIRMED: after appearing in the final phase, Mysterio laughs; at the end, one GroundToAirBeam rises exactly at his position to protect him and damage the player."},
    {"spawn_minions", "Describe the summon pose, minion entry effect, number spawned, and whether Mysterio remained vulnerable."},
    {"appear", "Teach this while Mysterio materializes on the ground; include the visual effect and the attack that follows."},
    {"disappear", "Teach this while Mysterio dematerializes; describe the effect, timing, and where he reappears."},
    {"attack_shockwave", "CONFIRMED: after appearing, Mysterio releases a circular ground shockwave that travels across the arena; the player must jump over it."},
    {"unnamed_effect_attack", "Use for a laser, orb, bomb, or other effect-driven move whose animation name is not enough."},
};

constexpr int kMysterioMoveCount = sizeof(kMysterioMoves) / sizeof(kMysterioMoves[0]);
static int g_mysterioMove = 0;
static bool g_mysterioResearchHud = false;
static bool g_mysterioAutoCapture = true;
static bool g_actionEffectLabels = true;
static bool g_mysterioKitEnabled = false;
static DWORD g_mysterioDodgeReadyAt = 0;
static char g_mysterioKitStatus[192] = "Kit disabled. Enable it, then test the native teleport dodge.";
static bool g_mysterioNoteSaved[kMysterioMoveCount]{};
static unsigned g_mysterioCaptureCount[kMysterioMoveCount]{};
static char g_mysterioNotes[kMysterioMoveCount][1024]{};

struct CameraVector { float x, y, z; };

struct ActorAnimationState {
    void* actor = nullptr;
    char name[96]{};
    DWORD startedAt = 0;
    float clipDuration = 0.0f;
};

struct AnimationTransitionRecord {
    int slot = -1;
    char name[96]{};
    float observedSeconds = 0.0f;
    float clipDuration = 0.0f;
};

static ActorAnimationState g_actorAnimations[10]{};
static std::vector<AnimationTransitionRecord> g_animationTransitions;
static DWORD g_nextAnimationScan = 0;

struct LiveEffectState {
    void* owner = nullptr;
    const CameraVector* position = nullptr;
    uint32_t attachment = 0;
    uint32_t variant = 0;
    char path[96]{};
    char label[96]{};
    DWORD lastObservedAt = 0;
    DWORD lifetimeMs = 6000;
    float labelHeight = 0.35f;
};

struct TaughtMysterioAction {
    std::string name;
    std::string description;
    std::string signature;
    unsigned recognizedCount = 0;
};

static std::vector<LiveEffectState> g_liveEffects;
static std::vector<TaughtMysterioAction> g_taughtMysterioActions;
static char g_teachActionName[96]{};
static char g_teachActionDescription[512]{};
static char g_currentActionSignature[512] = "No hostile action observed yet";
static char g_teachableActionSignature[512] = "No meaningful action observed yet";
static DWORD g_teachableActionSeenAt = 0;
static std::string g_lastRecognizedSignature;
static int g_selectedTaughtAction = -1;
static int g_activeTaughtAction = -1;

constexpr int kMenuPageCount = 10;
constexpr int kToolCount = 8;
constexpr int kMysterioKitPage = 8;
constexpr int kMysterioResearchPage = 9;

using XInputGetStateFn = DWORD (WINAPI*)(DWORD, XINPUT_STATE*);
static HMODULE g_xinputModule = nullptr;
static XInputGetStateFn g_xinputGetState = nullptr;
static UINT g_nativeControllerId = UINT_MAX;
static UINT g_genericControllerId = UINT_MAX;
static DWORD g_nextControllerScan = 0;
static bool g_controllerWasConnected = false;
static char g_controllerName[64] = "NOT FOUND";

struct SDL_GameController;
using SDLInitSubSystemFn = int (__cdecl*)(uint32_t);
using SDLNumJoysticksFn = int (__cdecl*)();
using SDLIsGameControllerFn = int (__cdecl*)(int);
using SDLOpenGameControllerFn = SDL_GameController* (__cdecl*)(int);
using SDLCloseGameControllerFn = void (__cdecl*)(SDL_GameController*);
using SDLGameControllerAttachedFn = int (__cdecl*)(SDL_GameController*);
using SDLGameControllerButtonFn = uint8_t (__cdecl*)(SDL_GameController*, int);
using SDLGameControllerNameFn = const char* (__cdecl*)(SDL_GameController*);
using SDLGameControllerUpdateFn = void (__cdecl*)();

static HMODULE g_sdlModule = nullptr;
static bool g_sdlOwnModule = false;
static bool g_sdlInitialized = false;
static SDL_GameController* g_sdlController = nullptr;
static SDLInitSubSystemFn g_sdlInitSubSystem = nullptr;
static SDLNumJoysticksFn g_sdlNumJoysticks = nullptr;
static SDLIsGameControllerFn g_sdlIsGameController = nullptr;
static SDLOpenGameControllerFn g_sdlOpenGameController = nullptr;
static SDLCloseGameControllerFn g_sdlCloseGameController = nullptr;
static SDLGameControllerAttachedFn g_sdlGameControllerAttached = nullptr;
static SDLGameControllerButtonFn g_sdlGameControllerButton = nullptr;
static SDLGameControllerNameFn g_sdlGameControllerName = nullptr;
static SDLGameControllerUpdateFn g_sdlGameControllerUpdate = nullptr;

struct ControllerState {
    bool connected;
    bool options;
    bool cross;
    bool circle;
    bool square;
    bool up;
    bool down;
    bool left;
    bool right;
    bool pagePrevious;
    bool pageNext;
};

static ControllerState g_previousController{};
static HANDLE g_hidController = INVALID_HANDLE_VALUE;
static OVERLAPPED g_hidOverlapped{};
static bool g_hidReadPending = false;
static unsigned char g_hidReport[128]{};
static ControllerState g_hidState{};
static DWORD g_hidLastPacketAt = 0;
static DWORD g_nextHidScan = 0;

constexpr uintptr_t kDamageFunction = 0x0045875F;
constexpr uintptr_t kCustomEffectDispatchFunction = 0x004B6233;
constexpr uintptr_t kCustomEffectTableBegin = 0x00584BD0;
constexpr uintptr_t kCustomEffectTableEnd = 0x00586474;
constexpr uintptr_t kFsaaAvailableFunction = 0x004035FC;
constexpr uintptr_t kApplyFsaaFunction = 0x0040363C;
constexpr uintptr_t kResolutionAvailableFunction = 0x00403397;
constexpr uintptr_t kVideoOptionsInitFunction = 0x005233B1;
constexpr uintptr_t kVideoDefaultsFunction = 0x0052358D;
constexpr uintptr_t kWindowedFlag = 0x0069EE42;
constexpr uintptr_t kResetGraphicsFunction = 0x00403C11;
constexpr uintptr_t kGameManagerPointer = 0x006A9900;
constexpr uintptr_t kGameplayStatePointer = 0x006A9988;
constexpr uintptr_t kWorldStatePointer = 0x006A9974;
constexpr uintptr_t kTransitionOverride = 0x0069EDA4;
constexpr uintptr_t kCharacterVtable = 0x00564528;
constexpr uintptr_t kSetGameplayMode = 0x004E207A;
constexpr uintptr_t kEnterNativePause = 0x004E2228;
constexpr uintptr_t kResumeNativePause = 0x004E229B;
constexpr uintptr_t kExitInEngineSequence = 0x004E3BB7;
constexpr uintptr_t kSelectProgressionTarget = 0x004DA986;
constexpr uintptr_t kStartLevelTransition = 0x004E2C13;
// Nepal's final boss link enters the three-area finale at Area 1.  For the
// explicit debug-menu boss jump, skip the two approach areas and select the
// actual Mysterio encounter record instead.
constexpr uintptr_t kMysterioBossApproachDestination = 0x00584740;
constexpr uintptr_t kMysterioBossFightDestination = 0x005846F8;
constexpr uintptr_t kFrontendManagerPointer = 0x006A9940;
// Retail registration path: allocates the selected screen through the factory,
// appends its object/ID pair to the front-end manager, then invokes vtable +0x20.
constexpr uintptr_t kRegisterFrontendScreen = 0x004E5FFF;
constexpr uintptr_t kOpenFrontendScreen = 0x004987C7;
constexpr uintptr_t kCameraManagerPointer = 0x006A9930;
constexpr uintptr_t kCameraUpdateFunction = 0x0040E63E;
constexpr uintptr_t kPrepareFrontendScreen = 0x0049882D;
constexpr uintptr_t kFocusFrontendScreen = 0x00498AC6;
constexpr uintptr_t kCloseFrontendScreen = 0x00497932;
constexpr uintptr_t kCompleteDebugStart = 0x0049AFD5;
constexpr uintptr_t kDebugStartDestinationTable = 0x00584928;
constexpr uintptr_t kDebugStartSidekickOptions = 0x0055AFE8;
constexpr uintptr_t kDebugStartSidekickId = 0x0069C624;
constexpr uintptr_t kDebugStartBlackSuit = 0x0069C628;
constexpr uintptr_t kDebugStartMode = 0x0069ECEC;
constexpr int kPlaygroundDebugStartIndex = 98;
constexpr uintptr_t kCreateActorFromResource = 0x0045CE3A;
constexpr uintptr_t kInitializeActorPool = 0x0045CB09;
constexpr uintptr_t kInitializeActorSystems = 0x004DB9C2;
constexpr uintptr_t kGameAllocate = 0x004DD1FF;
constexpr uintptr_t kConstructActor = 0x004520D8;
constexpr uintptr_t kLockCharacterManager = 0x0045CAFF;
constexpr uintptr_t kUnlockCharacterManager = 0x0040DBF6;
constexpr uintptr_t kActorRelationshipRegistry = 0x006A9904;
constexpr uintptr_t kCharacterResourceRegistry = 0x006A8808;
constexpr size_t kCharacterResourceSlotSize = 0x58;
constexpr int kCharacterResourceSlotCount = 10;
constexpr uintptr_t kCharacterNameTable = 0x0058A410;
constexpr uint32_t kCharacterNameCount = 70;
constexpr int kOriginalActorPoolSize = 8;
constexpr int kExpandedActorPoolSize = 10;
constexpr int kOriginalDebugSpawnLimit = 6;
constexpr int kExpandedDebugSpawnLimit = 8;
constexpr size_t kExpandedRelationshipRowSize = 0x7C;
constexpr int kOriginalDebugStartScreen = 63;
constexpr const char* kSupportedSha256 = "4431FABF46D1252663D8B0A83BB7D26F5C81C4090E9538802227B9C6CC24AEB6";
constexpr const char* kDebugStartSha256 = "1B362DFCAA67376D1CD9F5883B06F807231A8A4D18CAC30EA38CE10070D61644";
constexpr ALG_ID kSha256Algorithm = ALG_CLASS_HASH | ALG_TYPE_ANY | 12;

constexpr const wchar_t* kSettingsKey = L"Software\\Activision\\Spider-Man FoF\\Settings";
constexpr const wchar_t* kDisplayModeValue = L"DisplayMode";
constexpr const wchar_t* kPauseOnMenuValue = L"FoFDevPauseOnMenu";
constexpr const wchar_t* kOverShoulderCameraValue = L"FoFDevOverShoulderCamera";
constexpr const wchar_t* kCameraShoulderOffsetValue = L"FoFDevCameraShoulderOffset";
constexpr const wchar_t* kCameraHeightOffsetValue = L"FoFDevCameraHeightOffset";
constexpr const wchar_t* kCameraDistanceOffsetValue = L"FoFDevCameraDistanceOffset";

static void SetMenuOpen(bool open);
static void SetPauseWhenMenuOpen(bool enabled);
using CustomEffectDispatchFn = void (__cdecl*)(void*, uint32_t, uint32_t);
static CustomEffectDispatchFn g_realCustomEffectDispatch = nullptr;

static void Log(const char* message);
static bool IsDisplayModeSupported(int width, int height);

static DWORD ReadSetting(const wchar_t* name, DWORD fallback) {
    HKEY key = nullptr;
    DWORD value = fallback;
    DWORD size = sizeof(value);
    DWORD type = REG_DWORD;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kSettingsKey, 0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
        if (RegQueryValueExW(key, name, nullptr, &type, reinterpret_cast<BYTE*>(&value), &size) != ERROR_SUCCESS ||
            type != REG_DWORD) value = fallback;
        RegCloseKey(key);
    }
    return value;
}

static void WriteSetting(const wchar_t* name, DWORD value) {
    HKEY key = nullptr;
    DWORD disposition = 0;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kSettingsKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr,
                        &key, &disposition) == ERROR_SUCCESS) {
        RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof(value));
        RegCloseKey(key);
    }
}

static float ReadFloatSetting(const wchar_t* name, float fallback) {
    const DWORD fallbackBits = [&]() { DWORD bits = 0; std::memcpy(&bits, &fallback, sizeof(bits)); return bits; }();
    const DWORD bits = ReadSetting(name, fallbackBits);
    float value = fallback;
    std::memcpy(&value, &bits, sizeof(value));
    return std::isfinite(value) ? value : fallback;
}

static void WriteFloatSetting(const wchar_t* name, float value) {
    DWORD bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    WriteSetting(name, bits);
}

static bool IsWindowedMode() {
    return ReadSetting(kDisplayModeValue, 0) != 0;
}

static void InitializeDisplayModeSetting() {
    HKEY key = nullptr;
    DWORD value = 0;
    DWORD size = sizeof(value);
    DWORD type = REG_DWORD;
    bool exists = false;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kSettingsKey, 0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
        exists = RegQueryValueExW(key, kDisplayModeValue, nullptr, &type,
                                  reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS && type == REG_DWORD;
        RegCloseKey(key);
    }
    if (!exists) WriteSetting(kDisplayModeValue, 0);
}

static void InitializeNativeResolutionSetting() {
    if (ReadSetting(L"NativeResolutionInitialized", 0) != 0) return;
    if (g_nativeDisplayWidth < 640 || g_nativeDisplayHeight < 480) return;
    WriteSetting(L"ResolutionX", static_cast<DWORD>(g_nativeDisplayWidth));
    WriteSetting(L"ResolutionY", static_cast<DWORD>(g_nativeDisplayHeight));
    WriteSetting(L"NativeResolutionInitialized", 1);
    Log("Native resolution selected for the first upgraded launch");
}

static void ConfigureGameWindow(HWND window, bool windowed, UINT width, UINT height) {
    if (!window) return;
    if (windowed) {
        const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        RECT rect{0, 0, static_cast<LONG>(width), static_cast<LONG>(height)};
        AdjustWindowRect(&rect, style, FALSE);
        const int outerWidth = rect.right - rect.left;
        const int outerHeight = rect.bottom - rect.top;
        const int x = std::max(0, (GetSystemMetrics(SM_CXSCREEN) - outerWidth) / 2);
        const int y = std::max(0, (GetSystemMetrics(SM_CYSCREEN) - outerHeight) / 2);
        SetWindowLongPtrW(window, GWL_STYLE, style);
        SetWindowPos(window, HWND_NOTOPMOST, x, y, outerWidth, outerHeight,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else {
        SetWindowLongPtrW(window, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(window, HWND_TOP, 0, 0, static_cast<int>(width), static_cast<int>(height),
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    }
}

static void ConfigureBorderlessWindow(HWND window) {
    if (!window) return;
    const int width = g_nativeDisplayWidth > 0 ? g_nativeDisplayWidth : GetSystemMetrics(SM_CXSCREEN);
    const int height = g_nativeDisplayHeight > 0 ? g_nativeDisplayHeight : GetSystemMetrics(SM_CYSCREEN);
    SetWindowLongPtrW(window, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowPos(window, HWND_TOP, 0, 0, width, height, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
}

static void ConfigurePresentation(HWND window, D3DPRESENT_PARAMETERS* params) {
    if (!params || !g_supportedBuild) return;
    const bool windowed = IsWindowedMode();
    const bool borderlessFallback = !windowed &&
        !IsDisplayModeSupported(static_cast<int>(params->BackBufferWidth),
                                static_cast<int>(params->BackBufferHeight));
    params->MultiSampleType = D3DMULTISAMPLE_NONE;
    params->MultiSampleQuality = 0;
    params->Windowed = (windowed || borderlessFallback) ? TRUE : FALSE;
    if (windowed || borderlessFallback) {
        params->FullScreen_RefreshRateInHz = 0;
        params->BackBufferFormat = D3DFMT_UNKNOWN;
    }
    HWND target = params->hDeviceWindow ? params->hDeviceWindow : window;
    if (borderlessFallback) {
        ConfigureBorderlessWindow(target);
        Log("Unsupported exclusive resolution using safe borderless fullscreen fallback");
    } else {
        ConfigureGameWindow(target, windowed, params->BackBufferWidth, params->BackBufferHeight);
    }
}

struct ResolutionMode { int width; int height; };
struct GameResolutionMode { int width; int height; int refreshRate; int format; };

static bool IsDisplayModeSupported(int width, int height) {
    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    for (DWORD index = 0; EnumDisplaySettingsW(nullptr, index, &mode); ++index) {
        if (static_cast<int>(mode.dmPelsWidth) == width && static_cast<int>(mode.dmPelsHeight) == height &&
            mode.dmBitsPerPel >= 32) return true;
        mode = {};
        mode.dmSize = sizeof(mode);
    }
    return false;
}

enum class AddResolutionResult { Added, Existing, Unsupported, Full, Invalid };

static AddResolutionResult AddResolutionMode(void* menu, int width, int height, int refreshRate = 60,
                                               bool trustMode = false) {
    if (!menu || width < 640 || height < 480) return AddResolutionResult::Invalid;
    if (!trustMode && !IsDisplayModeSupported(width, height)) return AddResolutionResult::Unsupported;
    auto* list = reinterpret_cast<unsigned char*>(menu) + 0xC4;
    auto* count = reinterpret_cast<int*>(list + 0x204);
    if (*count < 0 || *count > 32) return AddResolutionResult::Invalid;
    for (int index = 0; index < *count; ++index) {
        auto* record = reinterpret_cast<int*>(list + 4 + index * 16);
        if (record[0] == width && record[1] == height) return AddResolutionResult::Existing;
    }
    if (*count >= 32) return AddResolutionResult::Full;
    auto* record = reinterpret_cast<int*>(list + 4 + *count * 16);
    record[0] = width;
    record[1] = height;
    record[2] = refreshRate > 0 ? refreshRate : 60;
    record[3] = D3DFMT_X8R8G8B8;
    ++*count;
    return AddResolutionResult::Added;
}

extern "C" void __cdecl PrepareVideoOptions(void* menu) {
    const int nativeWidth = g_nativeDisplayWidth > 0 ? g_nativeDisplayWidth : GetSystemMetrics(SM_CXSCREEN);
    const int nativeHeight = g_nativeDisplayHeight > 0 ? g_nativeDisplayHeight : GetSystemMetrics(SM_CYSCREEN);
    auto* list = reinterpret_cast<unsigned char*>(menu) + 0xC4;
    auto* count = reinterpret_cast<int*>(list + 0x204);
    char diagnostic[160]{};
    std::snprintf(diagnostic, sizeof(diagnostic), "Resolution table before injection: count=%d", *count);
    Log(diagnostic);
    if (0 <= *count && *count <= 32) {
        for (int index = 0; index < *count; ++index) {
            auto* record = reinterpret_cast<int*>(list + 4 + index * 16);
            std::snprintf(diagnostic, sizeof(diagnostic), "Resolution table [%d]=%dx%d (%d:%d)", index,
                          record[0], record[1], record[2], record[3]);
            Log(diagnostic);
        }
    }
    const AddResolutionResult nativeResult = AddResolutionMode(menu, nativeWidth, nativeHeight, 60, true);
    static const ResolutionMode preferred[] = {
        {1280, 720}, {1280, 800}, {1366, 768}, {1440, 900}, {1600, 900},
        {1680, 1050}, {1920, 1080}, {1920, 1200}, {2560, 1080}, {2560, 1440},
        {3440, 1440}, {3840, 2160}
    };
    for (const auto& mode : preferred) {
        if (mode.width <= nativeWidth && mode.height <= nativeHeight)
            AddResolutionMode(menu, mode.width, mode.height, 60, true);
    }
    DEVMODEW displayMode{};
    displayMode.dmSize = sizeof(displayMode);
    for (DWORD index = 0; EnumDisplaySettingsW(nullptr, index, &displayMode) && *count < 32; ++index) {
        if (displayMode.dmBitsPerPel >= 32 && displayMode.dmPelsWidth >= 800 && displayMode.dmPelsHeight >= 600 &&
            static_cast<int>(displayMode.dmPelsWidth) <= nativeWidth &&
            static_cast<int>(displayMode.dmPelsHeight) <= nativeHeight) {
            AddResolutionMode(menu, static_cast<int>(displayMode.dmPelsWidth),
                              static_cast<int>(displayMode.dmPelsHeight),
                              static_cast<int>(displayMode.dmDisplayFrequency), true);
        }
        displayMode = {};
        displayMode.dmSize = sizeof(displayMode);
    }
    if (0 < *count && *count <= 32) {
        auto* begin = reinterpret_cast<GameResolutionMode*>(list + 4);
        std::sort(begin, begin + *count, [](const GameResolutionMode& left, const GameResolutionMode& right) {
            return left.width != right.width ? left.width < right.width : left.height < right.height;
        });
    }
    std::snprintf(diagnostic, sizeof(diagnostic),
                  "Display options prepared; native=%dx%d result=%d count=%d", nativeWidth, nativeHeight,
                  static_cast<int>(nativeResult), *count);
    Log(diagnostic);
}

extern "C" __attribute__((naked)) void HookVideoOptionsInit() {
    __asm__ __volatile__(
        "pushal\n\t"
        "pushl %%eax\n\t"
        "call _PrepareVideoOptions\n\t"
        "addl $4, %%esp\n\t"
        "popal\n\t"
        "jmp *%0\n\t"
        : : "m"(g_realVideoOptionsInit));
}

static bool __cdecl HookFsaaAvailable(int value) {
    return value == 0 || value == 2;
}

static bool __cdecl HookResolutionAvailable(int width, int height, int refreshRate, int format) {
    if (width >= 800 && height >= 600 && width <= g_nativeDisplayWidth && height <= g_nativeDisplayHeight)
        return true;
    return g_realResolutionAvailable(width, height, refreshRate, format);
}

static unsigned __cdecl HookApplyFsaa(unsigned value) {
    const unsigned result = g_realApplyFsaa(value);
    const bool windowed = value == 2;
    WriteSetting(kDisplayModeValue, windowed ? 1 : 0);
    *reinterpret_cast<unsigned char*>(kWindowedFlag) = windowed ? 1 : 0;
    Log(windowed ? "Display mode changed to Windowed" : "Display mode changed to Fullscreen");
    return result;
}

extern "C" void __cdecl ToggleDisplayMode(void*) {
    const bool windowed = !IsWindowedMode();
    WriteSetting(kDisplayModeValue, windowed ? 1 : 0);
    *reinterpret_cast<unsigned char*>(kWindowedFlag) = windowed ? 1 : 0;
    reinterpret_cast<void (__cdecl*)()>(kResetGraphicsFunction)();
    Log(windowed ? "Display mode changed to Windowed" : "Display mode changed to Fullscreen");
}

extern "C" __attribute__((naked)) void HookVideoDefaults() {
    __asm__ __volatile__(
        "pushal\n\t"
        "pushl %eax\n\t"
        "call _ToggleDisplayMode\n\t"
        "addl $4, %esp\n\t"
        "popal\n\t"
        "ret\n\t");
}

struct Vertex { float x, y, z, rhw; DWORD color; };
constexpr DWORD kFvf = D3DFVF_XYZRHW | D3DFVF_DIFFUSE;

static void Log(const char* message) {
    char path[MAX_PATH]{};
    GetModuleFileNameA(reinterpret_cast<HMODULE>(&__ImageBase), path, MAX_PATH);
    char* slash = std::strrchr(path, '\\');
    if (slash) std::strcpy(slash + 1, "FoFDev-runtime-menu.log");
    FILE* file = std::fopen(path, "a");
    if (file) { std::fprintf(file, "%s\n", message); std::fclose(file); }
}

struct ActorPoolNode {
    ActorPoolNode* next;
    void* actor;
    int generation;
};

static ActorPoolNode* g_overflowActorNodes[kExpandedActorPoolSize - kOriginalActorPoolSize]{};
static void* g_overflowActorObjects[kExpandedActorPoolSize - kOriginalActorPoolSize]{};

struct CapacityPatch {
    uintptr_t address;
    unsigned char length;
    unsigned char expected[7];
    unsigned char replacement[7];
};

static const CapacityPatch kActorCapacityPatches[] = {
    {0x00582C98, 4, {0x9A,0x99,0xD9,0x3F}, {0x00,0x00,0x20,0x40}},       // Character_Global heap: 1.7 MiB -> 2.5 MiB
    {0x00452C58, 2, {0x6A,0x28}, {0x6A,0x2C}},                         // actor slot array: 10 -> 11 dwords
    {0x00452C64, 2, {0x6A,0x0A}, {0x6A,0x0B}},
    {0x00457F95, 2, {0x6A,0x09}, {0x6A,0x0A}},                         // null-attacker sentinel: 9 -> 10
    {0x0045B6DB, 2, {0x6A,0x09}, {0x6A,0x0A}},
    {0x004DB1EE, 5, {0x68,0x64,0x03,0x00,0x00}, {0x68,0x2C,0x05,0x00,0x00}}, // 8x8 -> 10x10 cache
    {0x004DB208, 7, {0xC7,0x45,0xF8,0x07,0x00,0x00,0x00}, {0xC7,0x45,0xF8,0x09,0x00,0x00,0x00}},
    {0x004DB216, 3, {0x83,0xC7,0x64}, {0x83,0xC7,0x7C}},
    {0x004DB21E, 2, {0x6A,0x07}, {0x6A,0x09}},
    {0x004DB220, 6, {0x8D,0x86,0x24,0x03,0x00,0x00}, {0x8D,0x86,0xDC,0x04,0x00,0x00}},
    {0x004DB25C, 3, {0x83,0xC1,0x64}, {0x83,0xC1,0x7C}},
    {0x004DAA42, 2, {0x6A,0x07}, {0x6A,0x09}},
    {0x00457908, 3, {0x6B,0xC0,0x64}, {0x6B,0xC0,0x7C}},
    {0x0045ECF9, 7, {0x8D,0xBC,0xC1,0x24,0x03,0x00,0x00}, {0x8D,0xBC,0xC1,0xDC,0x04,0x00,0x00}},
    {0x0045EE26, 3, {0x6B,0xC0,0x64}, {0x6B,0xC0,0x7C}},
};

static int ActorDebugSpawnLimit() {
    return g_actorCapacityExtensionReady ?
        kOriginalDebugSpawnLimit + g_extendedActorObjectCount : kOriginalDebugSpawnLimit;
}

static bool WriteCapacityPatch(const CapacityPatch& patch, const unsigned char* bytes) {
    DWORD oldProtect = 0;
    void* destination = reinterpret_cast<void*>(patch.address);
    if (!VirtualProtect(destination, patch.length, PAGE_EXECUTE_READWRITE, &oldProtect)) return false;
    std::memcpy(destination, bytes, patch.length);
    FlushInstructionCache(GetCurrentProcess(), destination, patch.length);
    DWORD ignored = 0;
    VirtualProtect(destination, patch.length, oldProtect, &ignored);
    return true;
}

static void* ConstructOverflowActor(void* storage, int slot, ActorPoolNode* node) {
    void* result = nullptr;
    const uintptr_t constructor = kConstructActor;
    const uint32_t actorFlags = 0x00026C00;
    asm volatile(
        "pushl %[node]\n\t"
        "pushl %[flags]\n\t"
        "movl %[slot], %%eax\n\t"
        "movl %[storage], %%edi\n\t"
        "call *%[constructor]\n\t"
        "movl %%eax, %[result]\n\t"
        : [result] "=m"(result)
        : [node] "m"(node), [flags] "m"(actorFlags), [slot] "m"(slot),
          [storage] "m"(storage), [constructor] "m"(constructor)
        : "eax", "ecx", "edx", "edi", "memory", "cc");
    return result;
}

static void __stdcall HookActorPoolInit(void* manager) {
    g_realActorPoolInit(manager);
    if (!manager) return;

    using AllocateFn = void* (__cdecl*)(size_t);
    const auto allocate = reinterpret_cast<AllocateFn>(kGameAllocate);
    reinterpret_cast<void (__cdecl*)()>(kLockCharacterManager)();
    for (int index = 0; index < kExpandedActorPoolSize - kOriginalActorPoolSize; ++index) {
        ActorPoolNode* node = static_cast<ActorPoolNode*>(allocate(sizeof(ActorPoolNode)));
        void* storage = allocate(0x4D0);
        if (!node || !storage) continue;
        node->next = nullptr;
        node->actor = nullptr;
        node->generation = -1;
        const int slot = kOriginalActorPoolSize + index;
        void* actor = ConstructOverflowActor(storage, slot, node);
        if (!actor || node->actor != actor) continue;

        auto bytes = static_cast<unsigned char*>(manager);
        auto& head = *reinterpret_cast<ActorPoolNode**>(bytes + 0x3C);
        auto& tail = *reinterpret_cast<ActorPoolNode**>(bytes + 0x40);
        node->next = nullptr;
        if (tail) tail->next = node;
        else head = node;
        tail = node;
        g_overflowActorNodes[index] = node;
        g_overflowActorObjects[index] = actor;
        ++g_extendedActorObjectCount;
    }
    reinterpret_cast<void (__cdecl*)()>(kUnlockCharacterManager)();
    char diagnostic[160]{};
    std::snprintf(diagnostic, sizeof(diagnostic),
                  "Actor pool extension created %d overflow objects; debug-spawn capacity=%d",
                  g_extendedActorObjectCount, ActorDebugSpawnLimit());
    Log(diagnostic);
}

static void __cdecl HookActorSystemsInit() {
    void* registry = *reinterpret_cast<void**>(kActorRelationshipRegistry);
    if (registry) {
        auto bytes = static_cast<unsigned char*>(registry);
        for (int index = 0; index < kExpandedActorPoolSize - kOriginalActorPoolSize; ++index) {
            const int slot = kOriginalActorPoolSize + index;
            *reinterpret_cast<void**>(bytes + 4 + slot * kExpandedRelationshipRowSize) = g_overflowActorObjects[index];
        }
    }
    g_realActorSystemsInit();
}

static bool InstallActorCapacityExtension() {
    if (MH_CreateHook(reinterpret_cast<void*>(kInitializeActorPool),
                      reinterpret_cast<void*>(&HookActorPoolInit),
                      reinterpret_cast<void**>(&g_realActorPoolInit)) != MH_OK) return false;
    if (MH_CreateHook(reinterpret_cast<void*>(kInitializeActorSystems),
                      reinterpret_cast<void*>(&HookActorSystemsInit),
                      reinterpret_cast<void**>(&g_realActorSystemsInit)) != MH_OK) {
        MH_RemoveHook(reinterpret_cast<void*>(kInitializeActorPool));
        return false;
    }
    for (const CapacityPatch& patch : kActorCapacityPatches) {
        if (std::memcmp(reinterpret_cast<const void*>(patch.address), patch.expected, patch.length) != 0) {
            MH_RemoveHook(reinterpret_cast<void*>(kInitializeActorSystems));
            MH_RemoveHook(reinterpret_cast<void*>(kInitializeActorPool));
            return false;
        }
    }
    size_t applied = 0;
    for (; applied < sizeof(kActorCapacityPatches) / sizeof(kActorCapacityPatches[0]); ++applied) {
        if (!WriteCapacityPatch(kActorCapacityPatches[applied], kActorCapacityPatches[applied].replacement)) break;
    }
    if (applied != sizeof(kActorCapacityPatches) / sizeof(kActorCapacityPatches[0])) {
        while (applied > 0) {
            --applied;
            WriteCapacityPatch(kActorCapacityPatches[applied], kActorCapacityPatches[applied].expected);
        }
        MH_RemoveHook(reinterpret_cast<void*>(kInitializeActorSystems));
        MH_RemoveHook(reinterpret_cast<void*>(kInitializeActorPool));
        return false;
    }
    if (MH_EnableHook(reinterpret_cast<void*>(kInitializeActorPool)) != MH_OK ||
        MH_EnableHook(reinterpret_cast<void*>(kInitializeActorSystems)) != MH_OK) {
        MH_DisableHook(reinterpret_cast<void*>(kInitializeActorSystems));
        MH_DisableHook(reinterpret_cast<void*>(kInitializeActorPool));
        for (const CapacityPatch& patch : kActorCapacityPatches) WriteCapacityPatch(patch, patch.expected);
        MH_RemoveHook(reinterpret_cast<void*>(kInitializeActorSystems));
        MH_RemoveHook(reinterpret_cast<void*>(kInitializeActorPool));
        return false;
    }
    g_actorCapacityExtensionReady = true;
    return true;
}

static bool IsMenuInputMessage(UINT message) {
    switch (message) {
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
        case WM_CHAR:
        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_RBUTTONDBLCLK:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
        case WM_MBUTTONDBLCLK:
        case WM_MOUSEWHEEL:
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP:
        case WM_XBUTTONDBLCLK:
            return true;
        default:
            return false;
    }
}

static LRESULT CALLBACK HookWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    // Do not let ImGui update the Windows cursor after the menu closes. The
    // retail game deliberately keeps its cursor hidden during gameplay.
    if (g_menuOpen) fofui::HandleWindowMessage(window, message, wParam, lParam);
    // The open menu owns keyboard and mouse input even before ImGui marks a
    // particular widget active. This prevents the first click/key from leaking
    // into gameplay during the frame in which the menu appears.
    if (g_menuOpen && IsMenuInputMessage(message)) {
        return message == WM_SETCURSOR ? FALSE : TRUE;
    }
    return g_originalWindowProc ? CallWindowProcA(g_originalWindowProc, window, message, wParam, lParam) :
                                  DefWindowProcA(window, message, wParam, lParam);
}

static void AttachWindow(HWND window) {
    if (!window || (g_gameWindow == window && g_originalWindowProc)) return;
    g_gameWindow = window;
    SetLastError(ERROR_SUCCESS);
    const LONG_PTR previous = SetWindowLongPtrA(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&HookWindowProc));
    if (previous || GetLastError() == ERROR_SUCCESS) {
        g_originalWindowProc = reinterpret_cast<WNDPROC>(previous);
        Log("Game window input hook installed");
    } else {
        Log("Game window input hook failed");
    }
}

static bool IsOriginalDebugStartExecutable() {
    char path[MAX_PATH]{};
    if (!GetModuleFileNameA(nullptr, path, MAX_PATH)) return false;
    const char* slash = std::strrchr(path, '\\');
    const char* name = slash ? slash + 1 : path;
    return _stricmp(name, "Game.FoFDev.OriginalDebugStart.exe") == 0;
}

static bool IsSupportedExecutable() {
    char path[MAX_PATH]{};
    if (!GetModuleFileNameA(nullptr, path, MAX_PATH)) return false;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    bool ok = CryptAcquireContextA(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT) &&
              CryptCreateHash(provider, kSha256Algorithm, 0, 0, &hash);
    unsigned char buffer[64 * 1024];
    DWORD count = 0;
    while (ok && ReadFile(file, buffer, sizeof(buffer), &count, nullptr) && count)
        ok = CryptHashData(hash, buffer, count, 0) != FALSE;
    unsigned char digest[32]{};
    DWORD digestSize = sizeof(digest);
    ok = ok && CryptGetHashParam(hash, HP_HASHVAL, digest, &digestSize, 0) && digestSize == sizeof(digest);
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider, 0);
    CloseHandle(file);
    if (!ok) return false;
    char text[65]{};
    for (unsigned i = 0; i < sizeof(digest); ++i) std::sprintf(text + i * 2, "%02X", digest[i]);
    return std::strcmp(text, kSupportedSha256) == 0 || std::strcmp(text, kDebugStartSha256) == 0;
}

static bool IsReadable(const void* pointer, size_t size = 1) {
    if (!pointer || !size) return false;
    MEMORY_BASIC_INFORMATION info{};
    if (!VirtualQuery(pointer, &info, sizeof(info)) || info.State != MEM_COMMIT) return false;
    if ((info.Protect & PAGE_GUARD) != 0 || (info.Protect & 0xff) == PAGE_NOACCESS) return false;
    const uintptr_t start = reinterpret_cast<uintptr_t>(pointer);
    const uintptr_t end = start + size;
    const uintptr_t regionEnd = reinterpret_cast<uintptr_t>(info.BaseAddress) + info.RegionSize;
    return end >= start && end <= regionEnd;
}

static bool CopyReadableText(const char* source, char* destination, size_t capacity) {
    if (!source || !destination || capacity < 2) return false;
    size_t length = 0;
    while (length + 1 < capacity && IsReadable(source + length, 1) && source[length] &&
           static_cast<unsigned char>(source[length]) >= 0x20)
        ++length;
    if (!length || !IsReadable(source + length, 1) || source[length] != '\0') return false;
    std::memcpy(destination, source, length);
    destination[length] = '\0';
    return true;
}

struct RetailCustomEffectEntry {
    uint32_t effectKind;
    uint32_t variant;
    const char* path;
    uint32_t implementationKind;
};

static const RetailCustomEffectEntry* FindRetailCustomEffect(void* owner, uint32_t variant) {
    if (!owner || !IsReadable(owner, sizeof(void*))) return nullptr;
    auto vtable = *reinterpret_cast<void***>(owner);
    if (!IsReadable(vtable + 3, sizeof(void*)) || !IsReadable(vtable[3], 1)) return nullptr;
    using GetEffectKindFn = uint32_t (__thiscall*)(void*);
    const uint32_t effectKind = reinterpret_cast<GetEffectKindFn>(vtable[3])(owner);
    auto entry = reinterpret_cast<const RetailCustomEffectEntry*>(kCustomEffectTableBegin);
    auto end = reinterpret_cast<const RetailCustomEffectEntry*>(kCustomEffectTableEnd);
    for (; entry < end; ++entry) {
        if (entry->effectKind == effectKind && (entry->variant == variant || entry->variant == 0))
            return entry;
    }
    return nullptr;
}

static const CameraVector* ReadEffectPositionPointer(void* owner) {
    if (!owner || !IsReadable(owner, sizeof(void*))) return nullptr;
    auto vtable = *reinterpret_cast<void***>(owner);
    if (!IsReadable(vtable + 0x40 / 4, sizeof(void*)) || !IsReadable(vtable[0x40 / 4], 1)) return nullptr;
    using GetEffectPositionFn = const CameraVector* (__thiscall*)(void*);
    const CameraVector* position = reinterpret_cast<GetEffectPositionFn>(vtable[0x40 / 4])(owner);
    return IsReadable(position, sizeof(CameraVector)) ? position : nullptr;
}

static void DescribeMysterioEffect(const char* path, char* label, size_t capacity,
                                   DWORD& lifetimeMs, float& labelHeight) {
    const char* text = path;
    lifetimeMs = 6000;
    labelHeight = 0.35f;
    if (std::strcmp(path, "CustomEffects/Mysterio/Shot") == 0) {
        text = "Homing Orb  [Mysterio/Shot]";
        lifetimeMs = 15000;
    } else if (std::strcmp(path, "CustomEffects/Mysterio/GroundToAirBeam") == 0) {
        text = "Spike Beam  [GroundToAirBeam]";
        lifetimeMs = 10000;
        labelHeight = 2.0f;
    } else if (std::strcmp(path, "CustomEffects/Mysterio/MysterioBeam") == 0) {
        // The boss arena creates these at the energy-mask emitters, often well before
        // the long laser phase has finished. Keep the emitter labels for the phase.
        text = "Arena Energy Laser  [MysterioBeam]";
        lifetimeMs = 10 * 60 * 1000;
    } else if (std::strcmp(path, "CustomEffects/Mysterio/FireworksBomb") == 0) {
        text = "Fireworks Bomb  [Mysterio/FireworksBomb]";
        lifetimeMs = 12000;
    } else if (std::strcmp(path, "CustomEffects/Mysterio/FireworksBombFragment") == 0) {
        text = "Fireworks Bomb Fragment  [4-way split]";
        lifetimeMs = 8000;
    } else if (std::strcmp(path, "CustomEffects/Mysterio/Shockwave") == 0) {
        text = "Ground Shockwave  [Mysterio/Shockwave]";
        lifetimeMs = 8000;
    } else if (std::strcmp(path, "CustomEffects/Mysterio/ImpulseWave") == 0) {
        text = "Moving Ground Wave  [Mysterio/ImpulseWave]";
        lifetimeMs = 8000;
    } else {
        constexpr const char* prefix = "CustomEffects/Mysterio/";
        if (std::strncmp(path, prefix, std::strlen(prefix)) == 0)
            text = path + std::strlen(prefix);
    }
    std::strncpy(label, text, capacity - 1);
    label[capacity - 1] = '\0';
}

static void __cdecl HookCustomEffectDispatch(void* owner, uint32_t attachment, uint32_t variant) {
    const RetailCustomEffectEntry* entry = FindRetailCustomEffect(owner, variant);
    g_realCustomEffectDispatch(owner, attachment, variant);
    if (!entry || !entry->path || !IsReadable(entry->path, 1) ||
        std::strncmp(entry->path, "CustomEffects/Mysterio/", 23) != 0) return;
    char name[96]{};
    if (!CopyReadableText(entry->path, name, sizeof(name))) return;
    const CameraVector* position = ReadEffectPositionPointer(owner);
    const DWORD now = GetTickCount();
    auto existing = std::find_if(g_liveEffects.begin(), g_liveEffects.end(),
        [owner, attachment, variant, &name](const LiveEffectState& effect) {
            return effect.owner == owner && effect.attachment == attachment && effect.variant == variant &&
                   std::strcmp(effect.path, name) == 0;
        });
    if (existing != g_liveEffects.end()) {
        existing->position = position;
        existing->lastObservedAt = now;
        return;
    }
    LiveEffectState state{};
    state.owner = owner;
    state.position = position;
    state.attachment = attachment;
    state.variant = variant;
    std::strncpy(state.path, name, sizeof(state.path) - 1);
    DescribeMysterioEffect(state.path, state.label, sizeof(state.label), state.lifetimeMs, state.labelHeight);
    state.lastObservedAt = now;
    g_liveEffects.push_back(state);
    if (g_liveEffects.size() > 96) g_liveEffects.erase(g_liveEffects.begin());
    char message[192]{};
    if (position)
        std::snprintf(message, sizeof(message), "Mysterio effect observed: %s at %.2f %.2f %.2f",
                      state.path, position->x, position->y, position->z);
    else
        std::snprintf(message, sizeof(message), "Mysterio effect observed without position: %s", state.path);
    Log(message);
}

static int ActorPoolObjectCount() {
    return kOriginalActorPoolSize + g_extendedActorObjectCount;
}

static void* GetActorObjectForSlot(unsigned char* manager, int slot) {
    if (!manager || slot < 0 || slot >= ActorPoolObjectCount()) return nullptr;
    if (slot < kOriginalActorPoolSize) {
        auto address = manager + 0x0C + slot * sizeof(void*);
        return IsReadable(address, sizeof(void*)) ? *reinterpret_cast<void**>(address) : nullptr;
    }
    return g_overflowActorObjects[slot - kOriginalActorPoolSize];
}

static CameraVector Subtract(const CameraVector& a, const CameraVector& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

static CameraVector Cross(const CameraVector& a, const CameraVector& b) {
    return {a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
}

static float Dot(const CameraVector& a, const CameraVector& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static bool Normalize(CameraVector& value) {
    const float lengthSquared = Dot(value, value);
    if (!(lengthSquared > 0.000001f) || !std::isfinite(lengthSquared)) return false;
    const float inverseLength = 1.0f / std::sqrt(lengthSquared);
    value.x *= inverseLength;
    value.y *= inverseLength;
    value.z *= inverseLength;
    return true;
}

static void BuildLookAtRightHanded(float* matrix, const CameraVector& eye,
                                   const CameraVector& target, const CameraVector& up) {
    CameraVector zAxis = Subtract(eye, target);
    if (!Normalize(zAxis)) return;
    CameraVector xAxis = Cross(up, zAxis);
    if (!Normalize(xAxis)) return;
    const CameraVector yAxis = Cross(zAxis, xAxis);
    const float result[16] = {
        xAxis.x, yAxis.x, zAxis.x, 0.0f,
        xAxis.y, yAxis.y, zAxis.y, 0.0f,
        xAxis.z, yAxis.z, zAxis.z, 0.0f,
        -Dot(xAxis, eye), -Dot(yAxis, eye), -Dot(zAxis, eye), 1.0f
    };
    std::memcpy(matrix, result, sizeof(result));
}

static void* GetGameplayCameraObject(bool requireActive = true) {
    auto managerSlot = reinterpret_cast<void**>(kCameraManagerPointer);
    if (!IsReadable(managerSlot, sizeof(void*)) || !*managerSlot) return nullptr;
    auto manager = reinterpret_cast<unsigned char*>(*managerSlot);
    if (!IsReadable(manager + 0x6C, sizeof(void*)) || !IsReadable(manager + 0x08, sizeof(void*))) return nullptr;
    void* controller = *reinterpret_cast<void**>(manager + 0x08);
    void* activeController = *reinterpret_cast<void**>(manager + 0x6C);
    if (!controller || (requireActive && activeController != controller) ||
        !IsReadable(reinterpret_cast<unsigned char*>(controller) + 0x98, sizeof(void*))) return nullptr;
    void* camera = *reinterpret_cast<void**>(reinterpret_cast<unsigned char*>(controller) + 0x98);
    return IsReadable(camera, 0x78) ? camera : nullptr;
}

static void __stdcall HookCameraUpdate(void* camera, float elapsed) {
    g_realCameraUpdate(camera, elapsed);
    if (!g_supportedBuild || !g_overShoulderCamera || camera != GetGameplayCameraObject(true) ||
        !IsReadable(camera, 0x78)) return;

    auto bytes = reinterpret_cast<unsigned char*>(camera);
    CameraVector eye = *reinterpret_cast<CameraVector*>(bytes + 0x60);
    CameraVector target = *reinterpret_cast<CameraVector*>(bytes + 0x6C);
    const CameraVector up{0.0f, 0.0f, 1.0f};
    CameraVector backward = Subtract(eye, target);
    if (!Normalize(backward)) return;
    CameraVector right = Cross(up, backward);
    if (!Normalize(right)) return;

    const CameraVector shift{right.x * g_cameraShoulderOffset,
                             right.y * g_cameraShoulderOffset,
                             g_cameraHeightOffset};
    eye.x += shift.x + backward.x * g_cameraDistanceOffset;
    eye.y += shift.y + backward.y * g_cameraDistanceOffset;
    eye.z += shift.z + backward.z * g_cameraDistanceOffset;
    target.x += shift.x;
    target.y += shift.y;
    target.z += shift.z;

    // Only replace this frame's verified view matrix. The engine-owned eye and
    // target remain untouched, preventing offsets from accumulating over time.
    BuildLookAtRightHanded(reinterpret_cast<float*>(bytes + 0x10), eye, target, up);
}

static bool EnsureCameraHook() {
    if (g_cameraHookInstalled) return true;
    if (!g_supportedBuild) return false;
    if (MH_CreateHook(reinterpret_cast<void*>(kCameraUpdateFunction),
                      reinterpret_cast<void*>(&HookCameraUpdate),
                      reinterpret_cast<void**>(&g_realCameraUpdate)) != MH_OK)
        return false;
    if (MH_EnableHook(reinterpret_cast<void*>(kCameraUpdateFunction)) != MH_OK) return false;
    g_cameraHookInstalled = true;
    Log("Ghidra-verified gameplay camera hook enabled at 0x0040E63E");
    return true;
}

static void* FindFrontendScreenExact(int screenId);

static bool PrepareOriginalDebugStart() {
    if (!g_originalDebugStartExecutable || g_originalDebugStartPrepared) return false;
    auto managerSlot = reinterpret_cast<void**>(kFrontendManagerPointer);
    if (!IsReadable(managerSlot, sizeof(void*)) || !*managerSlot) return false;
    void* manager = *managerSlot;
    // Frame count alone is not a safe startup boundary: with a warm renderer,
    // 120 frames can elapse before retail has finished constructing its normal
    // front-end registry. Registering Debug Start during that partial state
    // races later initialization and can crash. Retry until either the normal
    // 39-screen table/mode 0x10 or this special executable's stable 15-screen
    // setup table/mode 2 is observable.
    if (!IsReadable(reinterpret_cast<unsigned char*>(manager) + 0x404, sizeof(int)) ||
        *reinterpret_cast<int*>(reinterpret_cast<unsigned char*>(manager) + 0x404) < 15) return false;
    const int screenCount = *reinterpret_cast<int*>(reinterpret_cast<unsigned char*>(manager) + 0x404);
    auto frontendStateSlot = reinterpret_cast<unsigned char**>(0x0069E72C);
    if (!IsReadable(frontendStateSlot, sizeof(void*)) || !*frontendStateSlot ||
        !IsReadable(*frontendStateSlot + 8, sizeof(uint32_t) * 2)) return false;
    const uint32_t frontendCurrent = *reinterpret_cast<uint32_t*>(*frontendStateSlot + 8);
    const uint32_t frontendNext = *reinterpret_cast<uint32_t*>(*frontendStateSlot + 0x0C);
    const bool stableDebugSetup = screenCount >= 15 && frontendCurrent == 2 && frontendNext == 2;
    const bool stableNormalMenu = screenCount >= 39 && frontendCurrent == 0x10 && frontendNext == 0x10;
    if (!stableDebugSetup && !stableNormalMenu) return false;
    // The startup copy of screen 63 is discarded before the user finishes the
    // English FoFDev setup page. Re-register it through the complete retail
    // path (factory + manager entry + initial vtable call), not the open-screen
    // helper, which can only activate an object already present in the table.
    if (!FindFrontendScreenExact(kOriginalDebugStartScreen)) {
        using RegisterFrontendScreenFn = void(__cdecl*)(int);
        reinterpret_cast<RegisterFrontendScreenFn>(kRegisterFrontendScreen)(kOriginalDebugStartScreen);
        if (!FindFrontendScreenExact(kOriginalDebugStartScreen)) return false;
    }

    // Open it through the manager-owned retail path. This records the previous
    // screen on the native stack before preparing/focusing screen 63, allowing
    // its close animation to dispatch the real completion callback.
    const uintptr_t openScreen = kOpenFrontendScreen;
    __asm__ __volatile__(
        "movl %0, %%esi\n\t"
        "pushl $63\n\t"
        "call *%1\n\t"
        :
        : "r"(manager), "r"(openScreen)
        : "eax", "ecx", "edx", "esi", "memory", "cc");
    g_originalDebugStartPrepared = true;
    SetMenuOpen(true);
    Log("Original Debug Start registered, prepared and focused through retail lifecycle");
    return true;
}

static const char* const kDebugStartSidekickNames[] = {
    "Black Cat", "Blade", "Doctor Octopus", "Green Goblin", "New Goblin",
    "Iron Fist", "Lizard", "Prowler", "Rhino", "Sandman", "Scorpion",
    "Silver Sable", "Venom"
};

static void* FindFrontendScreenExact(int screenId) {
    auto managerSlot = reinterpret_cast<unsigned char**>(kFrontendManagerPointer);
    if (!IsReadable(managerSlot, sizeof(void*)) || !*managerSlot) return nullptr;
    auto manager = *managerSlot;
    if (!IsReadable(manager + 0x404, sizeof(int))) return nullptr;
    const int count = *reinterpret_cast<const int*>(manager + 0x404);
    if (count < 0 || count > 128 || !IsReadable(manager + 4, static_cast<size_t>(count) * 8)) return nullptr;
    for (int index = 0; index < count; ++index) {
        auto entry = manager + 4 + index * 8;
        if (*reinterpret_cast<const int*>(entry + 4) == screenId)
            return *reinterpret_cast<void**>(entry);
    }
    return nullptr;
}

static bool CanStartPlaygroundFromDebugStart() {
    return false;
}

static bool StartPlaygroundFromDebugStart() {
    std::snprintf(g_debugStartStatus, sizeof(g_debugStartStatus),
                  "Playground is disabled: world/location initialization is incomplete.");
    Log("Playground request rejected: research paused at loader fault 0x004D97F5");
    return false;
}

static bool IsPlayerSide(void* entity) {
    if (!IsReadable(reinterpret_cast<unsigned char*>(entity) + 0x304)) return false;
    return *(reinterpret_cast<const unsigned char*>(entity) + 0x304) != 0;
}

static void* GetPlayerEntity() {
    auto managerSlot = reinterpret_cast<void**>(kGameManagerPointer);
    if (!IsReadable(managerSlot, sizeof(void*))) return nullptr;
    void* manager = *managerSlot;
    if (!manager) return nullptr;
    auto playerSlot = reinterpret_cast<void**>(reinterpret_cast<unsigned char*>(manager) + 0x12c);
    return IsReadable(playerSlot, sizeof(void*)) ? *playerSlot : nullptr;
}

static bool TriggerMysterioTeleportDodge(const char* source) {
    if (!g_supportedBuild || !g_mysterioKitEnabled) {
        std::snprintf(g_mysterioKitStatus, sizeof(g_mysterioKitStatus),
                      "Teleport rejected: enable the kit on the MYSTERIO KIT page.");
        return false;
    }
    const DWORD now = GetTickCount();
    if (static_cast<LONG>(g_mysterioDodgeReadyAt - now) > 0) {
        std::snprintf(g_mysterioKitStatus, sizeof(g_mysterioKitStatus), "Teleport is cooling down.");
        return false;
    }
    void* player = GetPlayerEntity();
    if (!player || !IsReadable(player, 0x1D4) ||
        *reinterpret_cast<const uintptr_t*>(player) != kCharacterVtable) {
        std::snprintf(g_mysterioKitStatus, sizeof(g_mysterioKitStatus),
                      "Teleport unavailable: no verified player character is active.");
        return false;
    }
    const uintptr_t* vtable = *reinterpret_cast<const uintptr_t**>(player);
    if (!IsReadable(vtable + (0x5CC / sizeof(uintptr_t)), sizeof(uintptr_t)) ||
        !IsReadable(vtable + (0x2F4 / sizeof(uintptr_t)), sizeof(uintptr_t)) ||
        !IsReadable(vtable + (0x1FC / sizeof(uintptr_t)), sizeof(uintptr_t))) {
        std::snprintf(g_mysterioKitStatus, sizeof(g_mysterioKitStatus),
                      "Teleport rejected: character transform methods are unavailable.");
        return false;
    }

    using GetPositionFn = const CameraVector* (__thiscall*)(void*);
    using GetFacingFn = const uint16_t* (__thiscall*)(void*);
    using SetPositionFn = void (__thiscall*)(void*, const CameraVector*, int);
    const CameraVector* position = reinterpret_cast<GetPositionFn>(vtable[0x2F4 / 4])(player);
    const uint16_t* facing = reinterpret_cast<GetFacingFn>(vtable[0x1FC / 4])(player);
    if (!IsReadable(position, sizeof(CameraVector)) || !IsReadable(facing, sizeof(uint16_t))) {
        std::snprintf(g_mysterioKitStatus, sizeof(g_mysterioKitStatus),
                      "Teleport rejected: position or facing is unreadable.");
        return false;
    }

    CameraVector destination = *position;
    constexpr float kTwoPi = 6.28318530717958647692f;
    constexpr float kDodgeDistance = 4.0f;
    const float angle = kTwoPi * static_cast<float>(*facing) / 65536.0f;
    destination.x += std::sin(angle) * kDodgeDistance;
    destination.y += std::cos(angle) * kDodgeDistance;
    if (!std::isfinite(destination.x) || !std::isfinite(destination.y) || !std::isfinite(destination.z)) {
        std::snprintf(g_mysterioKitStatus, sizeof(g_mysterioKitStatus),
                      "Teleport rejected: destination was invalid.");
        return false;
    }

    // V10 character vtable +0x5CC forwards to 0x00459EB5 and synchronizes the
    // character position plus its collision proxy when the second argument is true.
    reinterpret_cast<SetPositionFn>(vtable[0x5CC / 4])(player, &destination, 1);
    g_mysterioDodgeReadyAt = now + 700;
    std::snprintf(g_mysterioKitStatus, sizeof(g_mysterioKitStatus),
                  "Teleport dodge triggered by %s (4.0 world units).", source ? source : "kit");
    Log(g_mysterioKitStatus);
    return true;
}

static int FindMysterioMove(const char* animation) {
    if (!animation || !*animation) return -1;
    for (int index = 0; index < kMysterioMoveCount; ++index)
        if (_stricmp(animation, kMysterioMoves[index].name) == 0) return index;
    return -1;
}

static bool ReadActorAnimation(void* actor, char* name, size_t nameSize, float& clipDuration) {
    if (!actor || !name || nameSize < 2 ||
        !IsReadable(reinterpret_cast<unsigned char*>(actor) + 0x1AC, sizeof(void*))) return false;
    auto controller = *reinterpret_cast<unsigned char**>(reinterpret_cast<unsigned char*>(actor) + 0x1AC);
    if (!controller || !IsReadable(controller + 0x18, sizeof(float)) ||
        !IsReadable(controller + 0x14, sizeof(void*))) return false;
    auto record = *reinterpret_cast<unsigned char**>(controller + 0x14);
    if (!record || !IsReadable(record, 12)) return false;
    const char* source = *reinterpret_cast<const char**>(record);
    if (!source) return false;
    size_t length = 0;
    while (length + 1 < nameSize && IsReadable(source + length, 1) && source[length]) ++length;
    if (!length || !IsReadable(source + length, 1) || source[length] != '\0') return false;
    std::memcpy(name, source, length);
    name[length] = '\0';
    const int frameCount = *reinterpret_cast<const int*>(record + 8);
    const float secondsPerFrame = *reinterpret_cast<const float*>(controller + 0x18);
    clipDuration = frameCount > 0 && std::isfinite(secondsPerFrame) ?
                   (frameCount - 1) * secondsPerFrame : 0.0f;
    if (!std::isfinite(clipDuration) || clipDuration < 0.0f || clipDuration > 120.0f) clipDuration = 0.0f;
    return true;
}

static std::string MysterioActionsPath() {
    char path[MAX_PATH]{};
    GetModuleFileNameA(reinterpret_cast<HMODULE>(&__ImageBase), path, MAX_PATH);
    char* slash = std::strrchr(path, '\\');
    if (slash) *(slash + 1) = '\0';
    return std::string(path) + "FoFDev-mysterio-actions.tsv";
}

static std::string OneLineField(const char* source) {
    std::string result = source ? source : "";
    for (char& value : result)
        if (value == '\t' || value == '\r' || value == '\n') value = ' ';
    return result;
}

static void SaveTaughtMysterioActions() {
    FILE* file = std::fopen(MysterioActionsPath().c_str(), "wb");
    if (!file) return;
    std::fputs("signature\tname\tdescription\n", file);
    for (const auto& action : g_taughtMysterioActions)
        std::fprintf(file, "%s\t%s\t%s\n", OneLineField(action.signature.c_str()).c_str(),
                     OneLineField(action.name.c_str()).c_str(), OneLineField(action.description.c_str()).c_str());
    std::fclose(file);
}

static void LoadTaughtMysterioActions() {
    FILE* file = std::fopen(MysterioActionsPath().c_str(), "rb");
    if (!file) return;
    char line[1400]{};
    bool first = true;
    while (std::fgets(line, sizeof(line), file)) {
        if (first) { first = false; continue; }
        char* signature = line;
        char* name = std::strchr(signature, '\t');
        if (!name) continue;
        *name++ = '\0';
        char* description = std::strchr(name, '\t');
        if (!description) continue;
        *description++ = '\0';
        description[std::strcspn(description, "\r\n")] = '\0';
        if (*signature && *name) g_taughtMysterioActions.push_back({name, description, signature, 0});
    }
    std::fclose(file);
}

static std::string CurrentActionFingerprint() {
    std::string animation;
    for (const auto& actor : g_actorAnimations)
        if (actor.actor && actor.name[0]) { animation = actor.name; break; }
    std::vector<std::string> names;
    const DWORD now = GetTickCount();
    for (const auto& effect : g_liveEffects)
        // Action recognition needs newly emitted effects, not long-lived arena hazards.
        // The LIVE EFFECTS panel intentionally continues to use each effect's full lifetime.
        if (static_cast<DWORD>(now - effect.lastObservedAt) <= 3000)
            names.emplace_back(effect.path);
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    std::string fingerprint = "animation=" + (animation.empty() ? std::string("<none>") : animation) + ";effects=";
    if (names.empty()) fingerprint += "<none>";
    else for (size_t index = 0; index < names.size(); ++index) {
        if (index) fingerprint += "+";
        fingerprint += names[index];
    }
    return fingerprint;
}

static bool TaughtSignatureMatches(const std::string& signature, const std::string& fingerprint) {
    constexpr const char* requiredEffectsPrefix = "requires-effects=";
    if (signature.rfind(requiredEffectsPrefix, 0) != 0) return signature == fingerprint;
    size_t cursor = std::strlen(requiredEffectsPrefix);
    while (cursor < signature.size()) {
        const size_t separator = signature.find('+', cursor);
        const std::string required = signature.substr(cursor, separator == std::string::npos ?
                                                       std::string::npos : separator - cursor);
        if (required.empty() || fingerprint.find(required) == std::string::npos) return false;
        if (separator == std::string::npos) break;
        cursor = separator + 1;
    }
    return true;
}

static void UpdateTaughtActionRecognition() {
    const std::string fingerprint = CurrentActionFingerprint();
    std::strncpy(g_currentActionSignature, fingerprint.c_str(), sizeof(g_currentActionSignature) - 1);
    const bool hasRetailAction = fingerprint.find("effects=<none>") == std::string::npos;
    const bool hasNamedMove = fingerprint.find("animation=attack_") != std::string::npos ||
                              fingerprint.find("animation=appear") != std::string::npos ||
                              fingerprint.find("animation=disappear") != std::string::npos;
    if (hasRetailAction || hasNamedMove) {
        std::strncpy(g_teachableActionSignature, fingerprint.c_str(), sizeof(g_teachableActionSignature) - 1);
        g_teachableActionSeenAt = GetTickCount();
    }
    if (fingerprint == g_lastRecognizedSignature) return;
    int nextActiveTaughtAction = -1;
    for (size_t index = 0; index < g_taughtMysterioActions.size(); ++index) {
        if (TaughtSignatureMatches(g_taughtMysterioActions[index].signature, fingerprint)) {
            nextActiveTaughtAction = static_cast<int>(index);
            break;
        }
    }
    if (nextActiveTaughtAction != g_activeTaughtAction) {
        if (g_activeTaughtAction >= 0 &&
            g_activeTaughtAction < static_cast<int>(g_taughtMysterioActions.size()) &&
            g_mysterioAutoCapture) {
            auto& taught = g_taughtMysterioActions[g_activeTaughtAction];
            fofprobe::RecordMarker(fofprobe::Marker::End);
            fofprobe::SaveObserverNote(taught.name.c_str(), "Learned action signature", taught.description.c_str());
            ++taught.recognizedCount;
            const int move = FindMysterioMove(taught.name.c_str());
            if (move >= 0) {
                ++g_mysterioCaptureCount[move];
                g_mysterioMove = move;
                if (g_menuPage == kMysterioResearchPage) g_selectedMenuItem = move;
            }
        }
        g_activeTaughtAction = nextActiveTaughtAction;
        if (g_activeTaughtAction >= 0) {
            g_selectedTaughtAction = g_activeTaughtAction;
            if (g_mysterioAutoCapture) fofprobe::RecordMarker(fofprobe::Marker::Baseline);
        }
    }
    g_lastRecognizedSignature = fingerprint;
}

static bool TeachCurrentMysterioAction() {
    if (!g_teachActionName[0] || !g_teachActionDescription[0] ||
        !g_teachableActionSeenAt || static_cast<LONG>(GetTickCount() - g_teachableActionSeenAt) > 30000) return false;
    const std::string signature = g_teachableActionSignature;
    auto found = std::find_if(g_taughtMysterioActions.begin(), g_taughtMysterioActions.end(),
        [&signature](const TaughtMysterioAction& item) { return item.signature == signature; });
    if (found == g_taughtMysterioActions.end()) {
        g_taughtMysterioActions.push_back({OneLineField(g_teachActionName),
                                           OneLineField(g_teachActionDescription), signature, 0});
        g_selectedTaughtAction = static_cast<int>(g_taughtMysterioActions.size()) - 1;
    } else {
        found->name = OneLineField(g_teachActionName);
        found->description = OneLineField(g_teachActionDescription);
        g_selectedTaughtAction = static_cast<int>(found - g_taughtMysterioActions.begin());
    }
    SaveTaughtMysterioActions();
    return true;
}

static void FinishAnimationTransition(int slot, ActorAnimationState& state, DWORD now) {
    if (!state.name[0]) return;
    AnimationTransitionRecord record{};
    record.slot = slot;
    std::strncpy(record.name, state.name, sizeof(record.name) - 1);
    record.observedSeconds = (now - state.startedAt) / 1000.0f;
    record.clipDuration = state.clipDuration;
    g_animationTransitions.push_back(record);
    if (g_animationTransitions.size() > 32) g_animationTransitions.erase(g_animationTransitions.begin());

    const int move = FindMysterioMove(state.name);
    if (move >= 0 && g_mysterioAutoCapture) {
        fofprobe::RecordMarker(fofprobe::Marker::End);
        fofprobe::SaveObserverNote(kMysterioMoves[move].name, kMysterioMoves[move].question,
                                  "Automatic animation capture; observer description pending.");
        ++g_mysterioCaptureCount[move];
        g_mysterioMove = move;
        if (g_menuPage == kMysterioResearchPage) g_selectedMenuItem = move;
    }
}

static void UpdateMysterioAnimationTracker() {
    if (!g_supportedBuild) return;
    const DWORD now = GetTickCount();
    if (static_cast<LONG>(g_nextAnimationScan - now) > 0) return;
    g_nextAnimationScan = now + 50;
    auto managerSlot = reinterpret_cast<void**>(kGameManagerPointer);
    auto manager = IsReadable(managerSlot, sizeof(void*)) && *managerSlot ?
                   reinterpret_cast<unsigned char*>(*managerSlot) : nullptr;
    if (!manager) return;

    const int count = std::min(ActorPoolObjectCount(), static_cast<int>(sizeof(g_actorAnimations) / sizeof(g_actorAnimations[0])));
    for (int slot = 0; slot < count; ++slot) {
        void* actor = GetActorObjectForSlot(manager, slot);
        ActorAnimationState& state = g_actorAnimations[slot];
        const bool valid = actor && IsReadable(actor, 0x1B0) &&
                           *reinterpret_cast<const uintptr_t*>(actor) == kCharacterVtable &&
                           !IsPlayerSide(actor);
        char animation[96]{};
        float clipDuration = 0.0f;
        if (!valid || !ReadActorAnimation(actor, animation, sizeof(animation), clipDuration)) {
            if (state.actor) FinishAnimationTransition(slot, state, now);
            state = {};
            continue;
        }
        if (state.actor != actor || std::strcmp(state.name, animation) != 0) {
            if (state.actor) FinishAnimationTransition(slot, state, now);
            state = {};
            state.actor = actor;
            std::strncpy(state.name, animation, sizeof(state.name) - 1);
            state.startedAt = now;
            state.clipDuration = clipDuration;
            const int move = FindMysterioMove(animation);
            if (move >= 0 && g_mysterioAutoCapture)
                fofprobe::RecordMarker(fofprobe::Marker::Baseline);
        }
    }
    UpdateTaughtActionRecognition();
}

static const char* GetCharacterName(uint32_t characterId) {
    if (characterId >= kCharacterNameCount) return "Unknown";
    auto nameSlot = reinterpret_cast<const char* const*>(
        kCharacterNameTable + characterId * sizeof(const char*));
    if (!IsReadable(nameSlot, sizeof(const char*)) || !*nameSlot) return "Unknown";
    const char* name = *nameSlot;
    for (size_t index = 0; index < 96; ++index) {
        if (!IsReadable(name + index, 1)) return "Unknown";
        if (name[index] == '\0') return index ? name : "Unknown";
    }
    return "Unknown";
}

static void* GetLoadedCharacterResource(int slot, uint32_t* characterId = nullptr) {
    if (slot < 0 || slot >= kCharacterResourceSlotCount) return nullptr;
    auto entry = reinterpret_cast<unsigned char*>(
        kCharacterResourceRegistry + slot * kCharacterResourceSlotSize);
    if (!IsReadable(entry + 0x50, sizeof(void*))) return nullptr;
    void* resource = *reinterpret_cast<void**>(entry + 0x50);
    if (!resource || !IsReadable(reinterpret_cast<unsigned char*>(resource) + 0x90, sizeof(uint32_t)))
        return nullptr;
    if (characterId)
        *characterId = *reinterpret_cast<const uint32_t*>(reinterpret_cast<unsigned char*>(resource) + 0x90);
    return resource;
}

struct NativeActorHandle {
    uint32_t first;
    void* actor;
    uint32_t third;
};

static bool IsTrackedSpawnAlive(const TrackedSpawn& tracked) {
    if (!tracked.actor || !IsReadable(tracked.actor, 0x3A0)) return false;
    if (*reinterpret_cast<const uintptr_t*>(tracked.actor) != kCharacterVtable) return false;
    const float health = *reinterpret_cast<const float*>(
        reinterpret_cast<const unsigned char*>(tracked.actor) + 0x398);
    return std::isfinite(health) && health > 0.0f;
}

static void PruneTrackedSpawns() {
    for (size_t index = 0; index < g_trackedSpawns.size();) {
        if (IsTrackedSpawnAlive(g_trackedSpawns[index])) {
            ++index;
            continue;
        }
        g_trackedSpawns.erase(g_trackedSpawns.begin() + index);
        if (g_selectedTrackedSpawn == static_cast<int>(index)) g_selectedTrackedSpawn = -1;
        else if (g_selectedTrackedSpawn > static_cast<int>(index)) --g_selectedTrackedSpawn;
    }
}

static bool SpawnOneSelectedResource(int placementIndex) {
    if (!g_supportedBuild || g_trackedSpawns.size() >= static_cast<size_t>(ActorDebugSpawnLimit())) return false;

    uint32_t characterId = 0;
    void* resource = GetLoadedCharacterResource(g_selectedResourceSlot, &characterId);
    void* player = GetPlayerEntity();
    auto managerSlot = reinterpret_cast<void**>(kGameManagerPointer);
    if (!resource || !player || !IsReadable(player, sizeof(void*)) ||
        !IsReadable(managerSlot, sizeof(void*)) || !*managerSlot) {
        std::snprintf(g_spawnStatus, sizeof(g_spawnStatus), "Spawn unavailable: resource, player, or world is missing.");
        return false;
    }

    const uintptr_t* playerVtable = *reinterpret_cast<const uintptr_t**>(player);
    if (!IsReadable(playerVtable + (0x2F4 / sizeof(uintptr_t)), sizeof(uintptr_t))) return false;
    using GetPositionFn = const CameraVector* (__thiscall*)(void*);
    const CameraVector* playerPosition = reinterpret_cast<GetPositionFn>(playerVtable[0x2F4 / 4])(player);
    if (!IsReadable(playerPosition, sizeof(CameraVector))) return false;
    CameraVector position = *playerPosition;
    constexpr float kPi = 3.14159265358979323846f;
    const int place = static_cast<int>(g_trackedSpawns.size()) + placementIndex;
    const float angle = (2.0f * kPi * static_cast<float>(place % 8)) / 8.0f;
    const float radius = 2.5f + 1.5f * static_cast<float>(place / 8);
    position.x += std::cos(angle) * radius;
    position.y += std::sin(angle) * radius;

    NativeActorHandle handle{};
    void* manager = *managerSlot;
    const uintptr_t createFunction = kCreateActorFromResource;
    asm volatile(
        "pushl $0\n\t"
        "pushl %[position]\n\t"
        "pushl %[handle]\n\t"
        "movl %[resource], %%eax\n\t"
        "movl %[manager], %%ecx\n\t"
        "call *%[function]\n\t"
        :
        : [position] "r"(&position), [handle] "r"(&handle),
          [resource] "m"(resource), [manager] "m"(manager), [function] "m"(createFunction)
        : "eax", "ecx", "edx", "memory", "cc");

    void* actor = handle.actor;
    if (!actor || !IsReadable(actor, sizeof(void*)) ||
        *reinterpret_cast<const uintptr_t*>(actor) != kCharacterVtable) {
        std::snprintf(g_spawnStatus, sizeof(g_spawnStatus), "Native creation rejected character ID %u.", characterId);
        return false;
    }

    const uintptr_t* vtable = *reinterpret_cast<const uintptr_t**>(actor);
    using ActorIntFn = void (__thiscall*)(void*, int);
    reinterpret_cast<ActorIntFn>(vtable[0x5BC / 4])(actor, -1);
    reinterpret_cast<ActorIntFn>(vtable[0x0C8 / 4])(actor, 1);
    g_trackedSpawns.push_back({actor, characterId});
    std::snprintf(g_spawnStatus, sizeof(g_spawnStatus), "Spawned %s (ID %u) at %p.",
                  GetCharacterName(characterId), characterId, actor);
    char diagnostic[192]{};
    std::snprintf(diagnostic, sizeof(diagnostic),
                  "Controlled spawn: character ID %u actor=%p resource-slot=%d",
                  characterId, actor, g_selectedResourceSlot);
    Log(diagnostic);
    return true;
}

static int SpawnSelectedResources() {
    PruneTrackedSpawns();
    const int available = ActorDebugSpawnLimit() - static_cast<int>(g_trackedSpawns.size());
    const int requested = std::max(1, std::min(g_spawnQuantity, available));
    int created = 0;
    for (int index = 0; index < requested; ++index) {
        if (!SpawnOneSelectedResource(index)) break;
        ++created;
    }
    std::snprintf(g_spawnStatus, sizeof(g_spawnStatus), "Spawned %d actor(s); %u tracked.",
                  created, static_cast<unsigned>(g_trackedSpawns.size()));
    return created;
}

static bool DispatchTrackedSpawnDeath(const TrackedSpawn& tracked) {
    if (!IsTrackedSpawnAlive(tracked) || !g_realDamage) return false;
    void* actor = tracked.actor;
    void* player = GetPlayerEntity();
    const float health = *reinterpret_cast<const float*>(reinterpret_cast<unsigned char*>(actor) + 0x398);
    const bool dispatched = g_realDamage(actor, health + 100000.0f, player, 0);
    char diagnostic[160]{};
    std::snprintf(diagnostic, sizeof(diagnostic),
                  "Controlled spawn cleanup: actor=%p native-damage-dispatched=%d",
                  actor, dispatched ? 1 : 0);
    Log(diagnostic);
    return dispatched;
}

static bool RemoveSelectedTrackedSpawn() {
    PruneTrackedSpawns();
    if (g_selectedTrackedSpawn < 0 || g_selectedTrackedSpawn >= static_cast<int>(g_trackedSpawns.size())) return false;
    const int selected = g_selectedTrackedSpawn;
    const bool dispatched = DispatchTrackedSpawnDeath(g_trackedSpawns[selected]);
    g_trackedSpawns.erase(g_trackedSpawns.begin() + selected);
    g_selectedTrackedSpawn = -1;
    std::snprintf(g_spawnStatus, sizeof(g_spawnStatus),
                  dispatched ? "Selected actor sent through native death cleanup." : "Native death dispatcher rejected cleanup.");
    return dispatched;
}

static int RemoveAllTrackedSpawns() {
    PruneTrackedSpawns();
    int dispatched = 0;
    for (const TrackedSpawn& tracked : g_trackedSpawns)
        if (DispatchTrackedSpawnDeath(tracked)) ++dispatched;
    g_trackedSpawns.clear();
    g_selectedTrackedSpawn = -1;
    std::snprintf(g_spawnStatus, sizeof(g_spawnStatus), "Sent %d actor(s) through native death cleanup.", dispatched);
    return dispatched;
}

static int KillCurrentEncounterEnemies() {
    if (!g_realDamage) return 0;
    auto managerSlot = reinterpret_cast<void**>(kGameManagerPointer);
    if (!IsReadable(managerSlot, sizeof(void*)) || !*managerSlot) return 0;
    auto manager = reinterpret_cast<unsigned char*>(*managerSlot);
    void* player = GetPlayerEntity();
    if (!player || !IsPlayerSide(player)) return 0;
    int dispatched = 0;
    for (int slot = 0; slot < ActorPoolObjectCount(); ++slot) {
        void* entity = GetActorObjectForSlot(manager, slot);
        if (!entity || entity == player || !IsReadable(entity, 0x39C)) continue;
        const uintptr_t vtable = *reinterpret_cast<const uintptr_t*>(entity);
        if (vtable != kCharacterVtable || IsPlayerSide(entity)) continue;
        const float health = *reinterpret_cast<const float*>(reinterpret_cast<unsigned char*>(entity) + 0x398);
        if (!(health > 0.0f && health < 100000000.0f)) continue;
        // Use the native damage/death dispatcher so encounter scripts receive normal deaths.
        g_realDamage(entity, health + 100000.0f, player, 0);
        ++dispatched;
    }
    return dispatched;
}

static bool ExitCurrentInEngineSequence() {
    auto stateSlot = reinterpret_cast<void**>(kGameplayStatePointer);
    if (!IsReadable(stateSlot, sizeof(void*)) || !*stateSlot) return false;
    auto state = reinterpret_cast<unsigned char*>(*stateSlot);
    if (!IsReadable(state + 0x2C, sizeof(uint32_t))) return false;
    // Two marked natural cutscene traces entered mode 6 through 0x004E3B7A.
    // The paired parameterless wrapper at 0x004E3BB7 performs the full native
    // exit/actor notification/presentation restore/cleanup sequence.
    if (*reinterpret_cast<const uint32_t*>(state + 0x2C) != 6) return false;
    reinterpret_cast<ExitInEngineSequenceFn>(kExitInEngineSequence)();
    return *reinterpret_cast<const uint32_t*>(state + 0x2C) == 0;
}

static uint32_t CurrentGameplayMode() {
    auto stateSlot = reinterpret_cast<void**>(kGameplayStatePointer);
    if (!IsReadable(stateSlot, sizeof(void*)) || !*stateSlot) return UINT32_MAX;
    auto state = reinterpret_cast<unsigned char*>(*stateSlot);
    if (!IsReadable(state + 0x2C, sizeof(uint32_t))) return UINT32_MAX;
    return *reinterpret_cast<const uint32_t*>(state + 0x2C);
}

static void* GetGameplayState() {
    auto stateSlot = reinterpret_cast<void**>(kGameplayStatePointer);
    return IsReadable(stateSlot, sizeof(void*)) ? *stateSlot : nullptr;
}

static bool EnterMenuPause() {
    void* state = GetGameplayState();
    if (!g_supportedBuild || !state || CurrentGameplayMode() != 0) return false;
    const uintptr_t function = kEnterNativePause;
    // Retail custom convention: gameplay state in EAX, one byte flag on the
    // stack, callee RET 4. Flag 0 avoids the unrelated auxiliary pause action.
    asm volatile(
        "movl %[state], %%eax\n\t"
        "pushl $0\n\t"
        "call *%[function]"
        :
        : [state] "r"(state), [function] "r"(function)
        : "eax", "ecx", "edx", "memory", "cc");
    return CurrentGameplayMode() == 1;
}

static bool ResumeMenuPause() {
    void* state = GetGameplayState();
    if (!g_supportedBuild || !state || CurrentGameplayMode() != 1) return false;
    const uintptr_t function = kResumeNativePause;
    // Retail custom convention: gameplay state in ESI, one byte flag on the
    // stack, callee RET 4. It restores state+0x30 instead of forcing mode 0.
    asm volatile(
        "movl %[state], %%esi\n\t"
        "pushl $0\n\t"
        "call *%[function]"
        :
        : [state] "r"(state), [function] "r"(function)
        : "eax", "ecx", "edx", "esi", "memory", "cc");
    return CurrentGameplayMode() != 1;
}

static void AcquireMenuPause() {
    g_pauseTransitionSucceeded = false;
    if (!g_pauseWhenMenuOpen || !g_menuOpen || g_menuOwnsPause) return;
    const uint32_t mode = CurrentGameplayMode();
    if (mode == 1) {
        Log("Menu opened while game was already paused; pause ownership preserved externally");
        return;
    }
    if (mode != 0) {
        Log("Pause-on-open deferred: gameplay is loading, transitioning, or in an engine sequence");
        return;
    }
    g_pauseTransitionSucceeded = EnterMenuPause();
    g_menuOwnsPause = g_pauseTransitionSucceeded;
    Log(g_menuOwnsPause ? "FoFDev acquired native pause ownership" : "FoFDev native pause request failed");
}

static void ReleaseMenuPause() {
    if (!g_menuOwnsPause) return;
    const bool resumed = CurrentGameplayMode() == 1 && ResumeMenuPause();
    g_menuOwnsPause = false;
    g_pauseTransitionSucceeded = resumed;
    Log(resumed ? "FoFDev released native pause ownership" :
                  "FoFDev pause ownership cleared without resume because engine state changed");
}

static void SetMenuOpen(bool open) {
    if (g_menuOpen == open) return;
    if (!open) ReleaseMenuPause();
    g_menuOpen = open;
    if (ImGui::GetCurrentContext()) ImGui::GetIO().MouseDrawCursor = open;
    if (!open) SetCursor(nullptr);
    // Debug Start is itself an initialization lifecycle. Pausing it here keeps
    // world-state creation from reaching the point where the selected level can
    // be accepted, so its English setup overlay must never acquire gameplay pause.
    if (open && !g_originalDebugStartExecutable) AcquireMenuPause();
}

static void SetPauseWhenMenuOpen(bool enabled) {
    if (g_pauseWhenMenuOpen == enabled) return;
    if (!enabled) ReleaseMenuPause();
    g_pauseWhenMenuOpen = enabled;
    WriteSetting(kPauseOnMenuValue, enabled ? 1u : 0u);
    Log(enabled ? "Pause game when debug menu is open enabled" :
                  "Pause game when debug menu is open disabled");
    if (enabled) AcquireMenuPause();
}

static void SetOverShoulderCamera(bool enabled) {
    g_overShoulderCamera = enabled && EnsureCameraHook();
    WriteSetting(kOverShoulderCameraValue, g_overShoulderCamera ? 1u : 0u);
    Log(g_overShoulderCamera ? "Over-the-shoulder camera enabled" : "Over-the-shoulder camera disabled");
}

static void PersistCameraOffsets() {
    WriteFloatSetting(kCameraShoulderOffsetValue, g_cameraShoulderOffset);
    WriteFloatSetting(kCameraHeightOffsetValue, g_cameraHeightOffset);
    WriteFloatSetting(kCameraDistanceOffsetValue, g_cameraDistanceOffset);
}

static bool HasProgressionDestination(int targetKind) {
    if (!g_supportedBuild || (targetKind != 1 && targetKind != 2)) return false;
    auto worldStateSlot = reinterpret_cast<void**>(kWorldStatePointer);
    if (!IsReadable(worldStateSlot, sizeof(void*)) || !*worldStateSlot) return false;
    auto worldState = reinterpret_cast<unsigned char*>(*worldStateSlot);
    if (!IsReadable(worldState + 0x18, sizeof(void*))) return false;
    auto world = *reinterpret_cast<unsigned char**>(worldState + 0x18);
    if (!world) return false;
    const size_t targetOffset = targetKind == 1 ? 0x14 : 0x10;
    return IsReadable(world + targetOffset, sizeof(void*)) &&
           *reinterpret_cast<void**>(world + targetOffset) != nullptr;
}

static bool CanLoadProgressionTarget(int targetKind) {
    const uint32_t mode = CurrentGameplayMode();
    auto managerSlot = reinterpret_cast<void**>(kGameManagerPointer);
    return HasProgressionDestination(targetKind) && (mode == 0 || mode == 1) &&
           IsReadable(managerSlot, sizeof(void*)) && *managerSlot != nullptr;
}

static bool SelectProgressionTarget(int targetKind) {
    auto worldStateSlot = reinterpret_cast<unsigned char**>(kWorldStatePointer);
    if (!IsReadable(worldStateSlot, sizeof(void*)) || !*worldStateSlot) return false;
    auto worldState = *worldStateSlot;
    if (!IsReadable(worldState + 0x18, sizeof(void*)) || !IsReadable(worldState + 0x1C, sizeof(void*))) return false;
    auto world = *reinterpret_cast<unsigned char**>(worldState + 0x18);
    if (!world) return false;
    const size_t targetOffset = targetKind == 1 ? 0x14 : 0x10;
    if (!IsReadable(world + targetOffset, sizeof(void*))) return false;
    void* expectedTarget = *reinterpret_cast<void**>(world + targetOffset);
    if (!expectedTarget) return false;

    // Retail script opcodes call 0x004DA986 first. It writes the selected
    // destination to worldState+0x1C and emits LoadNextLevel/LoadNextBossLevel.
    // The full transition below assumes that selection has already happened.
    const uintptr_t function = kSelectProgressionTarget;
    register int selector asm("edx") = targetKind;
    asm volatile(
        "call *%[function]"
        : "+d"(selector)
        : [function] "r"(function)
        : "eax", "ecx", "memory", "cc");
    auto selectedTargetSlot = reinterpret_cast<void**>(worldState + 0x1C);
    if (*selectedTargetSlot != expectedTarget) return false;

    // All other worlds keep the retail boss destination.  The final Nepal
    // route is the one exception: its boss link points at 4_Level/1_Area,
    // while the Mysterio encounter itself is 4_Level/3_Area.
    if (targetKind == 2 &&
        expectedTarget == reinterpret_cast<void*>(kMysterioBossApproachDestination)) {
        *selectedTargetSlot = reinterpret_cast<void*>(kMysterioBossFightDestination);
        return *selectedTargetSlot == reinterpret_cast<void*>(kMysterioBossFightDestination);
    }
    return true;
}

static bool StartSelectedDestinationTransition(void* gameplayState, int targetKind) {
    auto worldStateSlot = reinterpret_cast<unsigned char**>(kWorldStatePointer);
    if (!gameplayState || !IsReadable(worldStateSlot, sizeof(void*)) || !*worldStateSlot) return false;
    auto worldState = *worldStateSlot;
    if (!IsReadable(worldState + 0x14, sizeof(uint32_t))) return false;
    const size_t activeWorldOffset = *reinterpret_cast<const uint32_t*>(worldState + 0x14) == 0 ? 0x08 : 0x04;
    if (!IsReadable(worldState + activeWorldOffset, sizeof(void*))) return false;
    if (*reinterpret_cast<void**>(worldState + activeWorldOffset) == nullptr) {
        auto transitionOverride = reinterpret_cast<uint32_t*>(kTransitionOverride);
        if (!IsReadable(transitionOverride, sizeof(uint32_t))) return false;
        DWORD oldProtect = 0;
        if (!VirtualProtect(transitionOverride, sizeof(uint32_t), PAGE_READWRITE, &oldProtect)) return false;
        *transitionOverride = 1;
        VirtualProtect(transitionOverride, sizeof(uint32_t), oldProtect, &oldProtect);
    }
    const uintptr_t function = kStartLevelTransition;
    // The retail routine uses a custom convention: gameplay state in EAX and
    // the destination selector on the stack. It returns with RET 4.
    asm volatile(
        "pushl %[kind]\n\t"
        "call *%[function]"
        :
        : "a"(gameplayState), [kind] "r"(targetKind), [function] "r"(function)
        : "ecx", "edx", "memory", "cc");
    return CurrentGameplayMode() == 2;
}

static bool StartProgressionTransition(int targetKind) {
    if (!CanLoadProgressionTarget(targetKind)) return false;
    auto stateSlot = reinterpret_cast<void**>(kGameplayStatePointer);
    void* gameplayState = *stateSlot;
    if (CurrentGameplayMode() == 1) {
        reinterpret_cast<SetGameplayModeFn>(kSetGameplayMode)(gameplayState, 0);
        if (CurrentGameplayMode() != 0) return false;
    }
    if (!SelectProgressionTarget(targetKind)) return false;
    return StartSelectedDestinationTransition(gameplayState, targetKind);
}

static bool ContainsInsensitive(const char* text, const char* needle) {
    if (!text || !needle || !*needle) return false;
    for (; *text; ++text) {
        const char* left = text;
        const char* right = needle;
        while (*left && *right && std::tolower(static_cast<unsigned char>(*left)) ==
                                  std::tolower(static_cast<unsigned char>(*right))) {
            ++left;
            ++right;
        }
        if (!*right) return true;
    }
    return false;
}

static void InitializeSDL() {
    if (g_sdlInitialized) return;
    g_sdlInitialized = true;
    g_sdlModule = GetModuleHandleA("SDL2.dll");
    if (!g_sdlModule) {
        g_sdlModule = LoadLibraryA("SDL2.dll");
        g_sdlOwnModule = g_sdlModule != nullptr;
    }
    if (!g_sdlModule) return;
    g_sdlInitSubSystem = reinterpret_cast<SDLInitSubSystemFn>(GetProcAddress(g_sdlModule, "SDL_InitSubSystem"));
    g_sdlNumJoysticks = reinterpret_cast<SDLNumJoysticksFn>(GetProcAddress(g_sdlModule, "SDL_NumJoysticks"));
    g_sdlIsGameController = reinterpret_cast<SDLIsGameControllerFn>(GetProcAddress(g_sdlModule, "SDL_IsGameController"));
    g_sdlOpenGameController = reinterpret_cast<SDLOpenGameControllerFn>(GetProcAddress(g_sdlModule, "SDL_GameControllerOpen"));
    g_sdlCloseGameController = reinterpret_cast<SDLCloseGameControllerFn>(GetProcAddress(g_sdlModule, "SDL_GameControllerClose"));
    g_sdlGameControllerAttached = reinterpret_cast<SDLGameControllerAttachedFn>(GetProcAddress(g_sdlModule, "SDL_GameControllerGetAttached"));
    g_sdlGameControllerButton = reinterpret_cast<SDLGameControllerButtonFn>(GetProcAddress(g_sdlModule, "SDL_GameControllerGetButton"));
    g_sdlGameControllerName = reinterpret_cast<SDLGameControllerNameFn>(GetProcAddress(g_sdlModule, "SDL_GameControllerName"));
    g_sdlGameControllerUpdate = reinterpret_cast<SDLGameControllerUpdateFn>(GetProcAddress(g_sdlModule, "SDL_GameControllerUpdate"));
    if (!g_sdlInitSubSystem || !g_sdlNumJoysticks || !g_sdlIsGameController ||
        !g_sdlOpenGameController || !g_sdlCloseGameController ||
        !g_sdlGameControllerAttached || !g_sdlGameControllerButton) {
        Log("SDL2 found but GameController API is incomplete; using native fallbacks");
        return;
    }
    constexpr uint32_t SDL_INIT_GAMECONTROLLER = 0x00002000u;
    if (g_sdlInitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        Log("SDL2 GameController initialization failed; using native fallbacks");
        return;
    }
    Log("SDL2 GameController input initialized");
}

static bool PollSDLController(ControllerState& result) {
    InitializeSDL();
    if (!g_sdlModule || !g_sdlGameControllerButton) return false;
    if (g_sdlGameControllerUpdate) g_sdlGameControllerUpdate();
    if (g_sdlController && !g_sdlGameControllerAttached(g_sdlController)) {
        g_sdlCloseGameController(g_sdlController);
        g_sdlController = nullptr;
    }
    if (!g_sdlController) {
        const int count = g_sdlNumJoysticks();
        for (int index = 0; index < count; ++index) {
            if (!g_sdlIsGameController(index)) continue;
            g_sdlController = g_sdlOpenGameController(index);
            if (g_sdlController) break;
        }
    }
    if (!g_sdlController) return false;
    // SDL_GameControllerButton: A/B/X, Start, shoulders, then D-pad.
    result.connected = true;
    result.cross = g_sdlGameControllerButton(g_sdlController, 0) != 0;
    result.circle = g_sdlGameControllerButton(g_sdlController, 1) != 0;
    result.square = g_sdlGameControllerButton(g_sdlController, 2) != 0;
    result.options = g_sdlGameControllerButton(g_sdlController, 6) != 0;
    result.pagePrevious = g_sdlGameControllerButton(g_sdlController, 9) != 0;
    result.pageNext = g_sdlGameControllerButton(g_sdlController, 10) != 0;
    result.up = g_sdlGameControllerButton(g_sdlController, 11) != 0;
    result.down = g_sdlGameControllerButton(g_sdlController, 12) != 0;
    result.left = g_sdlGameControllerButton(g_sdlController, 13) != 0;
    result.right = g_sdlGameControllerButton(g_sdlController, 14) != 0;
    const char* name = g_sdlGameControllerName ? g_sdlGameControllerName(g_sdlController) : nullptr;
    std::snprintf(g_controllerName, sizeof(g_controllerName), "SDL2: %.48s", name ? name : "GAME CONTROLLER");
    return true;
}

static void InitializeXInput() {
    if (g_xinputModule) return;
    const char* libraries[] = {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"};
    for (const char* library : libraries) {
        HMODULE module = LoadLibraryA(library);
        if (!module) continue;
        auto function = reinterpret_cast<XInputGetStateFn>(GetProcAddress(module, "XInputGetState"));
        if (function) {
            g_xinputModule = module;
            g_xinputGetState = function;
            return;
        }
        FreeLibrary(module);
    }
}

static void ScanNativeControllers() {
    g_nativeControllerId = UINT_MAX;
    g_genericControllerId = UINT_MAX;
    const UINT count = joyGetNumDevs();
    for (UINT id = 0; id < count; ++id) {
        JOYCAPSA caps{};
        JOYINFOEX state{};
        state.dwSize = sizeof(state);
        state.dwFlags = JOY_RETURNBUTTONS | JOY_RETURNPOV;
        if (joyGetDevCapsA(id, &caps, sizeof(caps)) != JOYERR_NOERROR ||
            joyGetPosEx(id, &state) != JOYERR_NOERROR) continue;
        if (g_genericControllerId == UINT_MAX) g_genericControllerId = id;
        const bool sony = caps.wMid == 0x054C || ContainsInsensitive(caps.szPname, "DualSense") ||
                          ContainsInsensitive(caps.szPname, "Wireless Controller");
        if (sony) {
            g_nativeControllerId = id;
            break;
        }
    }
}

static bool PollWinMmController(UINT id, ControllerState& result, bool dualSense) {
    if (id == UINT_MAX) return false;
    JOYINFOEX state{};
    state.dwSize = sizeof(state);
    state.dwFlags = JOY_RETURNBUTTONS | JOY_RETURNPOV;
    if (joyGetPosEx(id, &state) != JOYERR_NOERROR) return false;
    result.connected = true;
    // Native DualSense/DirectInput ordering: Square, Cross, Circle, Triangle,
    // L1, R1, L2, R2, Create, Options, L3, R3, PS, Touchpad.
    result.cross = (state.dwButtons & (1u << 1)) != 0;
    result.circle = (state.dwButtons & (1u << 2)) != 0;
    result.square = (state.dwButtons & (1u << 0)) != 0;
    result.options = (state.dwButtons & (1u << 9)) != 0;
    result.pagePrevious = (state.dwButtons & (1u << 4)) != 0;
    result.pageNext = (state.dwButtons & (1u << 5)) != 0;
    result.up = state.dwPOV == JOY_POVFORWARD || state.dwPOV == 4500 || state.dwPOV == 31500;
    result.down = state.dwPOV == JOY_POVBACKWARD || state.dwPOV == 13500 || state.dwPOV == 22500;
    result.left = state.dwPOV == JOY_POVLEFT || state.dwPOV == 22500 || state.dwPOV == 31500;
    result.right = state.dwPOV == JOY_POVRIGHT || state.dwPOV == 4500 || state.dwPOV == 13500;
    std::strcpy(g_controllerName, dualSense ? "DUALSENSE NATIVE" : "DIRECTINPUT CONTROLLER");
    return true;
}

static bool PollXInputController(ControllerState& result) {
    InitializeXInput();
    if (!g_xinputGetState) return false;
    for (DWORD id = 0; id < XUSER_MAX_COUNT; ++id) {
        XINPUT_STATE state{};
        if (g_xinputGetState(id, &state) != ERROR_SUCCESS) continue;
        const WORD buttons = state.Gamepad.wButtons;
        result.connected = true;
        result.options = (buttons & XINPUT_GAMEPAD_START) != 0;
        result.cross = (buttons & XINPUT_GAMEPAD_A) != 0;
        result.circle = (buttons & XINPUT_GAMEPAD_B) != 0;
        result.square = (buttons & XINPUT_GAMEPAD_X) != 0;
        result.pagePrevious = (buttons & XINPUT_GAMEPAD_LEFT_SHOULDER) != 0;
        result.pageNext = (buttons & XINPUT_GAMEPAD_RIGHT_SHOULDER) != 0;
        result.up = (buttons & XINPUT_GAMEPAD_DPAD_UP) != 0;
        result.down = (buttons & XINPUT_GAMEPAD_DPAD_DOWN) != 0;
        result.left = (buttons & XINPUT_GAMEPAD_DPAD_LEFT) != 0;
        result.right = (buttons & XINPUT_GAMEPAD_DPAD_RIGHT) != 0;
        std::strcpy(g_controllerName, "XINPUT CONTROLLER");
        return true;
    }
    return false;
}

static void CloseHidController() {
    if (g_hidController != INVALID_HANDLE_VALUE) {
        CancelIo(g_hidController);
        CloseHandle(g_hidController);
        g_hidController = INVALID_HANDLE_VALUE;
    }
    if (g_hidOverlapped.hEvent) CloseHandle(g_hidOverlapped.hEvent);
    g_hidOverlapped = {};
    g_hidReadPending = false;
    g_hidState = {};
    g_hidLastPacketAt = 0;
}

static bool OpenDualSenseHid() {
    GUID hidGuid{};
    HidD_GetHidGuid(&hidGuid);
    HDEVINFO devices = SetupDiGetClassDevsA(&hidGuid, nullptr, nullptr,
                                             DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (devices == INVALID_HANDLE_VALUE) return false;

    bool opened = false;
    for (DWORD index = 0; !opened; ++index) {
        SP_DEVICE_INTERFACE_DATA interfaceData{};
        interfaceData.cbSize = sizeof(interfaceData);
        if (!SetupDiEnumDeviceInterfaces(devices, nullptr, &hidGuid, index, &interfaceData)) break;

        DWORD detailSize = 0;
        SetupDiGetDeviceInterfaceDetailA(devices, &interfaceData, nullptr, 0, &detailSize, nullptr);
        if (detailSize < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A)) continue;
        std::vector<unsigned char> detailStorage(detailSize);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_A*>(detailStorage.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
        if (!SetupDiGetDeviceInterfaceDetailA(devices, &interfaceData, detail, detailSize, nullptr, nullptr)) continue;

        HANDLE handle = CreateFileA(detail->DevicePath, GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
        if (handle == INVALID_HANDLE_VALUE) continue;

        HIDD_ATTRIBUTES attributes{};
        attributes.Size = sizeof(attributes);
        PHIDP_PREPARSED_DATA preparsed = nullptr;
        HIDP_CAPS caps{};
        const bool sony = HidD_GetAttributes(handle, &attributes) && attributes.VendorID == 0x054C;
        const bool dualSense = sony && (attributes.ProductID == 0x0CE6 || attributes.ProductID == 0x0DF2);
        const bool hasCaps = HidD_GetPreparsedData(handle, &preparsed) != FALSE;
        const bool gamepad = hasCaps && HidP_GetCaps(preparsed, &caps) == HIDP_STATUS_SUCCESS &&
                             caps.UsagePage == 0x01 && (caps.Usage == 0x05 || caps.Usage == 0x04);
        if (preparsed) HidD_FreePreparsedData(preparsed);
        if (!dualSense || !gamepad) {
            CloseHandle(handle);
            continue;
        }

        HANDLE event = CreateEventA(nullptr, TRUE, FALSE, nullptr);
        if (!event) {
            CloseHandle(handle);
            continue;
        }
        g_hidController = handle;
        g_hidOverlapped = {};
        g_hidOverlapped.hEvent = event;
        g_hidReadPending = false;
        g_hidState = {};
        g_hidLastPacketAt = 0;
        opened = true;
    }
    SetupDiDestroyDeviceInfoList(devices);
    return opened;
}

static bool ParseDualSenseReport(DWORD count) {
    if (count < 11) return false;
    size_t base = 0;
    if (g_hidReport[0] == 0x01) base = 1;       // USB input report.
    else if (g_hidReport[0] == 0x31) base = 2;  // Bluetooth input report.
    else return false;
    if (count <= base + 8) return false;

    const unsigned char face = g_hidReport[base + 7];
    const unsigned char system = g_hidReport[base + 8];
    const unsigned char dpad = face & 0x0F;
    ControllerState state{};
    state.connected = true;
    state.square = (face & 0x10) != 0;
    state.cross = (face & 0x20) != 0;
    state.circle = (face & 0x40) != 0;
    state.pagePrevious = (system & 0x01) != 0;
    state.pageNext = (system & 0x02) != 0;
    state.options = (system & 0x20) != 0;
    state.up = dpad == 0 || dpad == 1 || dpad == 7;
    state.right = dpad == 1 || dpad == 2 || dpad == 3;
    state.down = dpad == 3 || dpad == 4 || dpad == 5;
    state.left = dpad == 5 || dpad == 6 || dpad == 7;
    g_hidState = state;
    g_hidLastPacketAt = GetTickCount();
    return true;
}

static bool PollDualSenseHid(ControllerState& result) {
    const DWORD now = GetTickCount();
    if (g_hidController == INVALID_HANDLE_VALUE) {
        if (g_nextHidScan && static_cast<LONG>(now - g_nextHidScan) < 0) return false;
        g_nextHidScan = now + 2000;
        if (!OpenDualSenseHid()) return false;
    }

    if (g_hidReadPending) {
        DWORD bytes = 0;
        if (GetOverlappedResult(g_hidController, &g_hidOverlapped, &bytes, FALSE)) {
            g_hidReadPending = false;
            ParseDualSenseReport(bytes);
        } else if (GetLastError() != ERROR_IO_INCOMPLETE) {
            CloseHidController();
            g_nextHidScan = now + 2000;
            return false;
        }
    }

    if (!g_hidReadPending) {
        ResetEvent(g_hidOverlapped.hEvent);
        DWORD bytes = 0;
        if (ReadFile(g_hidController, g_hidReport, sizeof(g_hidReport), &bytes, &g_hidOverlapped)) {
            ParseDualSenseReport(bytes);
        } else if (GetLastError() == ERROR_IO_PENDING) {
            g_hidReadPending = true;
        } else {
            CloseHidController();
            g_nextHidScan = now + 2000;
            return false;
        }
    }

    if (!g_hidLastPacketAt || now - g_hidLastPacketAt > 2000) return false;
    result = g_hidState;
    std::strcpy(g_controllerName, "DUALSENSE HID");
    return true;
}

static ControllerState PollController() {
    ControllerState result{};
    const DWORD now = GetTickCount();
    if (!g_nextControllerScan || static_cast<LONG>(now - g_nextControllerScan) >= 0) {
        ScanNativeControllers();
        g_nextControllerScan = now + 2000;
    }
    // SDL2 has the most complete mappings for DualSense, Xbox and third-party
    // pads. Prefer XInput next because Steam Input/DS4Windows expose a fully
    // mapped virtual pad while the same physical DualSense can simultaneously
    // appear through WinMM with incompatible Bluetooth button numbering.
    if (PollSDLController(result)) return result;
    if (PollXInputController(result)) return result;

    if (PollDualSenseHid(result)) return result;
    if (PollWinMmController(g_nativeControllerId, result, true)) return result;
    if (PollWinMmController(g_genericControllerId, result, false)) return result;
    std::strcpy(g_controllerName, "NOT FOUND");
    return result;
}

static bool __fastcall HookDamage(void* target, void*, float damage, void* attacker, unsigned int flags) {
    // Controlled traces prove direction only from the target/attacker pair.
    // Equal-side and null-attacker events (including observed self-damage) pass through.
    const bool targetPlayer = IsPlayerSide(target);
    const bool attackerPlayer = IsPlayerSide(attacker);
    const bool hostileHitPlayer = target && attacker && targetPlayer && !attackerPlayer;
    const bool playerHitHostile = target && attacker && !targetPlayer && attackerPlayer;
    if (g_invincible && hostileHitPlayer) damage = 0.0f;
    if (g_oneHitKill && playerHitHostile && damage > 0.0f) {
        float& currentHealth = *reinterpret_cast<float*>(reinterpret_cast<unsigned char*>(target) + 0x398);
        if (currentHealth > 1.0f) currentHealth = 1.0f;
    }
    return g_realDamage(target, damage, attacker, flags);
}

static void ToggleInvincibility(const char* source) {
    if (!g_damageHookInstalled) return;
    g_invincible = !g_invincible;
    char message[96]{};
    std::sprintf(message, "%s invincibility %s", source, g_invincible ? "enabled" : "disabled");
    Log(message);
}

static void ToggleOneHitKill(const char* source) {
    if (!g_damageHookInstalled) return;
    g_oneHitKill = !g_oneHitKill;
    char message[96]{};
    std::sprintf(message, "%s one-hit kill %s", source, g_oneHitKill ? "enabled" : "disabled");
    Log(message);
}

static void TriggerKillAll(const char* source) {
    const DWORD now = GetTickCount();
    if (!g_damageHookInstalled || (g_lastKillAllTrigger && static_cast<LONG>(now - g_lastKillAllTrigger) < 1000)) return;
    g_lastKillAllTrigger = now;
    InterlockedExchange(&g_killAllCount, KillCurrentEncounterEnemies());
    g_killAllStatusUntil = now + 3000;
    char message[128]{};
    std::sprintf(message, "%s dispatched native lethal damage to %ld current-roster enemies", source,
                 InterlockedCompareExchange(&g_killAllCount, 0, 0));
    Log(message);
}

static void TriggerSkipSequence(const char* source) {
    const DWORD now = GetTickCount();
    if (!g_supportedBuild || (g_lastSkipTrigger && static_cast<LONG>(now - g_lastSkipTrigger) < 1000)) return;
    g_lastSkipTrigger = now;
    g_skipSucceeded = ExitCurrentInEngineSequence();
    g_skipStatusUntil = now + 2500;
    char message[128]{};
    std::sprintf(message, "%s %s", source, g_skipSucceeded ? "native in-engine sequence exit completed" :
                                                          "ignored: engine is not in captured cutscene mode 6");
    Log(message);
}

static void ToggleAutoSkipCutscenes(const char* source) {
    if (!g_supportedBuild) return;
    g_autoSkipCutscenes = !g_autoSkipCutscenes;
    g_autoSkipDetectedAt = 0;
    g_autoSkipAttempted = false;
    char message[112]{};
    std::snprintf(message, sizeof(message), "%s automatic in-engine cutscene skip %s", source,
                  g_autoSkipCutscenes ? "enabled" : "disabled");
    Log(message);
}

static void UpdateAutoSkipCutscenes() {
    if (!g_autoSkipCutscenes) return;
    const DWORD now = GetTickCount();
    if (CurrentGameplayMode() != 6) {
        g_autoSkipDetectedAt = 0;
        g_autoSkipAttempted = false;
        return;
    }
    if (!g_autoSkipDetectedAt) g_autoSkipDetectedAt = now;
    if (!g_autoSkipAttempted && static_cast<LONG>(now - g_autoSkipDetectedAt) >= 250) {
        g_autoSkipAttempted = true;
        TriggerSkipSequence("Auto skip");
    }
}

static void TriggerProgressionLoad(const char* source, int targetKind) {
    const DWORD now = GetTickCount();
    if (g_lastTransitionTrigger && static_cast<LONG>(now - g_lastTransitionTrigger) < 1500) return;
    g_lastTransitionTrigger = now;
    g_transitionTargetKind = targetKind;
    const bool available = CanLoadProgressionTarget(targetKind);
    if (available) SetMenuOpen(false);
    g_transitionStarted = StartProgressionTransition(targetKind);
    g_transitionStatusUntil = now + 3000;
    char message[160]{};
    std::snprintf(message, sizeof(message), "%s %s %s", source,
                  targetKind == 2 ? "boss-fight transition" : "next-location transition",
                  g_transitionStarted ? "started through native gameplay transition" : "unavailable in the current game state");
    Log(message);
}

struct FeatureRuntimeState {
    bool captured;
    unsigned char original[8];
};

static FeatureRuntimeState g_featureRuntime[kDebugFeatureCount]{};

static size_t FeatureSize(const DebugFeature& feature) {
    return feature.type == DebugValueType::Double ? sizeof(double) : sizeof(uint32_t);
}

static bool ReadFeature(int index, double& value) {
    if (!g_supportedBuild || index < 0 || index >= kDebugFeatureCount) return false;
    const DebugFeature& feature = kDebugFeatures[index];
    const void* address = reinterpret_cast<const void*>(feature.address);
    const size_t size = FeatureSize(feature);
    if (!IsReadable(address, size)) return false;
    if (!g_featureRuntime[index].captured) {
        std::memcpy(g_featureRuntime[index].original, address, size);
        g_featureRuntime[index].captured = true;
    }
    switch (feature.type) {
        case DebugValueType::Boolean: value = *reinterpret_cast<const uint32_t*>(address) ? 1.0 : 0.0; break;
        case DebugValueType::Integer: value = static_cast<double>(*reinterpret_cast<const int32_t*>(address)); break;
        case DebugValueType::Float: value = static_cast<double>(*reinterpret_cast<const float*>(address)); break;
        case DebugValueType::Double: value = *reinterpret_cast<const double*>(address); break;
    }
    return std::isfinite(value);
}

static bool WriteFeature(int index, double value) {
    double ignored = 0.0;
    if (!ReadFeature(index, ignored)) return false;
    const DebugFeature& feature = kDebugFeatures[index];
    if (value < feature.minimum) value = feature.minimum;
    if (value > feature.maximum) value = feature.maximum;
    void* address = reinterpret_cast<void*>(feature.address);
    switch (feature.type) {
        case DebugValueType::Boolean: *reinterpret_cast<uint32_t*>(address) = value != 0.0 ? 1u : 0u; break;
        case DebugValueType::Integer: *reinterpret_cast<int32_t*>(address) = static_cast<int32_t>(std::lround(value)); break;
        case DebugValueType::Float: *reinterpret_cast<float*>(address) = static_cast<float>(value); break;
        case DebugValueType::Double: *reinterpret_cast<double*>(address) = value; break;
    }
    char message[160]{};
    std::snprintf(message, sizeof(message), "Debug feature %s set to %.3f", feature.name, value);
    Log(message);
    return true;
}

static void ResetFeature(int index) {
    if (index < 0 || index >= kDebugFeatureCount || !g_featureRuntime[index].captured) return;
    const DebugFeature& feature = kDebugFeatures[index];
    void* address = reinterpret_cast<void*>(feature.address);
    if (!IsReadable(address, FeatureSize(feature))) return;
    std::memcpy(address, g_featureRuntime[index].original, FeatureSize(feature));
    Log("Debug feature restored to its startup value");
}

static DebugCategory PageCategory(int page) {
    switch (page) {
        case 3: return DebugCategory::Visuals;
        case 4: return DebugCategory::AiNavigation;
        case 5: return DebugCategory::Combat;
        case 6: return DebugCategory::Sidekick;
        default: return DebugCategory::BossWorld;
    }
}

static int FeatureIndexOnPage(int page, int item) {
    if (page <= 2 || item < 0) return -1;
    const DebugCategory category = PageCategory(page);
    int found = 0;
    for (int index = 0; index < kDebugFeatureCount; ++index) {
        if (kDebugFeatures[index].category != category) continue;
        if (found++ == item) return index;
    }
    return -1;
}

static int CurrentItemCount() {
    if (g_originalDebugStartExecutable && g_originalDebugStartPrepared) return 3;
    if (g_menuPage == 0) return kToolCount;
    if (g_menuPage == 1) return 8;
    if (g_menuPage == 2) return 4;
    if (g_menuPage == kMysterioKitPage) return 2;
    if (g_menuPage == kMysterioResearchPage) return kMysterioMoveCount;
    int count = 0;
    const DebugCategory category = PageCategory(g_menuPage);
    for (const DebugFeature& feature : kDebugFeatures)
        if (feature.category == category) ++count;
    return count;
}

static void NormalizeSelection() {
    const int count = CurrentItemCount();
    if (count <= 0) { g_selectedMenuItem = 0; g_menuScroll = 0; return; }
    if (g_selectedMenuItem < 0) g_selectedMenuItem = count - 1;
    if (g_selectedMenuItem >= count) g_selectedMenuItem = 0;
    if (g_menuScroll > g_selectedMenuItem) g_menuScroll = g_selectedMenuItem;
}

static void ChangePage(int direction) {
    if (g_originalDebugStartExecutable && g_originalDebugStartPrepared) return;
    g_menuPage = (g_menuPage + direction + kMenuPageCount) % kMenuPageCount;
    g_tabSelectionRequested = true;
    g_selectedMenuItem = 0;
    g_menuScroll = 0;
}

static void AdjustSelectedFeature(int direction) {
    if (g_originalDebugStartExecutable && g_originalDebugStartPrepared) {
        if (g_selectedMenuItem == 0) g_debugStartBlackSuit = !g_debugStartBlackSuit;
        if (g_selectedMenuItem == 1)
            g_debugStartSidekickOption = (g_debugStartSidekickOption + direction + 13) % 13;
        return;
    }
    if (g_menuPage == 2) {
        switch (g_selectedMenuItem) {
            case 0: SetOverShoulderCamera(!g_overShoulderCamera); return;
            case 1: g_cameraShoulderOffset = std::clamp(g_cameraShoulderOffset + 0.1f * direction, -4.0f, 4.0f); break;
            case 2: g_cameraHeightOffset = std::clamp(g_cameraHeightOffset + 0.1f * direction, -2.0f, 3.0f); break;
            case 3: g_cameraDistanceOffset = std::clamp(g_cameraDistanceOffset + 0.1f * direction, -2.0f, 5.0f); break;
        }
        PersistCameraOffsets();
        return;
    }
    if (g_menuPage == kMysterioKitPage) {
        if (g_selectedMenuItem == 0) g_mysterioKitEnabled = !g_mysterioKitEnabled;
        else TriggerMysterioTeleportDodge("menu");
        return;
    }
    if (g_menuPage == kMysterioResearchPage) {
        g_mysterioMove = (g_mysterioMove + direction + kMysterioMoveCount) % kMysterioMoveCount;
        g_selectedMenuItem = g_mysterioMove;
        return;
    }
    if (g_menuPage <= 1) return;
    const int index = FeatureIndexOnPage(g_menuPage, g_selectedMenuItem);
    if (index < 0) return;
    const DebugFeature& feature = kDebugFeatures[index];
    double value = 0.0;
    if (!ReadFeature(index, value)) return;
    if (feature.type == DebugValueType::Boolean)
        WriteFeature(index, value == 0.0 ? 1.0 : 0.0);
    else
        WriteFeature(index, value + feature.step * direction);
}

static void ActivateSelectedMenuItem(const char* source) {
    if (g_originalDebugStartExecutable && g_originalDebugStartPrepared) {
        if (g_selectedMenuItem < 2) AdjustSelectedFeature(1);
        else StartPlaygroundFromDebugStart();
        return;
    }
    if (g_menuPage == 1) return;
    if (g_menuPage == kMysterioKitPage) {
        AdjustSelectedFeature(1);
        return;
    }
    if (g_menuPage == kMysterioResearchPage) {
        g_mysterioMove = std::clamp(g_selectedMenuItem, 0, kMysterioMoveCount - 1);
        return;
    }
    if (g_menuPage == 2) {
        AdjustSelectedFeature(1);
        return;
    }
    if (g_menuPage != 0) {
        AdjustSelectedFeature(1);
        return;
    }
    switch (g_selectedMenuItem) {
        case 0: SetPauseWhenMenuOpen(!g_pauseWhenMenuOpen); break;
        case 1: ToggleInvincibility(source); break;
        case 2: ToggleOneHitKill(source); break;
        case 3: TriggerKillAll(source); break;
        case 4: TriggerSkipSequence(source); break;
        case 5: ToggleAutoSkipCutscenes(source); break;
        case 6: TriggerProgressionLoad(source, 1); break;
        case 7: TriggerProgressionLoad(source, 2); break;
    }
}

static void ResetSelectedFeature() {
    if (g_menuPage == 2) {
        if (g_selectedMenuItem == 1) g_cameraShoulderOffset = 1.25f;
        if (g_selectedMenuItem == 2) g_cameraHeightOffset = 0.35f;
        if (g_selectedMenuItem == 3) g_cameraDistanceOffset = 0.75f;
        PersistCameraOffsets();
    } else if (g_menuPage == kMysterioResearchPage) {
        g_mysterioNotes[g_mysterioMove][0] = '\0';
        g_mysterioNoteSaved[g_mysterioMove] = false;
    } else if (g_menuPage > 2) {
        ResetFeature(FeatureIndexOnPage(g_menuPage, g_selectedMenuItem));
    }
}

static bool KeyPressed(int key) {
    const bool down = (GetAsyncKeyState(key) & 0x8000) != 0;
    const bool pressed = down && !g_keyWasDown[key & 0xff];
    g_keyWasDown[key & 0xff] = down;
    return pressed;
}

static void UpdateController() {
    const ControllerState current = PollController();
    if (current.connected != g_controllerWasConnected) {
        if (current.connected) {
            char message[96]{};
            std::snprintf(message, sizeof(message), "Debug controller connected: %s", g_controllerName);
            Log(message);
        } else {
            Log("Debug controller disconnected");
        }
        g_controllerWasConnected = current.connected;
    }
    if (!current.connected) {
        g_previousController = {};
        return;
    }
    const bool debugStartSetup = g_originalDebugStartExecutable && g_originalDebugStartPrepared;
    if (current.options && !g_previousController.options) {
        if (debugStartSetup) SetMenuOpen(true);
        else SetMenuOpen(!g_menuOpen);
    }
    if (g_menuOpen) {
        if (current.pagePrevious && !g_previousController.pagePrevious) ChangePage(-1);
        if (current.pageNext && !g_previousController.pageNext) ChangePage(1);
        if (current.up && !g_previousController.up) --g_selectedMenuItem;
        if (current.down && !g_previousController.down) ++g_selectedMenuItem;
        NormalizeSelection();
        if (current.left && !g_previousController.left) AdjustSelectedFeature(-1);
        if (current.right && !g_previousController.right) AdjustSelectedFeature(1);
        if (current.cross && !g_previousController.cross) ActivateSelectedMenuItem("Controller");
        if (current.square && !g_previousController.square) ResetSelectedFeature();
        if (current.circle && !g_previousController.circle && !debugStartSetup) SetMenuOpen(false);
    }
    g_previousController = current;
}

static void UpdateHotkeys() {
    fofprobe::UpdateHotkeys();
    UpdateMysterioAnimationTracker();
    UpdateController();
    UpdateAutoSkipCutscenes();
    const bool debugStartSetup = g_originalDebugStartExecutable && g_originalDebugStartPrepared;
    if (KeyPressed(VK_F1)) {
        if (debugStartSetup) SetMenuOpen(true);
        else SetMenuOpen(!g_menuOpen);
    }
    if (KeyPressed(VK_F2)) ToggleInvincibility("F2");
    if (KeyPressed(VK_F3)) ToggleOneHitKill("F3");
    if (KeyPressed(VK_F4)) TriggerKillAll("F4");
    if (KeyPressed(VK_F5)) TriggerSkipSequence("F5");
    if (!g_menuOpen && KeyPressed(VK_F10)) TriggerMysterioTeleportDodge("F10");
    if (!g_menuOpen) return;
    if (KeyPressed(VK_PRIOR)) ChangePage(-1);
    if (KeyPressed(VK_NEXT) || KeyPressed(VK_TAB)) ChangePage(1);
    if (KeyPressed(VK_UP)) --g_selectedMenuItem;
    if (KeyPressed(VK_DOWN)) ++g_selectedMenuItem;
    NormalizeSelection();
    if (KeyPressed(VK_LEFT)) AdjustSelectedFeature(-1);
    if (KeyPressed(VK_RIGHT)) AdjustSelectedFeature(1);
    if (KeyPressed(VK_RETURN) || KeyPressed(VK_SPACE)) ActivateSelectedMenuItem("Keyboard");
    if (KeyPressed('R') || KeyPressed(VK_BACK)) ResetSelectedFeature();
    if (KeyPressed(VK_ESCAPE) && !debugStartSetup) SetMenuOpen(false);
}

static void Rect(IDirect3DDevice9* device, float x, float y, float w, float h, DWORD color) {
    Vertex v[4] = {
        {x, y, 0.0f, 1.0f, color}, {x + w, y, 0.0f, 1.0f, color},
        {x, y + h, 0.0f, 1.0f, color}, {x + w, y + h, 0.0f, 1.0f, color}
    };
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(Vertex));
}

static const unsigned char* Glyph(char c) {
    static const unsigned char blank[7] = {0,0,0,0,0,0,0};
    static const unsigned char glyphs[][7] = {
        {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14},
        {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
        {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},
        {7,2,2,2,2,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4}, {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31}
    };
    static const unsigned char digits[][7] = {
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14}
    };
    static const unsigned char colon[7] = {0,4,4,0,4,4,0};
    static const unsigned char dash[7] = {0,0,0,31,0,0,0};
    static const unsigned char slash[7] = {1,1,2,4,8,16,16};
    static const unsigned char bracketL[7] = {14,8,8,8,8,8,14};
    static const unsigned char bracketR[7] = {14,2,2,2,2,2,14};
    static const unsigned char dot[7] = {0,0,0,0,0,12,12};
    static const unsigned char plus[7] = {0,4,4,31,4,4,0};
    static const unsigned char bang[7] = {4,4,4,4,4,0,4};
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c >= 'A' && c <= 'Z') return glyphs[c - 'A'];
    if (c >= '0' && c <= '9') return digits[c - '0'];
    if (c == ':') return colon;
    if (c == '-') return dash;
    if (c == '/') return slash;
    if (c == '[') return bracketL;
    if (c == ']') return bracketR;
    if (c == '.') return dot;
    if (c == '+') return plus;
    if (c == '!') return bang;
    return blank;
}

static void Text(IDirect3DDevice9* device, float x, float y, const char* text, DWORD color, float scale = 2.0f) {
    for (const char* p = text; *p; ++p, x += 6.0f * scale) {
        if (*p == ' ') continue;
        const unsigned char* rows = Glyph(*p);
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if (rows[row] & (1 << (4 - col)))
                    Rect(device, x + col * scale, y + row * scale, scale, scale, color);
    }
}

static const char* PageName(int page) {
    static const char* names[kMenuPageCount] = {
        "TOOLS", "ACTORS", "CAMERA", "VISUALS", "AI NAV", "COMBAT", "SIDEKICK", "BOSS WORLD",
        "MYSTERIO KIT", "MYSTERIO LAB"
    };
    return names[page >= 0 && page < kMenuPageCount ? page : 0];
}

static void FormatFeatureLine(int featureIndex, char* output, size_t outputSize, DWORD& color) {
    const DebugFeature& feature = kDebugFeatures[featureIndex];
    double value = 0.0;
    if (!ReadFeature(featureIndex, value)) {
        std::snprintf(output, outputSize, "%s [UNAVAILABLE]", feature.name);
        color = D3DCOLOR_ARGB(255, 255, 110, 110);
        return;
    }
    if (feature.type == DebugValueType::Boolean) {
        std::snprintf(output, outputSize, "%s [%s]", feature.name, value != 0.0 ? "ON" : "OFF");
        color = value != 0.0 ? D3DCOLOR_ARGB(255, 100, 255, 140) : D3DCOLOR_ARGB(255, 210, 215, 225);
    } else if (feature.type == DebugValueType::Integer) {
        std::snprintf(output, outputSize, "%s [%d]", feature.name, static_cast<int>(value));
        color = D3DCOLOR_ARGB(255, 210, 215, 225);
    } else {
        std::snprintf(output, outputSize, "%s [%.2f]", feature.name, value);
        color = D3DCOLOR_ARGB(255, 210, 215, 225);
    }
}

static const char* MysterioCaptureGuidance() {
    const char* status = fofprobe::StatusText();
    if (std::strstr(status, "manual-export"))
        return "The last eight seconds were saved. Open F1, select the move, describe it, and press Save note.";
    return "When you recognize a Mysterio move, press F12 once - during it or just after it. No start/end timing is needed.";
}

static bool SaveCurrentMysterioNote() {
    const MysterioMoveResearch& move = kMysterioMoves[g_mysterioMove];
    const bool saved = fofprobe::SaveObserverNote(move.name, move.question, g_mysterioNotes[g_mysterioMove]);
    g_mysterioNoteSaved[g_mysterioMove] = saved;
    if (saved) {
        char message[160]{};
        std::snprintf(message, sizeof(message), "Mysterio observer note saved for %s", move.name);
        Log(message);
    }
    return saved;
}

static void DrawMysterioResearchHud() {
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(18.0f, 18.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(std::min(610.0f, io.DisplaySize.x - 36.0f), 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.84f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize |
                                   ImGuiWindowFlags_NoInputs;
    if (ImGui::Begin("Mysterio Research HUD", nullptr, flags)) {
        ImGui::Text("MYSTERIO RESEARCH: %s", kMysterioMoves[g_mysterioMove].name);
        ImGui::TextWrapped("Question: %s", kMysterioMoves[g_mysterioMove].question);
        ImGui::Separator();
        ImGui::Text("%s", fofprobe::StatusText());
        ImGui::TextWrapped("%s", MysterioCaptureGuidance());
        ImGui::TextDisabled("F12 = save previous 8 seconds | F1 = identify and describe it");
        for (int slot = 0; slot < static_cast<int>(sizeof(g_actorAnimations) / sizeof(g_actorAnimations[0])); ++slot) {
            if (g_actorAnimations[slot].actor && FindMysterioMove(g_actorAnimations[slot].name) >= 0)
                ImGui::TextColored(ImVec4(0.35f, 1.0f, 0.55f, 1.0f), "AUTO DETECTED: %s", g_actorAnimations[slot].name);
        }
    }
    ImGui::End();
}

static bool ProjectWorldToScreen(IDirect3DDevice9* device, const CameraVector& world, ImVec2& screen) {
    D3DMATRIX view{}, projection{};
    D3DVIEWPORT9 viewport{};
    if (FAILED(device->GetTransform(D3DTS_VIEW, &view)) ||
        FAILED(device->GetTransform(D3DTS_PROJECTION, &projection)) ||
        FAILED(device->GetViewport(&viewport))) return false;
    const float vx = world.x * view._11 + world.y * view._21 + world.z * view._31 + view._41;
    const float vy = world.x * view._12 + world.y * view._22 + world.z * view._32 + view._42;
    const float vz = world.x * view._13 + world.y * view._23 + world.z * view._33 + view._43;
    const float clipX = vx * projection._11 + vy * projection._21 + vz * projection._31 + projection._41;
    const float clipY = vx * projection._12 + vy * projection._22 + vz * projection._32 + projection._42;
    const float clipW = vx * projection._14 + vy * projection._24 + vz * projection._34 + projection._44;
    if (!(clipW > 0.01f) || !std::isfinite(clipX) || !std::isfinite(clipY)) return false;
    screen.x = viewport.X + (1.0f + clipX / clipW) * viewport.Width * 0.5f;
    screen.y = viewport.Y + (1.0f - clipY / clipW) * viewport.Height * 0.5f;
    return screen.x >= -200.0f && screen.y >= -100.0f &&
           screen.x <= viewport.Width + 200.0f && screen.y <= viewport.Height + 100.0f;
}

static void DrawActionEffectLabels(IDirect3DDevice9* device) {
    if (!g_actionEffectLabels || g_liveEffects.empty()) return;
    const DWORD now = GetTickCount();
    ImDrawList* draw = ImGui::GetForegroundDrawList();
    D3DVIEWPORT9 viewport{};
    const bool hasViewport = SUCCEEDED(device->GetViewport(&viewport));
    int fallbackRow = 0;
    std::vector<std::string> liveNames;
    for (auto& effect : g_liveEffects) {
        if (static_cast<DWORD>(now - effect.lastObservedAt) > effect.lifetimeMs) continue;
        if (std::find(liveNames.begin(), liveNames.end(), effect.label) == liveNames.end())
            liveNames.emplace_back(effect.label);
        // Arena MysterioBeam names belong only in the LIVE EFFECTS panel. The user
        // explicitly does not want labels attached to the two energy-mask emitters.
        if (std::strcmp(effect.path, "CustomEffects/Mysterio/MysterioBeam") == 0) continue;
        ImVec2 position(18.0f, 118.0f + fallbackRow * 22.0f);
        bool projected = false;
        // Projectile owners update their position continuously. Asking the owner again every
        // frame keeps labels on moving Mysterio shots instead of at their launch location.
        const CameraVector* livePosition = ReadEffectPositionPointer(effect.owner);
        if (livePosition) effect.position = livePosition;
        if (effect.position && IsReadable(effect.position, sizeof(CameraVector))) {
            CameraVector world = *effect.position;
            world.z += effect.labelHeight;
            projected = ProjectWorldToScreen(device, world, position);
        }
        if (!projected) ++fallbackRow;
        const ImVec2 textSize = ImGui::CalcTextSize(effect.label);
        if (projected) position.x -= textSize.x * 0.5f;
        draw->AddRectFilled(ImVec2(position.x - 6.0f, position.y - 4.0f),
                            ImVec2(position.x + textSize.x + 6.0f, position.y + textSize.y + 4.0f),
                            IM_COL32(8, 12, 18, 220), 4.0f);
        draw->AddText(position, IM_COL32(90, 235, 255, 255), effect.label);
    }

    // Always expose what the dispatcher captured. This makes projection failures visible
    // instead of making a valid effect observation look like no observation at all.
    if (!liveNames.empty() && hasViewport) {
        constexpr float padding = 8.0f;
        const float panelWidth = 310.0f;
        const float lineHeight = ImGui::GetTextLineHeightWithSpacing();
        const size_t visibleCount = (std::min)(liveNames.size(), static_cast<size_t>(8));
        const float panelHeight = padding * 2.0f + lineHeight * (visibleCount + 1);
        const ImVec2 panelMin(viewport.X + viewport.Width - panelWidth - 16.0f, viewport.Y + 18.0f);
        const ImVec2 panelMax(panelMin.x + panelWidth, panelMin.y + panelHeight);
        draw->AddRectFilled(panelMin, panelMax, IM_COL32(8, 12, 18, 220), 5.0f);
        draw->AddRect(panelMin, panelMax, IM_COL32(90, 235, 255, 210), 5.0f);
        ImVec2 cursor(panelMin.x + padding, panelMin.y + padding);
        draw->AddText(cursor, IM_COL32(255, 220, 90, 255), "LIVE EFFECTS");
        cursor.y += lineHeight;
        for (size_t index = 0; index < visibleCount; ++index) {
            draw->AddText(cursor, IM_COL32(90, 235, 255, 255), liveNames[index].c_str());
            cursor.y += lineHeight;
        }
    }
    g_liveEffects.erase(std::remove_if(g_liveEffects.begin(), g_liveEffects.end(),
        [now](const LiveEffectState& effect) {
            return static_cast<DWORD>(now - effect.lastObservedAt) > effect.lifetimeMs;
        }),
        g_liveEffects.end());
}

static void DrawMenu(IDirect3DDevice9* device) {
    if (!device || !fofui::BeginFrame()) return;

    ImGuiIO& io = ImGui::GetIO();
    DrawActionEffectLabels(device);
    // The retail game hides the OS cursor. Draw ImGui's own cursor while the
    // menu is rendered; closing the menu stops rendering it immediately.
    io.MouseDrawCursor = g_menuOpen;
    if (g_originalDebugStartExecutable && g_originalDebugStartPrepared) {
        ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
        ImGui::SetNextWindowSize(io.DisplaySize, ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(1.0f);
        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                       ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings;
        if (ImGui::Begin("FoFDev Playground Setup", nullptr, flags)) {
            const float panelWidth = std::min(680.0f, io.DisplaySize.x - 80.0f);
            ImGui::SetCursorPos(ImVec2(std::max(40.0f, (io.DisplaySize.x - panelWidth) * 0.5f),
                                      std::max(45.0f, io.DisplaySize.y * 0.16f)));
            ImGui::BeginGroup();
            ImGui::Text("FoFDev Playground Setup");
            ImGui::Separator();
            ImGui::TextWrapped("The retail Debug Start labels are missing from the shipped language bank. "
                               "This English setup replaces that unfinished screen and uses its complete native startup path.");
            ImGui::Spacing();

            char suitLabel[96]{};
            std::snprintf(suitLabel, sizeof(suitLabel), "Spider-Man suit: %s",
                          g_debugStartBlackSuit ? "Black Suit" : "Classic Red Suit");
            if (ImGui::Selectable(suitLabel, g_selectedMenuItem == 0, 0, ImVec2(panelWidth, 36.0f))) {
                g_selectedMenuItem = 0;
                g_debugStartBlackSuit = !g_debugStartBlackSuit;
            }

            char sidekickLabel[128]{};
            std::snprintf(sidekickLabel, sizeof(sidekickLabel), "Sidekick: %s",
                          kDebugStartSidekickNames[g_debugStartSidekickOption]);
            if (ImGui::Selectable(sidekickLabel, g_selectedMenuItem == 1, 0, ImVec2(panelWidth, 36.0f))) {
                g_selectedMenuItem = 1;
                g_debugStartSidekickOption = (g_debugStartSidekickOption + 1) % 13;
            }
            ImGui::TextDisabled("Use Left/Right or click repeatedly to change the selected value.");
            ImGui::Spacing();

            const bool ready = CanStartPlaygroundFromDebugStart();
            char startLabel[128]{};
            std::snprintf(startLabel, sizeof(startLabel), "Start Playground  [%s]", ready ? "READY" : "INITIALIZING");
            if (ImGui::Selectable(startLabel, g_selectedMenuItem == 2, 0, ImVec2(panelWidth, 42.0f))) {
                g_selectedMenuItem = 2;
                StartPlaygroundFromDebugStart();
            }
            ImGui::Spacing();
            ImGui::TextWrapped("%s", g_debugStartStatus);
            ImGui::TextDisabled("Keyboard: Up/Down, Left/Right, Enter  |  Controller: D-pad, A/Cross");
            ImGui::EndGroup();
        }
        ImGui::End();
        fofui::RenderFrame();
        return;
    }
    if (!g_menuOpen) {
        if (g_mysterioResearchHud) DrawMysterioResearchHud();
        fofui::RenderFrame();
        return;
    }
    ImGui::SetNextWindowPos(ImVec2(18.0f, 18.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(std::min(980.0f, io.DisplaySize.x - 36.0f),
                                    std::min(680.0f, io.DisplaySize.y - 36.0f)), ImGuiCond_FirstUseEver);
    bool open = true;
    if (ImGui::Begin("FoFDev Debug Menu", &open, ImGuiWindowFlags_NoCollapse)) {
        const ImVec4 good(0.35f, 1.00f, 0.55f, 1.00f);
        const ImVec4 warn(1.00f, 0.68f, 0.28f, 1.00f);
        ImGui::TextColored(g_supportedBuild ? good : warn, "%s",
                           g_supportedBuild ? "V10 executable verified" : "Unsupported executable - engine writes locked");
        ImGui::SameLine();
        ImGui::TextDisabled("| Controller: %s", g_controllerName);
        ImGui::TextDisabled("F1/Options toggle  |  LB/RB pages  |  D-pad navigate  |  A/Cross use");
        ImGui::Separator();

        if (ImGui::BeginTabBar("FoFDevPages", ImGuiTabBarFlags_FittingPolicyScroll)) {
            for (int page = 0; page < kMenuPageCount; ++page) {
                const ImGuiTabItemFlags flags = g_tabSelectionRequested && page == g_menuPage ?
                                                ImGuiTabItemFlags_SetSelected : 0;
                if (!ImGui::BeginTabItem(PageName(page), nullptr, flags)) continue;
                if (g_menuPage != page) {
                    g_menuPage = page;
                    g_selectedMenuItem = 0;
                    g_menuScroll = 0;
                }

                if (page == 0) {
                    static const char* toolLabels[kToolCount] = {
                        "Pause game when debug menu is open", "Invincibility", "One-hit kill",
                        "Complete current encounter", "Skip current in-engine cutscene",
                        "Auto-skip in-engine cutscenes", "Load next location", "Jump to boss fight"
                    };
                    ImGui::TextDisabled("Native tools are separated from the retail debug registry.");
                    ImGui::Spacing();
                    for (int item = 0; item < kToolCount; ++item) {
                        char label[160]{};
                        const DWORD now = GetTickCount();
                        const char* state = "RUN";
                        if (item == 0) state = g_pauseWhenMenuOpen ? (g_menuOwnsPause ? "ON / PAUSED" : "ON") : "OFF";
                        if (item == 1) state = g_invincible ? "ON" : "OFF";
                        if (item == 2) state = g_oneHitKill ? "ON" : "OFF";
                        if (item == 4 && static_cast<LONG>(g_skipStatusUntil - now) > 0)
                            state = g_skipSucceeded ? "SKIPPED" : "NOT IN CUTSCENE";
                        if (item == 5) state = g_autoSkipCutscenes ? "ON" : "OFF";
                        if (item == 6 || item == 7)
                            state = CanLoadProgressionTarget(item == 6 ? 1 : 2) ? "READY" :
                                    !HasProgressionDestination(item == 6 ? 1 : 2) ? "NO DESTINATION" : "BUSY";
                        std::snprintf(label, sizeof(label), "%s  [%s]", toolLabels[item], state);
                        if (ImGui::Selectable(label, g_selectedMenuItem == item)) {
                            g_selectedMenuItem = item;
                            ActivateSelectedMenuItem("Mouse");
                        }
                    }
                    ImGui::Spacing();
                    ImGui::TextColored(warn, "Acceptance status");
                    ImGui::BulletText("Pause-on-open: native mode ownership implemented; runtime acceptance pending.");
                    ImGui::BulletText("Invincibility and one-hit kill: gameplay verified on/off.");
                    ImGui::BulletText("Playground: disabled after a confirmed incomplete-character-setup crash.");
                    ImGui::BulletText("Encounter, cutscene, and progression tools: installed; mission/save acceptance pending.");
                } else if (page == 1) {
                    ImGui::Text("Native actor pool");
                    ImGui::SameLine();
                    ImGui::TextDisabled("Read-only pool inspector; this is not a global actor list.");
                    if (ImGui::BeginTable("ActorRoster", 6,
                                          ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                          ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY,
                                          ImVec2(0.0f, 210.0f))) {
                        ImGui::TableSetupColumn("Slot", ImGuiTableColumnFlags_WidthFixed, 44.0f);
                        ImGui::TableSetupColumn("Address", ImGuiTableColumnFlags_WidthFixed, 90.0f);
                        ImGui::TableSetupColumn("Role", ImGuiTableColumnFlags_WidthFixed, 90.0f);
                        ImGui::TableSetupColumn("Health");
                        ImGui::TableSetupColumn("Maximum");
                        ImGui::TableSetupColumn("Validation");
                        ImGui::TableHeadersRow();
                        auto managerSlot = reinterpret_cast<void**>(kGameManagerPointer);
                        auto manager = IsReadable(managerSlot, sizeof(void*)) && *managerSlot ?
                                       reinterpret_cast<unsigned char*>(*managerSlot) : nullptr;
                        void* player = GetPlayerEntity();
                        for (int slot = 0; slot < ActorPoolObjectCount(); ++slot) {
                            void* entity = GetActorObjectForSlot(manager, slot);
                            const bool valid = entity && IsReadable(entity, 0x3A0) &&
                                               *reinterpret_cast<const uintptr_t*>(entity) == kCharacterVtable;
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0);
                            ImGui::Text("%d", slot);
                            ImGui::TableSetColumnIndex(1);
                            ImGui::Text("%p", entity);
                            ImGui::TableSetColumnIndex(2);
                            ImGui::TextUnformatted(!valid ? "-" : entity == player ? "Player" :
                                                   IsPlayerSide(entity) ? "Ally" : "Hostile");
                            ImGui::TableSetColumnIndex(3);
                            if (valid) ImGui::Text("%.2f", *reinterpret_cast<const float*>(reinterpret_cast<unsigned char*>(entity) + 0x398));
                            else ImGui::TextDisabled("-");
                            ImGui::TableSetColumnIndex(4);
                            if (valid) ImGui::Text("%.2f", *reinterpret_cast<const float*>(reinterpret_cast<unsigned char*>(entity) + 0x39C));
                            else ImGui::TextDisabled("-");
                            ImGui::TableSetColumnIndex(5);
                            ImGui::TextColored(valid ? good : warn, "%s", valid ? "Character" : entity ? "Rejected" : "Empty");
                        }
                        ImGui::EndTable();
                    }
                    ImGui::Spacing();
                    ImGui::SeparatorText("Loaded character resources");
                    ImGui::TextDisabled("Native registry used by the game's scripted spawn path. Read-only; unloaded resources are rejected.");
                    if (ImGui::BeginTable("CharacterResources", 5,
                                          ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                          ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY,
                                          ImVec2(0.0f, 145.0f))) {
                        ImGui::TableSetupColumn("Slot", ImGuiTableColumnFlags_WidthFixed, 44.0f);
                        ImGui::TableSetupColumn("Resource", ImGuiTableColumnFlags_WidthFixed, 90.0f);
                        ImGui::TableSetupColumn("Character ID", ImGuiTableColumnFlags_WidthFixed, 110.0f);
                        ImGui::TableSetupColumn("Character name", ImGuiTableColumnFlags_WidthStretch);
                        ImGui::TableSetupColumn("State");
                        ImGui::TableHeadersRow();
                        for (int slot = 0; slot < kCharacterResourceSlotCount; ++slot) {
                            auto entry = reinterpret_cast<unsigned char*>(
                                kCharacterResourceRegistry + slot * kCharacterResourceSlotSize);
                            void* resource = IsReadable(entry + 0x50, sizeof(void*)) ?
                                             *reinterpret_cast<void**>(entry + 0x50) : nullptr;
                            const bool loaded = resource &&
                                                IsReadable(reinterpret_cast<unsigned char*>(resource) + 0x90,
                                                           sizeof(uint32_t));
                            const uint32_t characterId = loaded ?
                                *reinterpret_cast<const uint32_t*>(reinterpret_cast<unsigned char*>(resource) + 0x90) : 0;
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0);
                            char slotLabel[16]{};
                            std::snprintf(slotLabel, sizeof(slotLabel), "%d", slot);
                            if (ImGui::Selectable(slotLabel, g_selectedResourceSlot == slot,
                                                  ImGuiSelectableFlags_SpanAllColumns))
                                g_selectedResourceSlot = loaded ? slot : -1;
                            ImGui::TableSetColumnIndex(1);
                            ImGui::Text("%p", resource);
                            ImGui::TableSetColumnIndex(2);
                            if (loaded) ImGui::Text("%u (0x%X)", characterId, characterId);
                            else ImGui::TextDisabled("-");
                            ImGui::TableSetColumnIndex(3);
                            if (loaded) ImGui::TextUnformatted(GetCharacterName(characterId));
                            else ImGui::TextDisabled("-");
                            ImGui::TableSetColumnIndex(4);
                            ImGui::TextColored(loaded ? good : warn, "%s", loaded ? "Loaded / eligible" : "Empty");
                        }
                        ImGui::EndTable();
                    }
                    if (g_selectedResourceSlot >= 0) {
                        uint32_t selectedCharacterId = 0;
                        const bool selectedLoaded = GetLoadedCharacterResource(
                            g_selectedResourceSlot, &selectedCharacterId) != nullptr;
                        ImGui::TextColored(selectedLoaded ? good : warn, "Selected: %s (ID %u, slot %d)",
                                           GetCharacterName(selectedCharacterId), selectedCharacterId,
                                           g_selectedResourceSlot);
                    } else {
                        ImGui::TextDisabled("Select a loaded resource for the controlled test.");
                    }
                    PruneTrackedSpawns();
                    ImGui::SetNextItemWidth(180.0f);
                    ImGui::SliderInt("Quantity", &g_spawnQuantity, 1, ActorDebugSpawnLimit());
                    const bool canSpawn = g_supportedBuild && g_selectedResourceSlot >= 0 &&
                                          GetLoadedCharacterResource(g_selectedResourceSlot) &&
                                          g_trackedSpawns.size() < static_cast<size_t>(ActorDebugSpawnLimit());
                    if (!canSpawn) ImGui::BeginDisabled();
                    if (ImGui::Button("Spawn tracked actors")) SpawnSelectedResources();
                    if (!canSpawn) ImGui::EndDisabled();
                    ImGui::SameLine();
                    ImGui::TextColored(g_trackedSpawns.empty() ? warn : good, "%u / %d TRACKED",
                                       static_cast<unsigned>(g_trackedSpawns.size()), ActorDebugSpawnLimit());
                    ImGui::TextDisabled("FoFDev extends V10 to %d reusable character objects (%d total actor slots).",
                                        ActorDebugSpawnLimit(), ActorPoolObjectCount());
                    if (ImGui::BeginTable("TrackedSpawns", 4,
                                          ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                          ImGuiTableFlags_ScrollY, ImVec2(0.0f, 110.0f))) {
                        ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed, 38.0f);
                        ImGui::TableSetupColumn("Actor", ImGuiTableColumnFlags_WidthFixed, 100.0f);
                        ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_WidthFixed, 55.0f);
                        ImGui::TableSetupColumn("Character name");
                        ImGui::TableHeadersRow();
                        for (size_t index = 0; index < g_trackedSpawns.size(); ++index) {
                            const TrackedSpawn& tracked = g_trackedSpawns[index];
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0);
                            char trackedLabel[16]{};
                            std::snprintf(trackedLabel, sizeof(trackedLabel), "%u", static_cast<unsigned>(index + 1));
                            if (ImGui::Selectable(trackedLabel, g_selectedTrackedSpawn == static_cast<int>(index),
                                                  ImGuiSelectableFlags_SpanAllColumns))
                                g_selectedTrackedSpawn = static_cast<int>(index);
                            ImGui::TableSetColumnIndex(1);
                            ImGui::Text("%p", tracked.actor);
                            ImGui::TableSetColumnIndex(2);
                            ImGui::Text("%u", tracked.characterId);
                            ImGui::TableSetColumnIndex(3);
                            ImGui::TextUnformatted(GetCharacterName(tracked.characterId));
                        }
                        ImGui::EndTable();
                    }
                    const bool hasSelectedTracked = g_selectedTrackedSpawn >= 0 &&
                        g_selectedTrackedSpawn < static_cast<int>(g_trackedSpawns.size());
                    if (!hasSelectedTracked) ImGui::BeginDisabled();
                    if (ImGui::Button("Remove selected")) RemoveSelectedTrackedSpawn();
                    if (!hasSelectedTracked) ImGui::EndDisabled();
                    ImGui::SameLine();
                    const bool hasTrackedSpawns = !g_trackedSpawns.empty();
                    if (!hasTrackedSpawns) ImGui::BeginDisabled();
                    if (ImGui::Button("Remove all spawned")) RemoveAllTrackedSpawns();
                    if (!hasTrackedSpawns) ImGui::EndDisabled();
                    ImGui::TextWrapped("%s", g_spawnStatus);
                    ImGui::TextDisabled("Experimental: creation is limited to loaded resources; removal uses native damage/death, never direct memory free.");
                } else if (page == 2) {
                    void* camera = GetGameplayCameraObject(false);
                    const bool active = camera && camera == GetGameplayCameraObject(true);
                    ImGui::Text("Native gameplay camera");
                    ImGui::SameLine();
                    ImGui::TextColored(active ? good : warn, "%s", active ? "ACTIVE" : camera ? "INACTIVE CAMERA MODE" : "UNAVAILABLE");
                    ImGui::TextDisabled("V10 chain: manager -> gameplay controller -> camera object. Override is off by default.");
                    ImGui::Spacing();

                    bool enabled = g_overShoulderCamera;
                    if (!g_supportedBuild) ImGui::BeginDisabled();
                    if (ImGui::Checkbox("Over-the-shoulder camera", &enabled)) SetOverShoulderCamera(enabled);
                    if (!g_supportedBuild) ImGui::EndDisabled();

                    bool changed = false;
                    changed |= ImGui::SliderFloat("Shoulder side", &g_cameraShoulderOffset, -4.0f, 4.0f, "%.2f");
                    changed |= ImGui::SliderFloat("Height", &g_cameraHeightOffset, -2.0f, 3.0f, "%.2f");
                    changed |= ImGui::SliderFloat("Distance", &g_cameraDistanceOffset, -2.0f, 5.0f, "%.2f");
                    if (changed) PersistCameraOffsets();
                    if (ImGui::Button("Reset camera offsets")) {
                        g_cameraShoulderOffset = 1.25f;
                        g_cameraHeightOffset = 0.35f;
                        g_cameraDistanceOffset = 0.75f;
                        PersistCameraOffsets();
                    }

                    ImGui::Spacing();
                    ImGui::SeparatorText("Read-only camera state");
                    ImGui::Text("Camera object: %p", camera);
                    if (camera && IsReadable(camera, 0x78)) {
                        auto bytes = reinterpret_cast<unsigned char*>(camera);
                        const CameraVector eye = *reinterpret_cast<const CameraVector*>(bytes + 0x60);
                        const CameraVector target = *reinterpret_cast<const CameraVector*>(bytes + 0x6C);
                        ImGui::Text("Eye:    X %.3f   Y %.3f   Z %.3f", eye.x, eye.y, eye.z);
                        ImGui::Text("Target: X %.3f   Y %.3f   Z %.3f", target.x, target.y, target.z);
                    }
                    ImGui::TextColored(warn, "Experimental: native chain verified statically; visual/runtime acceptance still required.");
                    ImGui::TextDisabled("The override replaces only the frame view matrix and never writes engine camera coordinates.");
                } else if (page == kMysterioKitPage) {
                    ImGui::Text("Playable Mysterio - staged native kit");
                    ImGui::TextDisabled("Goblin2 remains the player controller; each boss move is transplanted independently.");
                    ImGui::Spacing();

                    bool kitEnabled = g_mysterioKitEnabled;
                    if (ImGui::Checkbox("Enable experimental Mysterio abilities", &kitEnabled)) {
                        g_mysterioKitEnabled = kitEnabled;
                        std::snprintf(g_mysterioKitStatus, sizeof(g_mysterioKitStatus), "%s",
                                      kitEnabled ? "Kit enabled. F10 performs the teleport dodge." :
                                                   "Kit disabled; no custom gameplay input is active.");
                    }
                    ImGui::TextDisabled("F10 while the menu is closed = short teleport dodge (700 ms cooldown)");
                    if (!g_mysterioKitEnabled) ImGui::BeginDisabled();
                    if (ImGui::Button("Test disappear / reappear dodge")) TriggerMysterioTeleportDodge("menu button");
                    if (!g_mysterioKitEnabled) ImGui::EndDisabled();
                    ImGui::TextWrapped("Status: %s", g_mysterioKitStatus);

                    ImGui::Spacing();
                    ImGui::SeparatorText("Ability implementation status");
                    if (ImGui::BeginTable("MysterioKitStatus", 4,
                                          ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                          ImGuiTableFlags_Resizable)) {
                        ImGui::TableSetupColumn("Playable slot", ImGuiTableColumnFlags_WidthFixed, 145.0f);
                        ImGui::TableSetupColumn("Mysterio move", ImGuiTableColumnFlags_WidthFixed, 190.0f);
                        ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthFixed, 120.0f);
                        ImGui::TableSetupColumn("Implementation evidence", ImGuiTableColumnFlags_WidthStretch);
                        ImGui::TableHeadersRow();
                        auto kitRow = [&](const char* slot, const char* move, const char* state,
                                          const ImVec4& color, const char* evidence) {
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted(slot);
                            ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(move);
                            ImGui::TableSetColumnIndex(2); ImGui::TextColored(color, "%s", state);
                            ImGui::TableSetColumnIndex(3); ImGui::TextWrapped("%s", evidence);
                        };
                        kitRow("Light / ranged", "Homing energy orb", "PLAYABLE", good,
                               "Goblin2 Razor Bat targeting and damage with Mysterio's original boss-shot mesh.");
                        kitRow("Dodge", "Disappear / reappear", "NATIVE MVP", good,
                               "F10 calls the verified character transform setter and synchronizes collision. Visual effects pending.");
                        kitRow("Heavy", "Two-hand laser blast", "TRACE REQUIRED", warn,
                               "attack_laser_sweep is identified; safe hand-beam ownership and damage path are not yet reproduced.");
                        kitRow("Charged heavy", "Laser sweep", "TRACE REQUIRED", warn,
                               "Boss beam uses arena/beam owners; it must be rebuilt around player hands, not invoked with a wrong owner.");
                        kitRow("Special", "Shockwave", "TRACE REQUIRED", warn,
                               "Seven-hit boss behavior is documented; custom-effect owner kind 2 is not the player actor.");
                        kitRow("Ranged special", "Spike Beam", "TRACE REQUIRED", warn,
                               "attack_summon_column and GroundToAirBeam are identified; target-location action construction remains.");
                        kitRow("Ultimate", "Pillar storm / bombs", "PLANNED", warn,
                               "Will reuse a proven player special entry after the single-column target action is safe.");
                        ImGui::EndTable();
                    }
                    ImGui::Spacing();
                    ImGui::TextColored(warn, "Experimental acceptance");
                    ImGui::BulletText("Orb: prior live smoke test passed; current compact asset build still needs another visual check.");
                    ImGui::BulletText("Teleport: native call is statically verified; in-game distance, collision, and direction need acceptance.");
                    ImGui::BulletText("Unsafe boss-only effect buttons remain disabled until their real owner/action constructors are known.");
                } else if (page == kMysterioResearchPage) {
                    g_mysterioMove = std::clamp(g_selectedMenuItem, 0, kMysterioMoveCount - 1);
                    ImGui::Checkbox("Show research HUD while menu is closed", &g_mysterioResearchHud);
                    ImGui::SameLine();
                    ImGui::TextDisabled("F12 saves the previous 8 seconds");
                    ImGui::Checkbox("Automatically capture recognized Mysterio attack animations", &g_mysterioAutoCapture);
                    ImGui::Checkbox("Show real custom-effect names above effects", &g_actionEffectLabels);
                    ImGui::TextDisabled("Reads the retail CustomEffects dispatcher and the effect owner's world-position pointer.");
                    ImGui::TextWrapped("Probe: %s", fofprobe::StatusText());
                    ImGui::Separator();

                    if (ImGui::BeginTable("MysterioResearch", 2,
                                          ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable)) {
                        ImGui::TableSetupColumn("Moves", ImGuiTableColumnFlags_WidthFixed, 245.0f);
                        ImGui::TableSetupColumn("Observation", ImGuiTableColumnFlags_WidthStretch);
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        if (ImGui::BeginChild("MysterioMoves", ImVec2(0.0f, 430.0f), true)) {
                            for (int move = 0; move < kMysterioMoveCount; ++move) {
                                char label[160]{};
                                if (g_mysterioCaptureCount[move])
                                    std::snprintf(label, sizeof(label), "%s  [CAPTURED %u]",
                                                  kMysterioMoves[move].name, g_mysterioCaptureCount[move]);
                                else
                                    std::snprintf(label, sizeof(label), "%s%s", kMysterioMoves[move].name,
                                                  g_mysterioNoteSaved[move] ? "  [SAVED]" : "");
                                if (ImGui::Selectable(label, g_mysterioMove == move)) {
                                    g_mysterioMove = move;
                                    g_selectedMenuItem = move;
                                }
                            }
                        }
                        ImGui::EndChild();

                        ImGui::TableSetColumnIndex(1);
                        const MysterioMoveResearch& move = kMysterioMoves[g_mysterioMove];
                        ImGui::TextColored(good, "%s", move.name);
                        ImGui::TextWrapped("Question: %s", move.question);
                        ImGui::Spacing();
                        ImGui::InputTextMultiline("##MysterioObservation", g_mysterioNotes[g_mysterioMove],
                                                  sizeof(g_mysterioNotes[g_mysterioMove]),
                                                  ImVec2(-1.0f, 155.0f));
                        ImGui::TextDisabled("Describe what you saw: pose, hands, projectile/effect, target, timing, and ending.");

                        if (ImGui::Button("Capture previous 8 seconds now (F12)"))
                            fofprobe::RecordMarker(fofprobe::Marker::ManualExport);
                        ImGui::SameLine();
                        if (ImGui::Button("Save note")) SaveCurrentMysterioNote();
                        ImGui::SameLine();
                        if (ImGui::Button("Clear note")) {
                            g_mysterioNotes[g_mysterioMove][0] = '\0';
                            g_mysterioNoteSaved[g_mysterioMove] = false;
                        }
                        ImGui::Spacing();
                        ImGui::TextColored(warn, "%s", MysterioCaptureGuidance());
                        ImGui::TextWrapped("You do not need to predict the move. Press F12 when you realize what it is; the probe looks backward and keeps the lead-in automatically. Then select its name here and tell us what happened.");
                        ImGui::SeparatorText("Automatically observed hostile animations");
                        if (ImGui::BeginTable("AnimationTransitions", 4,
                                              ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                              ImGuiTableFlags_ScrollY, ImVec2(0.0f, 125.0f))) {
                            ImGui::TableSetupColumn("Slot", ImGuiTableColumnFlags_WidthFixed, 42.0f);
                            ImGui::TableSetupColumn("Animation", ImGuiTableColumnFlags_WidthStretch);
                            ImGui::TableSetupColumn("Observed", ImGuiTableColumnFlags_WidthFixed, 70.0f);
                            ImGui::TableSetupColumn("Clip", ImGuiTableColumnFlags_WidthFixed, 58.0f);
                            ImGui::TableHeadersRow();
                            const size_t first = g_animationTransitions.size() > 8 ? g_animationTransitions.size() - 8 : 0;
                            for (size_t index = first; index < g_animationTransitions.size(); ++index) {
                                const AnimationTransitionRecord& transition = g_animationTransitions[index];
                                ImGui::TableNextRow();
                                ImGui::TableSetColumnIndex(0); ImGui::Text("%d", transition.slot);
                                ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(transition.name);
                                ImGui::TableSetColumnIndex(2); ImGui::Text("%.2fs", transition.observedSeconds);
                                ImGui::TableSetColumnIndex(3); ImGui::Text("%.2fs", transition.clipDuration);
                            }
                            ImGui::EndTable();
                        }
                        ImGui::SeparatorText("Teach an unnamed action");
                        ImGui::TextWrapped("Live fingerprint: %s", g_currentActionSignature);
                        ImGui::TextWrapped("Ready to teach (kept for 30 seconds): %s", g_teachableActionSignature);
                        ImGui::InputTextWithHint("##TeachActionName", "Your action name, for example appear_laser", g_teachActionName,
                                                 sizeof(g_teachActionName));
                        ImGui::InputTextMultiline("##TeachActionDescription", g_teachActionDescription,
                                                  sizeof(g_teachActionDescription), ImVec2(-1.0f, 72.0f));
                        ImGui::TextDisabled("Explain what happened. The animation plus observed CustomEffects paths become its reusable recognition signature.");
                        const bool teachReady = g_teachActionName[0] && g_teachActionDescription[0];
                        if (!teachReady) ImGui::BeginDisabled();
                        if (ImGui::Button("Teach / update current action")) TeachCurrentMysterioAction();
                        if (!teachReady) ImGui::EndDisabled();
                        ImGui::SameLine();
                        if (ImGui::Button("Use selected preset name"))
                            std::strncpy(g_teachActionName, kMysterioMoves[g_mysterioMove].name,
                                         sizeof(g_teachActionName) - 1);
                        if (!g_taughtMysterioActions.empty() &&
                            ImGui::BeginTable("TaughtActions", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg,
                                              ImVec2(0.0f, 115.0f))) {
                            ImGui::TableSetupColumn("Learned action", ImGuiTableColumnFlags_WidthFixed, 150.0f);
                            ImGui::TableSetupColumn("Recognition signature", ImGuiTableColumnFlags_WidthStretch);
                            ImGui::TableSetupColumn("Hits", ImGuiTableColumnFlags_WidthFixed, 38.0f);
                            ImGui::TableHeadersRow();
                            for (size_t index = 0; index < g_taughtMysterioActions.size(); ++index) {
                                const auto& taught = g_taughtMysterioActions[index];
                                ImGui::TableNextRow();
                                ImGui::TableSetColumnIndex(0);
                                if (ImGui::Selectable(taught.name.c_str(), g_selectedTaughtAction == static_cast<int>(index))) {
                                    g_selectedTaughtAction = static_cast<int>(index);
                                    std::strncpy(g_teachActionName, taught.name.c_str(), sizeof(g_teachActionName) - 1);
                                    std::strncpy(g_teachActionDescription, taught.description.c_str(),
                                                 sizeof(g_teachActionDescription) - 1);
                                }
                                ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(taught.signature.c_str());
                                ImGui::TableSetColumnIndex(2); ImGui::Text("%u", taught.recognizedCount);
                            }
                            ImGui::EndTable();
                        }
                        ImGui::EndTable();
                    }
                } else {
                    static ImGuiTextFilter filter;
                    filter.Draw("Filter", 280.0f);
                    ImGui::SameLine();
                    ImGui::TextDisabled("Live storage does not prove visible gameplay effect.");
                    if (ImGui::BeginTable("DebugRegistry", 4,
                                          ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                          ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY)) {
                        ImGui::TableSetupColumn("Control", ImGuiTableColumnFlags_WidthStretch, 2.0f);
                        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 1.0f);
                        ImGui::TableSetupColumn("Evidence", ImGuiTableColumnFlags_WidthFixed, 145.0f);
                        ImGui::TableSetupColumn("Reset", ImGuiTableColumnFlags_WidthFixed, 58.0f);
                        ImGui::TableHeadersRow();
                        int item = 0;
                        for (int index = 0; index < kDebugFeatureCount; ++index) {
                            const DebugFeature& feature = kDebugFeatures[index];
                            if (feature.category != PageCategory(page)) continue;
                            const int pageItem = item++;
                            if (!filter.PassFilter(feature.name)) continue;
                            double value = 0.0;
                            const bool available = ReadFeature(index, value);
                            ImGui::PushID(index);
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0);
                            if (ImGui::Selectable(feature.name, g_selectedMenuItem == pageItem,
                                                  ImGuiSelectableFlags_SpanAllColumns))
                                g_selectedMenuItem = pageItem;
                            ImGui::TableSetColumnIndex(1);
                            if (!available) {
                                ImGui::TextColored(warn, "Unavailable");
                            } else if (feature.type == DebugValueType::Boolean) {
                                bool enabled = value != 0.0;
                                if (ImGui::Checkbox("##value", &enabled)) WriteFeature(index, enabled ? 1.0 : 0.0);
                            } else {
                                double edited = value;
                                if (ImGui::DragScalar("##value", ImGuiDataType_Double, &edited, static_cast<float>(feature.step),
                                                      &feature.minimum, &feature.maximum, "%.3f"))
                                    WriteFeature(index, edited);
                            }
                            ImGui::TableSetColumnIndex(2);
                            ImGui::TextColored(warn, "Research / live value");
                            ImGui::TableSetColumnIndex(3);
                            if (ImGui::SmallButton("Reset")) ResetFeature(index);
                            ImGui::PopID();
                        }
                        ImGui::EndTable();
                    }
                }
                ImGui::EndTabItem();
            }
            g_tabSelectionRequested = false;
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
    if (!open) SetMenuOpen(false);
    fofui::RenderFrame();
}

static HRESULT STDMETHODCALLTYPE HookPresent(IDirect3DDevice9* device, const RECT* source, const RECT* dest,
                                               HWND window, const RGNDATA* dirty) {
    fofprobe::OnRenderCallback();
    if (!g_loggedFrame) { Log("Device Present callback active"); g_loggedFrame = true; }
    UpdateHotkeys();
    if ((g_menuOpen || g_mysterioResearchHud || g_actionEffectLabels) && !g_endSceneActive) DrawMenu(device);
    return g_realPresent(device, source, dest, window, dirty);
}

static HRESULT STDMETHODCALLTYPE HookEndScene(IDirect3DDevice9* device) {
    fofprobe::OnRenderCallback();
    g_endSceneActive = true;
    if (!g_loggedFrame) { Log("EndScene callback active"); g_loggedFrame = true; }
    if (!g_imguiInitialized && g_gameWindow) {
        AttachWindow(g_gameWindow);
        g_imguiInitialized = fofui::Initialize(g_gameWindow, device);
        Log(g_imguiInitialized ? "Dear ImGui Win32/D3D9 initialized on first EndScene" :
                                 "Dear ImGui initialization failed on first EndScene");
    }
    if (g_overShoulderCamera && !g_cameraHookInstalled && !EnsureCameraHook()) {
        g_overShoulderCamera = false;
        WriteSetting(kOverShoulderCameraValue, 0);
        Log("Persisted camera override disabled because its hook could not be enabled");
    }
    // Playground/Debug Start is intentionally not prepared. Runtime testing
    // reached the loader with a null current-location object at 0x004D97F5.
    UpdateHotkeys();
    if (g_menuOpen || g_mysterioResearchHud || g_actionEffectLabels) DrawMenu(device);
    return g_realEndScene(device);
}

static HRESULT STDMETHODCALLTYPE HookSwapPresent(IDirect3DSwapChain9* chain, const RECT* source, const RECT* dest,
    HWND window, const RGNDATA* dirty, DWORD flags) {
    fofprobe::OnRenderCallback();
    if (!g_loggedFrame) { Log("Swap-chain Present callback active"); g_loggedFrame = true; }
    UpdateHotkeys();
    if ((g_menuOpen || g_actionEffectLabels) && g_device && !g_endSceneActive) DrawMenu(g_device);
    return g_realSwapPresent(chain, source, dest, window, dirty, flags);
}

static HRESULT STDMETHODCALLTYPE HookReset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* params) {
    ConfigurePresentation(params ? params->hDeviceWindow : nullptr, params);
    fofui::BeforeDeviceReset();
    const HRESULT result = g_realReset(device, params);
    fofui::AfterDeviceReset(result);
    Log(SUCCEEDED(result) ? "Display reset completed" : "Display reset failed");
    return result;
}

static HRESULT STDMETHODCALLTYPE HookCreateDevice(IDirect3D9* self, UINT adapter, D3DDEVTYPE type,
    HWND focus, DWORD flags, D3DPRESENT_PARAMETERS* params, IDirect3DDevice9** outDevice) {
    ConfigurePresentation(focus, params);
    HRESULT result = g_realCreateDevice(self, adapter, type, focus, flags, params, outDevice);
    if (SUCCEEDED(result) && outDevice && *outDevice) {
        g_device = *outDevice;
        HWND window = params && params->hDeviceWindow ? params->hDeviceWindow : focus;
        if (!window) window = GetForegroundWindow();
        g_gameWindow = window;
        Log("Dear ImGui initialization deferred until first EndScene");
        fofprobe::Initialize(g_supportedBuild);
        if (g_supportedBuild && !g_damageHookInstalled &&
            MH_CreateHook(reinterpret_cast<void*>(kDamageFunction), reinterpret_cast<void*>(&HookDamage),
                          reinterpret_cast<void**>(&g_realDamage)) == MH_OK) {
            g_damageHookInstalled = true;
            Log("REA-verified damage hook installed at 0x0045875F");
        }
        void** vtable = *reinterpret_cast<void***>(*outDevice);
        MH_CreateHook(vtable[16], reinterpret_cast<void*>(&HookReset), reinterpret_cast<void**>(&g_realReset));
        MH_CreateHook(vtable[17], reinterpret_cast<void*>(&HookPresent), reinterpret_cast<void**>(&g_realPresent));
        MH_CreateHook(vtable[42], reinterpret_cast<void*>(&HookEndScene), reinterpret_cast<void**>(&g_realEndScene));
        IDirect3DSwapChain9* chain = nullptr;
        if (SUCCEEDED((*outDevice)->GetSwapChain(0, &chain)) && chain) {
            void** swapVtable = *reinterpret_cast<void***>(chain);
            MH_CreateHook(swapVtable[3], reinterpret_cast<void*>(&HookSwapPresent), reinterpret_cast<void**>(&g_realSwapPresent));
            chain->Release();
        }
        MH_EnableHook(MH_ALL_HOOKS);
        Log("Native trampoline hooks enabled");
    }
    return result;
}

extern "C" __declspec(dllexport) IDirect3D9* WINAPI Direct3DCreate9(UINT sdkVersion) {
    if (!g_realDirect3DCreate9) return nullptr;
    IDirect3D9* object = g_realDirect3DCreate9(sdkVersion);
    if (object) {
        void** vtable = *reinterpret_cast<void***>(object);
        DWORD oldProtect = 0;
        if (VirtualProtect(&vtable[16], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProtect)) {
            g_realCreateDevice = reinterpret_cast<CreateDeviceFn>(vtable[16]);
            vtable[16] = reinterpret_cast<void*>(&HookCreateDevice);
            VirtualProtect(&vtable[16], sizeof(void*), oldProtect, &oldProtect);
            FlushInstructionCache(GetCurrentProcess(), &vtable[16], sizeof(void*));
            Log("CreateDevice hook installed");
        }
    }
    return object;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        char systemDir[MAX_PATH]{};
        GetSystemDirectoryA(systemDir, MAX_PATH);
        std::strcat(systemDir, "\\d3d9.dll");
        g_realD3D9 = LoadLibraryA(systemDir);
        if (!g_realD3D9) return FALSE;
        g_realDirect3DCreate9 = reinterpret_cast<Direct3DCreate9Fn>(GetProcAddress(g_realD3D9, "Direct3DCreate9"));
        if (!g_realDirect3DCreate9) return FALSE;
        const MH_STATUS hookStatus = MH_Initialize();
        if (hookStatus != MH_OK && hookStatus != MH_ERROR_ALREADY_INITIALIZED) return FALSE;
        g_supportedBuild = IsSupportedExecutable();
        if (g_supportedBuild) {
            LoadTaughtMysterioActions();
            if (MH_CreateHook(reinterpret_cast<void*>(kCustomEffectDispatchFunction),
                              reinterpret_cast<void*>(&HookCustomEffectDispatch),
                              reinterpret_cast<void**>(&g_realCustomEffectDispatch)) == MH_OK)
                Log("Retail CustomEffects dispatcher observer armed at 0x004B6233");
            else
                Log("Retail CustomEffects dispatcher observer could not be armed");
            g_actorCapacityExtensionReady = InstallActorCapacityExtension();
            Log(g_actorCapacityExtensionReady ?
                "V10 actor-capacity extension armed before CharacterManager initialization" :
                "Actor-capacity extension rejected; original six debug-spawn slots retained");
            g_nativeDisplayWidth = GetSystemMetrics(SM_CXSCREEN);
            g_nativeDisplayHeight = GetSystemMetrics(SM_CYSCREEN);
            InitializeDisplayModeSetting();
            InitializeNativeResolutionSetting();
            g_pauseWhenMenuOpen = ReadSetting(kPauseOnMenuValue, 0) != 0;
            g_cameraShoulderOffset = std::clamp(ReadFloatSetting(kCameraShoulderOffsetValue, 1.25f), -4.0f, 4.0f);
            g_cameraHeightOffset = std::clamp(ReadFloatSetting(kCameraHeightOffsetValue, 0.35f), -2.0f, 3.0f);
            g_cameraDistanceOffset = std::clamp(ReadFloatSetting(kCameraDistanceOffsetValue, 0.75f), -2.0f, 5.0f);
            g_overShoulderCamera = ReadSetting(kOverShoulderCameraValue, 0) != 0;
            MH_CreateHook(reinterpret_cast<void*>(kResolutionAvailableFunction),
                          reinterpret_cast<void*>(&HookResolutionAvailable),
                          reinterpret_cast<void**>(&g_realResolutionAvailable));
            MH_CreateHook(reinterpret_cast<void*>(kVideoOptionsInitFunction), reinterpret_cast<void*>(&HookVideoOptionsInit),
                          reinterpret_cast<void**>(&g_realVideoOptionsInit));
            MH_CreateHook(reinterpret_cast<void*>(kVideoDefaultsFunction), reinterpret_cast<void*>(&HookVideoDefaults),
                          reinterpret_cast<void**>(&g_realVideoDefaults));
        }
        g_originalDebugStartExecutable = IsOriginalDebugStartExecutable();
        Log(g_supportedBuild ? "Supported executable SHA-256 confirmed" : "Unsupported executable; gameplay hooks disabled");
        if (g_originalDebugStartExecutable) Log("Original Debug Start detected; Playground remains disabled");
        Log("FoFDev runtime menu loaded");
    } else if (reason == DLL_PROCESS_DETACH) {
        // On an explicit unload, stop the worker before releasing dependencies.
        // During process termination Windows tears down all resources itself.
        if (!reserved) {
            ReleaseMenuPause();
            fofprobe::Shutdown();
            fofui::Shutdown();
            if (g_gameWindow && g_originalWindowProc)
                SetWindowLongPtrA(g_gameWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(g_originalWindowProc));
        }
        if (g_sdlController && g_sdlCloseGameController) g_sdlCloseGameController(g_sdlController);
        if (g_sdlOwnModule && g_sdlModule) FreeLibrary(g_sdlModule);
        CloseHidController();
        if (g_xinputModule) FreeLibrary(g_xinputModule);
        if (g_realD3D9) FreeLibrary(g_realD3D9);
    }
    return TRUE;
}
