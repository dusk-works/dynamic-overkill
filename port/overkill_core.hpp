// Modified by dusk-works, 2027-01-01: Dynamic Overkill v1.3.1 (GPL-3.0-only) — grounded realism, ballistic
// round-count dismemberment, 4-shell radial blast engine, loose gore persistence, directional limb physics,
// 7-zone anatomical wounds, engine-level non-vital bleed-out hook, human bailout/crash trauma, blood &
// growing bleed-out pools, 4-stage suffering audio & facial moods, fire runners & burnout overhaul, vehicle
// weight-class crush, walking wounded, muzzle awareness, honor-safe KOs, and optional peaceful pet protection.
// Previously modified by gw1337x, 2026-12-21: Brutal Overkill fork of WinterMeat's Overkill 1.3.0 (GPL-3.0-only).
// Changes: pistol-whip and bare-fist detection, blunt/blade dismemberment switches, dismemberment chance and damage
// threshold scale, seamless kill slow motion, Brutal Fistfights (melee damage ramp, hit-stop, blood), live host settings.
//
// Overkill core: shared by the standalone overkill.asi and by plugins that bundle it
// (Quicksilver World Controls). GTA VI 1.0.2.1, VISE.
//
// Any ped that loses a large share of its health in one hit has the part that was hit
// cut off through the game's own dismemberment manager: a headshot takes the head, a
// hit on an arm or leg takes that limb. Direct explosions and crushing explosion or
// vehicle hits to the torso tear the whole body apart.
//
// Detection: every tick, walk the game's ped pool and compare each ped's health with
// the previous tick. A big one-tick drop is classified (explosion nearby, vehicle
// damage flag, anything else) and the hit bone is read with GET_PED_LAST_DAMAGE_BONE.
//
// Game ABI (dismemberment request layout, manager, ped pool, handle conversion) comes
// from fxceless/bbc-mods' chainsaw research, as verified in Quicksilver World Controls.
//
// Use:  overkill::start(host, image_base, ini_path, bundled)   once, at plugin init
//       overkill::tick(dt)                                     every VISE script tick
//       overkill::stop()                                       at plugin shutdown
// A bundled copy stands down while the standalone overkill.asi is loaded.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <type_traits>

#include "overkill_os.hpp"
#include "cut_push.hpp"
#include "gore_life.hpp"
#include "impact_rules.hpp"
#include "mortal_hits.hpp"
#include "vise.hpp"
#include "vise_natives.hpp"
#ifdef _WIN32
#include "kerosene_abi.h"
#pragma comment(lib, "user32.lib") // the setup guide reads the keyboard
#endif
#include "vise_game.hpp"

// ------------------------------------------------------------------ gore API (C ABI)
// Other plugins hand a ped to Overkill's gore through overkill_gore_get_v1(), exported by every module that
// builds Overkill (OVERKILL_EXPORT_GORE_API below). Only the copy that is running answers; the others return
// NULL. Find it with GetProcAddress on each loaded module and use the first non-NULL table, or, in a plugin that
// bundles this file, just call overkill::bite(), which finds the running copy itself.
#ifndef OVERKILL_GORE_API_V1
#define OVERKILL_GORE_API_V1
extern "C" {
typedef struct OverkillHandle { uint64_t lo, hi; } OverkillHandle;   // same layout as vise::NativeHandle
typedef struct OverkillVec3 { float x, y, z; } OverkillVec3;         // same layout as vise::Vec3
enum { OVERKILL_BITE_KILL = 1u << 0 };                               // kill the ped (a tick later) if anything was cut
typedef struct OverkillGoreV1 {
    uint32_t size;    // sizeof(OverkillGoreV1)
    uint32_t version; // 1
    // Tear the parts of `ped` (a human NPC; never the player) whose bones lie within `radius` m of `at` off; the
    // torso, pelvis or root in reach bursts the whole body. Then the usual aftermath (blood pools, dying and
    // bleeding out, death for a lost head or a burst), and Overkill's damage scan leaves the ped alone for 1.5 s.
    // `attacker` may be NULL or not a ped. Returns the limb mask cut (> 0); 0 = nothing cut or refused (Overkill
    // off, not a human NPC, nothing left in reach); < 0 = the dismemberment request is unavailable or faulted.
    // Call from a VISE script tick (the game thread) only.
    int64_t(VISE_CALL* bite)(const OverkillHandle* ped, const OverkillHandle* attacker, const OverkillVec3* at, float radius,
                             uint32_t flags);
} OverkillGoreV1;
typedef const OverkillGoreV1*(VISE_CALL* OverkillGoreGetV1)(void);
}
#endif

namespace overkill {

inline constexpr const char* kVersion = "1.3.1 (Dynamic Overkill)";

namespace {

// ------------------------------------------------------------------ state

vise::Host g_host{nullptr};
vise::game::NativeInvoker g_inv;
uintptr_t g_base = 0;
double g_time = 0;
char g_ini[os::kPathMax] = {};
const char* g_section = "overkill"; // ini section read and written: the live settings, or a preset

// kill cam kinds, in Config::cam_on / cam_chance order (ini keys KillCam<Kind> and KillCam<Kind>Chance)
enum KillKind { KillDriving, KillHeadshot, KillGunshot, KillExplosion, KillBleedOut };
constexpr const char* kKillKinds[5] = {"Driving", "Headshot", "Gunshot", "Explosion", "BleedOut"};
// How the advanced kill cam gets from your view to the victim. Kills past kAlwaysZoomFrom always zoom.
enum Approach { ApproachAuto, ApproachFly, ApproachZoom, ApproachCut };
constexpr const char* kApproachKeys[4] = {"Auto", "Fly", "Zoom", "Cut"};
constexpr float kAlwaysZoomFrom = 200.f;
constexpr const char* kKillNames[5] = {"driving", "headshot", "gunshot", "explosion", "bleed-out"};

struct Config {
    bool enabled = true;
    bool explosions = true;
    bool vehicles = true;
    bool gunshots = true;        // gunshots and any other cause
    float share = 0.5f;          // fraction of max health lost in one tick
    float explosion_radius = 8.f;
    float burst_radius = 3.f;     // explosion this close = direct hit, whole body goes
    bool fatal_cuts = true;     // head or burst: instant death; leg: drop and bleed out
    float bleed_seconds = 30.f; // how long someone who lost a leg takes to bleed out
    float burn_seconds = 13.f;  // how long burning NPCs take to die (0 = vanilla)
    float fire_runner_chance = 75.f; // % chance upright burning NPCs sprint as panic runners (0..100)
    bool blood_pools = true;           // master blood overhaul switch
    bool muzzle_awareness = true;      // aiming firearm closely at conscious downed NPC triggers terror reaction
    bool hand_foot_fatal = false;      // false = hand/foot loss writhing survival; true = 30s fatal bleed-out
    bool suffering_overhaul = true;    // silence casual barks on downed/maimed peds & drive 4-stage agony/bleedout audio
    bool pain_audition = false;        // dev/tuning tool: tap D-pad Right/Left/Down on foot to audition GTA VI pain/scream hashes
    int blood_amount = 6;              // legacy ini blood pool count
    float blood_intensity = 1.5f;      // global blood master intensity (0 = off, 1.5 = default, >1.5 = bloodier)
    float gunshot_blood = 1.25f;       // non-dismemberment bullet splatter & directional exit smears
    float bleed_trail_intensity = 1.25f;// crawling arterial drag trails & vehicle tumble skid smears
    bool dying = true;          // maimed or badly hurt peds go down into the game's dying state (crawl, bleed out)
    float survive_small = 100.f; // % chance someone who loses a hand or a foot lives on, down and writhing
    float survive_large = 0.f;   // % chance someone who loses a forearm, calf, whole arm or whole leg lives on
    bool spare_companions = true; // your partner (Lucia or Jason) and peds in your group are left alone
    bool spare_story = true;      // story characters (the game's persistent characters, and anyone it won't let die)
    int dying_level = 5;        // injury level held while dying (0..6)
    float slowmo_speed = .25f;
    float slowmo_seconds = .65f;
    float slowmo_recover = .25f;
    float slowmo_cooldown = 2.0f;
    float seamless_slowmo_chance = 45.f;  // % chance for seamless kill slow-mo when KillCam is off (0..100)
    float killcam_range = 60.f;  // metres; kills further away do not count (gunshot kills: no limit)
    bool kill_cam = false;       // kill cam: your kills slow the game and a camera watches the victim die (off: seamless_slowmo)
    float killcam_seconds = 1.5f; // how long the kill cam holds (slow motion lasts at least this long)
    // which kills set it off, and how likely (percent): driving, headshot, other gunshot, explosion, bleed-out
    bool cam_on[5] = {false, true, true, true, false};
    float cam_chance[5] = {85.f, 100.f, 60.f, 85.f, 50.f};
    float cam_seconds[5] = {1.5f, 1.5f, 1.5f, 1.5f, 1.5f}; // how long it lingers, per kind
    // advanced kill cam: time freezes at the kill, the camera flies to the victim, then it plays in slow motion
    bool cam_adv[5] = {false, true, false, false, false};
    float adv_long_from = 100.f; // m; past this (0 = never) time stays frozen while the view zooms to them and their area loads
    int cam_approach[5] = {ApproachAuto, ApproachAuto, ApproachAuto, ApproachAuto, ApproachAuto}; // per kind
    float adv_long_hold = .45f;  // seconds that zoom-and-load hold lasts at adv_long_from (longer shots: up to twice)
    float adv_freeze = .8f;      // seconds frozen on the close-up after a long shot, before the slow motion
    float adv_fly_speed = 1.f;   // how fast the camera flies in (1 = normal)
    bool full_limbs = true;     // gunshots remove the piece they hit (game's own path, mask unlocked)
    bool post_mortem = true;    // allow cuts long after death
    float bullet_chance = 75.f; // gunshot dismemberment chance, %; 0 = the game's own roll
    // Per body part: the share of max health one hit must remove to take that piece off. While on, the game's
    // own bullet gore roll is held at (almost) never, so bullets also cut only when the part's threshold is met.
    bool part_thresholds = true;
    float part_share[7] = {.50f, .10f, .20f, .35f, .10f, .20f, .35f}; // PartKind order
    bool melee_dismember = false;         // blunt/unarmed/pistol-whip dismemberment (off by default)
    bool blade_dismember = true;          // knives/machetes can sever limbs
    bool vehicle_crush_dismember = true;  // heavy vehicle impacts sever limbs even when bone is torso/root
    bool mangled_limbs = true;            // engine compound-fracture mangled limbs (bits 15..22) before full severing
    bool blunt_mangles = false;           // allow heavy blunt weapons (bats/crowbars/hammers) to cause compound limb fractures
    bool head_blast = true;               // engine skull-burst head explosion (bit 1) on shotguns, heavy calibers & blasts
    bool charred_wounds = true;           // scorched/charred dismemberment effect (0xF4276F17) on blasts & burning peds
    bool combat_maiming = true;           // functional combat maiming: weapon drops, aim ruin, leg buckles/limps, hat knockoff
    bool corpse_melee = true;             // allow blades, knives, and heavy blunt weapons to chop/stab downed & dead peds
    bool non_vital_limb_dmg = true;       // reduce HP loss on hands/feet (30%) and forearms/calves (60%)
    float dismember_chance = 100.f;       // global % chance for qualifying cuts (0..100)
    float gun_gore_scale = 1.0f;          // per-category intensity: 0 = off, 1 = default, >1 = more gore
    float car_impact_gore = 1.0f;
    float car_crush_gore = 1.0f;
    float explosion_gore = 1.0f;
    float melee_gore = 1.0f;
    bool seamless_slowmo = true;          // smooth kill slow-mo without hijacking camera when KillCam is off
    bool brutal_fistfights = false;       // dynamic unarmed-only melee damage scaling (off by default)
    float melee_start_scale = 0.60f;      // starting unarmed damage multiplier (0.00..1.00)
    float melee_step_pct = 5.f;           // percentage points added per landed melee hit (0..100)
    float melee_max_pct = 100.f;          // max melee damage percentage cap (1..100)
    float melee_reset_ms = 3500.f;        // inactivity ms before melee combo resets (500..10000)
    bool melee_training = false;          // sparring mode: heavily reduces surviving melee damage + AI melee damage
    bool melee_facial_injuries = true;    // progressive facial bruising/blood damage packs during fistfights
    bool melee_hitstop = true;            // brief impact slow-mo on landed player melee strikes
    float hitstop_duration_ms = 30.f;     // melee hit-stop duration in ms (10..150)
    float hitstop_scale_pct = 25.f;       // simulation speed % during melee hit-stop (5..90)
    float hitstop_cooldown_ms = 400.f;    // minimum ms between melee hit-stop pulses (0..2000)
    bool hitstop_strong_only = true;      // only trigger hit-stop on strong hits >= threshold
    float hitstop_strong_threshold = 20.f;// minimum pre-refund raw damage for strong hit-stop (1..100)
    bool keep_corpses = true;             // retain nearby ambient corpses before releasing to engine cleanup
    float corpse_seconds = 180.f;         // seconds to retain claimed ambient corpses (10..900)
    float max_corpses = 12.f;             // max simultaneously retained ambient corpses (1..32)
    float corpse_range = 110.f;           // distance in metres before retained corpses release (40..250)
    float gore_seconds = 180.f;           // loose gore piece PTFX lifetime in seconds (0 = vanilla, up to 600)
    bool protect_animals = false;         // optional: shield peaceful ambient pets (dogs/cats) with auto-flee on aggro
    bool walking_wounded = true;          // non-lethal calf/thigh shots make standing NPCs visibly limp
    bool anatomical_wounds = true;        // 7-zone human-only vfxbloodinfo anatomical wound packs
    bool mortal_hits = true;              // engine-level non-vital killing blow interception -> bleed-out
    bool exit_momentum = true;            // preserve vehicle velocity on ordinary bailouts before first contact
    bool world_impact_damage = true;      // 20 Hz Delta-V cabin crash & world/fall trauma for human NPCs
    bool player_crash_trauma = false;     // opt-in cabin crash & fall trauma on the player (off by default)
    float impact_min_speed = 12.f;        // minimum Delta-V (m/s) for cabin crash / world impact trauma
    float occupant_impact_strength = 0.85f;
    float world_impact_strength = 0.85f;
    bool log = false;
    int ini_changes = 0;        // when overkill.ini is edited by hand while the game runs: IniChanges order
} g_cfg;
bool g_setup_done = false; // the setup guide was finished or closed once (SetupDone; kept out of presets)
bool g_training_applied = false; // whether AI melee damage modifier is lowered for sparring mode
enum IniChanges { IniAsk, IniAlways, IniOff };
constexpr const char* kIniChangesKeys[3] = {"Ask", "Always", "Off"};

enum PartKind { PartHead, PartHand, PartForearm, PartUpperArm, PartFoot, PartCalf, PartThigh };
constexpr const char* kPartKeys[7] = {"Head", "Hand", "Forearm", "UpperArm", "Foot", "Calf", "Thigh"};
// Which threshold a limb uses, or -1 (torso, unknown): those use HealthShare.
inline int part_kind(int limb)
{
    switch (limb) {
    case 0: return PartHead;
    case 3: case 6: return PartHand;
    case 4: case 7: return PartForearm;
    case 5: case 8: return PartUpperArm;
    case 9: case 12: return PartFoot;
    case 10: case 13: return PartCalf;
    case 11: case 14: return PartThigh;
    default: return -1;
    }
}
// The game's bullet gore roll Overkill asks for: the GunshotChance, or (nearly) never while per-part thresholds
// decide (0 would mean "leave the game's own roll", so a tiny chance stands for never).
// Overkill's weapon tuning decides every cut, so the game's own roll is always held at (almost) never.
inline float bullet_roll() { return .0001f; }

void logf(vise_log_level_t level, const char* fmt, ...)
{
    if (!g_host.get()) return;
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    const int n = std::vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n > 0) g_host.log(level, std::string_view(buf, std::min<size_t>(n, sizeof buf - 1)));
}

#ifdef _WIN32
// ------------------------------------------------------------------ ViceHook
// ViceHook's exports, looked up at run time: the real ViceHook under Kerosene, or VISE's own ViceHook bridge
// (VISE loads it beside vise_core.dll). The setup guide draws with them; a ViceHook-only install also runs
// Overkill through them (overkill.cpp).
namespace vh {
struct Api {
    HMODULE mod = nullptr;
    void (*drawRect)(float, float, float, float, uint32_t) = nullptr;
    void (*drawText)(const char*, float, float, float, uint32_t, int) = nullptr;
    float (*getTextWidth)(const char*, float) = nullptr;
    void (*blockGameInput)(uint32_t) = nullptr;
    BOOL (*getPadState)(VhPad*) = nullptr;
    void (*showNotification)(const char*) = nullptr;
    void (*logLine)(const char*) = nullptr;
    void* (*getGameBase)() = nullptr;
    void (*scriptRegister)(HMODULE, void (*)()) = nullptr;
    void (*scriptWait)(DWORD) = nullptr;
    void (*unloadHandlerRegister)(HMODULE, void (*)()) = nullptr;
    void (*nativeInit)(uint64_t) = nullptr;
    void (*nativePush64)(uint64_t) = nullptr;
    uint64_t* (*nativeCall)() = nullptr;
    BOOL (*nativeExists)(uint64_t) = nullptr;
    using KeyFn = void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
    void (*keyboardHandlerRegister)(KeyFn) = nullptr;
    void (*keyboardHandlerUnregister)(KeyFn) = nullptr;
    bool load()
    {
        if (mod) return true;
        HMODULE m = GetModuleHandleW(L"ViceHook.dll");
        if (!m) return false;
        auto get = [m](auto& f, const char* name) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(GetProcAddress(m, name)); };
        get(drawRect, "drawRect"); get(drawText, "drawText"); get(getTextWidth, "getTextWidth");
        get(blockGameInput, "blockGameInput"); get(getPadState, "getPadState"); get(showNotification, "showNotification");
        get(logLine, "logLine"); get(getGameBase, "getGameBase"); get(scriptRegister, "scriptRegister");
        get(scriptWait, "scriptWait"); get(unloadHandlerRegister, "unloadHandlerRegister");
        get(nativeInit, "nativeInit"); get(nativePush64, "nativePush64"); get(nativeCall, "nativeCall");
        get(nativeExists, "nativeExists");
        get(keyboardHandlerRegister, "keyboardHandlerRegister"); get(keyboardHandlerUnregister, "keyboardHandlerUnregister");
        mod = m;
        return true;
    }
    bool can_draw() { return load() && drawRect && drawText; }
};
inline Api api;
} // namespace vh
#endif

// ------------------------------------------------------------------ memory

using os::safe_copy;

template <typename T>
bool rd(uintptr_t addr, T& out)
{
    return addr > 0x10000 && safe_copy(&out, reinterpret_cast<const void*>(addr), sizeof(T));
}

// ------------------------------------------------------------------ game ABI (1.0.2.1)

namespace game {
constexpr uintptr_t manager_rva = 0x0AB56D88;
constexpr uintptr_t pool_rva = 0x0ABB6918;
constexpr uintptr_t ctor_rva = 0x01BFC6F0;
constexpr uintptr_t execute_rva = 0x033A8E00;
constexpr uintptr_t mask_helper_rva = 0x01B77B50;
constexpr uintptr_t entity_to_handle_rva = 0x1FBBAC0; // (entity, NativeHandle* out, int mode)
constexpr uint32_t invalid_ped = 0x1FFFF;
// CDismembermentMgr limb bits (1.0.2.1 verified: 0..22)
enum Limb : int {
    Head = 0, HeadBlast = 1,
    LHand = 3, LForearm = 4, LUpperArm = 5,
    RHand = 6, RForearm = 7, RUpperArm = 8,
    LFoot = 9, LCalf = 10, LThigh = 11,
    RFoot = 12, RCalf = 13, RThigh = 14,
    // Engine partial/compound-fracture limbs (45-60 deg bone bend + mangled drawable, non-fatal)
    LUpperArmPartial = 15, LForearmPartial = 16,
    RUpperArmPartial = 17, RForearmPartial = 18,
    LThighPartial = 19, LCalfPartial = 20,
    RThighPartial = 21, RCalfPartial = 22,
    Torso = -1, // no limb: chest, pelvis, root
};
// whole-body burst: head, both upper arms, both thighs
constexpr uint64_t burst_mask = (1ull << Head) | (1ull << LUpperArm) | (1ull << RUpperArm) | (1ull << LThigh) | (1ull << RThigh);
constexpr uint32_t kEffectDefault = 0xE4DF46D5u;
constexpr uint32_t kEffectCharred = 0xF4276F17u;

constexpr uint8_t ctor_sig[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xC4, 0xE2, 0x79, 0x18, 0x05};
constexpr uint8_t execute_sig[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53};
constexpr uint8_t mask_sig[] = {0xB8, 1, 0, 0, 0, 0xC4, 0xE2, 0xE9, 0xF7, 0xC0, 0xC1, 0xEA, 6, 0x48, 0x09, 0x44, 0xD1, 0x60, 0xC3};
constexpr uint8_t force_sig[] = {0x80, 0x7D, 0x6E, 0};

struct alignas(16) Request {
    uint32_t victim, attacker, other, reserved;
    float impulse[4], spin[4];
    uint8_t private_fields[0x28];
    uint32_t bone_hash;
    uint32_t private_pad;
    uint64_t limbs;
    uint32_t effect;
    uint8_t effects, partial, force, padding;
    uint8_t tail[0x10];
};
static_assert(sizeof(Request) == 0x80 && offsetof(Request, bone_hash) == 0x58 &&
              offsetof(Request, limbs) == 0x60 && offsetof(Request, force) == 0x6E);

inline uint32_t bone_hash_for_limbs(uint64_t limbs)
{
    if (limbs & ((1ull << Head) | (1ull << HeadBlast))) return 0x34C53E77u;
    if (limbs & (1ull << LHand)) return 0xA49BBD43u;
    if (limbs & ((1ull << LForearm) | (1ull << LForearmPartial))) return 0x052EA8FAu;
    if (limbs & ((1ull << LUpperArm) | (1ull << LUpperArmPartial))) return 0x3363E579u;
    if (limbs & (1ull << RHand)) return 0xB35ABA83u;
    if (limbs & ((1ull << RForearm) | (1ull << RForearmPartial))) return 0xB409B89Du;
    if (limbs & ((1ull << RUpperArm) | (1ull << RUpperArmPartial))) return 0x0295D8F8u;
    if (limbs & (1ull << LFoot)) return 0x3EC3BB37u;
    if (limbs & ((1ull << LCalf) | (1ull << LCalfPartial))) return 0xAF6F89C0u;
    if (limbs & ((1ull << LThigh) | (1ull << LThighPartial))) return 0x3314F242u;
    if (limbs & (1ull << RFoot)) return 0xAFCE3373u;
    if (limbs & ((1ull << RCalf) | (1ull << RCalfPartial))) return 0xD1BD2D01u;
    if (limbs & ((1ull << RThigh) | (1ull << RThighPartial))) return 0x364E7F26u;
    return 0;
}

bool available = false;

template <size_t N>
bool matches(uintptr_t at, const uint8_t (&want)[N])
{
    uint8_t got[N]{};
    return safe_copy(got, reinterpret_cast<const void*>(at), N) && std::memcmp(got, want, N) == 0;
}

bool signatures_match(uintptr_t base)
{
    return base && matches(base + ctor_rva, ctor_sig) && matches(base + execute_rva, execute_sig) &&
           matches(base + mask_helper_rva, mask_sig) && matches(base + 0x033A8EDD, force_sig);
}
bool verify()
{
    available = signatures_match(g_base);
    return available;
}

#ifdef _WIN32
// A mapped 64-bit image big enough to be the game, whose code is the code Overkill calls.
bool is_game(uintptr_t base)
{
    uint16_t mz = 0, magic = 0;
    uint32_t pe = 0, sig = 0, size = 0;
    return rd(base, mz) && mz == IMAGE_DOS_SIGNATURE && rd(base + 0x3C, pe) && pe < 0x1000 && rd(base + pe, sig) &&
           sig == IMAGE_NT_SIGNATURE && rd(base + pe + 24, magic) && magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
           rd(base + pe + 24 + 56, size) && size > pool_rva && signatures_match(base);
}

// The game's image: larp and VODKA name it larp-image-*; other runtimes name it differently or map it without
// the Windows loader, so failing that it is the image whose code matches.
uintptr_t find_image_base()
{
    uintptr_t found = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W e{};
        e.dwSize = sizeof e;
        for (BOOL ok = Module32FirstW(snap, &e); ok; ok = Module32NextW(snap, &e)) {
            const auto base = reinterpret_cast<uintptr_t>(e.modBaseAddr);
            if (wcsstr(e.szModule, L"larp-image")) { found = base; break; }
            if (!found && is_game(base)) found = base;
        }
        CloseHandle(snap);
    }
    MEMORY_BASIC_INFORMATION m{};
    for (uintptr_t at = 0x10000; !found && VirtualQuery(reinterpret_cast<const void*>(at), &m, sizeof m);) {
        const auto base = reinterpret_cast<uintptr_t>(m.BaseAddress);
        if (m.State == MEM_COMMIT && m.BaseAddress == m.AllocationBase && is_game(base)) found = base;
        if (base + m.RegionSize <= at) break;
        at = base + m.RegionSize;
    }
    return found;
}
#else
uintptr_t find_image_base() { return pengvin::host->title_base; }
#endif

struct Pool {
    uintptr_t storage = 0, flags = 0;
    uint32_t stride = 0, capacity = 0, live_mask = 0;
};

bool read_pool(Pool& p)
{
    uintptr_t pool = 0;
    if (!rd(g_base + pool_rva, pool) || !rd(pool, p.storage) || !rd(pool + 8, p.stride) || !rd(pool + 12, p.capacity) ||
        !rd(pool + 0x28, p.flags) || !rd(pool + 0x30, p.live_mask))
        return false;
    return p.storage && p.flags && p.stride && p.stride <= 0x10000 && p.capacity && p.capacity <= 0x20000 && p.live_mask;
}

// pool id of a ped (index | generation bits), as the dismemberment manager expects
bool pool_id(const Pool& p, uint32_t index, uint32_t& id)
{
    uint32_t entry = 0;
    if (index >= p.capacity || !rd(p.flags + index * 4ull, entry) || (entry & p.live_mask) != p.live_mask) return false;
    id = index | (entry & 0x07FE0000u);
    return id != invalid_ped;
}

bool to_handle(void* ent, vise::NativeHandle& h)
{
    uint64_t ret = 0;
    return os::call_game(g_base + entity_to_handle_rva, ret, reinterpret_cast<uintptr_t>(ent), reinterpret_cast<uintptr_t>(&h), 2) &&
           h.valid();
}

int submit(uint32_t victim, uint32_t attacker, uint64_t limbs, const cut_push::Push& push,
           bool sever = false, uint32_t effect = 0)
{
    uintptr_t manager = 0;
    if (!available || !rd(g_base + manager_rva, manager) || manager < 0x10000) return -1;
    Request r{};
    const auto request = reinterpret_cast<uintptr_t>(&r);
    uint64_t ret = 0;
    if (!os::call_game(g_base + ctor_rva, ret, request)) {
        available = false;
        return -2;
    }
    r.victim = victim;
    r.attacker = attacker;
    r.other = invalid_ped;
    r.impulse[0] = push.v.x; r.impulse[1] = push.v.y; r.impulse[2] = push.v.z; r.impulse[3] = 0;
    r.spin[0] = push.spin.x; r.spin[1] = push.spin.y; r.spin[2] = push.spin.z; r.spin[3] = 0;
    if (limbs & (0x7F8000ull | (1ull << HeadBlast))) {
        r.bone_hash = bone_hash_for_limbs(limbs);
        r.effect = effect ? effect : kEffectDefault;
    } else if (effect != 0) {
        r.effect = effect;
    }
    r.limbs = limbs;
    r.effects = 1;
    r.partial = sever ? 1 : 0; // 0 = immediate execution on script thread
    r.force = 1;
    if (!os::call_game(g_base + execute_rva, ret, manager, request)) {
        available = false;
        return -2;
    }
    return static_cast<uint8_t>(ret) ? 1 : 0;
}
} // namespace game


// ------------------------------------------------------------------ native gore switches (1.0.2.1)
// Three switches in the game's own dismemberment code, the ones GoreVI by Ridz showed can be turned on
// (found by Ridz; written anew here against the game's code, nothing of GoreVI's is used):
//  - bullet chance: the call that rolls a gunshot's dismemberment probability returns a fixed chance instead;
//  - full limbs: the gunshot path stops masking the limbs it may remove (and rdx,[rcx+60h] -> mov rdx,[rcx+60h]),
//    so the piece the bullet hit (hand, forearm, foot, calf...) comes off;
//  - post-mortem: the "more than 10 s after death" refusal is skipped.
// Each is written only where the game's bytes are exactly the original ones, with one aligned 8-byte store, and
// put back on stop. If another mod (GoreVI) already changed them, they are left alone.
namespace native_gore {
constexpr uintptr_t chance_site = 0x026D8970; // ... c5 f8 28 d6 | e8 <rel32 -> 0x1ACEE60> | 48 8b
constexpr uint8_t chance_orig[8] = {0xD6, 0xE8, 0xEA, 0x64, 0x3F, 0xFF, 0x48, 0x8B};
constexpr uintptr_t limbs_site = 0x026D8BD8;  // 00 | 48 23 51 60 | e8 6e 5f
constexpr uint8_t limbs_orig[8] = {0x00, 0x48, 0x23, 0x51, 0x60, 0xE8, 0x6E, 0x5F};
constexpr uintptr_t death_site = 0x033AB0F8;  // 27 00 00 | 7f c7 (jg) | 48 89 f1
constexpr uint8_t death_orig[8] = {0x27, 0x00, 0x00, 0x7F, 0xC7, 0x48, 0x89, 0xF1};

struct Site { uintptr_t at = 0; uint64_t orig = 0; bool on = false; };
Site g_chance, g_limbs, g_death;
uintptr_t g_stub = 0; // movss xmm0,[rip+8]; ret; <padding>; at +16 <float chance>

// Writes `value` over the 8 bytes at base+rva if they are exactly `orig`.
const char* apply(Site& s, uintptr_t rva, const uint8_t (&orig)[8], uint64_t value)
{
    if (s.on) return "on";
    uint64_t now = 0, want = 0;
    std::memcpy(&want, orig, 8);
    if (!rd(g_base + rva, now)) return "unreadable";
    if (now != want) return "already changed (GoreVI installed?)";
    if (!os::write_code(g_base + rva, &value)) return "write failed";
    s = {g_base + rva, want, true};
    return "on";
}
void undo(Site& s)
{
    if (s.on) os::write_code(s.at, &s.orig);
    s.on = false;
}

void set_chance(float chance)
{
    float slot[2] = {chance, 0.f};
    if (g_stub) os::write_code(g_stub + 16, slot);
}

void enable(bool full_limbs, bool post_mortem, float bullet_chance)
{
    if (full_limbs) {
        uint64_t v; std::memcpy(&v, limbs_orig, 8);
        reinterpret_cast<uint8_t*>(&v)[2] = 0x8B; // and -> mov
        logf(VISE_LOG_INFO, "overkill: full limbs from gunshots: %s", apply(g_limbs, limbs_site, limbs_orig, v));
    }
    if (post_mortem) {
        uint64_t v; std::memcpy(&v, death_orig, 8);
        reinterpret_cast<uint8_t*>(&v)[3] = 0x90; reinterpret_cast<uint8_t*>(&v)[4] = 0x90;
        logf(VISE_LOG_INFO, "overkill: cuts long after death: %s", apply(g_death, death_site, death_orig, v));
    }
    if (bullet_chance > 0.f) {
        const uintptr_t call_at = g_base + chance_site + 1;
        if (!g_stub) {
            const uint8_t code[24] = {0xF3, 0x0F, 0x10, 0x05, 0x08, 0x00, 0x00, 0x00, 0xC3};
            g_stub = reinterpret_cast<uintptr_t>(os::place_near(call_at, code, sizeof code));
        }
        if (!g_stub) {
            logf(VISE_LOG_WARN, "overkill: gunshot chance: no memory near the game");
        } else {
            set_chance(bullet_chance / 100.f);
            uint64_t v; std::memcpy(&v, chance_orig, 8);
            const int32_t rel = static_cast<int32_t>(static_cast<intptr_t>(g_stub) - static_cast<intptr_t>(call_at + 5));
            std::memcpy(reinterpret_cast<uint8_t*>(&v) + 2, &rel, 4);
            logf(VISE_LOG_INFO, "overkill: gunshot dismemberment chance %.0f%%: %s", bullet_chance,
                 apply(g_chance, chance_site, chance_orig, v));
        }
    }
}

void disable()
{
    undo(g_chance);
    undo(g_limbs);
    undo(g_death);
}
} // namespace native_gore

// Runtime ground-strike table swap (MIT GroundStabTable pattern from brutal-combat):
// Swaps the title's 3 downed/corpse stomp CMeleeAction bodies (+0x20..+0xD0, preserving each
// entry's name hash at +0x10) with the index-matched knife ground-stabs, heavy-blade ground-chops,
// or one-handed blunt ground-blows while the player holds a matching weapon. Restores cleanly on
// weapon switch, disable, or shutdown after verifying exact byte ownership.
namespace ground_stab {
constexpr uintptr_t kTableRva = 0x0ABB6490;
constexpr uintptr_t kFindSigRva = 0x013D7DC0;
constexpr uint8_t kFindSig[] = {0x56, 0x44, 0x0F, 0xB7, 0x81, 0xA8, 0x00, 0x00, 0x00, 0x4D, 0x85, 0xC0, 0x74};
constexpr size_t kNameOff = 0x10;
constexpr size_t kBodyOff = 0x20;
constexpr size_t kBodySize = 0xB0;
constexpr size_t kKindOff = 0xA0;
constexpr uint32_t kKindStomp = 0xD5885313u;
constexpr uint32_t kKindStrike = 0xE5105CF7u;

constexpr uint32_t kStomps[3] = {0x8E106171u, 0xDE10F0E9u, 0x313D3654u};
constexpr uint32_t kStabs[3]  = {0x01181B90u, 0x52B73ECDu, 0x73267FABu};
constexpr uint32_t kChops[3]  = {0x0C342F4Eu, 0xFA588B97u, 0x2DE272AAu};
constexpr uint32_t kBlows[3]  = {0x16B761EFu, 0xAE9C91ABu, 0xC4CABE07u};

enum class Pool : int { None = 0, Stabs = 1, Chops = 2, Blows = 3 };

struct SavedSlot {
    uintptr_t addr = 0;
    uint8_t was[kBodySize]{};
    uint8_t now[kBodySize]{};
};

bool checked_sig = false;
bool supported = false;
bool logged_diag = false;
Pool active = Pool::None;
SavedSlot saved[3]{};
double next_check = 0.0;

inline uintptr_t find_entry(uintptr_t elems, uint16_t cnt, uint32_t hash)
{
    // Layout 1: 8-byte atArray<CMeleeAction*> (entry->hash at +0x10)
    for (uint16_t i = 0; i < cnt; ++i) {
        uintptr_t p = 0;
        uint32_t h = 0;
        if (rd(elems + uintptr_t(i) * 8, p) && p > 0x10000 && rd(p + kNameOff, h) && h == hash)
            return p;
    }
    // Layout 2: 16-byte atBinaryMap<CMeleeAction*, uint32_t> ({uint32_t key, pad, CMeleeAction* ptr})
    // Require BOTH the sorted map key AND *(ptr + kNameOff) to match `hash`.
    for (uint16_t i = 0; i < cnt; ++i) {
        uint32_t k = 0;
        uintptr_t p = 0;
        uint32_t h = 0;
        if (rd(elems + uintptr_t(i) * 16, k) && k == hash &&
            rd(elems + uintptr_t(i) * 16 + 8, p) && p > 0x10000 &&
            rd(p + kNameOff, h) && h == hash)
            return p;
    }
    return 0;
}

inline bool resolve_array(uintptr_t& out_elems, uint16_t& out_count)
{
    auto test_at_array = [&](uintptr_t arr) -> bool {
        if (arr < 0x10000) return false;
        uintptr_t elems = 0;
        uint16_t cnt = 0;
        if (!rd(arr, elems) || !rd(arr + 8, cnt)) return false;
        if (elems < 0x10000 || cnt < 32 || cnt > 8192) return false;
        const uintptr_t s0 = find_entry(elems, cnt, kStomps[0]);
        if (!s0) return false;
        uint32_t kind = 0;
        if (!rd(s0 + kKindOff, kind) || (kind != kKindStomp && kind != kKindStrike)) return false;
        out_elems = elems;
        out_count = cnt;
        return true;
    };
    // 1. Direct static object at kTableRva + 0x00..0x120
    for (size_t off = 0; off <= 0x120; off += 8) {
        if (test_at_array(g_base + kTableRva + off)) return true;
    }
    // 2. Heap object pointed to by *(g_base + kTableRva) + 0x00..0x240
    uintptr_t ptr = 0;
    if (rd(g_base + kTableRva, ptr) && ptr > 0x10000) {
        for (size_t off = 0; off <= 0x240; off += 8) {
            if (test_at_array(ptr + off)) return true;
        }
        // 3. Nested table pointer inside *(g_base + kTableRva): sub->atArray at +0xA0 or +0x00
        for (size_t off = 0; off <= 0x120; off += 8) {
            uintptr_t sub = 0;
            if (rd(ptr + off, sub) && sub > 0x10000) {
                if (test_at_array(sub + 0xA0) || test_at_array(sub)) return true;
            }
        }
    }
    return false;
}

inline void restore()
{
    if (active == Pool::None) return;
    for (auto& s : saved) {
        if (!s.addr) continue;
        uint8_t cur[kBodySize]{};
        if (safe_copy(cur, reinterpret_cast<const void*>(s.addr + kBodyOff), kBodySize) &&
            std::memcmp(cur, s.now, kBodySize) == 0) {
            os::safe_write(s.addr + kBodyOff, s.was, kBodySize);
        }
        s = SavedSlot{};
    }
    if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: ground-stab table restored to default stomps");
    active = Pool::None;
}

inline void sync(Pool want, bool busy_melee)
{
    if (!g_base) return;
    if (!checked_sig) {
        checked_sig = true;
        supported = game::matches(g_base + kFindSigRva, kFindSig);
        if (g_cfg.log) {
            logf(VISE_LOG_INFO, "overkill: ground-stab table signature %s", supported ? "matched" : "not matched");
        }
    }
    if (!supported || busy_melee) return;
    if (want == active) return;
    if (g_time < next_check) return;
    next_check = g_time + 0.15;

    if (want == Pool::None) {
        restore();
        return;
    }
    // Always restore original stomp bytes first when switching pools so we verify authentic
    // kKindStomp on every target slot and never overwrite foreign mod modifications.
    if (active != Pool::None) restore();

    uintptr_t elems = 0;
    uint16_t cnt = 0;
    if (!resolve_array(elems, cnt)) {
        if (!logged_diag && g_cfg.log) {
            logged_diag = true;
            uintptr_t raw0 = 0, d_elems = 0;
            uint16_t d_cnt = 0;
            rd(g_base + kTableRva, raw0);
            rd(g_base + kTableRva + 0xA0, d_elems);
            rd(g_base + kTableRva + 0xA8, d_cnt);
            logf(VISE_LOG_INFO, "overkill: ground-stab resolve_array failed (raw0=0x%llX direct_elems=0x%llX direct_cnt=%u)",
                 (unsigned long long)raw0, (unsigned long long)d_elems, unsigned(d_cnt));
        }
        return;
    }

    const uint32_t* src_hashes = (want == Pool::Chops) ? kChops : (want == Pool::Stabs) ? kStabs : kBlows;
    uintptr_t stomp_addrs[3]{};
    uintptr_t src_addrs[3]{};
    for (int k = 0; k < 3; ++k) {
        stomp_addrs[k] = find_entry(elems, cnt, kStomps[k]);
        src_addrs[k] = find_entry(elems, cnt, src_hashes[k]);
        uint32_t skind = 0, tkind = 0;
        if (src_addrs[k]) rd(src_addrs[k] + kKindOff, skind);
        if (stomp_addrs[k]) rd(stomp_addrs[k] + kKindOff, tkind);
        if (!stomp_addrs[k] || !src_addrs[k] || skind != kKindStrike || tkind != kKindStomp) {
            if (!logged_diag && g_cfg.log) {
                logged_diag = true;
                logf(VISE_LOG_INFO, "overkill: ground-stab lookup failed k=%d cnt=%u stomp=0x%llX(kind=0x%08X) src=0x%llX(kind=0x%08X)",
                     k, unsigned(cnt), (unsigned long long)stomp_addrs[k], tkind,
                     (unsigned long long)src_addrs[k], skind);
            }
            return;
        }
    }
    SavedSlot next_saved[3]{};
    for (int k = 0; k < 3; ++k) {
        next_saved[k].addr = stomp_addrs[k];
        if (!safe_copy(next_saved[k].was, reinterpret_cast<const void*>(stomp_addrs[k] + kBodyOff), kBodySize) ||
            !safe_copy(next_saved[k].now, reinterpret_cast<const void*>(src_addrs[k] + kBodyOff), kBodySize)) {
            return;
        }
    }
    for (int k = 0; k < 3; ++k) {
        if (!os::safe_write(next_saved[k].addr + kBodyOff, next_saved[k].now, kBodySize)) {
            for (int r = k - 1; r >= 0; --r) {
                os::safe_write(next_saved[r].addr + kBodyOff, next_saved[r].was, kBodySize);
            }
            return;
        }
    }
    for (int k = 0; k < 3; ++k) saved[k] = next_saved[k];
    active = want;
    if (g_cfg.log) {
        const char* lbl = (want == Pool::Chops) ? "heavy-blade ground-chops"
                        : (want == Pool::Stabs) ? "knife ground-stabs"
                                                : "one-handed blunt ground-blows";
        logf(VISE_LOG_INFO, "overkill: ground-stab table swapped -> %s", lbl);
    }
}
} // namespace ground_stab

// ------------------------------------------------------------------ hit limb

using vise::game::joaat32;

struct BonePart { uint32_t bone; int limb; const char* name; };
// Bones the game reports for a hit, by JOAAT name hash, and the limb they belong to.
constexpr BonePart kBones[] = {
    {joaat32("SKEL_Head"), game::Head, "head"},        {joaat32("SKEL_Neck_1"), game::Head, "neck"},
    {joaat32("SKEL_Neck0"), game::Head, "neck"},       {joaat32("SKEL_Neck1"), game::Head, "neck"},
    {joaat32("SKEL_L_Hand"), game::LHand, "left hand"}, {joaat32("SKEL_R_Hand"), game::RHand, "right hand"},
    {joaat32("SKEL_L_Forearm"), game::LForearm, "left forearm"}, {joaat32("SKEL_R_Forearm"), game::RForearm, "right forearm"},
    {joaat32("RB_L_ForeArmRoll"), game::LForearm, "left forearm"}, {joaat32("RB_R_ForeArmRoll"), game::RForearm, "right forearm"},
    {joaat32("SKEL_L_UpperArm"), game::LUpperArm, "left upper arm"}, {joaat32("SKEL_R_UpperArm"), game::RUpperArm, "right upper arm"},
    {joaat32("RB_L_ArmRoll"), game::LUpperArm, "left upper arm"}, {joaat32("RB_R_ArmRoll"), game::RUpperArm, "right upper arm"},
    {joaat32("SKEL_L_Clavicle"), game::LUpperArm, "left shoulder"}, {joaat32("SKEL_R_Clavicle"), game::RUpperArm, "right shoulder"},
    {joaat32("SKEL_L_Foot"), game::LFoot, "left foot"}, {joaat32("SKEL_R_Foot"), game::RFoot, "right foot"},
    {joaat32("SKEL_L_Toe0"), game::LFoot, "left foot"}, {joaat32("SKEL_R_Toe0"), game::RFoot, "right foot"},
    {joaat32("SKEL_L_Calf"), game::LCalf, "left calf"}, {joaat32("SKEL_R_Calf"), game::RCalf, "right calf"},
    {joaat32("SKEL_L_Thigh"), game::LThigh, "left thigh"}, {joaat32("SKEL_R_Thigh"), game::RThigh, "right thigh"},
    {joaat32("RB_L_ThighRoll"), game::LThigh, "left thigh"}, {joaat32("RB_R_ThighRoll"), game::RThigh, "right thigh"},
    {joaat32("SKEL_ROOT"), game::Torso, "root"},       {joaat32("SKEL_Pelvis"), game::Torso, "pelvis"},
    {joaat32("SKEL_Spine_Root"), game::Torso, "torso"}, {joaat32("SKEL_Spine0"), game::Torso, "torso"},
    {joaat32("SKEL_Spine1"), game::Torso, "torso"},    {joaat32("SKEL_Spine2"), game::Torso, "chest"},
    {joaat32("SKEL_Spine3"), game::Torso, "chest"},
};
// Reference bones for hits on bones not listed above (fingers, toes, face...):
// the hit counts as the nearest of these.
constexpr uint32_t kNearest[] = {
    joaat32("SKEL_Head"), joaat32("SKEL_L_Hand"), joaat32("SKEL_R_Hand"), joaat32("SKEL_L_Forearm"),
    joaat32("SKEL_R_Forearm"), joaat32("SKEL_L_UpperArm"), joaat32("SKEL_R_UpperArm"), joaat32("SKEL_L_Foot"),
    joaat32("SKEL_R_Foot"), joaat32("SKEL_L_Calf"), joaat32("SKEL_R_Calf"), joaat32("SKEL_L_Thigh"),
    joaat32("SKEL_R_Thigh"), joaat32("SKEL_Spine2"), joaat32("SKEL_Pelvis"), joaat32("SKEL_Spine0"),
};

const BonePart* part_of(uint32_t bone)
{
    for (const auto& b : kBones) if (b.bone == bone) return &b;
    return nullptr;
}

uint32_t bone_hash_for_limbs(uint64_t limbs)
{
    for (const auto& b : kBones) {
        if (b.limb >= 0 && (limbs & (1ull << b.limb))) return b.bone;
    }
    return 0;
}

bool bone_position(const vise::NativeHandle& ped, uint32_t bone, vise::Vec3& at)
{
    const auto index = g_inv.try_call<int32_t>(vise::natives::ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME, ped, bone);
    if (!index || *index < 0) return false;
    at = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE, ped, *index);
    return std::isfinite(at.x) && std::isfinite(at.y) && std::isfinite(at.z) && (at.x || at.y || at.z);
}

// Event-driven tire-to-limb / tire-to-head contact lookup: checks up to 6 vehicle wheel bones
// against uncut, unblocked ped limb/head bones so slow wheel crushes damage the exact body part
// actually under the tire instead of picking a random limb.
int closest_wheel_limb(const vise::NativeHandle& veh, const vise::NativeHandle& ped,
                       uint64_t cut_mask, uint64_t blocked_mask, bool allow_head, float& out_dist)
{
    out_dist = 0.f;
    if (!veh.valid() || !ped.valid()) return -1;
    static constexpr uint32_t kWheels[6] = {
        joaat32("wheel_lf"), joaat32("wheel_rf"),
        joaat32("wheel_lr"), joaat32("wheel_rr"),
        joaat32("wheel_lm1"), joaat32("wheel_rm1")
    };
    vise::Vec3 wpos[6]{};
    int nwheels = 0;
    for (uint32_t wb : kWheels) {
        if (bone_position(veh, wb, wpos[nwheels])) ++nwheels;
    }
    if (nwheels == 0) return -1;
    constexpr float kMaxLimbD2 = 1.15f * 1.15f;
    constexpr float kMaxHeadD2 = 0.65f * 0.65f;
    float best_d2 = kMaxLimbD2 + 1.f;
    int best_limb = -1;
    for (uint32_t ref : kNearest) {
        const BonePart* bp = part_of(ref);
        if (!bp || bp->limb < 0) continue;
        if (bp->limb == game::Head && !allow_head) continue;
        const uint64_t bit = 1ull << bp->limb;
        if ((cut_mask | blocked_mask) & bit) continue;
        vise::Vec3 bpos{};
        if (!bone_position(ped, ref, bpos)) continue;
        const float limit_d2 = (bp->limb == game::Head) ? kMaxHeadD2 : kMaxLimbD2;
        for (int w = 0; w < nwheels; ++w) {
            const float dx = bpos.x - wpos[w].x;
            const float dy = bpos.y - wpos[w].y;
            const float dz = bpos.z - wpos[w].z;
            const float d2 = dx * dx + dy * dy + dz * dz;
            if (d2 <= limit_d2 && d2 < best_d2) {
                best_d2 = d2;
                best_limb = bp->limb;
            }
        }
    }
    if (best_limb >= 0) out_dist = std::sqrt(best_d2);
    return best_limb;
}

bool is_wall_pinned(const vise::NativeHandle& veh, const vise::NativeHandle& ped, const vise::Vec3& ped_pos)
{
    if (!veh.valid() || !ped.valid()) return false;
    const auto vpos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, veh, true);
    const auto vvel = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_VELOCITY, veh, int32_t(0));
    float dx = ped_pos.x - vpos.x, dy = ped_pos.y - vpos.y;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (!std::isfinite(len) || len < 0.25f) return false;
    dx /= len; dy /= len;
    const float push_spd = vvel.x * dx + vvel.y * dy;
    if (!std::isfinite(push_spd) || push_spd < 1.1f) return false;
    const vise::Vec3 behind{ped_pos.x + dx * 0.95f, ped_pos.y + dy * 0.95f, ped_pos.z + 0.15f};
    return !g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_CLEAR_LOS_TO_COORD, ped, behind, true, true);
}

// Returns true if `veh` is a running helicopter (class 15) or plane (class 16) and `ped_pos` is
// within blade reach of its spinning main/tail rotor or propellers.
bool aircraft_blade_hit(const vise::NativeHandle& veh, const vise::Vec3& ped_pos, int& out_cls, bool& out_main_rotor)
{
    out_cls = -1;
    out_main_rotor = false;
    if (!veh.valid()) return false;
    const auto vcls = g_inv.try_call<int32_t>(vise::natives::VEHICLE::GET_VEHICLE_CLASS, veh);
    if (!vcls || (*vcls != 15 && *vcls != 16)) return false;
    if (!g_inv.call<bool>(vise::natives::VEHICLE::GET_IS_VEHICLE_ENGINE_RUNNING, veh)) return false;
    out_cls = *vcls;
    static constexpr uint32_t kMainRotor = joaat32("rotor_main");
    static constexpr uint32_t kSmallBlades[5] = {
        joaat32("rotor_rear"), joaat32("prop_1"), joaat32("prop_2"), joaat32("prop_3"), joaat32("prop_4")
    };
    vise::Vec3 bpos{};
    if (bone_position(veh, kMainRotor, bpos)) {
        const float dx = ped_pos.x - bpos.x, dy = ped_pos.y - bpos.y, dz = ped_pos.z - bpos.z;
        if (dx * dx + dy * dy <= 3.8f * 3.8f && std::fabs(dz) <= 1.5f) {
            out_main_rotor = true;
            return true;
        }
    }
    for (uint32_t sb : kSmallBlades) {
        if (!bone_position(veh, sb, bpos)) continue;
        const float dx = ped_pos.x - bpos.x, dy = ped_pos.y - bpos.y, dz = ped_pos.z - bpos.z;
        if (dx * dx + dy * dy <= 1.75f * 1.75f && std::fabs(dz) <= 1.4f) {
            return true;
        }
    }
    return false;
}

// Which part of the body took the last hit. nullptr if the game recorded none.
const BonePart* hit_part(const vise::NativeHandle& ped, uint32_t& raw)
{
    alignas(16) uint32_t bone = 0;
    raw = 0;
    // GTA VI 1.0.2.1 GET_PED_LAST_DAMAGE_BONE: handle (2 cells), u32* out; returns bool.
    // The out value is the JOAAT hash of the bone name; SKEL_ROOT when none is recorded.
    const auto ok = g_inv.try_call<bool>(vise::natives::PED::GET_PED_LAST_DAMAGE_BONE, ped, &bone);
    if (!ok || !*ok) return nullptr;
    raw = bone;
    if (const BonePart* p = part_of(bone)) return p;
    vise::Vec3 hit{};
    if (!bone_position(ped, bone, hit)) return nullptr;
    const BonePart* best = nullptr;
    float best_d = 1e9f;
    for (uint32_t ref : kNearest) {
        vise::Vec3 at{};
        if (!bone_position(ped, ref, at)) continue;
        const float dx = at.x - hit.x, dy = at.y - hit.y, dz = at.z - hit.z, d = dx * dx + dy * dy + dz * dz;
        if (d < best_d) { best_d = d; best = part_of(ref); }
    }
    return best;
}

// ------------------------------------------------------------------ rng (blood spread)

struct Rng {
    uint32_t s;
    float next() { s = s * 1664525u + 1013904223u; return float((s >> 8) & 0xFFFF) / 65535.f; } // 0..1
};


// ------------------------------------------------------------------ kill slow motion
//
// A nearby kill slows the game briefly, then eases back to normal speed. Only when the game is running at
// normal speed (a time-control mod's slow world, time stop or anything else changing game speed wins), and it stops
// at once, without touching the speed, if someone else changes it meanwhile.
// While the game is slowed it never takes a step shorter than 1/30 s: it saves up slowed time and moves the
// world in 1/30 s jumps, a few times a second, so slow motion is choppy and a near-freeze barely freezes.
// The two loads of that minimum in the engine timer are pointed at our own value, made tiny during the kill
// cam (as Quicksilver does for its slow world). Standalone only: bundled, the host plugin owns these sites
// and asks kill_cam_running() instead.
namespace fine_time {
constexpr uintptr_t kMinRva = 0x06847660;                  // the engine's minimum slowed step (1/30 s)
constexpr uintptr_t kSites[2] = {0x0222607D, 0x0222609C};  // vmovss xmm1|xmm3, [rip -> kMinRva]
constexpr size_t kSiteGap = size_t(kSites[1] - kSites[0]);
constexpr size_t kSpan = kSiteGap + 8;                     // both sites live in one 39-byte span on the same page
constexpr uint8_t kRegs[2] = {0x0D, 0x1D};
constexpr float kTinyStep = 1e-9f;
const void* value = nullptr;
float* rw_value = nullptr; // writable near float: zero runtime code-patching when available
float original = 1.f / 30.f;
uint8_t saved_span[kSpan]{};
uint8_t patched_span[kSpan]{};
bool ready = false, fine = false;
bool patched = false;       // true while the tiny step is active (for hit-stop guard)
bool sites_patched = false; // true while the two instructions point at value/rw_value
bool warned_differ = false;

inline void store_rw(float v)
{
    if (!rw_value) return;
    uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof bits);
#if defined(__GNUC__) || defined(__clang__)
    __atomic_store_n(reinterpret_cast<uint32_t*>(rw_value), bits, __ATOMIC_RELEASE);
#else
    std::memcpy(rw_value, &bits, sizeof bits);
#endif
}

bool patch_sites(bool on)
{
    if (on == sites_patched) return true;
    const uint8_t* want = on ? saved_span : patched_span;
    const uint8_t* next = on ? patched_span : saved_span;
    if (os::write_code_n(g_base + kSites[0], next, kSpan, want)) {
        sites_patched = on;
        return true;
    }
    // If anything touched the 23 middle bytes, fall back to patching/restoring each 8-byte site individually.
    if (on) {
        if (!os::write_code(g_base + kSites[0], patched_span, saved_span)) return false;
        if (!os::write_code(g_base + kSites[1], patched_span + kSiteGap, saved_span + kSiteGap)) {
            os::write_code(g_base + kSites[0], saved_span, patched_span);
            return false;
        }
        sites_patched = true;
        return true;
    } else {
        os::write_code(g_base + kSites[0], saved_span, patched_span);
        os::write_code(g_base + kSites[1], saved_span + kSiteGap, patched_span + kSiteGap);
        const bool still0 = std::memcmp(reinterpret_cast<const void*>(g_base + kSites[0]), patched_span, 8) == 0;
        const bool still1 = std::memcmp(reinterpret_cast<const void*>(g_base + kSites[1]), patched_span + kSiteGap, 8) == 0;
        sites_patched = still0 || still1;
        return !sites_patched;
    }
}

// Checks the two sites and allocates a writable near float (falling back to a read-only stub if none fits).
// With a writable near float, the two sites are redirected once here and toggled via a 1-ns float write.
void install()
{
    if (ready || !g_base) return;
    float v = 0;
    if (!rd(g_base + kMinRva, v) || !std::isfinite(v) || v <= 0 || v > .1f) return;
    original = v;
    uint8_t expect[2][8];
    for (int i = 0; i < 2; ++i) {
        const uintptr_t site = g_base + kSites[i];
        const int32_t disp = int32_t(intptr_t(g_base + kMinRva) - intptr_t(site + 8));
        const uint8_t e[8] = {0xC5, 0xFA, 0x10, kRegs[i], 0, 0, 0, 0};
        std::memcpy(expect[i], e, 8);
        std::memcpy(expect[i] + 4, &disp, 4);
        if (std::memcmp(reinterpret_cast<const void*>(site), expect[i], 8) != 0) {
            if (!warned_differ) {
                warned_differ = true;
                logf(VISE_LOG_WARN, "overkill: timer step site differs (another mod owns it?); smooth slow-mo disabled");
            }
            return;
        }
    }
    sites_patched = false; // stock bytes verified above
    if (!rw_value && !value) {
        rw_value = static_cast<float*>(os::place_near_rw(g_base + kSites[0], &original, sizeof original));
        if (rw_value) value = rw_value;
        else value = os::place_near(g_base + kSites[0], &kTinyStep, sizeof kTinyStep);
    }
    if (!value) return;
    std::memcpy(saved_span, reinterpret_cast<const void*>(g_base + kSites[0]), kSpan);
    std::memcpy(patched_span, saved_span, kSpan);
    for (int i = 0; i < 2; ++i) {
        const uintptr_t site = g_base + kSites[i];
        const size_t off = i == 0 ? 0 : kSiteGap;
        const int32_t disp = int32_t(reinterpret_cast<intptr_t>(value) - intptr_t(site + 8));
        std::memcpy(patched_span + off + 4, &disp, 4);
    }
    if (rw_value) {
        store_rw(original);
        if (!patch_sites(true)) return;
    }
    ready = true;
    logf(rw_value ? VISE_LOG_INFO : VISE_LOG_WARN,
         "overkill: smooth slow motion ready (%s, game minimum step %.4f s)",
         rw_value ? "zero-patch rw float" : "fallback live patch", original);
}

// Mirrors the game's own minimum step while idle so Focus / built-in slow-mo works identically to stock.
void sync_idle()
{
    if (!ready || !rw_value || fine) return;
    float cur = original;
    if (rd(g_base + kMinRva, cur) && std::isfinite(cur) && cur > 0 && cur <= 1.f) store_rw(cur);
}

void set(bool on)
{
    if (!ready || on == patched) return;
    if (rw_value) {
        if (on) {
            store_rw(kTinyStep);
        } else {
            float cur = original;
            if (!rd(g_base + kMinRva, cur) || !std::isfinite(cur) || cur <= 0 || cur > 1.f) cur = original;
            store_rw(cur);
        }
        patched = fine = on;
        return;
    }
    if (!patch_sites(on)) return;
    patched = fine = on;
}
void remove()
{
    if (!ready) return;
    if (rw_value) {
        set(false);
        patch_sites(false);
    } else {
        set(false);
    }
    ready = fine = patched = false; // the value page is kept: a game thread may still be reading it
}
} // namespace fine_time

namespace slowmo {
// The game keeps a time scale per system (scripts, Focus and other slowdowns of its own) and runs at the slowest
// of them, written to its current time scale. SET_TIME_SCALE sets only the scripts' one, so the kill cam stacks
// with Focus (the slower wins) and the checks below read that one: Focus is not someone else taking the speed.
constexpr uintptr_t scale_rva = 0x06DD88F4;      // the scripts' time scale (float), set by SET_TIME_SCALE
constexpr uintptr_t scale_lock_rva = 0x098F8278; // SET_TIME_SCALE's lock byte (as Quicksilver clears it)
bool active = false;
double fine_hold_until = 0;
bool is_hitstop = false; // the slowdown running is a melee hit-stop: a kill may take over from it
double started = 0, next_allowed = 0, next_hitstop_allowed = 0, last_shot = -100;
float last_set = 1.f, hold = 0;
float cur_speed = .25f, cur_recover = .25f, cur_cooldown = 2.f;
uint32_t rng = 0x5EED1234u;

// kill cam
constexpr uint64_t POINT_CAM_AT_ENTITY = 0xF8B2C59E03D79819ull; // (cam, entity, Vec3 offset, bool), 1.0.2.1 handler
constexpr uint64_t SET_CAM_ACTIVE_WITH_INTERP = 0x783E537074EA51D6ull; // (to, from, ms, ease pos, ease rot)
constexpr uint64_t SET_HD_AREA = 0x05CA34B247746FA5ull;   // (Vec3 pos, float radius), 1.0.2.1 handler
constexpr uint64_t CLEAR_HD_AREA = 0xB1AD8D7227C4DDBCull;
constexpr uint64_t IS_CAM_INTERPOLATING = 0x55E842D4A87070E3ull; // (cam) -> bool
constexpr uint64_t HAS_DAMAGED_BY_ENTITY = 0xEEBC537984918413ull; // (entity, entity, bool, bool) -> bool
int32_t cam = 0, cam_mid = 0, cam_end = 0, cam_zoom = 0;
bool focused = false; // a high-detail area set round a far victim
bool cam_checked = false;
// advanced kill cam: frozen while the camera flies from your view to the victim, then slow motion
constexpr float kFreezeScale = .01f; // as near a stop as the game takes through SET_TIME_SCALE
bool adv = false;
double frozen_for = 0, fly_for = 0;
vise::NativeHandle adv_victim{};
vise::Vec3 fly_from{}, fly_to{}, adv_head{};
float fov_from = 50.f, adv_side = 1.f, adv_angle = 0.f, adv_lift = .6f;

bool read_scale(float& out)
{
    return rd(g_base + scale_rva, out) && std::isfinite(out);
}
void set_scale(float v)
{
    os::clear_byte(g_base + scale_lock_rva);
    g_inv.invoke_void(vise::natives::MISC::SET_TIME_SCALE, v);
    last_set = v;
}

void release_cam()
{
    adv = false;
    if (focused) {
        g_inv.invoke_void(CLEAR_HD_AREA); // drop the extra high-detail area round the victim
        focused = false;
    }
    vise::game::Camera c(g_inv);
    if (cam || cam_zoom || cam_mid || cam_end) c.render_script_cams(false, true, 300, true, false, 0);
    for (int32_t* k : {&cam, &cam_zoom, &cam_mid, &cam_end}) {
        if (!*k) continue;
        c.set_active(*k, false);
        c.destroy_cam(*k, false);
        *k = 0;
    }
}
// Two cameras around the victim, both looking at them; the game blends from the first to the second every
// frame (smooth, unlike moving one camera from a script tick): a slow arc round them and a gentle push in.
void start_cam(const vise::NativeHandle& victim, const vise::Vec3& at, const vise::Vec3& from, float seconds)
{
    float dx = from.x - at.x, dy = from.y - at.y;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < .1f) { dx = 1; dy = 0; } else { dx /= len; dy /= len; }
    rng = rng * 1664525u + 1013904223u;
    const float side = (rng >> 31) ? 1.f : -1.f;
    // start between you and them, off to one side; end further round and a little closer
    const float a0 = std::atan2(dy, dx) + side * .7f, a1 = a0 - side * .75f;
    const float r0 = 3.0f, r1 = 2.3f;
    const vise::Vec3 p0{at.x + std::cos(a0) * r0, at.y + std::sin(a0) * r0, at.z + .6f};
    const vise::Vec3 p1{at.x + std::cos(a1) * r1, at.y + std::sin(a1) * r1, at.z + .35f};
    vise::game::Camera c(g_inv);
    const uint32_t kind = vise::game::joaat32("DEFAULT_SCRIPTED_CAMERA");
    cam = c.create_camera_with_params(kind, p0, vise::Vec3{0, 0, 0}, 42.f, true, 2);
    cam_end = c.create_camera_with_params(kind, p1, vise::Vec3{0, 0, 0}, 34.f, false, 2);
    if (!cam || !cam_end) {
        if (g_cfg.log) logf(VISE_LOG_WARN, "overkill: kill cam could not be created");
        release_cam();
        return;
    }
    const vise::Vec3 aim{0, 0, .15f};
    g_inv.invoke_void(POINT_CAM_AT_ENTITY, cam, victim, aim, true);
    g_inv.invoke_void(POINT_CAM_AT_ENTITY, cam_end, victim, aim, true);
    c.render_script_cams(true, false, 0, true, false, 0);
    g_inv.invoke_void(SET_CAM_ACTIVE_WITH_INTERP, cam_end, cam, int32_t(seconds * 1000.f), int32_t(1), int32_t(1));
    cam_checked = false;
}
inline float smooth(float k) { k = k < 0 ? 0 : k > 1 ? 1 : k; return k * k * (3.f - 2.f * k); }
// Advanced: three cameras, and the game's own camera blends between them every rendered frame. (Moving a
// camera from the script tick looked choppy: while the game is slowed, script ticks come only about four
// times a second.) Your view -> close-up of the head (while frozen) -> a slow drift back round them.
bool adv_drift = false, adv_flying = false, adv_cut = false;
double adv_logged = 0, load_for = 0;
// Long shots: the game has to load the victim's area in full detail before the camera gets there, or it
// hitches and video memory jumps. The approach (per kind of kill) picks how the camera gets there:
//   Auto: fly; past the long-shot distance, first zoom down the line of fire while their area loads, then fly.
//   Fly: fly from your view.  Zoom: zoom while their area loads, then cut.  Cut: straight to the close-up.
// Past kAlwaysZoomFrom it always zooms and cuts, so only the one place has to load.
bool start_adv(const vise::NativeHandle& victim, const vise::Vec3& at, int kill)
{
    vise::game::Camera c(g_inv);
    // start exactly where the screen is looking from, at its zoom (through a scope: the scope's zoom)
    fly_from = g_inv.call<vise::Vec3>(vise::natives::CAMERA::GET_FINAL_RENDERED_CAM_COORD);
    fov_from = g_inv.call<float>(vise::natives::CAMERA::GET_FINAL_RENDERED_CAM_FOV);
    if (!(fov_from > .5f && fov_from < 130.f)) { fly_from = c.coords(); fov_from = c.fov(); }
    if (!(fov_from > .5f && fov_from < 130.f)) fov_from = 50.f;
    if (!bone_position(victim, joaat32("SKEL_Head"), adv_head)) adv_head = vise::Vec3{at.x, at.y, at.z + .6f};
    {
        // Aiming down a scope the view sits inside the rifle: a camera there shows the inside of the scope
        // (black, then a ring). Start a little way out in front of it, along the line to them, instead.
        const bool scoped = g_inv.call<bool>(vise::natives::CAMERA::IS_FIRST_PERSON_AIM_CAM_ACTIVE) || fov_from < 25.f;
        const float ex = adv_head.x - fly_from.x, ey = adv_head.y - fly_from.y, ez = adv_head.z - fly_from.z;
        const float d = std::sqrt(ex * ex + ey * ey + ez * ez);
        if (scoped && d > 3.f) {
            const float k = 1.2f / d;
            fly_from = vise::Vec3{fly_from.x + ex * k, fly_from.y + ey * k, fly_from.z + ez * k};
        }
    }
    adv_lift = adv_head.z - at.z;
    float dx = fly_from.x - adv_head.x, dy = fly_from.y - adv_head.y;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < .1f) { dx = 1; dy = 0; } else { dx /= len; dy /= len; }
    rng = rng * 1664525u + 1013904223u;
    adv_side = (rng >> 31) ? 1.f : -1.f;
    adv_angle = std::atan2(dy, dx) + adv_side * .45f; // from your side, a little off the line of fire
    fly_to = vise::Vec3{adv_head.x + std::cos(adv_angle) * 1.6f, adv_head.y + std::sin(adv_angle) * 1.6f, adv_head.z + .12f};
    // where the drift ends: further round, a little back and above, looking down at where they fall
    const float a2 = adv_angle - adv_side * .6f;
    const vise::Vec3 drift_to{at.x + std::cos(a2) * 2.3f, at.y + std::sin(a2) * 2.3f, at.z + 1.1f};
    // longer flights for longer shots: .7 s up close, up to 1.6 s from far off
    fly_for = (std::min)(1.6, .7 + double(len) / 250.0) / g_cfg.adv_fly_speed;
    const bool long_shot = (g_cfg.adv_long_from > 0 && len > g_cfg.adv_long_from) || len > kAlwaysZoomFrom;
    const int approach = len > kAlwaysZoomFrom ? ApproachZoom : g_cfg.cam_approach[kill];
    const bool zoom = approach == ApproachZoom || (approach == ApproachAuto && long_shot);
    adv_cut = approach == ApproachZoom || approach == ApproachCut;
    load_for = 0;
    if (long_shot) {
        // an extra high-detail area round them; loading stays centred on you, so your surroundings keep their
        // detail (moving the loading focus there made everything round you go rough for a moment)
        g_inv.invoke_void(SET_HD_AREA, adv_head, 60.f);
        focused = true;
    }
    if (zoom) {
        // time stays stopped while it loads, zoomed in on them (below): .45 s (by default), up to twice that
        // for the longest shots. Short, and the zoom starts at once, so it reads as part of the shot.
        const double base = g_cfg.adv_long_hold;
        const double past = g_cfg.adv_long_from > 0 && len > g_cfg.adv_long_from ? double(len - g_cfg.adv_long_from) : 0.0;
        load_for = (std::min)(2.0 * base, base + past / 450.0);
    }
    // then a beat on the close-up before it moves again; longer after a long shot, so the last of their
    // area finishes loading while everything is still stopped
    frozen_for = load_for + (adv_cut ? 0.0 : fly_for) + (long_shot ? double(g_cfg.adv_freeze) : .3);
    if (g_cfg.log)
        logf(VISE_LOG_INFO, "overkill: advanced kill cam %.0f m: %s%s", len, zoom ? "zoom, then " : "", adv_cut ? "cut" : "fly");
    const uint32_t kind = vise::game::joaat32("DEFAULT_SCRIPTED_CAMERA");
    cam = c.create_camera_with_params(kind, fly_from, vise::Vec3{0, 0, 0}, fov_from, true, 2);
    cam_mid = c.create_camera_with_params(kind, fly_to, vise::Vec3{0, 0, 0}, 38.f, false, 2);
    cam_end = c.create_camera_with_params(kind, drift_to, vise::Vec3{0, 0, 0}, 42.f, false, 2);
    if (!cam || !cam_mid || !cam_end) {
        if (g_cfg.log) logf(VISE_LOG_WARN, "overkill: advanced kill cam could not be created");
        release_cam();
        return false;
    }
    adv_victim = victim;
    g_inv.invoke_void(POINT_CAM_AT_ENTITY, cam, victim, vise::Vec3{0, 0, adv_lift}, true);
    g_inv.invoke_void(POINT_CAM_AT_ENTITY, cam_mid, victim, vise::Vec3{0, 0, adv_lift}, true);
    g_inv.invoke_void(POINT_CAM_AT_ENTITY, cam_end, victim, vise::Vec3{0, 0, .3f}, true);
    c.render_script_cams(true, false, 0, true, false, 0);
    if (load_for > 0) {
        // While their area loads, zoom down the line of fire to them like a scope. The game picks a ped's
        // high-detail model by distance from the camera scaled by its zoom, so this close framing makes it start
        // loading theirs now, not only once the camera reaches them (it used to arrive a second too early and
        // show the rough model through the whole close-up).
        const float zoom = (std::clamp)(2.f * std::atan(2.5f / len) * 57.2958f, 1.5f, 12.f);
        cam_zoom = c.create_camera_with_params(kind, fly_from, vise::Vec3{0, 0, 0}, zoom, false, 2);
        if (cam_zoom) {
            g_inv.invoke_void(POINT_CAM_AT_ENTITY, cam_zoom, victim, vise::Vec3{0, 0, adv_lift}, true);
            g_inv.invoke_void(SET_CAM_ACTIVE_WITH_INTERP, cam_zoom, cam, int32_t(load_for * .6 * 1000.0),
                              int32_t(1), int32_t(1));
        }
    }
    adv = true;
    adv_flying = false;
    adv_drift = false;
    adv_logged = 0;
    return true;
}
void move_adv()
{
    if (!adv || !cam_end) return;
    const double t = g_time - started;
    if (g_cfg.log && t >= adv_logged) {
        // how far the blend has got (the game runs it; this shows whether it keeps going while frozen)
        adv_logged = t + .25;
        const auto at = g_inv.call<vise::Vec3>(vise::natives::CAMERA::GET_FINAL_RENDERED_CAM_COORD);
        const float tx = fly_to.x - fly_from.x, ty = fly_to.y - fly_from.y, tz = fly_to.z - fly_from.z;
        const float d2 = tx * tx + ty * ty + tz * tz;
        const float k = d2 > 1e-4f ? ((at.x - fly_from.x) * tx + (at.y - fly_from.y) * ty + (at.z - fly_from.z) * tz) / d2 : 1.f;
        logf(VISE_LOG_INFO, "overkill: advanced kill cam t=%.2fs fly %.0f%% (%s)", t, k * 100.f, adv_drift ? "drift" : "frozen");
    }
    if (!adv_flying && t >= load_for) {
        // loaded (or close): fly in, or cut straight there for very long shots
        adv_flying = true;
        g_inv.invoke_void(SET_CAM_ACTIVE_WITH_INTERP, cam_mid, cam_zoom ? cam_zoom : cam, int32_t(adv_cut ? 0 : fly_for * 1000.0),
                          int32_t(1), int32_t(1));
        if (g_cfg.log && load_for > 0)
            logf(VISE_LOG_INFO, "overkill: zoomed while their area loaded for %.2fs, then %s", load_for, adv_cut ? "cut" : "fly");
    }
    if (!adv_drift && t >= frozen_for) {
        adv_drift = true;
        g_inv.invoke_void(SET_CAM_ACTIVE_WITH_INTERP, cam_end, cam_mid, int32_t((std::max)(.5f, hold) * 1000.f), int32_t(1), int32_t(1));
    }
}
void move_cam()
{
    if (adv) { move_adv(); return; }
    // The game moves the camera. Once, halfway through, log whether its blend is still running, to learn
    // whether the blend runs in real time or slowed game time.
    if (cam_end && !cam_checked && g_cfg.log && g_time - started >= hold * .5f) {
        cam_checked = true;
        logf(VISE_LOG_INFO, "overkill: kill cam halfway: blend running=%d",
             g_inv.call<bool>(IS_CAM_INTERPOLATING, cam_end) ? 1 : 0);
    }
}

// What kind of kill it was, or -1 when it does not count (someone else's kill, a fall...).
int kill_kind(const vise::NativeHandle& victim, const vise::NativeHandle& player, const vise::Vec3& at, const vise::Vec3& you,
              bool bleeding, bool head)
{
    const bool by_you = g_inv.call<bool>(HAS_DAMAGED_BY_ENTITY, victim, player, true, true);
    const bool shot = by_you && g_time - last_shot < 1.0;
    if (bleeding && !shot) return KillBleedOut; // bled out (a finishing shot counts as a shot)
    const float dx = at.x - you.x, dy = at.y - you.y;
    if (g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE, victim) &&
        g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, player, false) && dx * dx + dy * dy < 20.f * 20.f)
        return KillDriving;
    if (!by_you) return -1;
    if (vise::game::Fire(g_inv).is_explosion_in_sphere(vise::game::ExplosionTag::DontCare, at, g_cfg.explosion_radius))
        return KillExplosion;
    if (shot) return head ? KillHeadshot : KillGunshot;
    return -1;
}
void on_kill(const vise::NativeHandle& victim, const vise::NativeHandle& player, bool bleeding, bool head)
{
    const bool over_hitstop = active && is_hitstop;
    if ((!g_cfg.kill_cam && !g_cfg.seamless_slowmo) || (active && !over_hitstop) || g_time < next_allowed || !player.valid()) return;
    float now = 0;
    if (!read_scale(now)) return;
    // another script or mod has the game's speed (during a hit-stop it should be the one that set)
    if (over_hitstop ? std::fabs(now - last_set) > .02f : (now < .99f || now > 1.01f)) return;
    const auto a = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, victim, true);
    const auto b = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, player, true);
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    const int kind = kill_kind(victim, player, a, b, bleeding, head);
    if (kind < 0 || !g_cfg.cam_on[kind]) return;
    if (g_cfg.kill_cam && !g_cfg.cam_on[KillDriving] &&
        g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, player, false))
        return;
    // your shots count at any distance (sniper kills); other kills only within the range
    const bool shot = kind == KillHeadshot || kind == KillGunshot;
    if (!shot && dx * dx + dy * dy + dz * dz > g_cfg.killcam_range * g_cfg.killcam_range) return;
    const float roll_chance = g_cfg.kill_cam ? g_cfg.cam_chance[kind] : g_cfg.seamless_slowmo_chance;
    rng = rng * 1664525u + 1013904223u;
    if (float((rng >> 8) & 0xFFFF) / 655.35f >= roll_chance) {
        if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: %s kill, slow-mo not rolled (%.0f%%)", kKillNames[kind], roll_chance);
        return;
    }
    active = true;
    is_hitstop = false;
    started = g_time;
    cur_speed = g_cfg.slowmo_speed;
    cur_recover = g_cfg.slowmo_recover;
    cur_cooldown = g_cfg.slowmo_cooldown;
    frozen_for = 0;
    fine_hold_until = g_time + 4.0;
    fine_time::set(true);
    if (g_cfg.kill_cam) {
        hold = (std::max)(g_cfg.slowmo_seconds, g_cfg.cam_seconds[kind]);
        if (g_cfg.cam_adv[kind] && start_adv(victim, a, kind)) {
            set_scale(kFreezeScale);
        } else {
            set_scale(cur_speed);
            start_cam(victim, a, b, hold);
        }
    } else {
        // Seamless slow-mo: smooth combat slowdown without hijacking camera or player control.
        adv = false;
        hold = g_cfg.slowmo_seconds;
        set_scale(cur_speed);
    }
    if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: %s kill, %s (%.2fx)%s", kKillNames[kind],
                        g_cfg.kill_cam ? (adv ? "advanced kill cam" : "basic kill cam") : "seamless slow-mo",
                        cur_speed, cam ? "" : " without camera");
}
void trigger_hitstop(float speed, float duration_s, float cooldown_s)
{
    if (!g_cfg.melee_hitstop || active || g_time < next_hitstop_allowed) return;
    float now = 0;
    if (!read_scale(now) || now < .99f || now > 1.01f) return;
    fine_time::set(true);
    if (!fine_time::patched) return; // avoid 1/30 s step freeze when fine_time is unavailable
    fine_hold_until = g_time + 4.0;
    active = true;
    is_hitstop = true;
    adv = false;
    started = g_time;
    hold = duration_s;
    frozen_for = 0;
    cur_speed = speed;
    cur_recover = (std::min)(.04f, duration_s);
    cur_cooldown = cooldown_s;
    set_scale(cur_speed);
}
void end()
{
    release_cam();
    active = false;
    fine_hold_until = g_time + 4.0;
    // each has its own cooldown: a punch never holds back a kill's slow motion
    (is_hitstop ? next_hitstop_allowed : next_allowed) = g_time + cur_cooldown;
    is_hitstop = false;
}
void tick()
{
    // With a writable near float, toggling is a 1-ns store with no Focus overlap; fallback keeps the 4 s hold.
    if (fine_time::rw_value) {
        fine_time::set(active);
        if (!active) fine_time::sync_idle();
    } else {
        fine_time::set(active || g_time < fine_hold_until);
    }
    const auto player = vise::game::Player::local(g_inv).ped_handle();
    if (player.valid() && g_inv.call<bool>(vise::natives::PED::IS_PED_SHOOTING, player)) last_shot = g_time;
    if (!active) return;
    float now = 0;
    if (!read_scale(now) || std::fabs(now - last_set) > .02f) { end(); return; } // another script or mod changed the speed: theirs now
    move_cam();
    const double t = g_time - started - frozen_for;
    if (t < 0) {
        set_scale(kFreezeScale); // advanced: frozen while the camera flies in
    } else if (t < hold) {
        set_scale(cur_speed);
    } else if (t < hold + cur_recover) {
        release_cam(); // ease back to your view while the speed comes back
        const float k = float((t - hold) / cur_recover);
        set_scale(cur_speed + (1.f - cur_speed) * k * k * (3.f - 2.f * k));
    } else {
        set_scale(1.f);
        end();
    }
}
void stop()
{
    release_cam();
    if (active) set_scale(1.f);
    active = is_hitstop = false;
    fine_hold_until = 0;
    fine_time::set(false);
}
} // namespace slowmo

// Progressive facial bruising & blood decals for Brutal Fistfights.
constexpr uint32_t joaat(const char* s)
{
    uint32_t h = 0;
    for (; *s; ++s) {
        char c = *s;
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        h += uint8_t(c);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

enum class TraumaKind { FaceBlunt, Vehicle, Blade, BloodSoak, Blast, Gunshot };

struct DamagePackCatalog {
    bool discovered = false;
    bool queue_verified = false;
    std::unordered_map<uintptr_t, uint32_t> ptr_to_hash;
    std::vector<uint32_t> face_blunt;
    std::vector<uint32_t> vehicle;
    std::vector<uint32_t> blade;
    std::vector<uint32_t> blood_soak;
    std::vector<uint32_t> blast;
    std::vector<uint32_t> gunshot;
} g_packs;

// Walks GTA VI 1.0.2.1's live PedDamagePack hash table (FindPedDamagePack @ 0x04EF6EA0,
// buckets @ 0x0AAF41A0, count @ 0x0AAF41A8) to discover which authentic damage pack hashes
// actually exist in this build — zero guessing, zero silent no-ops.
void discover_damage_packs()
{
    if (g_packs.discovered || !g_base) return;
    static constexpr uint8_t kSig[] = {0x44, 0x8B, 0x05, 0x01, 0xD3, 0xBF, 0x05, 0x45, 0x85, 0xC0};
    if (!game::matches(g_base + 0x04EF6EA0, kSig)) {
        g_packs.discovered = true;
        return;
    }
    uint32_t nbuckets = 0;
    uintptr_t buckets_ptr = 0;
    if (!rd(g_base + 0x0AAF41A8, nbuckets) || !rd(g_base + 0x0AAF41A0, buckets_ptr) ||
        nbuckets == 0 || nbuckets > 65536 || buckets_ptr < 0x10000)
        return; // table not populated yet; retry on next tick

    std::vector<uint32_t> live_hashes;
    live_hashes.reserve(256);
    for (uint32_t b = 0; b < nbuckets; ++b) {
        uintptr_t node = 0;
        if (!rd(buckets_ptr + uintptr_t(b) * 8, node)) continue;
        int guard = 0;
        while (node > 0x10000 && guard++ < 64) {
            uint32_t h = 0;
            uintptr_t val = 0, nxt = 0;
            if (!rd(node, h) || !rd(node + 0x08, val) || !rd(node + 0x10, nxt)) break;
            if (h != 0) {
                live_hashes.push_back(h);
                if (val > 0x10000) g_packs.ptr_to_hash[val] = h;
            }
            node = nxt;
        }
    }
    if (live_hashes.empty()) return; // retry once assets finish loading
    g_packs.discovered = true;
    static constexpr uint8_t kQueueSig[] = {0x8B, 0x05, 0xF6, 0xE2, 0x59, 0x09, 0x48, 0x89, 0x3B};
    g_packs.queue_verified = game::matches(g_base + 0x01564D28, kQueueSig);

    auto has_live = [&](uint32_t h) {
        for (uint32_t x : live_hashes) if (x == h) return true;
        return false;
    };
    struct Cand { const char* name; TraumaKind kind; };
    static constexpr Cand kCands[] = {
        // Blunt / Facial Trauma
        {"TD_MELEE_FACE_L", TraumaKind::FaceBlunt}, {"TD_MELEE_FACE_R", TraumaKind::FaceBlunt},
        {"TD_MELEE_FACE_JAW", TraumaKind::FaceBlunt}, {"TD_MELEE_BATWAIST", TraumaKind::FaceBlunt},
        {"TD_MELEE_BAT_HEAD", TraumaKind::FaceBlunt}, {"Skin_Melee_0", TraumaKind::FaceBlunt},
        {"Skin_Melee_1", TraumaKind::FaceBlunt}, {"SCR_Torture", TraumaKind::FaceBlunt},
        {"SCR_TrevorTreeBang", TraumaKind::FaceBlunt}, {"TD_PISTOL_MELEE", TraumaKind::FaceBlunt},
        {"TD_RIFLE_MELEE", TraumaKind::FaceBlunt}, {"MELEE_FACE_L", TraumaKind::FaceBlunt},
        {"MELEE_FACE_R", TraumaKind::FaceBlunt}, {"MELEE_FACE_JAW", TraumaKind::FaceBlunt},
        {"Face_Bruise", TraumaKind::FaceBlunt}, {"Blunt_Face", TraumaKind::FaceBlunt},
        // Vehicle / Road Rash
        {"BigHitByVehicle", TraumaKind::Vehicle}, {"BigRunOverByVehicle", TraumaKind::Vehicle},
        {"HitByVehicle", TraumaKind::Vehicle}, {"RunOverByVehicle", TraumaKind::Vehicle},
        {"Car_Crash_Heavy", TraumaKind::Vehicle}, {"Car_Crash_Light", TraumaKind::Vehicle},
        {"Fall", TraumaKind::Vehicle}, {"Fall_Low", TraumaKind::Vehicle},
        {"SCR_Dumpster", TraumaKind::Vehicle}, {"RoadRash", TraumaKind::Vehicle},
        // Blade Lacerations / Slashes
        {"TD_KNIFE_FRONT", TraumaKind::Blade}, {"TD_KNIFE_FRONT_VA", TraumaKind::Blade},
        {"TD_KNIFE_FRONT_VB", TraumaKind::Blade}, {"TD_KNIFE_REAR", TraumaKind::Blade},
        {"TD_KNIFE_REAR_VA", TraumaKind::Blade}, {"TD_KNIFE_REAR_VB", TraumaKind::Blade},
        {"TD_KNIFE_STEALTH", TraumaKind::Blade}, {"TD_MACHETE", TraumaKind::Blade},
        {"TD_HATCHET", TraumaKind::Blade}, {"SCR_Cougar", TraumaKind::Blade},
        {"SCR_Shark", TraumaKind::Blade}, {"Knife_Slash", TraumaKind::Blade},
        // Blood Soaking / Arterial / Shotgun
        {"Splashback_Face_0", TraumaKind::BloodSoak}, {"Splashback_Face_1", TraumaKind::BloodSoak},
        {"Splashback_Torso_0", TraumaKind::BloodSoak}, {"Splashback_Torso_1", TraumaKind::BloodSoak},
        {"TD_SHOTGUN_FRONT_KILL", TraumaKind::BloodSoak}, {"TD_SHOTGUN_REAR_KILL", TraumaKind::BloodSoak},
        {"TD_SHOTGUN_FRONT", TraumaKind::BloodSoak}, {"TD_SHOTGUN_REAR", TraumaKind::BloodSoak},
        {"Hose_Blood", TraumaKind::BloodSoak}, {"Blood_Soak", TraumaKind::BloodSoak},
        // Explosion / Blast
        {"Explosion_Med", TraumaKind::Blast}, {"Explosion_Large", TraumaKind::Blast},
        {"Explosion_Small", TraumaKind::Blast}, {"Burn_Med", TraumaKind::Blast},
        {"Burn_Large", TraumaKind::Blast},
        // Gunshot / Bullet Holes (probed safely against the live 1.0.2.1 pack table)
        {"BulletSmall", TraumaKind::Gunshot}, {"BulletLarge", TraumaKind::Gunshot},
        {"BulletMedium", TraumaKind::Gunshot}, {"BulletHole", TraumaKind::Gunshot},
        {"Bullet_Small", TraumaKind::Gunshot}, {"Bullet_Large", TraumaKind::Gunshot},
        {"ShotgunSmall", TraumaKind::Gunshot}, {"ShotgunLarge", TraumaKind::Gunshot},
        {"ShotgunSmallMonochrome", TraumaKind::Gunshot}, {"ShotgunLargeMonochrome", TraumaKind::Gunshot},
        {"Shotgun_Small", TraumaKind::Gunshot}, {"Shotgun_Large", TraumaKind::Gunshot},
        {"TD_PISTOL_FRONT", TraumaKind::Gunshot}, {"TD_PISTOL_REAR", TraumaKind::Gunshot},
        {"TD_PISTOL_FRONT_KILL", TraumaKind::Gunshot}, {"TD_PISTOL_REAR_KILL", TraumaKind::Gunshot},
        {"TD_RIFLE_FRONT", TraumaKind::Gunshot}, {"TD_RIFLE_REAR", TraumaKind::Gunshot},
        {"TD_SMG_FRONT", TraumaKind::Gunshot}, {"TD_SMG_REAR", TraumaKind::Gunshot},
        {"TD_SHOTGUN_HEAD", TraumaKind::Gunshot}, {"Gunshot_Small", TraumaKind::Gunshot},
        {"Gunshot_Large", TraumaKind::Gunshot}, {"EntryWound", TraumaKind::Gunshot},
        {"ExitWound", TraumaKind::Gunshot}, {"Big_Bullet", TraumaKind::Gunshot},
        {"Small_Bullet", TraumaKind::Gunshot},
    };
    // Verified live GTA VI 1.0.2.1 damage pack hashes captured directly from the engine's
    // ApplyPedDamagePack queue (0x0AB03028):
    //   0x83B76FDB, 0x8F904CD7, 0xD936C304             = bleeding / blood-soaking trauma packs
    //   0x4279339D, 0x44713C19, 0x59E79CA8, 0x7F685B01 = blunt / fistfight / bat bruising packs
    //   0x10DB1351, 0xDF09B128, 0xB19DCB8F, 0x36C4CF49 = knife stab / machete slash packs
    //   0xB1145DE1                                     = vehicle impact / road-rash pack
    static constexpr uint32_t kLiveBloodSoak[] = {0x83B76FDBu, 0x8F904CD7u, 0xD936C304u};
    static constexpr uint32_t kLiveBluntFace[] = {0x59E79CA8u, 0x4279339Du, 0x44713C19u, 0x7F685B01u};
    static constexpr uint32_t kLiveBladeCut[]  = {0x10DB1351u, 0xDF09B128u, 0xB19DCB8Fu, 0x36C4CF49u};
    static constexpr uint32_t kLiveVehicle[]   = {0xB1145DE1u};
    for (uint32_t h : kLiveBladeCut) {
        if (has_live(h)) g_packs.blade.push_back(h);
    }
    for (uint32_t h : kLiveVehicle) {
        if (has_live(h)) g_packs.vehicle.push_back(h);
    }
    for (uint32_t h : kLiveBloodSoak) {
        if (!has_live(h)) continue;
        g_packs.blood_soak.push_back(h);
        if (g_packs.blade.size() < 2) g_packs.blade.push_back(h);
        g_packs.blast.push_back(h);
        g_packs.vehicle.push_back(h);
    }
    for (uint32_t h : kLiveBluntFace) {
        if (!has_live(h)) continue;
        g_packs.face_blunt.push_back(h);
        g_packs.vehicle.push_back(h);
    }

    int matched = 0;
    for (const auto& c : kCands) {
        const uint32_t h = joaat(c.name);
        if (!has_live(h)) continue;
        ++matched;
        switch (c.kind) {
        case TraumaKind::FaceBlunt: g_packs.face_blunt.push_back(h); break;
        case TraumaKind::Vehicle:   g_packs.vehicle.push_back(h); break;
        case TraumaKind::Blade:     g_packs.blade.push_back(h); break;
        case TraumaKind::BloodSoak: g_packs.blood_soak.push_back(h); break;
        case TraumaKind::Blast:     g_packs.blast.push_back(h); break;
        case TraumaKind::Gunshot:   g_packs.gunshot.push_back(h); break;
        }
        if (g_cfg.log)
            logf(VISE_LOG_INFO, "overkill: damage pack verified: %s (0x%08X)", c.name, h);
    }
    if (g_cfg.log) {
        logf(VISE_LOG_INFO, "overkill: damage pack table scan: %zu live packs (%d matched by name: face=%zu veh=%zu blade=%zu soak=%zu blast=%zu gun=%zu)",
             live_hashes.size(), matched, g_packs.face_blunt.size(), g_packs.vehicle.size(),
             g_packs.blade.size(), g_packs.blood_soak.size(), g_packs.blast.size(), g_packs.gunshot.size());
        // Log up to 40 live hashes from the table so we can inspect any GTA VI-specific packs.
        char buf[384];
        size_t pos = 0;
        const size_t limit = (std::min)(live_hashes.size(), size_t(40));
        for (size_t i = 0; i < limit; ++i) {
            const int n = std::snprintf(buf + pos, sizeof(buf) - pos, "%s0x%08X", i ? " " : "", live_hashes[i]);
            if (n <= 0 || pos + size_t(n) >= sizeof(buf) - 16) {
                logf(VISE_LOG_INFO, "overkill: live damage pack hashes: %s", buf);
                pos = 0;
                std::snprintf(buf, sizeof(buf), "0x%08X", live_hashes[i]);
                pos = std::strlen(buf);
            } else {
                pos += size_t(n);
            }
        }
        if (pos > 0) logf(VISE_LOG_INFO, "overkill: live damage pack hashes: %s", buf);
    }
}

void spy_damage_pack_queue()
{
    if (!g_cfg.log || !g_packs.discovered || !g_packs.queue_verified || !g_base) return;
    uint32_t cnt = 0;
    uintptr_t arr = 0;
    if (!rd(g_base + 0x0AB03024, cnt) || !rd(g_base + 0x0AB03028, arr) || cnt == 0 || cnt > 64 || arr < 0x10000)
        return;
    static uint32_t s_last_h = 0;
    static double s_last_at = -10.0;
    const uint32_t n = (std::min)(cnt, uint32_t(16));
    for (uint32_t k = 0; k < n; ++k) {
        uintptr_t p = 0;
        float dmg = 0.f, mult = 0.f;
        if (!rd(arr + uintptr_t(k) * 24, p) || p < 0x10000) continue;
        auto it = g_packs.ptr_to_hash.find(p);
        if (it == g_packs.ptr_to_hash.end()) continue;
        rd(arr + uintptr_t(k) * 24 + 0x0C, dmg);
        rd(arr + uintptr_t(k) * 24 + 0x10, mult);
        if (it->second == s_last_h && g_time - s_last_at < 0.08) continue;
        s_last_h = it->second;
        s_last_at = g_time;
        logf(VISE_LOG_INFO, "overkill: [%.2fs] engine damage pack hash=0x%08X (dmg=%.2f, mult=%.2f, q=%u)",
             g_time, it->second, dmg, mult, cnt);
    }
}

void apply_trauma_pack(const vise::NativeHandle& ped, TraumaKind kind, float damage, float mult = 1.0f)
{
    if (!g_packs.discovered) discover_damage_packs();
    const std::vector<uint32_t>* pool = nullptr;
    switch (kind) {
    case TraumaKind::FaceBlunt: pool = &g_packs.face_blunt; break;
    case TraumaKind::Vehicle:   pool = &g_packs.vehicle; break;
    case TraumaKind::Blade:     pool = &g_packs.blade; break;
    case TraumaKind::BloodSoak: pool = &g_packs.blood_soak; break;
    case TraumaKind::Blast:     pool = &g_packs.blast; break;
    case TraumaKind::Gunshot:   pool = &g_packs.gunshot; break;
    }
    if (!pool || pool->empty()) return;
    static size_t s_pack_rr = 0;
    const uint32_t pack = (*pool)[(s_pack_rr++) % pool->size()];
    // GTA VI 1.0.2.1 engine callers pass damage=0.0f, mult=1.0f to apply full pack strength.
    (void)damage;
    g_inv.invoke_void(vise::natives::PED::APPLY_PED_DAMAGE_PACK, ped, pack, 0.0f, std::clamp(mult, 0.5f, 2.0f));
}

void apply_facial_injury(const vise::NativeHandle& ped, int hits)
{
    if (!g_cfg.melee_facial_injuries || hits < 2) return;
    if (!g_packs.discovered) discover_damage_packs();
    const int stage = (hits - 2) / 2;
    if (!g_packs.face_blunt.empty()) {
        const uint32_t pack = g_packs.face_blunt[size_t(stage) % g_packs.face_blunt.size()];
        g_inv.invoke_void(vise::natives::PED::APPLY_PED_DAMAGE_PACK, ped, pack, 0.0f, 1.0f);
        return;
    }
}

inline void set_suffering_mood(const vise::NativeHandle& ped, int stage)
{
    const uint32_t mood = (stage <= 1) ? joaat32("mood_stressed_1") : joaat32("mood_injured_1");
    g_inv.invoke_void(vise::natives::PED::_SET_PLAYER_FACIAL_MOOD, ped, mood, uint32_t(5));
}

inline void clear_suffering_mood(const vise::NativeHandle& ped)
{
    g_inv.invoke_void(vise::natives::PED::_CLEAR_PLAYER_FACIAL_MOOD, ped);
}

// Optional ambient-only corpse retention (off by default). Only retains street population types 1..5,
// never story mission (7) or scripted scene (8) peds, and releases everything on expiry, range, or disable.
namespace corpses {
struct Claimed {
    vise::NativeHandle ped{};
    double claimed_at = 0;
};
std::vector<Claimed> g_list;

void release_one(vise::NativeHandle ped)
{
    if (ped.valid() && g_inv.call<bool>(vise::natives::ENTITY::DOES_ENTITY_EXIST, ped)) {
        g_inv.invoke_void(vise::natives::ENTITY::SET_PED_AS_NO_LONGER_NEEDED, &ped);
    }
}

void release_all()
{
    for (const auto& c : g_list) release_one(c.ped);
    g_list.clear();
}

void claim(const vise::NativeHandle& ped)
{
    if (!g_cfg.keep_corpses || !ped.valid()) return;
    for (const auto& c : g_list) if (c.ped.lo == ped.lo && c.ped.hi == ped.hi) return;
    const uint32_t pop = g_inv.call<uint32_t>(vise::natives::ENTITY::GET_ENTITY_POPULATION_TYPE, ped);
    if (pop < 1u || pop > 5u) return; // ambient street peds only; never mission (7) or scene (8)
    const size_t cap = size_t(std::clamp(g_cfg.max_corpses, 1.f, 32.f));
    while (g_list.size() >= cap) {
        release_one(g_list.front().ped);
        g_list.erase(g_list.begin());
    }
    g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_AS_MISSION_ENTITY, ped, true, true);
    g_list.push_back({ped, g_time});
}

void tick()
{
    if (!g_cfg.keep_corpses) {
        if (!g_list.empty()) release_all();
        return;
    }
    if (g_list.empty()) return;
    static double next_check = 0;
    if (g_time < next_check) return;
    next_check = g_time + 0.25; // 4 Hz is plenty for distance/TTL cleanup
    const auto player = vise::game::Player::local(g_inv).ped_handle();
    const bool have_player = player.valid();
    const auto you = have_player ? g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, player, true) : vise::Vec3{};
    const double ttl = std::clamp(double(g_cfg.corpse_seconds), 10.0, 900.0);
    const size_t cap = size_t(std::clamp(g_cfg.max_corpses, 1.f, 32.f));
    while (g_list.size() > cap) {
        release_one(g_list.front().ped);
        g_list.erase(g_list.begin());
    }
    for (size_t i = 0; i < g_list.size();) {
        auto& c = g_list[i];
        bool drop_it = !g_inv.call<bool>(vise::natives::ENTITY::DOES_ENTITY_EXIST, c.ped) || (g_time - c.claimed_at >= ttl);
        if (!drop_it && have_player) {
            const auto at = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, c.ped, true);
            const float dx = at.x - you.x, dy = at.y - you.y, dz = at.z - you.z;
            const float r = std::clamp(g_cfg.corpse_range, 40.f, 250.f);
            if (dx * dx + dy * dy + dz * dz > r * r) drop_it = true;
        }
        if (drop_it) {
            release_one(c.ped);
            g_list.erase(g_list.begin() + ptrdiff_t(i));
        } else {
            ++i;
        }
    }
}
} // namespace corpses

// ------------------------------------------------------------------ aftermath: blood
//
// After a cut, follow the body until it lands, then project a directional exit/impact blood pool
// pattern without blowing out RAGE's decal cap.

struct Fall {
    vise::NativeHandle ped{};
    double cut_at = 0;
    bool whole = false;     // whole-body burst
    int parts = 0;          // pieces cut off
    bool airborne = false;
    bool kill = false;      // fatal cut still to be applied
    float dir_x = 0.f;      // normalized horizontal splatter/impact direction
    float dir_y = 0.f;
    bool has_dir = false;
};
std::vector<Fall> g_falls;
Rng g_rng{0xC0FFEEu};

// Global per-second decal ring-buffer guard so rapid firefights don't immediately evict older blood pools.
double g_blood_sec_at = 0.0;
int g_blood_sec_used = 0;
// Global blood multiplier with 1.5x baked into the 1.0 default baseline (0.0 = stock GTA VI only).
inline float effective_blood() { return std::clamp(g_cfg.blood_intensity * 1.5f, 0.f, 4.5f); }

bool blood_budget_take()
{
    if (g_time - g_blood_sec_at >= 1.0) {
        g_blood_sec_at = g_time;
        g_blood_sec_used = 0;
    }
    const int cap = static_cast<int>(std::clamp(28.f * (std::max)(effective_blood(), 0.5f), 14.f, 64.f));
    if (g_blood_sec_used >= cap) return false;
    ++g_blood_sec_used;
    return true;
}

inline vise::Vec3 floor_at_ped(const vise::NativeHandle& ped, const vise::Vec3& at)
{
    const float h = g_inv.call<float>(vise::natives::ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND, ped);
    return {at.x, at.y, at.z - (std::isfinite(h) && h >= 0.f && h < 4.f ? h : 0.f)};
}

void add_blood_pool_safe(const vise::Vec3& p)
{
    if (!g_cfg.blood_pools || effective_blood() <= 0.01f) return;
    // Skip static floor blood decals underwater or in the wave-washed surf zone (waves don't wash away static decals).
    float water_z = 0.0f;
    if (g_inv.call<bool>(vise::natives::WATER::GET_WATER_HEIGHT, p, &water_z) && p.z <= water_z + 0.18f) {
        return;
    }
    if (!blood_budget_take()) return;
    g_inv.invoke_void(vise::natives::GRAPHICS::_ADD_BLOOD_POOL_AT_COORDS, p);
}

// Progressive expanding bleed-out pools under settled injured/dead bodies (0s -> 5s -> 12s -> 22s).
namespace growing_pools {
struct Entry {
    vise::NativeHandle ped{};
    uint32_t bone = 0;
    float scale = 1.0f;
    double settled_at = 0.0;
    double next_at = 0.0;
    int stage = 0;
    int reanchors = 0;
    bool settled = false;
    vise::Vec3 anchor{};
};
std::vector<Entry> g_list;

void clear() { g_list.clear(); }

void queue(const vise::NativeHandle& ped, uint32_t bone, float scale)
{
    if (!g_cfg.blood_pools || effective_blood() <= 0.01f || scale < 0.3f) return;
    for (auto& e : g_list) {
        if (e.ped.lo == ped.lo && e.ped.hi == ped.hi) {
            if (scale > e.scale) { e.scale = scale; e.bone = bone; }
            return;
        }
    }
    if (g_list.size() >= 16) g_list.erase(g_list.begin());
    g_list.push_back(Entry{ped, bone, scale, 0.0, g_time + 0.5, 0, 0, false, {}});
}

void tick()
{
    if (!g_cfg.blood_pools || effective_blood() <= 0.01f) { g_list.clear(); return; }
    static constexpr double kStageDelay[4] = {2.5, 8.0, 15.0, 24.0};
    static constexpr float kStageRad[4] = {0.15f, 0.36f, 0.58f, 0.82f};
    for (size_t i = 0; i < g_list.size();) {
        Entry& e = g_list[i];
        if (!g_inv.call<bool>(vise::natives::ENTITY::DOES_ENTITY_EXIST, e.ped)) {
            g_list.erase(g_list.begin() + i);
            continue;
        }
        const auto pos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, e.ped, true);
        if (!e.settled) {
            const auto vel = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_VELOCITY, e.ped, int32_t(0));
            const float spd2 = vel.x * vel.x + vel.y * vel.y + vel.z * vel.z;
            const float h = g_inv.call<float>(vise::natives::ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND, e.ped);
            if (spd2 < 0.015f && std::isfinite(h) && h < 0.65f) {
                if (e.settled_at <= 0.0) e.settled_at = g_time;
                if (g_time - e.settled_at >= 1.1) {
                    e.settled = true;
                    vise::Vec3 bpos = pos;
                    if (e.bone == 0 || !bone_position(e.ped, e.bone, bpos)) {
                        if (!bone_position(e.ped, joaat32("SKEL_Spine2"), bpos)) bpos = pos;
                    }
                    e.anchor = floor_at_ped(e.ped, bpos);
                    e.next_at = g_time;
                }
            } else {
                e.settled_at = 0.0;
            }
            ++i;
            continue;
        }
        // If body was dragged/bumped > 0.65m, re-settle once or twice at new location.
        const float mdx = pos.x - e.anchor.x, mdy = pos.y - e.anchor.y;
        if (mdx * mdx + mdy * mdy > 0.65f * 0.65f) {
            if (e.reanchors < 2) {
                ++e.reanchors;
                e.settled = false;
                e.settled_at = 0.0;
                ++i;
                continue;
            }
            g_list.erase(g_list.begin() + i);
            continue;
        }
        if (g_time >= e.next_at) {
            const float rad = kStageRad[e.stage] * e.scale * std::clamp(effective_blood() / 1.5f, 0.6f, 1.5f);
            const int drops = (e.stage == 0) ? 2 : 3;
            const float base_a = g_rng.next() * 6.2831853f;
            for (int d = 0; d < drops; ++d) {
                const float ang = base_a + (6.2831853f / float(drops)) * float(d) + (g_rng.next() - 0.5f) * 0.5f;
                add_blood_pool_safe({e.anchor.x + std::cos(ang) * rad, e.anchor.y + std::sin(ang) * rad, e.anchor.z});
            }
            ++e.stage;
            if (e.stage >= 4) {
                g_list.erase(g_list.begin() + i);
                continue;
            }
            e.next_at = e.settled_at + 1.1 + kStageDelay[e.stage];
        }
        ++i;
    }
}
} // namespace growing_pools

// Attach native active bleeding/arterial/entry wound VFX to a severed stump or bullet/blade wound.
void trigger_bleeding_wound_vfx(const vise::NativeHandle& ped, uint32_t bone_hash,
                                float dir_x, float dir_y, float intensity,
                                const vise::Vec3& off = {0.f, 0.f, 0.f})
{
    if (!g_cfg.blood_pools || intensity <= 0.05f) return;
    const auto bidx = g_inv.try_call<int32_t>(vise::natives::ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME, ped, bone_hash);
    if (!bidx || *bidx < 0) return;
    const vise::Vec3 norm{dir_x, dir_y, 0.25f};
    g_inv.invoke_void(vise::natives::PED::_SET_BLEEDING_WOUND_EFFECT_ON_PED,
                      ped, *bidx, int32_t(1), off, norm, std::clamp(intensity, 0.1f, 2.5f));
}

void spill(const vise::NativeHandle& ped, const vise::Vec3& at, bool whole, int parts,
           float dir_x = 0.f, float dir_y = 0.f, bool has_dir = false)
{
    const float bi = effective_blood();
    if (!g_cfg.blood_pools || bi <= 0.01f) return;
    g_inv.invoke_void(vise::natives::GRAPHICS::_ADD_BLOOD_POOLS_FOR_PED, ped);

    const int base_pools = whole ? 7 : (std::min)(6, 2 + parts);
    const int pools = (std::max)(1, static_cast<int>(std::lround(float(base_pools) * bi)));
    const float spread = whole ? 1.55f : 0.95f;
    const float base_ang = has_dir ? std::atan2(dir_y, dir_x) : 0.f;
    for (int i = 0; i < pools; ++i) {
        float a = g_rng.next() * 6.2831853f;
        float r = spread * std::sqrt(g_rng.next());
        // Bias ~65% of pools into a directional exit/impact cone behind the victim when direction is known.
        if (has_dir && g_rng.next() < 0.65f) {
            const float cone = whole ? 0.90f : 0.55f; // radians half-angle
            a = base_ang + (g_rng.next() * 2.f - 1.f) * cone;
            r = (0.30f + 1.25f * g_rng.next()) * (whole ? 1.35f : 1.0f);
        }
        add_blood_pool_safe({at.x + std::cos(a) * r, at.y + std::sin(a) * r, at.z});
    }
}

// Non-dismemberment caliber-scaled directional bullet splatter & exit streaks.
void spill_gunshot(const vise::NativeHandle& ped, const vise::Vec3& at, const vise::Vec3& from_pos,
                   int wtype, int pcls_int, bool headshot, bool killed)
{
    if (!g_cfg.blood_pools) return;
    const float eff = std::clamp(effective_blood() * g_cfg.gunshot_blood, 0.f, 5.0f);
    if (eff <= 0.01f) return;

    float dx = at.x - from_pos.x, dy = at.y - from_pos.y;
    const float len = std::sqrt(dx * dx + dy * dy);
    const bool has_dir = len > 0.15f;
    if (has_dir) { dx /= len; dy /= len; }

    const bool is_shotgun = (wtype == 4 /*TShotgun*/);
    const bool is_heavy = (wtype == 7 /*TSniper*/ || wtype == 8 /*TMg*/ || pcls_int == 6 /*PcSniper*/ || pcls_int == 7 /*PcFifty*/);
    const bool is_rifle = (wtype == 5 /*TRifle*/ || wtype == 6 /*TRepeater*/ || wtype == 1 /*TRevolver*/);

    float expected = is_shotgun ? 2.4f : is_heavy ? 2.2f : is_rifle ? 1.15f : 0.45f;
    if (headshot) expected *= 1.55f;
    if (killed) expected *= 1.35f;
    expected *= eff;

    int count = static_cast<int>(std::floor(expected));
    if (g_rng.next() < (expected - float(count))) ++count;
    count = (std::min)(count, 6);
    if (count <= 0) return;

    const vise::Vec3 fl = floor_at_ped(ped, at);
    if (killed || headshot || is_shotgun || is_heavy) {
        g_inv.invoke_void(vise::natives::GRAPHICS::_ADD_BLOOD_POOLS_FOR_PED, ped);
    }
    const float base_ang = has_dir ? std::atan2(dy, dx) : (g_rng.next() * 6.2831853f);
    const float cone = is_shotgun ? 0.58f : is_heavy ? 0.25f : 0.38f;
    const float max_throw = is_shotgun ? 1.9f : is_heavy ? 2.1f : is_rifle ? 1.25f : 0.70f;
    for (int i = 0; i < count; ++i) {
        const float a = has_dir ? (base_ang + (g_rng.next() * 2.f - 1.f) * cone) : (g_rng.next() * 6.2831853f);
        const float r = 0.20f + g_rng.next() * max_throw;
        add_blood_pool_safe({fl.x + std::cos(a) * r, fl.y + std::sin(a) * r, fl.z});
    }
}



constexpr uint64_t kHeadMask = (1ull << game::Head) | (1ull << game::HeadBlast); // head: instant death
constexpr uint64_t kLegMask = 0x3Full << 9;      // feet, calves, thighs (bits 9..14): bleed out
constexpr uint64_t kThighMask = (1ull << game::LThigh) | (1ull << game::RThigh); // hip-level amputation: no thigh left for writhe anim
constexpr uint64_t kSmallMask = (1ull << 3) | (1ull << 6) | (1ull << 9) | (1ull << 12); // hands and feet

// Immediately fatal limb loss: head, whole-body burst, hip-level thigh amputation (femoral shock + avoids
// GTA VI's leg-clutching writhe animation grabbing empty air), or 2+ major limbs blown off at once.
inline bool fatal_limb_loss(uint64_t severed, bool whole)
{
    if (whole || (severed & (kHeadMask | kThighMask))) return true;
    uint64_t major = severed & ~kSmallMask;
    int major_cnt = 0;
    for (; major; major &= major - 1) ++major_cnt;
    return major_cnt >= 2;
}

void kill_now(const vise::NativeHandle& ped)
{
    g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, ped, int32_t(0), vise::NativeHandle{}, false, false);
}

// Limp ragdoll ("relax"), the same request Quicksilver's touch-ragdoll uses.
bool drop_limp(const vise::NativeHandle& ped, int32_t ms)
{
    alignas(16) static int32_t req[64]{};
    std::memset(req, 0, sizeof req);
    req[0] = static_cast<int32_t>(0x4349E22Bu); // joaat("relax")
    req[1] = ms;
    req[2] = ms + 1000;
    g_inv.invoke_void(vise::natives::PED::SET_PED_CAN_RAGDOLL, ped, true);
    g_inv.invoke_void(vise::natives::PED::CLEAR_RAGDOLL_BLOCKING_FLAGS, ped, static_cast<int>(0x3FFFFu & ~0x1000u));
    return g_inv.call<bool>(vise::natives::PED::_REQUEST_RAGDOLL_FOR_PED, ped, static_cast<void*>(req));
}

// The game's own dying state. Argument shapes read from the 1.0.2.1 native handlers.
// The ped does not die when injured, is held at an injury level, gets the game's bleed-out time and its
// injured locomotion. What the game then reports (dying, writhing) is logged.
constexpr uint64_t SET_PED_DIES_WHEN_INJURED = 0x3AF3ADE13DC2D490ull;   // (ped, bool)
constexpr uint64_t SET_PED_MIN_INJURY_LEVEL = 0xD4284D0DB6C62766ull;    // (ped, int 0..6)
constexpr uint64_t SET_PED_BLEEDOUT_TIME = 0xF7BC525D02CEA2CFull;       // (ped, float)
constexpr uint64_t FAKE_SET_PED_LOCO_INJURED = 0xA7167B7E74C34F7Eull;   // (ped, bool, float)
constexpr uint64_t IS_PED_DYING = 0x8056C6514B649B62ull;                // (ped) -> bool
constexpr uint64_t WEAPON_IS_TWO_HANDED = 0x130C62FEFAA9162Dull;         // (uint32_t hash) -> bool
constexpr uint64_t SET_PED_MOVE_RATE_OVERRIDE = 0x5AF5C62EF7A407F0ull;   // (ped, float)
constexpr uint64_t TRIGGER_PED_FLINCH_AT_COORD = 0x7021A23EF6E8E590ull;  // (ped, Vec3, int32_t)

// GTA VI 1.0.2.1 PLAY_PED_AMBIENT_SPEECH_NATIVE params struct
// Verified directly by disassembling game_scarlett_master.exe @ 0x4C0D280 -> 0x2AAA9E0 & 0x7D1E30:
//   r14 = &params + 0x08
//   [r14+0x08] (+0x10) = uint32_t speech_hash (used directly when non-zero; avoids RAGE script string ptr)
//   [r14+0x0C] (+0x14) = uint32_t voice_hash (0 = ped's own voice)
//   [r14+0x10] (+0x18) = int32_t  variation (0 = random)
//   [r14+0x14] (+0x1C) = uint32_t params_hash (SPEECH_PARAMS_* preset hash)
//   [r14+0x34] (+0x3C) = uint8_t  flag_104 (2 = inherit from SPEECH_PARAMS; 0 clobbers forced flags!)
//   [r14+0x3C] (+0x44) = uint8_t  flag_107 (2 = inherit from SPEECH_PARAMS)
//   [r14+0x3D] (+0x45) = uint8_t  flag_1a2 (1 = engine default true)
struct alignas(16) AmbientSpeechParams {
    uint64_t pad0 = 0;         // +0x00
    uint64_t script_str = 0;   // +0x08
    uint32_t speech_hash = 0;  // +0x10
    uint32_t voice_hash = 0;   // +0x14
    int32_t variation = 0;     // +0x18
    uint32_t params_hash = 0;  // +0x1C
    uint32_t u20 = 0;          // +0x20
    uint32_t u24 = 0;          // +0x24
    uint32_t u28 = 0;          // +0x28
    uint32_t listener[4] = {}; // +0x2C
    uint8_t flag_104 = 2;      // +0x3C
    uint8_t pad3d[3] = {};     // +0x3D..0x3F
    uint8_t flag_1a = 0;       // +0x40
    uint8_t pad41[3] = {};     // +0x41..0x43
    uint8_t flag_107 = 2;      // +0x44
    uint8_t flag_1a2 = 1;      // +0x45
    uint8_t flag_1be = 0;      // +0x46
    uint8_t pad47 = 0;         // +0x47
};
static_assert(offsetof(AmbientSpeechParams, speech_hash) == 0x10);
static_assert(offsetof(AmbientSpeechParams, voice_hash) == 0x14);
static_assert(offsetof(AmbientSpeechParams, variation) == 0x18);
static_assert(offsetof(AmbientSpeechParams, params_hash) == 0x1C);
static_assert(offsetof(AmbientSpeechParams, listener) == 0x2C);
static_assert(offsetof(AmbientSpeechParams, flag_104) == 0x3C);
static_assert(offsetof(AmbientSpeechParams, flag_107) == 0x44);
static_assert(offsetof(AmbientSpeechParams, flag_1a2) == 0x45);

struct SavedSpeechCtx {
    uintptr_t ptr = 0;
    uint32_t orig_cd = 0;
    float orig_prob = 1.0f;
};
std::vector<SavedSpeechCtx> g_saved_speech_ctx;

void restore_speech_cooldowns()
{
#ifndef _WIN32
    if (!pengvin::host || !pengvin::host->memory.write) {
        g_saved_speech_ctx.clear();
        return;
    }
    for (const SavedSpeechCtx& s : g_saved_speech_ctx) {
        pengvin::host->memory.write(s.ptr + 0x20, reinterpret_cast<const uint8_t*>(&s.orig_cd), sizeof(s.orig_cd));
        pengvin::host->memory.write(s.ptr + 0x30, reinterpret_cast<const uint8_t*>(&s.orig_prob), sizeof(s.orig_prob));
    }
#endif
    g_saved_speech_ctx.clear();
}

// Resets GTA VI 1.0.2.1's internal 5-second SpeechContext repeat timer (+0x20) and random probability
// gate (+0x30) via FindSpeechContext (RVA 0x01FC0750), and optionally clears the 8-slot pain ring
// buffer (RVA 0x07BC8400, used by audition_tick).
// Verified directly against game_scarlett_master.exe @ 0x2A9AC90..0x2A9AD25 & 0x2AA9F30.
void reset_speech_cooldown(uint32_t speech_hash, bool clear_pain_ring = false)
{
#ifndef _WIN32
    if (!g_base || !pengvin::host || !pengvin::host->memory.write || !speech_hash) return;
    static constexpr uint8_t kFindSig[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x89, 0xCF, 0x31, 0xC9};
    static constexpr uint8_t kRingSig[] = {0x39, 0x0D, 0xCA, 0xE4, 0x11, 0x05, 0x74, 0x49};
    static int s_verified = -1;
    if (s_verified < 0) {
        s_verified = (game::matches(g_base + 0x01FC0750, kFindSig) ? 1 : 0) |
                     (game::matches(g_base + 0x02AA9F30, kRingSig) ? 2 : 0);
    }
    if (s_verified & 1) {
        uint64_t ctx_ptr = 0, dummy_ptr = 0;
        uint32_t type_id = 0;
        rd(g_base + 0x07BD0648, dummy_ptr);
        if (os::call_game(g_base + 0x01FC0750, ctx_ptr, uint64_t(speech_hash)) &&
            ctx_ptr > 0x10000 && ctx_ptr != dummy_ptr && rd(ctx_ptr, type_id) && type_id == 0x11) {
            bool already_saved = false;
            for (const SavedSpeechCtx& s : g_saved_speech_ctx) {
                if (s.ptr == static_cast<uintptr_t>(ctx_ptr)) { already_saved = true; break; }
            }
            if (!already_saved) {
                SavedSpeechCtx saved{};
                saved.ptr = static_cast<uintptr_t>(ctx_ptr);
                if (rd(ctx_ptr + 0x20, saved.orig_cd) && rd(ctx_ptr + 0x30, saved.orig_prob)) {
                    g_saved_speech_ctx.push_back(saved);
                }
            }
            const uint32_t zero_ms = 0;
            const float full_prob = 1.0f;
            pengvin::host->memory.write(ctx_ptr + 0x20, reinterpret_cast<const uint8_t*>(&zero_ms), sizeof(zero_ms));
            pengvin::host->memory.write(ctx_ptr + 0x30, reinterpret_cast<const uint8_t*>(&full_prob), sizeof(full_prob));
        }
    }
    if (clear_pain_ring && (s_verified & 2)) {
        const uint32_t zero = 0;
        for (uintptr_t k = 0; k < 8; ++k) {
            pengvin::host->memory.write(g_base + 0x07BC8400 + k * 0x18,
                                        reinterpret_cast<const uint8_t*>(&zero), sizeof(zero));
        }
    }
#else
    (void)speech_hash;
    (void)clear_pain_ring;
#endif
}

bool play_ambient_speech_hash(const vise::NativeHandle& ped, uint32_t speech_hash,
                              bool bypass_cooldown = false, bool clear_pain_ring = false)
{
    if (bypass_cooldown) reset_speech_cooldown(speech_hash, clear_pain_ring);
    static constexpr uint32_t kPresets[] = {
        joaat32("SPEECH_PARAMS_FORCE_SHOUTED"),
        joaat32("SPEECH_PARAMS_FORCE"),
        joaat32("SPEECH_PARAMS_FORCE_SHOUTED_CRITICAL"),
        joaat32("SPEECH_PARAMS_FORCE_NORMAL"),
        0u,
    };
    alignas(16) AmbientSpeechParams sp{};
    sp.speech_hash = speech_hash;
    sp.voice_hash = 0;
    sp.variation = 0;
    for (uint32_t preset : kPresets) {
        sp.params_hash = preset;
        if (g_inv.call<bool>(vise::natives::AUDIO::PLAY_PED_AMBIENT_SPEECH_NATIVE, ped, &sp)) {
            if (bypass_cooldown) {
                const uint32_t resolved = g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, ped);
                if (resolved && resolved != speech_hash) reset_speech_cooldown(resolved, clear_pain_ring);
            }
            return true;
        }
    }
    return false;
}

// 4-Stage Suffering Overhaul: play ear-verified GTA VI agony/scream/gasping/death audio
// on dismembered and non-dismembered downed/bleeding-out NPCs.
//   stage 1 = immediate impact / downed shock
//   stage 2 = active writhing / crawling agony
//   stage 3 = terminal bleed-out / losing consciousness
//   stage 4 = final bleed-out death cry
inline bool is_chest_or_neck_bone(uint32_t bone)
{
    return bone == joaat32("SKEL_Spine2") || bone == joaat32("SKEL_Spine3") ||
           bone == joaat32("SKEL_Neck_1") || bone == joaat32("SKEL_Neck0") ||
           bone == joaat32("SKEL_Neck1");
}

inline bool is_loud_suffering_ctx(uint32_t ctx)
{
    return ctx == 0x3A54A3C3u || ctx == joaat32("PAIN_HIGH") ||
           ctx == joaat32("SCREAM_TERROR") || ctx == 0xC0698860u ||
           ctx == 0xBA08D132u;
}

inline bool is_allowed_suffering_ctx(uint32_t ctx)
{
    return ctx == joaat32("SCREAM_TERROR") || ctx == joaat32("PAIN_HIGH") ||
           ctx == joaat32("PAIN_MED") || ctx == joaat32("PAIN_LOW") ||
           ctx == joaat32("DYING_MOAN") || ctx == 0x3A54A3C3u ||
           ctx == 0x826E153Au || ctx == 0xBA08D132u || ctx == 0x66FFB56Du ||
           ctx == 0x45F82B9Cu || ctx == 0x580C76FFu || ctx == 0xDD462A9Du ||
           ctx == 0xD7A490C8u || ctx == 0x3C21D384u || ctx == 0x663765A1u ||
           ctx == 0x020849A9u || ctx == 0xA7781B6Du || ctx == 0xD436CCF3u ||
           ctx == 0x47DCB760u || ctx == 0x2C0A11CBu || ctx == 0x582D2180u ||
           ctx == 0xC6BC8E17u;
}

// Measures a downed NPC's physical writhing/crawling energy (m/s of head + hands motion relative to pelvis)
// so vocal intensity matches whether they are actively thrashing or lying limp/motionless on the ground.
struct WritheEnergy {
    double last_sample = 0;
    vise::Vec3 prev_h{}, prev_l{}, prev_r{};
    bool has_prev = false;
    float ema = 0.6f;

    float update(const vise::NativeHandle& ped)
    {
        if (g_time - last_sample < 0.25) return ema;
        const double dt = (last_sample > 0.0) ? (g_time - last_sample) : 0.25;
        last_sample = g_time;
        vise::Vec3 p{}, h{}, l{}, r{};
        if (!bone_position(ped, joaat32("SKEL_Pelvis"), p) ||
            !bone_position(ped, joaat32("SKEL_Head"), h) ||
            !bone_position(ped, joaat32("SKEL_L_Hand"), l) ||
            !bone_position(ped, joaat32("SKEL_R_Hand"), r))
            return ema;
        const vise::Vec3 rh{h.x - p.x, h.y - p.y, h.z - p.z};
        const vise::Vec3 rl{l.x - p.x, l.y - p.y, l.z - p.z};
        const vise::Vec3 rr{r.x - p.x, r.y - p.y, r.z - p.z};
        if (has_prev && dt > 0.05 && dt < 2.0) {
            auto dist = [](const vise::Vec3& a, const vise::Vec3& b) {
                const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
                return std::sqrt(dx * dx + dy * dy + dz * dz);
            };
            const float spd = (dist(rh, prev_h) + dist(rl, prev_l) + dist(rr, prev_r)) / float(dt);
            ema = 0.72f * ema + 0.28f * (std::min)(spd, 3.0f);
        }
        prev_h = rh; prev_l = rl; prev_r = rr;
        has_prev = true;
        return ema;
    }
    void reset() { last_sample = 0; has_prev = false; ema = 0.6f; }
};

void play_suffering_scream(const vise::NativeHandle& ped, int stage, bool dismembered,
                           bool arterial, bool early, bool chest_trauma, bool gut_trauma,
                           const char* why, float energy = -1.f)
{
    if (!g_cfg.suffering_overhaul) return;
    g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, ped, false);
    if (stage >= 1 && stage <= 3) set_suffering_mood(ped, stage);

    // Stage 1: Impact / Downed Shock
    static constexpr uint32_t kS1DismArterial[] = {
        joaat32("SCREAM_TERROR"), joaat32("SCREAM_TERROR"), joaat32("PAIN_HIGH"), 0x3A54A3C3u
    };
    static constexpr uint32_t kS1DismSmall[] = {
        joaat32("SCREAM_TERROR"), joaat32("PAIN_HIGH"), 0x3A54A3C3u
    };
    static constexpr uint32_t kS1NonDism[] = {
        joaat32("PAIN_HIGH"), 0x3A54A3C3u, joaat32("SCREAM_TERROR"), 0x826E153Au
    };

    // Stage 2: Active Writhing / Crawling Agony
    static constexpr uint32_t kS2DismEarly[] = {
        0x3A54A3C3u, 0x826E153Au, 0xBA08D132u, joaat32("DYING_MOAN"),
        joaat32("PAIN_HIGH"), joaat32("SCREAM_TERROR"), 0x66FFB56Du
    };
    static constexpr uint32_t kS2Torso[] = {
        0x3A54A3C3u, 0x826E153Au, 0xBA08D132u, joaat32("DYING_MOAN"),
        joaat32("PAIN_HIGH"), 0xD7A490C8u, 0x66FFB56Du
    };
    static constexpr uint32_t kS2Clean[] = {
        0x3A54A3C3u, 0x826E153Au, 0xBA08D132u, joaat32("DYING_MOAN"),
        joaat32("PAIN_HIGH"), 0x66FFB56Du
    };

    // Stage 3: Terminal Bleed-Out / Losing Consciousness
    // Choking (0x3C21D384 / 0x663765A1) and raspy lung breathing (0xDD462A9D) are strictly gated to
    // upper-chest / neck trauma. Gut/abdomen trauma adds winded gasps (0xD7A490C8) without lung choking.
    // Clean-torso limb losses soften down purely into fading blood-loss whispers and moans.
    static constexpr uint32_t kS3ChestTrauma[] = {
        0x45F82B9Cu, 0x580C76FFu, 0xDD462A9Du, 0xD7A490C8u,
        0x3C21D384u, 0x663765A1u, joaat32("DYING_MOAN")
    };
    static constexpr uint32_t kS3GutTrauma[] = {
        0x45F82B9Cu, 0x580C76FFu, 0xD7A490C8u, joaat32("DYING_MOAN"), 0x826E153Au
    };
    static constexpr uint32_t kS3BloodLoss[] = {
        0x45F82B9Cu, 0x580C76FFu, joaat32("DYING_MOAN"), 0x826E153Au
    };

    // Stage 4: Final Bleed-Out Death Cry
    static constexpr uint32_t kS4Death[] = {
        0xA7781B6Du, 0xD436CCF3u, 0x47DCB760u
    };

    const uint32_t* pool = nullptr;
    int count = 0;
    if (stage == 1) {
        if (dismembered && arterial) { pool = kS1DismArterial; count = 4; }
        else if (dismembered)        { pool = kS1DismSmall;    count = 3; }
        else                         { pool = kS1NonDism;      count = 4; }
    } else if (stage == 2) {
        if (dismembered && early)            { pool = kS2DismEarly;    count = 7; }
        else if (chest_trauma || gut_trauma) { pool = kS2Torso;        count = 7; }
        else                                 { pool = kS2Clean;        count = 6; }
    } else if (stage == 3) {
        if (chest_trauma)                    { pool = kS3ChestTrauma;  count = 7; }
        else if (gut_trauma)                 { pool = kS3GutTrauma;    count = 5; }
        else                                 { pool = kS3BloodLoss;    count = 4; }
    } else {
        pool = kS4Death;
        count = 3;
    }

    const int start = static_cast<int>(g_rng.next() * float(count)) % count;
    for (int k = 0; k < count; ++k) {
        const uint32_t h = pool[(start + k) % count];
        if (play_ambient_speech_hash(ped, h, true, false)) {
            if (g_cfg.log)
                logf(VISE_LOG_INFO, "overkill: [%.2fs] suffering audio (%s, stage=%d, dism=%d, chest=%d, gut=%d, energy=%.2f, hash=0x%08X)",
                     g_time, why, stage, dismembered ? 1 : 0, chest_trauma ? 1 : 0, gut_trauma ? 1 : 0, energy, h);
            return;
        }
    }
    // Fallback for minimal voice banks that lack ambient scream clips:
    const int32_t pain_id = stage >= 3 ? 3 : 6;
    g_inv.invoke_void(vise::natives::AUDIO::PLAY_PAIN, ped, pain_id, 100.f, false, false);
    if (g_cfg.log)
        logf(VISE_LOG_INFO, "overkill: [%.2fs] suffering fallback (%s, stage=%d, PLAY_PAIN=%d dmg=100)",
             g_time, why, stage, pain_id);
}

// Maimed or badly hurt: down in the dying state, health drained to zero, blood keeps pooling under them.
struct Bleeder {
    vise::NativeHandle ped{};
    double start = 0, next_pool = 0, next_drop = 0, next_report = 0, next_scream = 0;
    int32_t from = 0;
    int reports = 0;
    float duration = 30.f;    // bleed-out duration (shorter for catastrophic chest wounds, full bleed_seconds for limbs/gut)
    bool survive = false;     // lives on: down and writhing, never bled out
    bool missing_leg = false; // lost foot/calf/thigh: can never stand or mount a vehicle
    bool arterial = false;    // major limb/torso arterial bleed (faster pooling & drag trail)
    bool dismembered = false;   // lost limb/hand/foot vs non-dismembered heavy torso bleed-out
    bool chest_trauma = false;  // gun/blade/explosive hit to upper chest or neck (unlocks choking/lung rasping)
    bool gut_trauma = false;    // gun/blade/explosive hit to lower torso/pelvis (unlocks winded gasps)
    bool stage1_pending = false;// waiting 40ms after stopping pre-existing bark before firing Stage 1
    bool stage4_fired = false;  // fired final bleed-out death cry ~1.5s before kill_now
    bool was_speaking = false;  // tracks clip end (ours OR vanilla) to enforce real silence gaps
    uint32_t prev_ctx = 0;      // previous frame's speech ctx so Stage 3 never chops an in-progress Stage 2 scream
    WritheEnergy motion{};      // physical writhing/crawling energy so vocal intensity matches body motion
    double gag_after = 0;       // 0.30s grace window after triggering our clip before re-applying STOP_PED_SPEAKING
    vise::Vec3 last_pool_pos{};
    bool has_pool_pos = false;
    int pools_dropped = 0;
    uint32_t last_speech = 0; // last logged speech hash while bleeding (for zero-guesswork audio mapping)
    int32_t last_hp = 0;      // previous tick's HP to distinguish real weapon hits from GTA VI's ~4 HP/s drain
};
std::vector<Bleeder> g_bleeders;

struct BledOut { vise::NativeHandle ped{}; double until = 0; };
BledOut g_bled[16]{};
int g_bled_next = 0;
bool is_bleeding(const vise::NativeHandle& ped)
{
    for (auto& b : g_bleeders) if (b.ped.lo == ped.lo && b.ped.hi == ped.hi) return true;
    for (auto& b : g_bled) if (b.until > g_time && b.ped.lo == ped.lo && b.ped.hi == ped.hi) return true;
    return false;
}

void enter_dying(const vise::NativeHandle& ped, bool survive = false, bool arterial = false, float bleed_dur = 0.f)
{
    g_inv.invoke_void(SET_PED_DIES_WHEN_INJURED, ped, false);
    const int32_t lvl = (g_cfg.suffering_overhaul && arterial) ? int32_t(6) : int32_t(g_cfg.dying_level);
    g_inv.invoke_void(SET_PED_MIN_INJURY_LEVEL, ped, lvl);
    const float dur = bleed_dur > 0.f ? bleed_dur : g_cfg.bleed_seconds;
    g_inv.invoke_void(SET_PED_BLEEDOUT_TIME, ped, survive ? 3600.f : dur); // survivors: the game never bleeds them out
    g_inv.invoke_void(FAKE_SET_PED_LOCO_INJURED, ped, true, 1.0f);
}

void start_bleeding(const vise::NativeHandle& ped, const char* why, bool survive = false, bool missing_leg = false, bool dismembered = false, bool chest_trauma = false, bool gut_trauma = false, uint32_t wound_bone = 0, const vise::NativeHandle& attacker = {}, uint32_t weapon_hash = 0)
{
    // Catastrophic center-mass chest wounds collapse quickly (~6-10s), gut/pelvis wounds bleed out
    // in ~10-15s, and severed limbs / arterial extremity wounds use the full bleed_out_seconds.
    const float bleed_dur = (chest_trauma && !dismembered)
        ? std::clamp(g_cfg.bleed_seconds * 0.30f, 6.0f, 10.0f)
        : (gut_trauma && !dismembered)
        ? std::clamp(g_cfg.bleed_seconds * 0.45f, 10.0f, 15.0f)
        : g_cfg.bleed_seconds;
    for (auto& b : g_bleeders)
        if (b.ped.lo == ped.lo && b.ped.hi == ped.hi) {
            if (missing_leg) b.missing_leg = true;
            if (chest_trauma) {
                b.chest_trauma = true;
                if (!b.dismembered) b.duration = (std::min)(b.duration, bleed_dur);
            }
            if (gut_trauma) b.gut_trauma = true;
            const bool upgrade_dism = dismembered && !b.dismembered;
            const bool upgrade_fatal = b.survive && !survive;
            if (dismembered) b.dismembered = true;
            // already down: a fatal loss on top of a survivable one ends the survival
            if (upgrade_fatal) {
                b.survive = false;
                b.duration = bleed_dur;
                b.start = g_time;
                b.from = std::clamp(g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, ped), int32_t(2), int32_t(45));
                b.last_hp = b.from;
                if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: %s on top, now bleeding out over %.0fs", why, b.duration);
            }
            if ((upgrade_dism || upgrade_fatal) && g_cfg.suffering_overhaul && !g_cfg.pain_audition &&
                !g_inv.call<bool>(vise::natives::FIRE::IS_ENTITY_ON_FIRE, ped)) {
                g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_SPEECH, ped, int32_t(0));
                g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH, ped, int32_t(0));
                b.stage1_pending = true;
                b.next_scream = g_time + 0.04;
                b.gag_after = g_time + 0.30;
            }
            return;
        }
    if (g_bleeders.size() >= 32) {
        // full: let the longest survivor go (it stays as it is), or kill a new fatal one at once
        size_t oldest = g_bleeders.size();
        for (size_t i = 0; i < g_bleeders.size(); ++i)
            if (g_bleeders[i].survive && (oldest == g_bleeders.size() || g_bleeders[i].start < g_bleeders[oldest].start)) oldest = i;
        if (oldest == g_bleeders.size()) { if (!survive) kill_now(ped); return; }
        g_bleeders[oldest] = g_bleeders.back();
        g_bleeders.pop_back();
    }
    int32_t hp = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, ped);
    // Match Rockstar's stock shotgun maiming blueprint: GTA VI's native downed/writhing/crawling
    // state (IS_PED_DYING == 1) only activates at <= 49 HP. Clamp maimed peds to <= 45 HP on frame 1,
    // cancel active AI / vehicle-mounting tasks, and buckle them off their feet so they never keep
    // walking on a missing foot or climb onto a motorcycle with a missing leg.
    // Set dies-when-injured=false BEFORE clamping health to <=45 so GTA VI never kills a standing ped on the drop.
    if (g_cfg.dying) enter_dying(ped, survive, !survive, bleed_dur);
    const int32_t maimed_hp = survive ? (hp > 15 ? int32_t(45) : (std::max)(hp, int32_t(2)))
                                      : std::clamp(hp, int32_t(2), int32_t(45));
    if (hp > 49 && hp > maimed_hp) {
        const uint32_t dmg_wep = weapon_hash ? weapon_hash : joaat32("WEAPON_FALL");
        g_inv.invoke_void(vise::natives::PED::APPLY_DAMAGE_TO_PED, ped, int32_t(hp - maimed_hp), int32_t(0),
                          attacker, false, dmg_wep);
        hp = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, ped);
        if (hp > maimed_hp) {
            g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, ped, maimed_hp, vise::NativeHandle{}, false, false);
            hp = maimed_hp;
        }
    } else if (hp > maimed_hp) {
        g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, ped, maimed_hp, vise::NativeHandle{}, false, false);
        hp = maimed_hp;
    }
    const bool in_veh = g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, ped, false);
    const bool entering_veh = !in_veh && g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, ped, true);
    if (entering_veh) {
        g_inv.invoke_void(vise::natives::TASK::CLEAR_PED_TASKS_IMMEDIATELY, ped);
    } else if (!in_veh) {
        g_inv.invoke_void(vise::natives::TASK::CLEAR_PED_TASKS, ped);
    }
    if (!in_veh && !g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, ped)) {
        drop_limp(ped, g_cfg.dying ? 1600 : 8000);
    }
    Bleeder b{ped, g_time, g_time + 1.0, g_time + 0.5, g_time + 1.0, g_time + 2.4 + g_rng.next() * 2.0, maimed_hp, 0};
    b.duration = bleed_dur;
    b.last_hp = maimed_hp;
    b.survive = survive;
    b.missing_leg = missing_leg;
    b.arterial = !survive;
    b.dismembered = dismembered;
    b.chest_trauma = chest_trauma;
    b.gut_trauma = gut_trauma;
    if (g_cfg.suffering_overhaul && !g_cfg.pain_audition &&
        !g_inv.call<bool>(vise::natives::FIRE::IS_ENTITY_ON_FIRE, ped)) {
        const bool speaking = g_inv.call<bool>(vise::natives::AUDIO::IS_ANY_SPEECH_PLAYING, ped) ||
                              g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, ped) != 0;
        if (speaking) {
            g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_SPEECH, ped, int32_t(0));
            g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH, ped, int32_t(0));
            b.stage1_pending = true;
            b.next_scream = g_time + 0.04;
            b.gag_after = g_time + 0.30;
        } else {
            play_suffering_scream(ped, 1, b.dismembered, b.arterial, true, b.chest_trauma, b.gut_trauma, why);
            b.was_speaking = true;
            b.gag_after = g_time + 0.30;
            b.next_scream = g_time + 3.5 + g_rng.next() * 2.0;
        }
    }
    g_bleeders.push_back(b);
    if (!survive) growing_pools::queue(ped, wound_bone ? wound_bone : joaat32("SKEL_Pelvis"), 1.0f);
    if (g_cfg.log) {
        if (survive) logf(VISE_LOG_INFO, "overkill: %s, %s and lives on", why, g_cfg.dying ? "down writhing" : "down");
        else logf(VISE_LOG_INFO, "overkill: %s, %s over %.0fs", why,
                  g_cfg.dying ? "dying state (crawl and bleed out)" : "down and bleeding out", b.duration);
    }
}


void bleed_tick()
{
    for (size_t i = 0; i < g_bleeders.size();) {
        Bleeder& b = g_bleeders[i];
        const bool exists = g_inv.call<bool>(vise::natives::ENTITY::DOES_ENTITY_EXIST, b.ped);
        bool done = !exists || g_inv.call<bool>(vise::natives::PED::IS_PED_DEAD_OR_DYING, b.ped, true);
        if (done && exists && b.survive && g_cfg.log)
            logf(VISE_LOG_INFO, "overkill: a survivor died anyway after %.1fs (health %d)", g_time - b.start,
                 g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, b.ped));
        const bool on_fire = !done && g_inv.call<bool>(vise::natives::FIRE::IS_ENTITY_ON_FIRE, b.ped);
        if (on_fire) {
            // Yield completely to vanilla fire screams and the burn HP buffer when a bleeder catches fire.
            g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, b.ped, false);
            b.stage1_pending = false;
        }
        if (!done && !on_fire && b.survive) {
            // Hold survivors inside Rockstar's 1..48 HP native writhing band (never >= 50 HP where they
            // stand back up), while letting real follow-up weapon hits (>= 5 HP drop) reduce their floor.
            // During the first 15s, keep non-fatal follow-up limb pellets from pushing them straight into
            // GTA VI's 10 HP unconscious state (real 0 HP lethal hits still set done=true above).
            const int32_t cur_hp = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, b.ped);
            if (cur_hp > 48) {
                b.from = 45;
                g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, b.ped, int32_t(45), vise::NativeHandle{}, false, false);
            } else if (cur_hp <= b.from - 3) {
                // scan() already refunded hand/foot hits to 1 HP chip before bleed_tick(), so >=3 HP drops
                // are real torso/upper-limb hits that should reduce b.from naturally without blocking kills.
                b.from = (std::max)(cur_hp, int32_t(2));
                if (cur_hp < b.from) {
                    g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, b.ped, b.from, vise::NativeHandle{}, false, false);
                }
            } else if (cur_hp < b.from) {
                g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, b.ped, b.from, vise::NativeHandle{}, false, false);
            }
        }
        if (!done) {
            const float dur = b.duration > 0.f ? b.duration : g_cfg.bleed_seconds;
            const double t = b.survive ? 0.0 : (g_time - b.start) / dur;
            if (t >= 1.0) {
                const int32_t b_hp = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, b.ped);
                const bool unconscious = (b_hp <= 10) && !g_inv.call<bool>(IS_PED_DYING, b.ped);
                if (!unconscious && !on_fire && !b.stage4_fired && g_cfg.suffering_overhaul && !g_cfg.pain_audition) {
                    g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, b.ped, false);
                    g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_SPEECH, b.ped, int32_t(0));
                    g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH, b.ped, int32_t(0));
                    play_suffering_scream(b.ped, 4, b.dismembered, b.arterial, false, b.chest_trauma, b.gut_trauma, "bled-out-death", b.motion.ema);
                    b.stage4_fired = true;
                }
                const bool still_speaking = !unconscious && (
                    g_inv.call<bool>(vise::natives::AUDIO::IS_ANY_SPEECH_PLAYING, b.ped) ||
                    g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, b.ped) != 0);
                // Let any active Stage 4 death cry finish naturally (up to 1.8s grace) before kill_now.
                if (!still_speaking || g_time >= b.start + static_cast<double>(dur) + 1.8) {
                    kill_now(b.ped);
                    if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: bled out");
                    done = true;
                }
            } else {
                if (!on_fire && g_cfg.dying) {
                    // Enforce native maimed collapse on EVERY frame (0 ms delay) whenever a maimed ped
                    // tries to stand up from a car-hit ragdoll or mount a vehicle, while refreshing
                    // enter_dying on a 0.5 s cadence.
                    const bool is_dying = g_inv.call<bool>(IS_PED_DYING, b.ped);
                    const bool is_rag = g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, b.ped);
                    const bool in_veh = g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, b.ped, false);
                    const bool entering_veh = !in_veh && g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, b.ped, true);
                    if (entering_veh || (!in_veh && !is_dying && !is_rag)) {
                        const int32_t cur_hp = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, b.ped);
                        if (cur_hp > 48) {
                            g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, b.ped, int32_t(45), vise::NativeHandle{}, false, false);
                        }
                        if (entering_veh) g_inv.invoke_void(vise::natives::TASK::CLEAR_PED_TASKS_IMMEDIATELY, b.ped);
                        else g_inv.invoke_void(vise::natives::TASK::CLEAR_PED_TASKS, b.ped);
                        drop_limp(b.ped, b.missing_leg ? 2500 : 1600);
                        enter_dying(b.ped, b.survive, b.arterial, dur);
                        b.next_drop = g_time + 0.5;
                    } else if (g_time >= b.next_drop) {
                        const int32_t cur_hp = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, b.ped);
                        if (cur_hp > 48) {
                            g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, b.ped, int32_t(45), vise::NativeHandle{}, false, false);
                        }
                        enter_dying(b.ped, b.survive, b.arterial, dur);
                        b.next_drop = g_time + 0.5;
                    }
                    // Zero-guesswork speech hash spy (verbose logging only): captures exact GTA VI speech
                    // hashes played by bleeding/maimed NPCs so we can map agony cries vs. casual barks.
                    if (g_cfg.log && g_time >= b.next_drop - 0.05) {
                        const uint32_t sp = g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_LAST_PLAYED_SPEECH_FOR_PED, b.ped);
                        if (sp != 0 && sp != b.last_speech) {
                            b.last_speech = sp;
                            logf(VISE_LOG_INFO, "overkill: [%.2fs] bleeder speech hash=0x%08X (hp=%d, dying=%d, arterial=%d)",
                                 g_time, sp, g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, b.ped),
                                 is_dying ? 1 : 0, b.arterial ? 1 : 0);
                        }
                    }
                    if (g_cfg.log && b.reports < 4 && g_time >= b.next_report) {
                        ++b.reports;
                        b.next_report = g_time + 2.0;
                        // (not IS_PED_IN_WRITHE: in 1.0.2.1 it faults inside the game's native lock and hangs the game)
                        logf(VISE_LOG_INFO, "overkill: dying ped after %.1fs: dying=%d ragdoll=%d health=%d",
                             g_time - b.start, g_inv.call<bool>(IS_PED_DYING, b.ped) ? 1 : 0,
                             g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, b.ped) ? 1 : 0,
                             g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, b.ped));
                    }
                } else if (!on_fire && g_time >= b.next_drop && !g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, b.ped)) {
                    // stay down: ask again whenever they are not ragdolled (trying to get up)
                    drop_limp(b.ped, 8000);
                    b.next_drop = g_time + .5;
                }
                if (!on_fire && g_cfg.suffering_overhaul && !g_cfg.pain_audition) {
                    const int32_t b_hp = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, b.ped);
                    const bool unconscious = (b_hp <= 10) && !g_inv.call<bool>(IS_PED_DYING, b.ped);
                    if (unconscious) {
                        // Unconscious survivor (GTA VI 10 HP KO state): stay silent and clear grimace.
                        g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, b.ped, false);
                        clear_suffering_mood(b.ped);
                        b.stage1_pending = false;
                        b.was_speaking = false;
                        b.prev_ctx = 0;
                    } else {
                    const double age = g_time - b.start;
                    const float energy = b.motion.update(b.ped);
                    const bool limp = (age >= 4.0) && (energy < 0.35f);
                    const bool terminal = (!b.survive && (t >= 0.60)) || limp;
                    const bool early = age < 8.0 && !limp;
                    const uint32_t cur_ctx = g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, b.ped);
                    bool speaking = (cur_ctx != 0) || g_inv.call<bool>(vise::natives::AUDIO::IS_ANY_SPEECH_PLAYING, b.ped);
                    // Fire Stage 4 death cry ~1.5s before kill_now so GTA VI's hp=0 death transition doesn't swallow it.
                    if (!b.survive && !b.stage4_fired && t >= 0.95 && (!speaking || t >= 0.985)) {
                        b.stage4_fired = true;
                        g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, b.ped, false);
                        if (speaking) {
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_SPEECH, b.ped, int32_t(0));
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH, b.ped, int32_t(0));
                        }
                        play_suffering_scream(b.ped, 4, b.dismembered, b.arterial, false, b.chest_trauma, b.gut_trauma, "bled-out-death", energy);
                        b.was_speaking = true;
                        b.prev_ctx = g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, b.ped);
                    } else if (!b.stage4_fired) {
                        const bool newly_started = (cur_ctx != 0 && cur_ctx != b.prev_ctx);
                        // Kill non-pain casual/pleading lines immediately, and block NEW loud screams once in Stage 3
                        // (never chopping a Stage 2 scream that was already mid-playback when terminal flipped true).
                        if (!b.stage1_pending && cur_ctx != 0 &&
                            (!is_allowed_suffering_ctx(cur_ctx) || (terminal && newly_started && is_loud_suffering_ctx(cur_ctx)))) {
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_SPEECH, b.ped, int32_t(0));
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH, b.ped, int32_t(0));
                            speaking = false;
                            b.prev_ctx = 0;
                            // Wait 2 frames (0.06s) for RAGE's audio channel to clear without starving our Stage 3 timer.
                            b.next_scream = (std::max)(b.next_scream, g_time + 0.06);
                        } else {
                            b.prev_ctx = cur_ctx;
                        }
                        // Enforce real breathing-room silence AFTER any clip finishes (ours or vanilla).
                        if (!b.stage1_pending && b.was_speaking && !speaking) {
                            const double gap = terminal ? (6.0 + g_rng.next() * 3.5)
                                             : early    ? (3.5 + g_rng.next() * 2.0)
                                                        : (4.5 + g_rng.next() * 2.5);
                            b.next_scream = (std::max)(b.next_scream, g_time + gap);
                        }
                        b.was_speaking = speaking;
                        if (g_time >= b.next_scream) {
                            if (b.stage1_pending) {
                                b.stage1_pending = false;
                                play_suffering_scream(b.ped, 1, b.dismembered, b.arterial, true, b.chest_trauma, b.gut_trauma, "sever-shock", energy);
                                b.was_speaking = true;
                                b.gag_after = g_time + 0.30;
                                b.next_scream = g_time + 3.5 + g_rng.next() * 2.0;
                            } else if (!speaking) {
                                play_suffering_scream(b.ped, terminal ? 3 : 2, b.dismembered, b.arterial, early, b.chest_trauma, b.gut_trauma,
                                                      terminal ? (limp ? "bleedout-limp" : "bleedout-terminal") : "writhing-agony", energy);
                                b.was_speaking = true;
                                b.gag_after = g_time + 0.30;
                                b.next_scream = g_time + (terminal ? (6.0 + g_rng.next() * 3.5) : (4.5 + g_rng.next() * 2.5));
                            }
                        } else if (g_time >= b.gag_after) {
                            // Re-gag immediately after the 0.30s start grace (blocks new dialogue without cutting active clip).
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, b.ped, true);
                        }
                    }
                    }
                }
                if (!on_fire && !b.survive) {
                    const int32_t cur_hp = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, b.ped);
                    const bool unconscious = (cur_hp <= 10) && !g_inv.call<bool>(IS_PED_DYING, b.ped);
                    if (cur_hp > 0 && !unconscious) {
                        if (b.last_hp > 0 && cur_hp <= b.last_hp - 3) {
                            // Real follow-up torso/limb hit (post-refund from scan()): let the damage stick.
                            const double rem = (std::max)(1.0 - t, 0.05);
                            b.from = (std::min)(b.from, (std::max)(int32_t(2), int32_t(cur_hp / rem)));
                            b.last_hp = cur_hp;
                        } else if (dur > 12.f) {
                            // Pace HP smoothly over bleed_out_seconds against GTA VI's faster ~11s internal bleed drain
                            // (only for long limb/gut bleed-outs; fast chest collapses let native bleed drain naturally).
                            const int32_t target_hp = (std::max)(int32_t(2), int32_t(b.from * (1.0 - t)));
                            if (cur_hp != target_hp) {
                                g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, b.ped, target_hp, vise::NativeHandle{}, false, false);
                            }
                            b.last_hp = target_hp;
                        } else {
                            b.last_hp = cur_hp;
                        }
                    }
                }
                const float trail_eff = std::clamp(effective_blood() * g_cfg.bleed_trail_intensity, 0.f, 5.0f);
                const int max_bleed_pools = static_cast<int>(std::clamp(14.f * trail_eff, 0.f, 36.f));
                if (g_cfg.blood_pools && trail_eff > 0.01f && b.pools_dropped < max_bleed_pools &&
                    (b.survive ? (g_time - b.start < 25.0) : (g_time - b.start < dur))) {
                    const auto at = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, b.ped, true);
                    float moved = 0.f;
                    if (b.has_pool_pos) {
                        const float mdx = at.x - b.last_pool_pos.x, mdy = at.y - b.last_pool_pos.y;
                        moved = std::sqrt(mdx * mdx + mdy * mdy);
                    }
                    const float drag_step = 0.48f / std::clamp(trail_eff, 0.5f, 2.0f);
                    const bool dragged = b.has_pool_pos && moved >= drag_step;
                    const bool timed = g_time >= b.next_pool;
                    if (dragged || timed) {
                        const double interval = (b.arterial ? 1.15 : 2.20) / static_cast<double>(std::clamp(trail_eff, 0.35f, 2.5f));
                        b.next_pool = g_time + interval;
                        b.last_pool_pos = at;
                        b.has_pool_pos = true;
                        ++b.pools_dropped;
                        const vise::Vec3 fl = floor_at_ped(b.ped, at);
                        const float a = g_rng.next() * 6.2831853f;
                        const float r = dragged ? (0.12f * g_rng.next()) : (0.35f * g_rng.next());
                        add_blood_pool_safe({fl.x + std::cos(a) * r, fl.y + std::sin(a) * r, fl.z});
                        // Pulse GTA VI's native bleeding wound VFX, tapering off as they bleed out.
                        const float pulse = std::clamp((b.arterial ? 1.1f : 0.6f) * trail_eff * float(1.0 - t * 0.6), 0.15f, 2.2f);
                        g_inv.invoke_void(vise::natives::PED::_UPDATE_BLEEDING_WOUND_EFFECT_ON_PED, b.ped, pulse);
                    }
                }
            }
        }
        if (done) {
            if (exists) {
                g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, b.ped, false);
                clear_suffering_mood(b.ped);
            }
            g_bled[g_bled_next++ % 16] = {b.ped, g_time + 5.0};
            g_bleeders[i] = g_bleeders.back();
            g_bleeders.pop_back();
        }
        else ++i;
    }
}

void queue_aftermath(const vise::NativeHandle& ped, uint64_t limbs, bool whole, bool alive,
                     float dir_x = 0.f, float dir_y = 0.f, bool has_dir = false,
                     bool chest_trauma = false, bool gut_trauma = false, uint32_t wound_bone = 0,
                     const vise::NativeHandle& attacker = {}, uint32_t weapon_hash = 0)
{
    int parts = 0;
    for (uint64_t m = limbs; m; m &= m - 1) ++parts;
    const bool kill = alive && g_cfg.fatal_cuts && fatal_limb_loss(limbs, whole);
    if (kill) {
        // Silence any active speech immediately when a head or whole-body cut kills them.
        g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_SPEECH, ped, int32_t(0));
        g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH, ped, int32_t(0));
    }
    if (alive && g_cfg.fatal_cuts && !kill && limbs) {
        // a hand or a foot, or a larger piece: each with its own chance to live on
        const bool hand_foot = (limbs & ~kSmallMask) == 0;
        const bool has_leg = (limbs & kLegMask) != 0;
        const float small_survive = g_cfg.hand_foot_fatal ? 0.f : g_cfg.survive_small;
        const bool lives = g_rng.next() * 100.f < (hand_foot ? small_survive : g_cfg.survive_large);
        const char* why = hand_foot ? (has_leg ? "lost a foot" : "lost a hand") : (has_leg ? "lost a leg" : "lost an arm");
        start_bleeding(ped, why, lives, has_leg, true, chest_trauma, gut_trauma,
                       wound_bone ? wound_bone : bone_hash_for_limbs(limbs), attacker, weapon_hash);
    }
    if (g_falls.size() < 64) {
        Fall f{};
        f.ped = ped;
        f.cut_at = g_time;
        f.whole = whole;
        f.parts = parts;
        f.kill = kill;
        f.dir_x = dir_x;
        f.dir_y = dir_y;
        f.has_dir = has_dir;
        g_falls.push_back(f);
    } else if (kill) kill_now(ped);
}

struct PendingCut {
    uint32_t slot = 0;
    uint32_t id = 0;
    vise::NativeHandle ped{};
    uint64_t limbs = 0;
    cut_push::Push push{};
    uint32_t submit_effect = 0;
    uint32_t raw_bone = 0;
    bool whole = false;
    bool chest_trauma = false;
    bool gut_trauma = false;
    float sdx = 0.f, sdy = 0.f;
    bool has_sdir = false;
    int32_t pre_cut_hp = 0;
    vise::NativeHandle attacker{};
    uint32_t weapon_hash = 0;
    double queued_at = 0.0;
    char what[64] = {};
    char by[112] = {};
};
std::vector<PendingCut> g_pending_cuts;

void aftermath_tick()
{
    for (size_t i = 0; i < g_falls.size();) {
        Fall& f = g_falls[i];
        const double age = g_time - f.cut_at;
        bool done = age > 4.0 || !g_inv.call<bool>(vise::natives::ENTITY::DOES_ENTITY_EXIST, f.ped);
        if (!done && f.kill && age > .05) {
            // a tick after the cut, so the dismemberment request is already processed
            f.kill = false;
            if (g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, f.ped) > 0) {
                g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_SPEECH, f.ped, int32_t(0));
                g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH, f.ped, int32_t(0));
                kill_now(f.ped);
                if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: fatal cut (%s), ped killed", f.whole ? "whole body" : "head");
            }
        }
        if (!done) {
            const float height = g_inv.call<float>(vise::natives::ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND, f.ped);
            const auto vel = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_VELOCITY, f.ped, int32_t(0));
            if (height > .9f || vel.z < -2.f) f.airborne = true;
            // on the floor: low and no longer dropping (thrown bodies must have left the ground first)
            const bool down = std::isfinite(height) && height < .6f && vel.z > -1.2f && (f.airborne || age > .35);
            if (down || age > 3.0) {
                const auto at = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, f.ped, true);
                const vise::Vec3 floor{at.x, at.y, at.z - (std::isfinite(height) ? height : 0.f)};
                spill(f.ped, floor, f.whole, f.parts, f.dir_x, f.dir_y, f.has_dir);
                if (g_cfg.log)
                    logf(VISE_LOG_INFO, "overkill: body landed %.2fs after the cut (%s, %d part(s), height %.2f) -> blood=%d",
                         age, f.whole ? "whole body" : "limb", f.parts, height, g_cfg.blood_pools);
                done = true;
            }
        }
        if (done) { g_falls[i] = g_falls.back(); g_falls.pop_back(); }
        else ++i;
    }
}

// ------------------------------------------------------------------ weapon tuning
// What it takes to cut, in three layers: Simple (one set for everything), per weapon type, per weapon. A type or
// weapon without its own settings uses the layer above; the tuning mode says how deep to look.
enum TuneMode { ModeSimple, ModeType, ModeWeapon };
constexpr const char* kModeKeys[3] = {"Simple", "ByType", "ByWeapon"};
enum TunePart { TpHead, TpHand, TpForearm, TpUpperArm, TpFoot, TpCalf, TpThigh, TpTorso, kTuneParts };
constexpr const char* kTunePartKeys[kTuneParts] = {"head", "hand", "forearm", "upperarm", "foot", "calf", "thigh", "torso"};
constexpr float kNever = 100.f; // above any cumulative hit: this part never comes off

struct Tune {
    bool own = false; // types and weapons: off = use the layer above
    bool cut = true;  // can dismember at all (the torso's dying state still applies)
    // share of max health one hit must remove; the torso's puts them in the dying state
    float need[kTuneParts] = {.5f, .1f, .2f, .35f, .1f, .2f, .35f, .5f};
    float fall_from = 0, fall_to = 0, fall_min = 1; // range falloff: full to fall_from, fall_min left past fall_to (0: none)
    float drop = .4f;                               // chance a cut limb drops away rather than being blasted off
    // how much of the hit counts at this range
    float strength(float dist) const
    {
        if (fall_to <= 0 || dist <= fall_from) return 1.f;
        if (dist >= fall_to) return fall_min;
        return 1.f - (1.f - fall_min) * (dist - fall_from) / (std::max)(fall_to - fall_from, .1f);
    }
};

// Weapon types: the game's own weapon groups, SMGs split by whether the game calls them one-handed.
enum WType { TPistol, TRevolver, TCompactSmg, TSmg, TShotgun, TRifle, TRepeater, TSniper, TMg, TLauncher, TThrown,
             TBlade, TBlunt, TExplosion, TVehicle, TOther, kTypes };
constexpr const char* kTypeKeys[kTypes] = {"Pistols", "Revolvers", "CompactSMGs", "SMGs", "Shotguns", "Rifles",
                                           "Repeaters", "SniperRifles", "MachineGuns", "Launchers", "Thrown",
                                           "Blades", "Blunt", "Explosions", "Vehicles", "Other"};
constexpr const char* kTypeNames[kTypes] = {"Pistols", "Revolvers", "Compact SMGs", "SMGs", "Shotguns", "Rifles",
                                            "Repeaters", "Sniper rifles", "Machine guns", "Launchers", "Thrown",
                                            "Blades", "Blunt weapons", "Explosions (any source)", "Vehicles",
                                            "Fists and other"};
// The game's weapon group hashes (GET_WEAPONTYPE_GROUP).
constexpr uint32_t kGroupMg = 0x451B04BC, kGroupPistol = 0x18D5FA97, kGroupRepeater = 0xDC8FB3E9,
                   kGroupRevolver = 0xBE5B8969, kGroupRifle = 0x39D5C192, kGroupShotgun = 0x33431399,
                   kGroupSmg = 0xC6E9A5C5, kGroupSniper = 0xB7BBD827, kGroupMelee = 0xD49321D4,
                   kGroupThrown = 0x5C4C5883, kGroupHeavy = 0xA27A4F9F, kGroupLauncher = 0x992827F7;

// How hard a weapon hits, in real-world terms; each class has a Realistic Weapons and a Rockstar Weapons tuning.
enum PClass { PcNone, PcSmall, PcPistol, PcMagnum, PcIntermediate, PcFull, PcSniper, PcFifty, PcBuck, PcSawn, PcLongBuck,
              PcExplosive, PcHeavyBlade, PcKnife, PcHeavyBlunt, PcVehicle };

struct WeaponDef { uint32_t hash; const char* name; WType type; PClass cls; };
// GTA VI 1.0.2.1 weapons (hashes as the game gives them) and the closest real-world equivalent's power.
// `type` is the expected type: the game's own group decides at runtime.
constexpr WeaponDef kWeapons[] = {
    {0x63701876u, "Duke 1922", TPistol, PcPistol},            {0x29EB8AE0u, "Fairview Kalinga .50", TPistol, PcMagnum},
    {0xB46F4EFEu, "Girardi ES18", TPistol, PcPistol},         {0x362C337Eu, "Girardi ES9", TPistol, PcPistol},
    {0x5875B5DCu, "Klose K17", TPistol, PcPistol},            {0x58A6DAA2u, "Klose K17 MCD", TPistol, PcPistol},
    {0x9FCAD864u, "Schlamm DRX", TPistol, PcPistol},          {0xA0F6D6A7u, "Scorpio Nipper .38", TPistol, PcSmall},
    {0x63900E61u, "Duke Mustang .357", TRevolver, PcMagnum},  {0xB0942FB7u, "Hawk & Little .38", TRevolver, PcSmall},
    {0x796A1F2Au, "Hawk & Little Morgan", TRevolver, PcMagnum}, {0xA96D4140u, "Scorpio Akulus", TRevolver, PcMagnum},
    {0x40C2BFB8u, "Wortham WCR1", TRevolver, PcMagnum},
    {0x78F78BADu, "AdB PD-90", TSmg, PcPistol},               {0x5EA6E528u, "BZI Vatra", TCompactSmg, PcSmall},
    {0x3B209582u, "Deever Tech DSG", TCompactSmg, PcPistol},  {0x42A2194Au, "Schlamm DW-9", TCompactSmg, PcPistol},
    {0x9B877501u, "Vom Feuer VF5", TSmg, PcPistol},           {0xEDDA1BF8u, "Vom Feuer VF5C", TCompactSmg, PcPistol},
    {0x241C85A2u, "Wortham W-10", TCompactSmg, PcPistol},     {0x817F229Bu, "Zhang Wu Type 9", TSmg, PcPistol},
    {0x73C0E6BDu, "Fortune & Son Gorse 425", TShotgun, PcBuck}, {0xF238661Cu, "Fortune & Son Moreland 850", TShotgun, PcBuck},
    {0x2E40179Cu, "Girardi AZ1200", TShotgun, PcBuck},        {0xA4C51AAEu, "Girardi Super400", TShotgun, PcBuck},
    {0x218CBD7Du, "Girardi Verro", TShotgun, PcBuck},         {0x8A47693Cu, "Goodwin Comshot 12", TShotgun, PcBuck},
    {0x62315124u, "Kozlov KVGA-12", TShotgun, PcBuck},        {0x6EE185ACu, "Mason & Keen Longshot", TShotgun, PcLongBuck},
    {0xDD26FA33u, "Mason & Keen Shortstraw", TShotgun, PcSawn}, {0x3A7F4DE1u, "Shrewsbury Drifter", TShotgun, PcBuck},
    {0xF6A49C8Cu, "Shrewsbury Hobo", TShotgun, PcSawn},
    {0xD20C3144u, "AdB FRA", TRifle, PcFull},                 {0x298D4E30u, "Duke 556", TRifle, PcIntermediate},
    {0x1CDD313Eu, "Hillinger Heathen", TRifle, PcIntermediate}, {0x01B42DD9u, "Kozlov Hind", TRifle, PcIntermediate},
    {0x5DD5E66Du, "Kozlov KZ-59", TRifle, PcIntermediate},    {0xB371B958u, "Vom Feuer VF-G1", TRifle, PcFull},
    {0xE685E32Fu, "Hawk & Little Mediator", TRifle, PcIntermediate}, {0xACBF3E81u, "Hillinger M306", TRifle, PcIntermediate},
    {0xCF339C0Du, "Hillinger M306 TMR", TRifle, PcFull},      {0x77080F3Eu, "Wortham W-14", TRifle, PcFull},
    {0x5694B416u, "Wortham W-22", TRifle, PcSmall},
    {0xF6F083A9u, "Fairview FF-50", TSniper, PcFifty},        {0x2F824957u, "Fairview FF-SR", TSniper, PcSniper},
    {0x13A8DC79u, "Fortune & Son Laird 350", TSniper, PcSniper}, {0x3DB03763u, "Shrewsbury SM-69", TSniper, PcSniper},
    {0xC4E9D4EDu, "Shrewsbury SMS-01", TSniper, PcSniper},
    {0xD1882243u, "AdB M350 Combat MG", TMg, PcFull},         {0xF2FB85F4u, "Goodwin LMG 6", TMg, PcIntermediate},
    {0x9C7767FEu, "Arras Bullhead", TLauncher, PcExplosive},  {0x7115D13Au, "Deever Tech GLR40", TLauncher, PcExplosive},
    {0x1FEF3CBDu, "Hauners H-AT RPG", TLauncher, PcExplosive}, {0x9A605B86u, "Hillinger Boomer", TLauncher, PcExplosive},
    {0xCECD88ABu, "Arras Flasher", TLauncher, PcNone},        {0xF591E1D5u, "Coil Shocker", TOther, PcNone},
    {0x82ACE2D4u, "Flash Grenade", TThrown, PcNone},          {0xC24E18BFu, "Frag Grenade", TThrown, PcExplosive},
    {0x517AB3F0u, "Molotov", TThrown, PcNone},                {0x25EAE03Cu, "Sticky Bomb", TThrown, PcExplosive},
    {0xA856495Au, "Aluminum Bat", TBlunt, PcNone},            {0x29E48687u, "Baseball Bat", TBlunt, PcNone},
    {0x304358EDu, "Baton", TBlunt, PcNone},                   {0xE9578D10u, "Brass Knuckles", TBlunt, PcNone},
    {0x8D6185FCu, "Bushcraft Knife", TBlade, PcKnife},        {0x98E79C22u, "Chef's Knife", TBlade, PcKnife},
    {0xF59F9D17u, "Claw Hammer", TBlunt, PcNone},             {0xD5B28DE0u, "Cleaver", TBlade, PcHeavyBlade},
    {0x92B24A47u, "Club Hammer", TBlunt, PcNone},             {0x4969611Cu, "Combat Knife", TBlade, PcKnife},
    {0xD39BACD9u, "Crowbar", TBlunt, PcNone},                 {0xEC26DA4Au, "Diving Knife", TBlade, PcKnife},
    {0xBB98E9A9u, "EDC Knife", TBlade, PcKnife},              {0x1F1A340Cu, "Fillet Knife", TBlade, PcKnife},
    {0x6B992EEEu, "Hunting Knife", TBlade, PcKnife},          {0xED6E6008u, "Machete", TBlade, PcHeavyBlade},
    {0x72E7B75Cu, "Mallet", TBlunt, PcNone},                  {0x2EDAFB4Bu, "Pipe", TBlunt, PcNone},
    {0xDC972F17u, "Pipe Wrench", TBlunt, PcNone},             {0x25DCBACCu, "Pool Cue", TBlunt, PcNone},
    {0xFB1F3128u, "Shovel", TBlunt, PcNone},                  {0x027DF103u, "Sledgehammer", TBlunt, PcHeavyBlunt},
    {0x44B3E022u, "Spade", TBlunt, PcNone},                   {0xA17B7528u, "Survival Knife", TBlade, PcKnife},
    {0x3DEF9F33u, "Switchblade", TBlade, PcKnife},            {0xC64CC482u, "Torque Wrench", TBlunt, PcNone},
    {0x8A545EC9u, "Vegetable Knife", TBlade, PcKnife},        {0x6531E559u, "Wrench", TBlunt, PcNone},
};
constexpr int kWeaponCount = int(sizeof kWeapons / sizeof kWeapons[0]);
// the class a type's own settings come from
// Each weapon's damage per hit as the game sets it (its weapon data, 1.0.2.1: packs.rpf), and shotgun pellets per
// shot. Rockstar Weapons follows these, and a hit on a corpse counts as this share of a person's 150 health.
struct GameDamage { uint32_t hash; float damage; int pellets; };
constexpr GameDamage kGameDamage[] = {
    {0x63701876u, 40.f, 1}, {0x29EB8AE0u, 60.f, 1}, {0xB46F4EFEu, 23.f, 1}, {0x362C337Eu, 23.f, 1},
    {0x5875B5DCu, 25.f, 1}, {0x58A6DAA2u, 25.f, 1}, {0x9FCAD864u, 30.f, 1}, {0xA0F6D6A7u, 20.f, 1},
    {0x63900E61u, 45.f, 1}, {0xB0942FB7u, 35.f, 1}, {0x796A1F2Au, 50.f, 1}, {0xA96D4140u, 55.f, 1},
    {0x40C2BFB8u, 25.f, 1}, {0x78F78BADu, 26.f, 1}, {0x5EA6E528u, 18.f, 1}, {0x3B209582u, 16.f, 1},
    {0x42A2194Au, 22.f, 1}, {0x9B877501u, 22.f, 1}, {0xEDDA1BF8u, 22.f, 1}, {0x241C85A2u, 16.f, 1},
    {0x817F229Bu, 18.f, 1}, {0x73C0E6BDu, 18.f, 8}, {0xF238661Cu, 18.f, 8}, {0x2E40179Cu, 21.f, 8},
    {0xA4C51AAEu, 21.f, 8}, {0x218CBD7Du, 21.f, 8}, {0x8A47693Cu, 27.f, 8}, {0x62315124u, 21.f, 8},
    {0x6EE185ACu, 30.f, 8}, {0xDD26FA33u, 30.f, 8}, {0x3A7F4DE1u, 30.f, 8}, {0xF6A49C8Cu, 30.f, 8},
    {0xD20C3144u, 26.f, 1}, {0x298D4E30u, 22.f, 1}, {0x1CDD313Eu, 30.f, 1}, {0x01B42DD9u, 20.f, 1},
    {0x5DD5E66Du, 20.f, 1}, {0xB371B958u, 22.f, 1}, {0xE685E32Fu, 27.f, 1}, {0xACBF3E81u, 35.f, 1},
    {0xCF339C0Du, 35.f, 1}, {0x77080F3Eu, 30.f, 1}, {0x5694B416u, 14.f, 1}, {0xF6F083A9u, 120.f, 1},
    {0x2F824957u, 120.f, 1}, {0x13A8DC79u, 70.f, 1}, {0x3DB03763u, 70.f, 1}, {0xC4E9D4EDu, 70.f, 1},
    {0xD1882243u, 55.f, 1}, {0xF2FB85F4u, 65.f, 1}, {0x9C7767FEu, 50.f, 1}, {0x7115D13Au, 50.f, 1},
    {0x1FEF3CBDu, 90.f, 1}, {0x9A605B86u, 50.f, 1}, {0xCECD88ABu, 1.f, 1}, {0xF591E1D5u, 1.f, 1},
    {0x82ACE2D4u, 3.5f, 1}, {0xC24E18BFu, 3.5f, 1}, {0x517AB3F0u, 3.5f, 1}, {0x25EAE03Cu, 3.5f, 1},
    {0xA856495Au, 70.f, 1}, {0x29E48687u, 70.f, 1}, {0x304358EDu, 70.f, 1}, {0xE9578D10u, 15.f, 1},
    {0x8D6185FCu, 150.f, 1}, {0x98E79C22u, 150.f, 1}, {0xF59F9D17u, 70.f, 1}, {0xD5B28DE0u, 150.f, 1},
    {0x92B24A47u, 70.f, 1}, {0x4969611Cu, 150.f, 1}, {0xD39BACD9u, 70.f, 1}, {0xEC26DA4Au, 150.f, 1},
    {0xBB98E9A9u, 121.f, 1}, {0x1F1A340Cu, 150.f, 1}, {0x6B992EEEu, 150.f, 1}, {0xED6E6008u, 150.f, 1},
    {0x72E7B75Cu, 70.f, 1}, {0x2EDAFB4Bu, 70.f, 1}, {0xDC972F17u, 70.f, 1}, {0x25DCBACCu, 70.f, 1},
    {0xFB1F3128u, 90.f, 1}, {0x027DF103u, 90.f, 1}, {0x44B3E022u, 70.f, 1}, {0xA17B7528u, 150.f, 1},
    {0x3DEF9F33u, 121.f, 1}, {0xC64CC482u, 70.f, 1}, {0x8A545EC9u, 150.f, 1}, {0x6531E559u, 70.f, 1}};
float game_hit(uint32_t hash)
{
    for (const auto& g : kGameDamage) if (g.hash == hash) return (std::min)(1.f, g.damage * float(g.pellets) / 150.f);
    return -1.f;
}

constexpr PClass kTypeClass[kTypes] = {PcPistol, PcMagnum, PcPistol, PcPistol, PcBuck, PcIntermediate, PcFull,
                                       PcSniper, PcFull, PcExplosive, PcExplosive, PcKnife, PcNone, PcExplosive,
                                       PcVehicle, PcNone};

// The two built-in tunings. Realistic Weapons: what the closest real weapon could plausibly do (most guns never take a
// limb off). Rockstar Weapons: the same order of power, scaled so every gun can cut given a heavy enough hit.
Tune class_tune(PClass c, bool scaled)
{
    constexpr float N = kNever;
    Tune t;
    t.own = true;
    auto set = [&](std::initializer_list<float> v) { int i = 0; for (float x : v) t.need[i++] = x; };
    auto fall = [&](float a, float b, float m) { t.fall_from = a; t.fall_to = b; t.fall_min = m; };
    t.cut = true;
    switch (c) {
    case PcNone: t.cut = false; set({N, N, N, N, N, N, N, .5f}); t.drop = .4f; break;
    case PcSmall:
        // .22 / tiny pocket calibers: never sever anything.
        t.cut = false; set({N, N, N, N, N, N, N, .5f});
        fall(15, 60, .5f); t.drop = .8f; break;
    case PcPistol:
        // 9mm pistols & SMGs (round-count): 3-4 hits hands/feet (min 2); never heads/arms/legs.
        set({N, 3.0f, N, N, 3.0f, N, N, .5f});
        fall(15, 50, .5f); t.drop = .85f; break;
    case PcMagnum:
        // .357 / .50 AE (round-count): 2 hand/foot, 2-3 forearm/calf, 3-4 upper arm, never thigh, 4-6 head.
        set({5.0f, 1.8f, 2.8f, 3.8f, 1.8f, 2.8f, N, .45f});
        fall(25, 90, .65f); t.drop = .75f; break;
    case PcIntermediate:
        // 5.56 / 7.62x39 rifles (round-count): 1-2 hand/foot, 2-3 forearm/calf (mangles on 2),
        // 3 upper arm/thigh (mangles on 2) in live gunfights; tempered on corpses by corpse_scale.
        set({3.2f, 1.5f, 2.0f, 2.5f, 1.5f, 2.0f, 2.5f, .45f});
        fall(60, 350, .75f); t.drop = .75f; break;
    case PcFull:
        // Battle rifles & LMGs (round-count): noticeably punchier than 5.56 without melting like snipers.
        set({2.6f, 1.3f, 1.7f, 2.2f, 1.3f, 1.7f, 2.2f, .40f});
        fall(100, 450, .80f); t.drop = .70f; break;
    case PcSniper:
        // Bolt-action snipers (round-count, 12 s decay): 1 hand/foot, 1-2 forearm/calf/head, 2 upper arm/thigh.
        set({1.6f, .85f, 1.4f, 1.8f, .85f, 1.4f, 2.0f, .35f});
        fall(150, 600, .85f); t.drop = .65f; break;
    case PcFifty:
        // .50 cal anti-materiel (round-count): 1 shot everything.
        set({.75f, .70f, .75f, .80f, .70f, .75f, .85f, .30f});
        fall(200, 1000, .90f); t.drop = .45f; break;
    case PcBuck: case PcSawn: case PcLongBuck:
        // 12-gauge shotguns (round-count): 1 blast close range for anything hit, tapering smoothly with distance.
        set({.75f, .65f, .70f, .80f, .65f, .70f, .90f, .35f});
        if (c == PcBuck) fall(6, 22, .15f);
        else if (c == PcSawn) fall(4, 16, .10f);
        else fall(9, 28, .20f);
        t.drop = .65f; break;
    case PcExplosive:
        if (scaled) set({.08f, .08f, .08f, .08f, .08f, .08f, .08f, .19f}); else set({.3f, .2f, .2f, .25f, .2f, .2f, .3f, .3f});
        t.drop = .15f; break;
    case PcHeavyBlade:
        // Machete / Cleaver: never explodes heads on downward overhand chops; cleanly severs arms/hands/legs
        // on real 30%+ blade chops while staying safely above 24% held-weapon melee kicks; keeps torso at 0.50.
        if (scaled) set({N, .26f, .27f, .28f, .26f, .28f, .27f, .50f}); else set({N, .4f, .6f, N, N, N, N, .5f});
        t.drop = 1.f; break;
    case PcKnife:
        if (scaled) set({N, .38f, N, N, N, N, N, .5f}); else { t.cut = false; set({N, N, N, N, N, N, N, .5f}); }
        t.drop = 1.f; break;
    case PcHeavyBlunt:
        if (scaled) set({.34f, .22f, .34f, .45f, .22f, .34f, .45f, .5f}); else { t.cut = false; set({N, N, N, N, N, N, N, .5f}); }
        t.drop = 0.f; break;
    case PcVehicle:
        if (scaled) set({.50f, .28f, .28f, .35f, .28f, .28f, .35f, .30f}); else set({.9f, .65f, .65f, .75f, .65f, .65f, .75f, .75f});
        t.drop = .92f; break;
    }
    return t;
}

// Reference single-shot damage per firearm class for the bounded +/-15% weapon punch bonus.
inline float class_ref_dmg(PClass c)
{
    switch (c) {
    case PcPistol:       return 23.f;
    case PcMagnum:       return 50.f;
    case PcIntermediate: return 21.f;
    case PcFull:         return 26.f;
    case PcSniper:       return 70.f;
    case PcFifty:        return 120.f;
    case PcBuck: case PcSawn: case PcLongBuck: return 192.f;
    default:             return 30.f;
    }
}

// Minimum chain hits required at baseline intensity (gun_gore_scale <= 1.25) so boosted variants
// can never 1-shot limbs that belong to multi-round classes.
inline int class_min_hits(PClass c, int tp)
{
    switch (c) {
    case PcPistol:
        return (tp == PartHand || tp == PartFoot) ? 2 : 99;
    case PcMagnum:
        if (tp == PartHead || tp == PartUpperArm) return 3;
        return 2;
    case PcIntermediate:
        if (tp == PartHead) return 3;
        if (tp == PartUpperArm || tp == PartThigh) return 3;
        if (tp == PartForearm || tp == PartCalf) return 2;
        return 2;
    case PcFull:
        if (tp == PartHead) return 2;
        if (tp == PartUpperArm || tp == PartThigh) return 2;
        if (tp == PartForearm || tp == PartCalf) return 2;
        return 1;
    case PcSniper:
        return (tp == PartUpperArm || tp == PartThigh) ? 2 : 1;
    default:
        return 1;
    }
}

inline int limb_chain(int lidx)
{
    switch (lidx) {
    case game::Head: return 0;
    case game::LHand: case game::LForearm: case game::LUpperArm: return 1;
    case game::RHand: case game::RForearm: case game::RUpperArm: return 2;
    case game::LFoot: case game::LCalf:    case game::LThigh:    return 3;
    case game::RFoot: case game::RCalf:    case game::RThigh:    return 4;
    default: return -1;
    }
}

// Deterministic per-ped, per-limb durability variance in [0.75, 1.25] (+/-25%) for organic feel.
inline float ped_limb_variance(uint32_t ped_id, int lidx)
{
    uint32_t x = ped_id * 0x9E3779B1u ^ static_cast<uint32_t>(lidx + 1) * 0x85EBCA77u;
    x ^= x >> 16;
    x *= 0x27D4EB2Du;
    x ^= x >> 15;
    const float u = static_cast<float>(x & 0xFFFFu) / 65535.f;
    return 0.75f + 0.50f * u;
}

struct Tuning {
    int mode = ModeWeapon;
    Tune simple{};
    Tune types[kTypes]{};
    Tune weapons[kWeaponCount]{};
} g_tune;

// Fill types and weapons with a built-in tuning; Simple is left as it is. A weapon gets its own settings only
// where it differs from its type, so tuning a type carries every ordinary weapon of it along.
void apply_style(bool scaled)
{
    for (int t = 0; t < kTypes; ++t) g_tune.types[t] = class_tune(kTypeClass[t], scaled);
    for (int w = 0; w < kWeaponCount; ++w) {
        g_tune.weapons[w] = class_tune(kWeapons[w].cls, scaled);
        g_tune.weapons[w].own = kWeapons[w].cls != kTypeClass[kWeapons[w].type];
    }
    g_tune.mode = ModeWeapon;
}

// Pure read-only weapon type lookup safe for off-thread engine hooks (never mutates g_type_of or invokes natives).
inline int weapon_type_readonly(uint32_t hash)
{
    if (!hash) return TOther;
    for (const auto& w : kWeapons) if (w.hash == hash) return w.type;
    return TOther;
}
// The weapon's type as the game groups it (cached per hash, script thread only); TOther for anything it does not group.
std::unordered_map<uint32_t, int> g_type_of;
int weapon_type(uint32_t hash)
{
    if (!hash) return TOther;
    if (auto it = g_type_of.find(hash); it != g_type_of.end()) return it->second;
    // listed weapons by their list: the game files the machete and cleaver under blunt melee (not knives)
    for (const auto& w : kWeapons) if (w.hash == hash) return g_type_of[hash] = w.type;
    int t = TOther;
    if (g_inv.call<bool>(vise::natives::WEAPON::IS_WEAPON_VALID, hash)) {
        const uint32_t g = static_cast<uint32_t>(g_inv.call<int32_t>(vise::natives::WEAPON::GET_WEAPONTYPE_GROUP, hash));
        switch (g) {
        case kGroupPistol: t = TPistol; break;
        case kGroupRevolver: t = TRevolver; break;
        case kGroupSmg: t = g_inv.call<bool>(vise::natives::WEAPON::_IS_WEAPON_ONE_HANDED, hash) ? TCompactSmg : TSmg; break;
        case kGroupShotgun: t = TShotgun; break;
        case kGroupRifle: t = TRifle; break;
        case kGroupRepeater: t = TRepeater; break;
        case kGroupSniper: t = TSniper; break;
        case kGroupMg: t = TMg; break;
        case kGroupHeavy: case kGroupLauncher: t = TLauncher; break;
        case kGroupThrown: t = TThrown; break;
        case kGroupMelee: t = g_inv.call<bool>(vise::natives::WEAPON::_IS_WEAPON_KNIFE, hash) ? TBlade : TBlunt; break;
        default: break;
        }
    }
    g_type_of[hash] = t;
    return t;
}
int weapon_index(uint32_t hash)
{
    for (int i = 0; i < kWeaponCount; ++i) if (kWeapons[i].hash == hash) return i;
    return -1;
}
// A listed weapon's type: the game's grouping once it can be asked, the expected one before.
int listed_type(int w) { return g_type_of.count(kWeapons[w].hash) ? g_type_of[kWeapons[w].hash] : kWeapons[w].type; }

// The settings that apply to a type or weapon (w < 0: the type itself) under the current mode.
const Tune& effective(int type, int w)
{
    if (g_tune.mode == ModeSimple) return g_tune.simple;
    if (g_tune.mode == ModeWeapon && w >= 0 && g_tune.weapons[w].own) return g_tune.weapons[w];
    if (type >= 0 && type < kTypes && g_tune.types[type].own) return g_tune.types[type];
    return g_tune.simple;
}
// What a type or weapon falls back on when it has no settings of its own.
const Tune& inherited(int type, int w)
{
    if (w >= 0 && type >= 0 && g_tune.types[type].own) return g_tune.types[type];
    return g_tune.simple;
}

// ini text of a tune: "inherit", or "cut head=0.30 ... torso=0.50 falloff=15-60:0.50 drop=0.40"
std::string tune_text(const Tune& t, bool layered)
{
    if (layered && !t.own) return "inherit";
    std::string s = t.cut ? "cut" : "nocut";
    char b[48];
    for (int p = 0; p < kTuneParts; ++p) {
        if (t.need[p] >= kNever) std::snprintf(b, sizeof b, " %s=never", kTunePartKeys[p]);
        else std::snprintf(b, sizeof b, " %s=%.2f", kTunePartKeys[p], t.need[p]);
        s += b;
    }
    if (t.fall_to > 0) std::snprintf(b, sizeof b, " falloff=%g-%g:%.2f", t.fall_from, t.fall_to, t.fall_min);
    else std::snprintf(b, sizeof b, " falloff=off");
    s += b;
    std::snprintf(b, sizeof b, " drop=%.2f", t.drop);
    return s + b;
}
// Reads what tune_text wrote; anything missing keeps `t`'s value. False for an empty text.
bool parse_tune(const char* text, Tune& t)
{
    std::string s = text;
    if (s.empty()) return false;
    if (os::same_text(s.c_str(), "inherit")) { t.own = false; return true; }
    t.own = true;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && (s[i] == ' ' || s[i] == ',' || s[i] == '\t')) ++i;
        size_t j = i;
        while (j < s.size() && s[j] != ' ' && s[j] != ',' && s[j] != '\t') ++j;
        std::string tok = s.substr(i, j - i);
        i = j;
        if (tok.empty()) continue;
        if (os::same_text(tok.c_str(), "cut")) { t.cut = true; continue; }
        if (os::same_text(tok.c_str(), "nocut")) { t.cut = false; continue; }
        const size_t eq = tok.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = tok.substr(0, eq), v = tok.substr(eq + 1);
        auto num = [&](const std::string& x, float lo, float hi, float def) {
            const float f = float(std::atof(x.c_str()));
            return std::isfinite(f) ? std::clamp(f, lo, hi) : def;
        };
        bool done = false;
        for (int p = 0; p < kTuneParts && !done; ++p)
            if (os::same_text(k.c_str(), kTunePartKeys[p])) {
                t.need[p] = os::same_text(v.c_str(), "never") ? kNever : num(v, .01f, 50.f, t.need[p]);
                done = true;
            }
        if (done) continue;
        if (os::same_text(k.c_str(), "drop")) t.drop = num(v, 0.f, 1.f, t.drop);
        else if (os::same_text(k.c_str(), "falloff")) {
            if (os::same_text(v.c_str(), "off")) { t.fall_to = 0; continue; }
            float a = 0, b = 0, m = 1;
            if (std::sscanf(v.c_str(), "%f-%f:%f", &a, &b, &m) >= 2 && b > a && a >= 0) {
                t.fall_from = a; t.fall_to = (std::min)(b, 5000.f); t.fall_min = std::clamp(m, 0.f, 1.f);
            }
        }
    }
    return true;
}
std::string type_key(int t) { return std::string("Type.") + kTypeKeys[t]; }
std::string weapon_key(int w) { return std::string("Weapon.") + kWeapons[w].name; }

// ------------------------------------------------------------------ detection

inline bool is_dog_model(uint64_t m)
{
    using vise::game::model_hash64;
    static constexpr uint64_t kDogs[] = {
        model_hash64("crm_dog_boxer_f_00"), model_hash64("crm_dog_boxer_m_00"), model_hash64("crm_dog_boxerstray_f_00"), model_hash64("crm_dog_boxerstray_m_00"),
        model_hash64("crm_dog_bulldogfrench_f_00"), model_hash64("crm_dog_bulldogfrench_m_00"), model_hash64("crm_dog_bulldogfrenchstray_f_00"), model_hash64("crm_dog_bulldogfrenchstray_m_00"),
        model_hash64("crm_dog_carolina_f_00"), model_hash64("crm_dog_carolina_m_00"), model_hash64("crm_dog_carolinastray_f_00"), model_hash64("crm_dog_carolinastray_m_00"),
        model_hash64("crm_dog_catahoulacur_f_00"), model_hash64("crm_dog_catahoulacur_m_00"), model_hash64("crm_dog_catahoulacurstray_f_00"), model_hash64("crm_dog_catahoulacurstray_m_00"),
        model_hash64("crm_dog_chihuahua_f_00"), model_hash64("crm_dog_chihuahua_m_00"), model_hash64("crm_dog_chihuahuastray_f_00"), model_hash64("crm_dog_chihuahuastray_m_00"),
        model_hash64("crm_dog_collieborder_f_00"), model_hash64("crm_dog_collieborder_m_00"), model_hash64("crm_dog_collieborderstray_f_00"), model_hash64("crm_dog_collieborderstray_m_00"),
        model_hash64("crm_dog_dachshund_f_00"), model_hash64("crm_dog_dachshund_m_00"), model_hash64("crm_dog_dachshundstray_f_00"), model_hash64("crm_dog_dachshundstray_m_00"),
        model_hash64("crm_dog_foxhoundamerican_f_00"), model_hash64("crm_dog_foxhoundamerican_m_00"), model_hash64("crm_dog_foxhoundamericanstray_f_00"), model_hash64("crm_dog_foxhoundamericanstray_m_00"),
        model_hash64("crm_dog_malinoisbelgian_f_00"), model_hash64("crm_dog_malinoisbelgian_m_00"), model_hash64("crm_dog_malinoisbelgianstray_f_00"), model_hash64("crm_dog_malinoisbelgianstray_m_00"),
        model_hash64("crm_dog_maltese_f_00"), model_hash64("crm_dog_maltese_m_00"), model_hash64("crm_dog_maltesestray_f_00"), model_hash64("crm_dog_maltesestray_m_00"),
        model_hash64("crm_dog_pinscherdoberman_f_00"), model_hash64("crm_dog_pinscherdoberman_m_00"), model_hash64("crm_dog_pinscherdobermanstray_f_00"), model_hash64("crm_dog_pinscherdobermanstray_m_00"),
        model_hash64("crm_dog_poodlestandard_f_00"), model_hash64("crm_dog_poodlestandard_m_00"), model_hash64("crm_dog_poodlestandardstray_f_00"), model_hash64("crm_dog_poodlestandardstray_m_00"),
        model_hash64("crm_dog_retrieverlabrador_f_00"), model_hash64("crm_dog_retrieverlabrador_m_00"), model_hash64("crm_dog_retrieverlabradorstray_f_00"), model_hash64("crm_dog_retrieverlabradorstray_m_00"),
        model_hash64("crm_dog_rottweiler_f_00"), model_hash64("crm_dog_rottweiler_m_00"), model_hash64("crm_dog_rottweilerstray_f_00"), model_hash64("crm_dog_rottweilerstray_m_00"),
        model_hash64("crm_dog_shepherdaustralian_f_00"), model_hash64("crm_dog_shepherdaustralian_m_00"), model_hash64("crm_dog_shepherdaustralianstray_f_00"), model_hash64("crm_dog_shepherdaustralianstray_m_00"),
        model_hash64("crm_dog_shepherdgerman_f_00"), model_hash64("crm_dog_shepherdgerman_m_00"), model_hash64("crm_dog_shepherdgermanstray_f_00"), model_hash64("crm_dog_shepherdgermanstray_m_00"),
        model_hash64("crm_dog_terrierbullpitamerican_f_00"), model_hash64("crm_dog_terrierbullpitamerican_m_00"), model_hash64("crm_dog_terrierbullpitamericanstray_f_00"), model_hash64("crm_dog_terrierbullpitamericanstray_m_00"),
        model_hash64("crm_dog_terrieryorkshire_f_00"), model_hash64("crm_dog_terrieryorkshire_m_00"), model_hash64("crm_dog_terrieryorkshirestray_f_00"), model_hash64("crm_dog_terrieryorkshirestray_m_00"),
        model_hash64("m_coa_dog_f_00"), model_hash64("m_coa_dog_m_00"), model_hash64("cti_mech_bdog_f_00"), model_hash64("sws_assdog_f_00"), model_hash64("sws_assdog_m_00"),
    };
    for (uint64_t h : kDogs) if (m == h) return true;
    return false;
}

inline bool is_cat_model(uint64_t m)
{
    using vise::game::model_hash64;
    return m == model_hash64("crm_cat_domestic_m_00") || m == model_hash64("crm_cat_domestic_f_00") ||
           m == model_hash64("crm_cat_feral_m_00") || m == model_hash64("crm_cat_feral_f_00") ||
           m == model_hash64("crm_cat_shorthairamerican_m_00") || m == model_hash64("crm_cat_shorthairamerican_f_00");
}

struct Tracked {
    uint32_t id = 0;        // pool id incl. generation; 0 = slot unused
    int32_t health = 0;
    int32_t max_health = 0;
    bool skip = false;      // player or non-human
    bool is_animal = false; // whitelisted pet (dog or domestic cat)
    bool is_dog = false;    // whitelisted dog (exclusively grants 3.5 m owner-protection aura)
    bool animal_protected = false; // SET_ENTITY_INVINCIBLE currently applied to this peaceful ambient pet
    bool animal_was_hostile = false; // mission/scripted/guard/K9 dog: never protected
    double pet_flee_cd = 0;     // cooldown between flee tasks if a peaceful ambient pet gets startled/aggroed
    uint64_t cut = 0;       // limbs already taken off
    uint64_t mangled = 0;   // compound-fracture / mangled limbs already applied (bits 15..22)
    uint64_t blocked = 0;   // limb bits rejected by this ped's outfit mesh (skip repeated submit spam)
    double hold_until = 0;  // cut through the gore API (a bite): the scan leaves it alone until then
    double seen_at = 0;     // when the scan first saw it (just spawned: health still being set up)
    double dead_at = 0;     // when it died (0: alive)
    bool corpse_ready = false; // damage from before the death has been cleared: later hits are hits on the corpse
    int melee_hits = 0;     // landed player melee strikes in current fight
    double last_melee_at = 0;
    double last_splat_at = -100; // last blood added by a melee or gunshot strike
    double last_wound_vfx_at = -100; // last per-shot entry bleeding wound VFX / blood-soak pass
    double last_buckle_at = -100; // cooldown between leg-shot knee-buckle staggers
    uint8_t arm_maim = 0;         // progressive arm injury level (1..3) degrading accuracy & shoot rate
    uint8_t leg_hits = 0;         // non-fatal leg hits for knee-buckle stagger
    bool props_knocked = false;   // hat/glasses/helmet already knocked off this ped
    bool head_blood_pending = false; // waiting for blunt-head-hit victim to land before pooling under SKEL_Head
    double head_blood_at = 0;
    double burn_start = 0;  // when this ped caught fire (0 = not burning)
    double burn_dur = 0;    // staggered per-ped burn duration (breaks unison & stays under GTA VI's 12.5s fire hitch)
    double burn_drop_at = 0;// scheduled collapse time for early-collapse archetype (0 = none/done)
    double burn_flee_retry = 0; // wait until runner stands up before issuing one-shot TASK_FLEE_COORD
    double burn_stuck_since = 0; // tracks when a runner who actually sprinted got pinned at low speed
    double burn_gag_at = 0; // 0.30s grace after firing burn suffocation before blocking new full-lung fire screams
    vise::Vec3 burn_origin{}; // original Molotov ignition point so runners sprint straight away from it
    vise::Vec3 burn_flee_anchor{}; // flee anchor (opposite nearby water with +/-22 deg panic error)
    bool burn_was_running = false; // gates stuck check so stationary flailing peds are never collapsed early
    uint32_t last_melee_bone = 0; // last non-head bone struck on this corpse (varies follow-up chops)
    uint8_t burn_style = 0; // 0 = vanilla flail, 1 = frantic runner, 2 = early ground-collapse
    bool burn_flee_sent = false; // one-shot TASK_FLEE_COORD issued once runner is upright (never restarts sprint)
    bool burn_slumped = false;   // entered pre-suffocation slump (~3.6s left) so body settles limp before choking audio
    bool burn_suffocate = false; // entered final ~2.7s seared-airway suffocation phase (fire_a / fire_b)
    bool burn_downed = false;    // ped was already downed/maimed when ignited: keep them on the ground
    int32_t burn_from = 0;  // real remaining HP when burn timer began (decremented by gunfire/car hits)
    int32_t burn_last_hp = 0; // previous frame's buffered HP to detect gunfire without per-frame SET_ENTITY_HEALTH
    float veh_dmg = 0;       // cumulative vehicle crush HP share over rolling window
    uint8_t veh_hits = 0;    // vehicle crush ticks in current rolling window (separates 1st bumper tap from tire crush)
    double last_veh_at = 0;
    double last_veh_cut_at = -100;    // cooldown between vehicle mangles/severs so impacts don't double-trigger
    double last_corpse_veh_at = -100; // cooldown between corpse vehicle-touch crush pulses
    float limb_dmg[15] = {};  // normalized ballistic wound progress per exact limb (1.0 = baseline sever)
    uint8_t chain_hits[5] = {}; // ballistic hit count per limb chain (Head, LArm, RArm, LLeg, RLeg)
    double last_limb_at = 0;
    uint32_t last_speech = 0; // last logged speech hash on injured ped (verbose logging only)
    bool down_suffering = false;
    bool down_stage1_pending = false;
    bool down_stage4_fired = false;
    bool down_was_speaking = false;
    uint32_t down_prev_ctx = 0;
    WritheEnergy down_motion{};
    bool chest_trauma = false; // gun/blade/explosive hit to upper chest or neck
    bool gut_trauma = false;   // gun/blade/explosive hit to lower torso/pelvis
    double down_since = 0;
    double next_down_scream = 0;
    double down_gag_after = 0;
    double last_breath_cut = 0; // cooldown for chest-hit winded gasp so bursts never spam
    double limp_until = 0;      // walking-wounded injured locomotion expiry (0 = inactive)
    double last_flinch_at = -100.0;
    uint8_t corpse_chop_hits[15] = {};
    bool leg_unstable = false;
    uint8_t leg_snap_count = 0;
    double next_leg_snap_at = 0.0;
    double leg_weight_since = 0.0;
    float armour = 0.0f;
    double next_armour_check = 0.0;
    double muzzle_aim_since = 0;// when player began aiming gun directly at this downed ped
    double muzzle_cd_until = 0; // cooldown between muzzle-awareness panicked reactions
    double next_may = 0;        // next refresh of mortal_hits eligibility for this slot
    double next_blast = 0;      // cooldown so one multi-frame explosion only rolls radial shells once
    bool is_spared = false;     // cached spared() result (refreshed 1 Hz + on spawn + on damage)
    double next_spared_at = -100.0;
    double next_fire_check = 0.0;
    double next_pet_check = 0.0;
    double next_corpse_poll = 0.0;
    double next_traffic_poll = 0.0;
    int32_t down_from = 0;
    int32_t down_last_hp = 0;
};
std::vector<Tracked> g_peds;
int g_bursts = 0;
uint32_t g_player_id = game::invalid_ped; // attacker credited for bursts
double g_settle_until = 0;                // health changes are not damage until then (loading, reload after death)


// Story characters: the game's persistent characters (its named cast), and anyone it has made undamageable.
bool is_story(const vise::NativeHandle& h)
{
    if (!g_inv.call<bool>(vise::natives::ENTITY::GET_ENTITY_CAN_BE_DAMAGED, h)) return true;
    return g_inv.call<vise::NativeHandle>(vise::natives::PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX, h).valid();
}
// Left alone like the player: your partner and your group (SpareCompanions), story characters (SpareStoryCharacters).
// partner and group: the partner ped and your group, or invalid handles to look them up here.
bool spared(const vise::NativeHandle& h, vise::NativeHandle partner = {}, vise::NativeHandle group = {})
{
    if (g_cfg.spare_story && is_story(h)) return true;
    if (!g_cfg.spare_companions) return false;
    if (!partner.valid()) partner = vise::game::Protagonist(g_inv).get_partner_ped();
    if (partner.valid() && h.lo == partner.lo && h.hi == partner.hi) return true;
    if (!group.valid()) {
        const auto player = vise::game::Player::local(g_inv).ped_handle();
        if (player.valid()) group = vise::game::Ped(g_inv, player).get_ped_group_index();
    }
    if (!group.valid()) return false;
    const vise::NativeHandle g = vise::game::Ped(g_inv, h).get_ped_group_index();
    return g.valid() && g.lo == group.lo && g.hi == group.hi;
}

#include "vehicle_impacts.hpp"
#include "wounds.hpp"

// What hurt a ped: the weapon's type and listed weapon (or vehicle, explosion), and how far away it was.
struct Source { int type = TOther; int weapon = -1; uint32_t hash = 0; float dist = 0; float veh_mph = 0; float veh_crush_weight = 1.0f; bool is_melee = false; bool by_player = false;
                bool unarmed = false; /* bare fists: the game has no weapon group for them, so their type is TOther */
                vise::NativeHandle by{}; };

// Directional limb impulse & spin helpers (cut_push.hpp).
struct Throw { float speed, lift; };
Throw cause_throw(int type, int weapon)
{
    switch (weapon >= 0 ? kWeapons[weapon].cls : kTypeClass[type]) {
    case PcSmall: return {1.2f, .15f};
    case PcPistol: return {1.8f, .15f};
    case PcMagnum: return {2.8f, .15f};
    case PcIntermediate: return {2.6f, .15f};
    case PcFull: return {3.4f, .15f};
    case PcSniper: return {4.0f, .18f};
    case PcFifty: return {5.0f, .20f};
    case PcBuck: case PcSawn: case PcLongBuck: return {4.0f, .20f};
    case PcExplosive: return {9.0f, .40f};
    case PcHeavyBlade: return {.6f, 0.f};
    case PcKnife: return {.3f, 0.f};
    case PcHeavyBlunt: return {3.0f, .20f};
    case PcVehicle: return {6.0f, .35f};
    default: return {.8f, .10f};
    }
}

inline cut_push::Vec flat3(const vise::Vec3& v) { return {v.x, v.y, v.z}; }

bool find_blast(const cut_push::Vec& at, cut_push::Vec& centre)
{
    const float reach = g_cfg.explosion_radius + 2.f;
    auto inside = [&](cut_push::Vec p, float r) {
        return vise::game::Fire(g_inv).is_explosion_in_sphere(vise::game::ExplosionTag::DontCare, vise::Vec3{p.x, p.y, p.z}, r);
    };
    auto gap_to = [&](cut_push::Vec p) {
        float in = 0.f, out = reach;
        if (!inside(p, out)) return -1.f;
        for (int n = 0; n < 9; ++n) { const float mid = (in + out) * .5f; (inside(p, mid) ? out : in) = mid; }
        return (in + out) * .5f;
    };
    return cut_push::blast_centre(at, gap_to, centre);
}

cut_push::Push push_for(const vise::NativeHandle& ped, const Source& src, const vise::Vec3& body, const BonePart* part,
                        uint32_t slot, bool blast, bool whole, float force, bool falls)
{
    vise::Vec3 bone = body;
    if (part && !whole) bone_position(ped, part->bone, bone);
    const cut_push::Vec at = flat3(bone);
    const cut_push::Vec outward = cut_push::minus(at, flat3(body));
    const Throw kind = cause_throw(src.type, src.weapon);
    const bool there = src.by.valid() && g_inv.call<bool>(vise::natives::ENTITY::DOES_ENTITY_EXIST, src.by);
    cut_push::Vec way = outward;
    float speed = cut_push::speed(kind.speed, force);
    if (blast) {
        cut_push::Vec centre{};
        if (find_blast(at, centre)) way = cut_push::minus(at, centre);
        if (whole) way.z = (std::max)(way.z, cut_push::length(way));
    } else if (src.type == TVehicle) {
        // Keep wheel crushes and low/medium vehicle impacts grounded; high-speed impacts carry car velocity.
        if (src.veh_mph < 35.f) {
            speed = 0.35f;
        } else {
            cut_push::Vec moving = flat3(vehicle_impacts::motion_before(slot));
            if (there) moving = flat3(g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_VELOCITY, src.by, int32_t(0)));
            if (cut_push::length(moving) > 1.f) {
                way = moving;
                speed = cut_push::from_motion(cut_push::length(moving));
                if (src.veh_mph < 110.f) speed = (std::min)(speed, 2.2f);
            } else {
                speed = (std::min)(speed, src.veh_mph >= 110.f ? 3.5f : 1.0f);
            }
        }
    } else if (falls) {
        speed = (std::min)(speed, 0.55f);
    } else if (there) {
        way = cut_push::minus(at, flat3(g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, src.by, true)));
    }
    return cut_push::make(way, speed * (.9f + .2f * g_rng.next()), falls ? 0.05f : kind.lift);
}

// Wheel-crush weight multiplier from vehicle class (GET_VEHICLE_CLASS):
// bikes/cycles never crush limbs; sedans/sports = 1.0x; muscle = 1.2x; SUVs/vans/pickups = 1.45x;
// utility/buses = 1.75-1.85x; semis/heavy trucks = 2.25x.
inline float vehicle_crush_weight_from_class(int32_t vcls)
{
    switch (vcls) {
    case 8: case 13: return 0.0f;            // Motorcycles, Cycles
    case 4:          return 1.20f;           // Muscle
    case 2: case 9: case 12: case 18: return 1.45f; // SUVs, Off-Road, Vans, Emergency
    case 11:         return 1.75f;           // Utility
    case 17:         return 1.85f;           // Service (buses, trash trucks)
    case 10: case 19: case 20: return 2.25f; // Industrial, Military, Commercial (semis/trucks)
    default:         return 1.0f;            // Compacts, Sedans, Coupes, Sports, Super, Classics
    }
}
constexpr uint64_t kPartialMask = 0xFFull << 15; // engine compound-fracture / mangled limb bits (15..22)
constexpr uint64_t kPartialLegMask = (1ull << game::LThighPartial) | (1ull << game::LCalfPartial) |
                                     (1ull << game::RThighPartial) | (1ull << game::RCalfPartial);

inline uint64_t partial_bit_for(int limb)
{
    switch (limb) {
    case game::LUpperArm: return 1ull << game::LUpperArmPartial;
    case game::LForearm:  return 1ull << game::LForearmPartial;
    case game::RUpperArm: return 1ull << game::RUpperArmPartial;
    case game::RForearm:  return 1ull << game::RForearmPartial;
    case game::LThigh:    return 1ull << game::LThighPartial;
    case game::LCalf:     return 1ull << game::LCalfPartial;
    case game::RThigh:    return 1ull << game::RThighPartial;
    case game::RCalf:     return 1ull << game::RCalfPartial;
    default: return 0;
    }
}

inline uint64_t partial_mask_blocked_by(uint64_t cut)
{
    uint64_t m = 0;
    if (cut & (1ull << game::LUpperArm)) m |= (1ull << game::LUpperArmPartial) | (1ull << game::LForearmPartial);
    if (cut & (1ull << game::LForearm))  m |= (1ull << game::LForearmPartial);
    if (cut & (1ull << game::RUpperArm)) m |= (1ull << game::RUpperArmPartial) | (1ull << game::RForearmPartial);
    if (cut & (1ull << game::RForearm))  m |= (1ull << game::RForearmPartial);
    if (cut & (1ull << game::LThigh))    m |= (1ull << game::LThighPartial) | (1ull << game::LCalfPartial);
    if (cut & (1ull << game::LCalf))     m |= (1ull << game::LCalfPartial);
    if (cut & (1ull << game::RThigh))    m |= (1ull << game::RThighPartial) | (1ull << game::RCalfPartial);
    if (cut & (1ull << game::RCalf))     m |= (1ull << game::RCalfPartial);
    return m;
}

inline int sever_limb_for_partial(uint64_t mangled, uint64_t cut)
{
    static constexpr int kPairs[][2] = {
        {game::LCalfPartial,     game::LCalf},
        {game::LThighPartial,    game::LThigh},
        {game::RCalfPartial,     game::RCalf},
        {game::RThighPartial,    game::RThigh},
        {game::LForearmPartial,  game::LForearm},
        {game::LUpperArmPartial, game::LUpperArm},
        {game::RForearmPartial,  game::RForearm},
        {game::RUpperArmPartial, game::RUpperArm},
    };
    for (const auto& p : kPairs) {
        if ((mangled & (1ull << p[0])) && !(cut & (1ull << p[1]))) return p[1];
    }
    return -1;
}

constexpr uint32_t kUnarmed = 0x5595784Fu;

// Engine-level non-vital killing blow interception (mortal_hits.hpp, title build 1.0.2.1).
// Clamps non-vital killing hits (extremities, lower torso) to <= 40 HP so victims drop into
// Dynamic Overkill's 30 s screaming bleed-out instead of dying instantly on foot/leg blasts.
namespace mortal_hook {
using namespace mortal;
constexpr uintptr_t site = 0x026D3470; // vmovss xmm9,[rsp+4Ch] | first two bytes of next instruction
constexpr uint8_t orig[8] = {0xC5, 0x7A, 0x10, 0x4C, 0x24, 0x4C, 0xC4, 0x41};
constexpr uintptr_t bone_name_rva = 0x00302820;
native_gore::Site g_site;
uintptr_t g_stub = 0;
std::atomic<uintptr_t> g_storage{0};
std::atomic<uint32_t> g_stride{0};
std::atomic<int> g_inside{0};

// Immediately lethal / unintercepted: head, neck, heart/upper chest (Spine2/Spine3, non-explosive),
// follow-up lower-torso hits on already-wounded peds (health < 110), zero/unknown bone (falls, fire,
// script kills), unarmed fists, blunt melee, and fire/Molotov weapons.
// Non-vital killing blows (arms, hands, legs, feet, or fresh lower gut) drop victims into screaming bleed-out.
bool vital(uint32_t bone, uint32_t weapon, float health = 150.f)
{
    if (!bone) return true;
    if (weapon == 0 || weapon == kUnarmed || weapon == 0x517AB3F0u) return true;
    const int type = weapon_type_readonly(weapon);
    if (type == TBlunt) return true;
    if (const BonePart* p = part_of(bone); p && p->limb == game::Head) return true;
    if (bone == joaat32("SKEL_Neck_1") || bone == joaat32("SKEL_Neck_2")) return true;
    const bool explosive = (type == TLauncher || type == TThrown || type == TExplosion);
    if (bone == joaat32("SKEL_Spine3") || bone == joaat32("SKEL_Spine2")) return !explosive;
    if (!explosive && health < 110.f &&
        (bone == joaat32("SKEL_Spine1") || bone == joaat32("SKEL_Spine0") ||
         bone == joaat32("SKEL_Pelvis") || bone == joaat32("SKEL_ROOT")))
        return true;
    return false;
}
bool is_hand_or_foot_bone(uint32_t bone, uint32_t weapon)
{
    if (!bone || weapon == 0 || weapon == kUnarmed || weapon == 0x517AB3F0u) return false;
    const int type = weapon_type_readonly(weapon);
    if (type == TBlunt || type == TLauncher || type == TThrown || type == TExplosion || type == TVehicle) return false;
    if (const BonePart* p = part_of(bone)) {
        return p->limb == game::LHand || p->limb == game::RHand ||
               p->limb == game::LFoot || p->limb == game::RFoot;
    }
    return false;
}
// Realistic center-mass & raised-upper-arm bullet damage floor applied natively inside the engine's
// damage calculation (before health subtraction), so lethal shots trigger native red kill hitmarkers,
// honor updates, kill stats, and kill audio without post-frame silent SET_ENTITY_HEALTH kills.
float boost_bullet_damage(uint32_t bone, uint32_t weapon, float health, float damage, bool armored = false)
{
    if (!bone || !weapon || weapon == kUnarmed || weapon == 0x517AB3F0u) return damage;
    const int type = weapon_type_readonly(weapon);
    const bool single_bullet_gun = (type == TPistol || type == TRevolver || type == TSmg ||
                                    type == TCompactSmg || type == TRifle || type == TMg || type == TSniper);
    if (!single_bullet_gun) return damage;
    const int wi = weapon_index(weapon);
    const PClass cls = wi >= 0 ? kWeapons[wi].cls : kTypeClass[type];
    // Multi-pellet shotguns call on_hit per pellet and already hit hard natively; .22 stays light.
    if (cls == PcBuck || cls == PcSawn || cls == PcLongBuck || cls == PcSmall || cls == PcNone) return damage;

    const bool chest_hit = is_chest_or_neck_bone(bone);
    const BonePart* bp = part_of(bone);
    const bool torso_hit = chest_hit || !bp || bp->limb < 0;
    if (armored && torso_hit && cls != PcFull && cls != PcSniper && cls != PcFifty) {
        // Let intact stock body armour absorb pistol, SMG, magnum, and intermediate-rifle torso hits naturally.
        return damage;
    }
    const bool leg_hit = !torso_hit && bp &&
        (bp->limb == game::LCalf || bp->limb == game::RCalf ||
         bp->limb == game::LThigh || bp->limb == game::RThigh);
    if (leg_hit && health >= 95.f && cls != PcSniper && cls != PcFifty) {
        // Keep the first non-sniper leg shot on a healthy standing ped above the 49 HP
        // native incapacitation floor so compound-fracture leg mangles can buckle, let
        // them try to stand, and snap/give way under weight instead of instant-downing.
        const float max_first_leg_dmg = health - 62.f;
        if (damage > max_first_leg_dmg) return max_first_leg_dmg;
        return damage;
    }
    const bool upper_arm_hit = !torso_hit && bp &&
        (bp->limb == game::LUpperArm || bp->limb == game::RUpperArm);
    if (!torso_hit && !upper_arm_hit) return damage;

    const bool high_power = (cls == PcIntermediate || cls == PcFull || cls == PcSniper ||
                             cls == PcFifty || cls == PcMagnum);
    const bool instant_chest = (cls == PcSniper || cls == PcFifty);
    float floor_dmg = 0.f;
    if (health <= 49.f) {
        if (torso_hit) {
            floor_dmg = high_power ? (health + 10.f) : (chest_hit ? 46.f : 38.f);
        } else if (upper_arm_hit) {
            floor_dmg = high_power ? 42.f : 30.f;
        }
    } else {
        if (chest_hit) {
            floor_dmg = instant_chest ? (health + 10.f)
                      : high_power    ? 74.f
                                      : 72.f;
        } else if (torso_hit) {
            floor_dmg = high_power ? 58.f : 58.f;
        } else if (upper_arm_hit) {
            floor_dmg = high_power ? 50.f : 38.f;
        }
    }
    float out = (std::max)(damage, floor_dmg);
    // Never let a center-mass gunshot stall on GTA VI's 10 HP unconscious cap.
    if (torso_hit && health - out <= 15.f) {
        out = (std::max)(out, health + 10.f);
    }
    return out;
}
#ifndef _WIN32
__attribute__((ms_abi))
#endif
float on_hit(uintptr_t ped, uintptr_t result, float health, float damage, uintptr_t hit)
{
    if (health <= 0.f || damage <= 1.f) return damage;
    float counts = damage;
    ++g_inside;
#ifdef _WIN32
    __try {
        const uintptr_t storage = g_storage;
        const uint32_t stride = g_stride;
        const uint64_t slot = storage && stride && ped >= storage ? (ped - storage) / stride : kSlots;
        if (slot < kSlots && slots[slot].may.load(std::memory_order_acquire)) {
            uint32_t bone = 0;
            const uint64_t handle = *reinterpret_cast<const uint64_t*>(result + 0x48);
            const uint32_t weapon = *reinterpret_cast<const uint32_t*>(hit + 0x7C);
            reinterpret_cast<void (*)(uint32_t*, uint64_t)>(g_base + bone_name_rva)(&bone, handle);
            counts = boost_bullet_damage(bone, weapon, health, damage,
                                         slots[slot].armored.load(std::memory_order_relaxed) != 0);
            if (kills(health, counts)) {
                counts = weigh(slots[slot], os::ticks_ms(), vital(bone, weapon, health), health, counts,
                               bone, weapon, is_hand_or_foot_bone(bone, weapon));
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        counts = damage;
    }
#else
    const uintptr_t storage = g_storage;
    const uint32_t stride = g_stride;
    const uint64_t slot = storage && stride && ped >= storage ? (ped - storage) / stride : kSlots;
    if (slot < kSlots) {
        uint32_t weapon = 0;
        if (rd(hit + 0x7C, weapon) && weapon != 0) {
            slots[slot].hit_weapon.store(weapon, std::memory_order_relaxed);
            const uint32_t ms = os::ticks_ms();
            slots[slot].hit_ms.store(ms ? ms : 1, std::memory_order_release);
        }
        if (slots[slot].may.load(std::memory_order_acquire)) {
            uint32_t bone = 0;
            uint64_t handle = 0;
            uint64_t ret = 0;
            if (weapon != 0 && rd(result + 0x48, handle) &&
                os::call_game(g_base + bone_name_rva, ret, reinterpret_cast<uintptr_t>(&bone), handle)) {
                counts = boost_bullet_damage(bone, weapon, health, damage,
                                         slots[slot].armored.load(std::memory_order_relaxed) != 0);
                if (kills(health, counts)) {
                    counts = weigh(slots[slot], os::ticks_ms(), vital(bone, weapon, health), health, counts,
                                   bone, weapon, is_hand_or_foot_bone(bone, weapon));
                }
            }
        }
    }
#endif
    --g_inside;
    return counts;
}
void enable()
{
    game::Pool pool{};
    if (!game::read_pool(pool)) return;
    g_stride = pool.stride;
    g_storage = pool.storage;
    static bool tried = false;
    if (g_site.on || tried) return;
    const uintptr_t at = g_base + site;
    if (!g_stub) {
        uint8_t code[kStubSize];
        build(code, reinterpret_cast<uint64_t>(&on_hit), at + 6);
        g_stub = reinterpret_cast<uintptr_t>(os::place_near(at, code, sizeof code));
    }
    if (!g_stub) {
        tried = true;
        logf(VISE_LOG_WARN, "overkill: non-vital bleed-out hook: no memory near image");
        return;
    }
    const intptr_t diff = static_cast<intptr_t>(g_stub) - static_cast<intptr_t>(at + 5);
    if (diff < INT32_MIN || diff > INT32_MAX) {
        tried = true;
        logf(VISE_LOG_WARN, "overkill: non-vital bleed-out hook: stub out of rel32 range");
        return;
    }
    uint64_t v;
    std::memcpy(&v, orig, 8);
    const int32_t rel = static_cast<int32_t>(diff);
    reinterpret_cast<uint8_t*>(&v)[0] = 0xE9;
    std::memcpy(reinterpret_cast<uint8_t*>(&v) + 1, &rel, 4);
    reinterpret_cast<uint8_t*>(&v)[5] = 0x90;
    logf(VISE_LOG_INFO, "overkill: non-vital bleed-out hook: %s", native_gore::apply(g_site, site, orig, v));
    tried = !g_site.on;
}
void disable()
{
    if (!g_site.on) return;
    for (Slot& s : slots) s.may = 0;
    native_gore::undo(g_site);
    os::sleep_ms(1);
    for (int i = 0; i < 100 && g_inside; ++i) os::sleep_ms(1);
}
} // namespace mortal_hook
// How much of a person's health one shot takes, per weapon: learnt from hits on the living (not melee), used for hits on corpses
// (a corpse has no health left to lose). Until a weapon has hit someone alive, its type's usual share.
std::unordered_map<uint32_t, float> g_share;
constexpr float kTypeShare[kTypes] = {.35f, .65f, .3f, .35f, 1.f, .5f, .6f, 1.f, .5f, 1.f, 1.f, .5f, .4f, 1.f, .6f, .2f};
inline bool is_firearm_type(int t)
{
    return t == TPistol || t == TRevolver || t == TCompactSmg || t == TSmg || t == TShotgun ||
           t == TRifle || t == TRepeater || t == TSniper || t == TMg || t == TLauncher;
}
float corpse_share(const Source& s)
{
    if (s.is_melee && is_firearm_type(weapon_type(s.hash))) return kTypeShare[s.type]; // pistol-whip: not the gun's share
    if (s.hash) if (auto it = g_share.find(s.hash); it != g_share.end()) return it->second;
    if (s.type != TLauncher && s.type != TThrown && s.hash) if (const float g = game_hit(s.hash); g > 0) return g;
    return kTypeShare[s.type];
}
constexpr float kSmallestHit = .05f; // below this share of health a hit is never looked at
Source hit_source(uint32_t slot, const vise::NativeHandle& ped, const vise::NativeHandle& player, const vise::Vec3& at, bool blast, bool by_vehicle, bool dead)
{
    Source s;
    const auto who = g_inv.call<vise::NativeHandle>(vise::natives::ENTITY::_GET_ENTITY_MOST_RECENT_DAMAGER, ped);
    bool who_ped = false, who_vehicle = false, who_melee = false, who_shooting = false;
    if (who.valid() && g_inv.call<bool>(vise::natives::ENTITY::DOES_ENTITY_EXIST, who)) {
        s.by = who;
        who_ped = g_inv.call<bool>(vise::natives::ENTITY::IS_ENTITY_A_PED, who);
        who_vehicle = g_inv.call<bool>(vise::natives::ENTITY::IS_ENTITY_A_VEHICLE, who);
        if (who_ped && player.valid() && who.lo == player.lo && who.hi == player.hi) s.by_player = true;
        if (who_ped) {
            who_shooting = g_inv.call<bool>(vise::natives::PED::IS_PED_SHOOTING, who);
            const bool in_melee = g_inv.call<bool>(vise::natives::PED::IS_PED_IN_MELEE_COMBAT, who) ||
                                  g_inv.call<bool>(vise::natives::PED::IS_PED_PERFORMING_MELEE_ACTION, who, int32_t(1), uint32_t(0));
            who_melee = in_melee && !who_shooting;
        }
        const auto from = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, who, true);
        const float dx = from.x - at.x, dy = from.y - at.y, dz = from.z - at.z;
        const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (std::isfinite(d)) s.dist = d;
        if (who_vehicle || (by_vehicle && who_ped)) {
            const float spd = g_inv.call<float>(vise::natives::ENTITY::GET_ENTITY_SPEED, who);
            if (std::isfinite(spd) && spd >= 0.f) s.veh_mph = spd * 2.23694f;
            vise::NativeHandle vh = who_vehicle ? who
                : g_inv.call<vise::NativeHandle>(vise::natives::PED::GET_VEHICLE_PED_IS_USING, who, false);
            if (vh.valid()) {
                if (who_vehicle || by_vehicle) s.by = vh;
                const auto vcls = g_inv.try_call<int32_t>(vise::natives::VEHICLE::GET_VEHICLE_CLASS, vh);
                if (vcls) s.veh_crush_weight = vehicle_crush_weight_from_class(*vcls);
            }
        }
    }
    if (by_vehicle && s.veh_mph <= 0.1f && player.valid() &&
        g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, player, false)) {
        const auto ppos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, player, true);
        const float pdx = ppos.x - at.x, pdy = ppos.y - at.y, pdz = ppos.z - at.z;
        if (pdx * pdx + pdy * pdy + pdz * pdz <= 12.f * 12.f) {
            const float spd = g_inv.call<float>(vise::natives::ENTITY::GET_ENTITY_SPEED, player);
            if (std::isfinite(spd) && spd >= 0.f) s.veh_mph = spd * 2.23694f;
            const auto vh = g_inv.call<vise::NativeHandle>(vise::natives::PED::GET_VEHICLE_PED_IS_USING, player, false);
            if (vh.valid()) {
                s.by = vh;
                const auto vcls = g_inv.try_call<int32_t>(vise::natives::VEHICLE::GET_VEHICLE_CLASS, vh);
                if (vcls) s.veh_crush_weight = vehicle_crush_weight_from_class(*vcls);
            }
        }
    }
    // Prefer the exact engine weapon hash from mortal_hook::on_hit (living hits) or GET_PED_CAUSE_OF_DEATH
    // (killing blows) before falling back to current_weapon(who), so unarmed kicks/shoves while holding a
    // blade or firearm never inherit the held weapon's dismemberment rules.
    if (dead) s.hash = g_inv.call<uint32_t>(vise::natives::PED::GET_PED_CAUSE_OF_DEATH, ped);
    if (!s.hash) {
        const uint32_t hook_w = mortal::recent_weapon(slot, os::ticks_ms(), 300);
        if (hook_w != 0) s.hash = hook_w;
    }
    const bool known_env_or_unarmed =
        s.hash == kUnarmed ||
        s.hash == joaat32("WEAPON_FALL") ||
        s.hash == joaat32("WEAPON_DROWNING") ||
        s.hash == joaat32("WEAPON_DROWNING_IN_VEHICLE") ||
        s.hash == joaat32("WEAPON_FIRE") ||
        s.hash == joaat32("WEAPON_BLEEDING") ||
        s.hash == joaat32("WEAPON_EXHAUSTION") ||
        s.hash == joaat32("WEAPON_RAMMED_BY_CAR") ||
        s.hash == joaat32("WEAPON_RUN_OVER_BY_CAR");
    if ((!s.hash || (!known_env_or_unarmed && weapon_type(s.hash) == TOther)) && who_ped)
        if (auto w = vise::game::Weapon(g_inv).current_weapon(who)) s.hash = *w;
    s.type = weapon_type(s.hash);
    s.weapon = weapon_index(s.hash);
    const bool who_ped_in_veh = who_ped && g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, who, false);
    if (who_vehicle || (by_vehicle && s.type == TOther && (!who_ped || (who_ped_in_veh && !who_melee)))) {
        s.type = TVehicle;
        s.weapon = -1;
    }
    else if (blast && s.type != TLauncher && s.type != TThrown) { s.type = TExplosion; s.weapon = -1; }
    else if (who_melee && is_firearm_type(s.type) && s.dist < 3.5f &&
             (!s.by_player || g_time - slowmo::last_shot > .15)) { // you just fired: a point-blank shot in a brawl
        // Pistol-whip / rifle-butt melee strike: classify as blunt melee, never a point-blank gunshot.
        s.type = TBlunt;
        s.weapon = -1;
        s.is_melee = true;
    } else if (s.by_player && !who_ped_in_veh && is_firearm_type(s.type) && s.type != TLauncher &&
               !who_shooting &&
               (g_time - slowmo::last_shot > 0.45 + std::clamp(double(s.dist) / 250.0, 0.0, 1.5))) {
        // Player on foot has not fired recently: a grapple, shove, stomp, or delayed fall/barrier bump
        // while holding a gun must never be misattributed as a gunshot.
        s.type = TOther;
        s.weapon = -1;
        s.is_melee = false;
    } else if (s.by_player && s.type == TBlade && s.dist > 3.5f) {
        // Beyond melee reach: a delayed fall or collision while holding a blade is not a slash.
        s.type = TOther;
        s.weapon = -1;
        s.is_melee = false;
    } else if (s.type == TBlunt || s.type == TBlade || (s.type == TOther && who_melee)) {
        s.is_melee = true;
    }
    // only what is left as TOther: a car or a grenade of someone with empty hands is not a punch
    s.unarmed = who_ped && s.type == TOther && (s.hash == 0 || s.hash == kUnarmed);
    return s;
}

bool find_nearby_water(const vise::Vec3& origin, vise::Vec3& out_water)
{
    float best_d2 = 1e9f;
    bool found = false;
    for (float r : {12.0f, 24.0f}) {
        for (int k = 0; k < 8; ++k) {
            const float ang = float(k) * 0.78539816f;
            const vise::Vec3 probe{origin.x + std::cos(ang) * r, origin.y + std::sin(ang) * r, origin.z + 1.5f};
            if (auto wz = vise::game::Water::get_water_height_no_waves(g_inv, probe)) {
                if (std::isfinite(*wz) && *wz >= origin.z - 5.0f && *wz <= origin.z + 2.5f) {
                    const float dx = probe.x - origin.x, dy = probe.y - origin.y;
                    const float d2 = dx * dx + dy * dy;
                    if (d2 < best_d2) {
                        best_d2 = d2;
                        out_water = {probe.x, probe.y, *wz};
                        found = true;
                    }
                }
            }
        }
        if (found) break;
    }
    return found;
}

void pending_cuts_tick(const game::Pool& pool)
{
    for (size_t idx = 0; idx < g_pending_cuts.size();) {
        PendingCut& pc = g_pending_cuts[idx];
        if (pc.slot >= g_peds.size() || !g_inv.call<bool>(vise::natives::ENTITY::DOES_ENTITY_EXIST, pc.ped)) {
            g_pending_cuts[idx] = g_pending_cuts.back();
            g_pending_cuts.pop_back();
            continue;
        }
        uint32_t cur_id = 0;
        if (!game::pool_id(pool, pc.slot, cur_id) || cur_id != pc.id) {
            g_pending_cuts[idx] = g_pending_cuts.back();
            g_pending_cuts.pop_back();
            continue;
        }
        if (g_time - pc.queued_at < 0.05) {
            ++idx;
            continue;
        }
        const bool dying = g_inv.call<bool>(IS_PED_DYING, pc.ped);
        const int32_t hp = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, pc.ped);
        if (!dying && hp > 0 && g_time - pc.queued_at < 0.12) {
            ++idx;
            continue;
        }
        Tracked& pt = g_peds[pc.slot];
        pc.limbs &= ~(pt.cut | pt.mangled | pt.blocked | partial_mask_blocked_by(pt.cut));
        if (!pc.limbs) {
            g_pending_cuts[idx] = g_pending_cuts.back();
            g_pending_cuts.pop_back();
            continue;
        }
        int result = game::submit(pc.id, g_player_id, pc.limbs, pc.push, false, pc.submit_effect);
        if (result == 0 && !pc.whole) {
            uint64_t fb = 0;
            for (int b = 0; b <= 22; ++b) {
                if (!(pc.limbs & (1ull << b))) continue;
                int nb = b;
                if (b == game::LForearm) nb = game::LUpperArm;
                else if (b == game::RForearm) nb = game::RUpperArm;
                else if (b == game::LCalf) nb = game::LThigh;
                else if (b == game::RCalf) nb = game::RThigh;
                fb |= (1ull << nb);
            }
            fb &= ~(pt.cut | pt.mangled | pt.blocked | partial_mask_blocked_by(pt.cut));
            if (fb && fb != pc.limbs) {
                if (game::submit(pc.id, g_player_id, fb, pc.push, false, pc.submit_effect) == 1) {
                    pc.limbs = fb;
                    result = 1;
                    if (fb == (1ull << game::LUpperArm)) std::snprintf(pc.what, sizeof pc.what, "left arm (whole-limb fallback)");
                    else if (fb == (1ull << game::RUpperArm)) std::snprintf(pc.what, sizeof pc.what, "right arm (whole-limb fallback)");
                    else if (fb == (1ull << game::LThigh)) std::snprintf(pc.what, sizeof pc.what, "left leg (whole-limb fallback)");
                    else if (fb == (1ull << game::RThigh)) std::snprintf(pc.what, sizeof pc.what, "right leg (whole-limb fallback)");
                }
            }
            if (result == 0 && !(pc.limbs & kPartialMask)) {
                uint64_t dfb = 0;
                for (int b = 0; b < 15; ++b) {
                    if (!(pc.limbs & (1ull << b))) continue;
                    int nb = -1;
                    if (b == game::LForearm || b == game::LUpperArm) nb = game::LHand;
                    else if (b == game::RForearm || b == game::RUpperArm) nb = game::RHand;
                    else if (b == game::LCalf || b == game::LThigh) nb = game::LFoot;
                    else if (b == game::RCalf || b == game::RThigh) nb = game::RFoot;
                    if (nb >= 0) dfb |= (1ull << nb);
                }
                dfb &= ~(pt.cut | pt.blocked);
                if (dfb && dfb != pc.limbs) {
                    if (game::submit(pc.id, g_player_id, dfb, pc.push, false, pc.submit_effect) == 1) {
                        pc.limbs = dfb;
                        result = 1;
                        if (dfb == (1ull << game::LHand)) std::snprintf(pc.what, sizeof pc.what, "left hand (outfit fallback)");
                        else if (dfb == (1ull << game::RHand)) std::snprintf(pc.what, sizeof pc.what, "right hand (outfit fallback)");
                        else if (dfb == (1ull << game::LFoot)) std::snprintf(pc.what, sizeof pc.what, "left foot (outfit fallback)");
                        else if (dfb == (1ull << game::RFoot)) std::snprintf(pc.what, sizeof pc.what, "right foot (outfit fallback)");
                    }
                }
            }
        }
        if (result == 1) {
            const uint64_t sev = pc.limbs & ~kPartialMask;
            pt.cut |= sev;
            if (sev & kHeadMask) pt.cut |= kHeadMask;
            if (sev & (1ull << game::LUpperArm)) pt.cut |= (1ull << game::LForearm) | (1ull << game::LHand);
            if (sev & (1ull << game::LForearm))  pt.cut |= (1ull << game::LHand);
            if (sev & (1ull << game::RUpperArm)) pt.cut |= (1ull << game::RForearm) | (1ull << game::RHand);
            if (sev & (1ull << game::RForearm))  pt.cut |= (1ull << game::RHand);
            if (sev & (1ull << game::LThigh))    pt.cut |= (1ull << game::LCalf) | (1ull << game::LFoot);
            if (sev & (1ull << game::LCalf))     pt.cut |= (1ull << game::LFoot);
            if (sev & (1ull << game::RThigh))    pt.cut |= (1ull << game::RCalf) | (1ull << game::RFoot);
            if (sev & (1ull << game::RCalf))     pt.cut |= (1ull << game::RFoot);
            pt.mangled |= (pc.limbs & kPartialMask);
            for (int b = 0; b < 15; ++b) {
                if (sev & (1ull << b)) {
                    pt.limb_dmg[b] = 0.f;
                    const int ch = limb_chain(b);
                    if (ch >= 0) pt.chain_hits[ch] = 0;
                }
            }
            ++g_bursts;
            queue_aftermath(pc.ped, sev, pc.whole, hp > 0, pc.sdx, pc.sdy, pc.has_sdir,
                            pc.chest_trauma, pc.gut_trauma,
                            pc.raw_bone ? pc.raw_bone : bone_hash_for_limbs(sev),
                            pc.attacker, pc.weapon_hash);
            const uint32_t vfx_bone = pc.raw_bone ? pc.raw_bone : bone_hash_for_limbs(pc.limbs);
            if (g_cfg.blood_pools && effective_blood() > 0.01f && vfx_bone != 0) {
                const float vfx_scale = std::clamp(effective_blood() * g_cfg.bleed_trail_intensity *
                                                   (pc.whole ? 1.5f : 1.0f), 0.2f, 2.5f);
                trigger_bleeding_wound_vfx(pc.ped, vfx_bone, pc.has_sdir ? pc.sdx : 0.f, pc.has_sdir ? pc.sdy : 0.f, vfx_scale);
                apply_trauma_pack(pc.ped, TraumaKind::BloodSoak, std::clamp(0.45f * effective_blood(), 0.15f, 1.0f), 1.0f);
            }
            pt.health = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, pc.ped);
            if (g_cfg.log) {
                logf(VISE_LOG_INFO, "overkill: [%.2fs] %s (deferred %.0fms, dying=%d) -> %s: accepted",
                     g_time, pc.by, (g_time - pc.queued_at) * 1000.0, dying ? 1 : 0, pc.what);
            }
        } else {
            pt.blocked |= (pc.limbs & ~kPartialMask);
            // Only restore pre_cut_hp if the ped has not already entered bleeding/dismemberment or taken further hits.
            if (hp > 0 && !is_bleeding(pc.ped) && pt.cut == 0 && hp >= 40) {
                g_inv.invoke_void(SET_PED_DIES_WHEN_INJURED, pc.ped, true);
                g_inv.invoke_void(SET_PED_MIN_INJURY_LEVEL, pc.ped, int32_t(0));
                if (pc.pre_cut_hp > 45) {
                    g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, pc.ped, pc.pre_cut_hp, vise::NativeHandle{}, false, false);
                    pt.health = pc.pre_cut_hp;
                } else {
                    pt.health = hp;
                }
            } else {
                pt.health = hp;
            }
        }
        g_pending_cuts[idx] = g_pending_cuts.back();
        g_pending_cuts.pop_back();
    }
}

void scan()
{
    game::Pool pool{};
    if (!game::read_pool(pool)) return;
    if (g_peds.size() < pool.capacity) g_peds.resize(pool.capacity);
    pending_cuts_tick(pool);

    const auto player = vise::game::Player::local(g_inv).ped_handle();
    // Spawning, loading and reloading after a death set peds' health directly (150 down to 100, all at once):
    // health drops then are not damage. Hold off until a few seconds after the screen is back and you are alive.
    if (g_inv.call<bool>(vise::natives::DLC::GET_IS_LOADING_SCREEN_ACTIVE) ||
        g_inv.call<bool>(vise::natives::CAMERA::IS_SCREEN_FADED_OUT) ||
        (player.valid() && g_inv.call<bool>(vise::natives::PED::IS_PED_DEAD_OR_DYING, player, true)))
        g_settle_until = g_time + 3.0;
    const bool settling = g_time < g_settle_until;
    // your partner (the protagonist you are not playing), spared with the rest of your group
    vise::NativeHandle partner{};
    vise::NativeHandle your_group{};
    const bool player_in_veh = player.valid() &&
        g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, player, false);
    const vise::Vec3 player_pos = player.valid()
        ? g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, player, true)
        : vise::Vec3{};
    if (g_cfg.spare_companions) {
        partner = vise::game::Protagonist(g_inv).get_partner_ped();
        if (player.valid()) your_group = vise::game::Ped(g_inv, player).get_ped_group_index();
    }

    // Unified corpse bullet-ray detection:
    // GTA VI stops firing HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED on dead peds. When the player fires a
    // bullet firearm, we trace the bullet ray (weapon/hand -> GET_PED_LAST_WEAPON_IMPACT_COORD, or
    // gameplay camera aim ray fallback) against nearby corpse bones. That catches both direct hits
    // and pass-throughs into the ground behind a corpse, feeding straight into our round-count model.
    uint32_t corpse_hit_slot = UINT32_MAX;
    const BonePart* corpse_hit_part = nullptr;
    float corpse_hit_dist = 0.f;
    float corpse_hit_bone_err = 0.f;
    uint32_t corpse_hit_weapon = 0;
    const char* corpse_hit_src = "corpse-imp";
    bool corpse_melee_hit = false;
    if (!settling && player.valid() && g_inv.call<bool>(vise::natives::PED::IS_PED_SHOOTING, player)) {
        static double prev_corpse_shot_at = -100.0;
        if (g_time - prev_corpse_shot_at >= 0.075) {
            if (auto pw = vise::game::Weapon(g_inv).current_weapon(player)) {
                const int ptype = weapon_type(*pw);
                const bool p_bullet = is_firearm_type(ptype) && ptype != TLauncher;
                if (p_bullet) {
                    prev_corpse_shot_at = g_time;
                    vise::Vec3 ray_a{}, ray_b{};
                    bool have_ray = false;
                    alignas(16) vise::game::AlignedVec3 imp_raw{};
                    const auto ok = g_inv.try_call<bool>(vise::natives::WEAPON::GET_PED_LAST_WEAPON_IMPACT_COORD, player, &imp_raw);
                    if (ok && *ok) {
                        const vise::Vec3 imp = imp_raw.to_vec3();
                        if (std::isfinite(imp.x) && std::isfinite(imp.y) && std::isfinite(imp.z) &&
                            (imp.x != 0.f || imp.y != 0.f || imp.z != 0.f)) {
                            if (!bone_position(player, joaat32("SKEL_R_Hand"), ray_a)) {
                                ray_a = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, player, true);
                                ray_a.z += 0.55f;
                            }
                            ray_b = imp;
                            have_ray = true;
                            corpse_hit_src = "corpse-imp";
                        }
                    }
                    if (!have_ray) {
                        // Fallback: gameplay camera aim ray (GET_GAMEPLAY_CAM_ROT returns radians in GTA VI 1.0.2.1).
                        const auto cam_p = g_inv.call<vise::Vec3>(vise::natives::CAMERA::GET_GAMEPLAY_CAM_COORD);
                        const auto cam_r = g_inv.call<vise::Vec3>(vise::natives::CAMERA::GET_GAMEPLAY_CAM_ROT, int32_t(2));
                        if (std::isfinite(cam_p.x) && std::isfinite(cam_r.x) && std::isfinite(cam_r.z)) {
                            const float cp = std::cos(cam_r.x);
                            const float fx = -std::sin(cam_r.z) * cp;
                            const float fy =  std::cos(cam_r.z) * cp;
                            const float fz =  std::sin(cam_r.x);
                            ray_a = cam_p;
                            ray_b = {cam_p.x + fx * 45.f, cam_p.y + fy * 45.f, cam_p.z + fz * 45.f};
                            have_ray = true;
                            corpse_hit_src = "corpse-cam";
                        }
                    }
                    if (have_ray) {
                        const float abx = ray_b.x - ray_a.x, aby = ray_b.y - ray_a.y, abz = ray_b.z - ray_a.z;
                        const float ab_len2 = abx * abx + aby * aby + abz * abz;
                        if (ab_len2 > 0.01f) {
                            const auto ppos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, player, true);
                            const auto seg_dist2 = [&](const vise::Vec3& pt, float& out_t) {
                                const float apx = pt.x - ray_a.x, apy = pt.y - ray_a.y, apz = pt.z - ray_a.z;
                                const float t = std::clamp((apx * abx + apy * aby + apz * abz) / ab_len2, 0.f, 1.f);
                                out_t = t;
                                const float cx = ray_a.x + abx * t - pt.x;
                                const float cy = ray_a.y + aby * t - pt.y;
                                const float cz = ray_a.z + abz * t - pt.z;
                                return cx * cx + cy * cy + cz * cz;
                            };
                            float best_d2 = 0.14f * 0.14f;
                            struct LimbSeg { uint32_t a, b, target; };
                            static constexpr LimbSeg kLimbSegs[] = {
                                {joaat32("SKEL_L_UpperArm"), joaat32("SKEL_L_Forearm"), joaat32("SKEL_L_UpperArm")},
                                {joaat32("SKEL_L_Forearm"),  joaat32("SKEL_L_Hand"),    joaat32("SKEL_L_Forearm")},
                                {joaat32("SKEL_R_UpperArm"), joaat32("SKEL_R_Forearm"), joaat32("SKEL_R_UpperArm")},
                                {joaat32("SKEL_R_Forearm"),  joaat32("SKEL_R_Hand"),    joaat32("SKEL_R_Forearm")},
                                {joaat32("SKEL_L_Thigh"),    joaat32("SKEL_L_Calf"),    joaat32("SKEL_L_Thigh")},
                                {joaat32("SKEL_L_Calf"),     joaat32("SKEL_L_Foot"),    joaat32("SKEL_L_Calf")},
                                {joaat32("SKEL_R_Thigh"),    joaat32("SKEL_R_Calf"),    joaat32("SKEL_R_Thigh")},
                                {joaat32("SKEL_R_Calf"),     joaat32("SKEL_R_Foot"),    joaat32("SKEL_R_Calf")},
                            };
                            for (uint32_t ci = 0; ci < pool.capacity; ++ci) {
                                const Tracked& ct = g_peds[ci];
                                if (ct.id == 0 || ct.skip || ct.health > 0 || ct.dead_at <= 0.0 ||
                                    g_time < ct.hold_until || g_time - ct.dead_at < 0.14 ||
                                    (ct.cut & game::burst_mask) == game::burst_mask)
                                    continue;
                                uint32_t cid = 0;
                                if (!game::pool_id(pool, ci, cid) || cid != ct.id) continue;
                                void* cent = reinterpret_cast<void*>(pool.storage + ci * uintptr_t(pool.stride));
                                vise::NativeHandle ch{};
                                if (!game::to_handle(cent, ch)) continue;
                                const auto cpos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, ch, true);
                                float ct_seg = 0.f;
                                if (seg_dist2(cpos, ct_seg) > 1.6f * 1.6f) continue;
                                auto try_corpse_pt = [&](const BonePart* bp, const vise::Vec3& pt, float max_r2) {
                                    float bt_seg = 0.f;
                                    const float d2 = seg_dist2(pt, bt_seg);
                                    if (bt_seg > 0.01f && d2 < max_r2 && d2 < best_d2) {
                                        best_d2 = d2;
                                        corpse_hit_slot = ci;
                                        corpse_hit_part = bp;
                                        corpse_hit_weapon = *pw;
                                        const float sdx = ppos.x - pt.x, sdy = ppos.y - pt.y, sdz = ppos.z - pt.z;
                                        corpse_hit_dist = std::sqrt(sdx * sdx + sdy * sdy + sdz * sdz);
                                        corpse_hit_bone_err = std::sqrt(d2);
                                    }
                                };
                                for (uint32_t ref : kNearest) {
                                    const BonePart* bp = part_of(ref);
                                    if (!bp) continue;
                                    if (bp->limb >= 0 && (ct.cut & (1ull << bp->limb))) continue;
                                    vise::Vec3 bpos{};
                                    if (!bone_position(ch, ref, bpos)) continue;
                                    const float max_r2 = bp->limb < 0 ? (0.105f * 0.105f) : (0.14f * 0.14f);
                                    try_corpse_pt(bp, bpos, max_r2);
                                }
                                // Sample along each arm & leg bone shaft so shots hitting mid-forearm/bicep/calf/thigh
                                // never fall into a dead zone between joint endpoints.
                                for (const LimbSeg& seg : kLimbSegs) {
                                    const BonePart* bp = part_of(seg.target);
                                    if (!bp || bp->limb < 0 || (ct.cut & (1ull << bp->limb))) continue;
                                    vise::Vec3 pa{}, pb{};
                                    if (!bone_position(ch, seg.a, pa) || !bone_position(ch, seg.b, pb)) continue;
                                    const float ldx = pb.x - pa.x, ldy = pb.y - pa.y, ldz = pb.z - pa.z;
                                    if (ldx * ldx + ldy * ldy + ldz * ldz > 0.65f * 0.65f) continue;
                                    for (float f : {0.33f, 0.67f}) {
                                        const vise::Vec3 mp{pa.x + ldx * f, pa.y + ldy * f, pa.z + ldz * f};
                                        try_corpse_pt(bp, mp, 0.14f * 0.14f);
                                    }
                                }
                            }
                            // Keep torso corpse hits (limb < 0) so shooting a corpse's chest still applies
                            // per-shot anatomical bullet wounds, blood-soak, and splatter (part->limb < 0
                            // naturally skips limb dismemberment later in scan()).
                        }
                    }
                }
            }
        }
    }
    // Downed & corpse melee strike table + physical hand-contact corpse chop detection:
    // 1) Keep GroundStabTable synced with the player's held weapon so pressing attack near a downed ped
    //    or corpse performs the real downward machete chop / knife stab / 1-hand blunt blow instead of kicking.
    // 2) For dead corpses (where GTA VI stops firing native melee damage), sample the player's weapon hand
    //    (SKEL_R_Hand) at swing apex (+0.22s): ONLY triggers when the hand actually plunges downward toward
    //    the ground (hand.z <= player_pos.z + 0.15) and physically reaches within 0.85 m of a corpse bone
    //    so horizontal mid-air swings never falsely hit nearby bodies.
    if (!settling && player.valid()) {
        auto pw = (!player_in_veh && g_cfg.corpse_melee) ? vise::game::Weapon(g_inv).current_weapon(player)
                                                         : std::optional<uint32_t>{};
        const int ptype = pw ? weapon_type(*pw) : TOther;
        const int pwi = pw ? weapon_index(*pw) : -1;
        const PClass pcls = pwi >= 0 ? kWeapons[pwi].cls : kTypeClass[ptype];
        ground_stab::Pool want_pool = ground_stab::Pool::None;
        if (pw && g_cfg.corpse_melee && !player_in_veh) {
            if (pcls == PcHeavyBlade) {
                want_pool = ground_stab::Pool::Chops;
            } else if (ptype == TBlade) {
                want_pool = ground_stab::Pool::Stabs;
            } else if (ptype == TBlunt) {
                // 1-handed blunt tools whose vanilla ground attack falls back to stomping
                // (2-handed bats/shovels/pipes already swing downward natively).
                const uint32_t h = *pw;
                const bool one_hand_blunt = (h == 0xF59F9D17u || h == 0x92B24A47u || h == 0xD39BACD9u ||
                                             h == 0xC64CC482u || h == 0x6531E559u || h == joaat32("WEAPON_NIGHTSTICK") ||
                                             h == joaat32("WEAPON_HAMMER") || h == joaat32("WEAPON_CROWBAR") ||
                                             h == joaat32("WEAPON_WRENCH"));
                if (one_hand_blunt) want_pool = ground_stab::Pool::Blows;
            }
        }
        const bool busy_melee = g_inv.call<bool>(vise::natives::PED::IS_PED_PERFORMING_MELEE_ACTION,
                                                 player, int32_t(0x8000), uint32_t(0));
        ground_stab::sync(want_pool, busy_melee);

        if (g_cfg.corpse_melee && corpse_hit_slot == UINT32_MAX && !player_in_veh &&
            (ptype == TBlade || ptype == TBlunt)) {
            static bool prev_melee_swing = false;
            static double swing_start_at = -100.0;
            static double swing_end_at = -100.0;
            static double next_melee_allowed = -100.0;
            static bool swing_hit_done = false;
            static uint32_t swing_weapon = 0;
            // Detect both standard attacks (0x0001) and ground-strike/execution animations (0x8000).
            const bool swinging = busy_melee ||
                g_inv.call<bool>(vise::natives::PED::IS_PED_PERFORMING_MELEE_ACTION,
                                 player, int32_t(1), uint32_t(0));
            if (swinging && !prev_melee_swing && g_time >= next_melee_allowed) {
                swing_start_at = g_time;
                swing_end_at = g_time + 0.85;
                swing_hit_done = false;
                swing_weapon = *pw;
            }
            prev_melee_swing = swinging;
            // Continuously watch SKEL_R_Hand through the downward arc (0.12..0.85s after swing start):
            // fires once on the exact frame the weapon hand plunges below waist height and physically
            // reaches a corpse bone (air swings stay at chest height and never trigger).
            if (swinging && !swing_hit_done && g_time >= swing_start_at + 0.12 && g_time <= swing_end_at) {
                const bool is_blunt_swing = (weapon_type(swing_weapon) == TBlunt);
                const float z_drop = is_blunt_swing ? 0.05f : 0.15f;
                const float reach_head = is_blunt_swing ? 0.90f : 0.72f;
                const float reach_limb = is_blunt_swing ? 0.92f : 0.78f;
                const float reach_torso = is_blunt_swing ? 0.85f : 0.70f;
                vise::Vec3 hand_pos{};
                if (*pw == swing_weapon && bone_position(player, joaat32("SKEL_R_Hand"), hand_pos) &&
                    hand_pos.z <= player_pos.z - z_drop) {
                    float best_head_d2 = reach_head * reach_head;
                    float best_limb_score = reach_limb * reach_limb;
                    float best_limb_d2 = reach_limb * reach_limb;
                    float best_torso_d2 = reach_torso * reach_torso;
                    uint32_t head_slot = UINT32_MAX, limb_slot = UINT32_MAX, torso_slot = UINT32_MAX;
                    const BonePart* head_bp = nullptr;
                    const BonePart* limb_bp = nullptr;
                    const BonePart* torso_bp = nullptr;
                    float head_dist = 0.f, limb_dist = 0.f, torso_dist = 0.f;
                    for (uint32_t ci = 0; ci < pool.capacity; ++ci) {
                        const Tracked& ct = g_peds[ci];
                        if (ct.id == 0 || ct.skip || ct.health > 0 || ct.dead_at <= 0.0 ||
                            g_time < ct.hold_until || g_time - ct.dead_at < 0.25 ||
                            (ct.cut & game::burst_mask) == game::burst_mask)
                            continue;
                        uint32_t cid = 0;
                        if (!game::pool_id(pool, ci, cid) || cid != ct.id) continue;
                        void* cent = reinterpret_cast<void*>(pool.storage + ci * uintptr_t(pool.stride));
                        vise::NativeHandle ch{};
                        if (!game::to_handle(cent, ch)) continue;
                        if (spared(ch, partner, your_group)) continue;
                        const auto cpos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, ch, true);
                        const float dx = cpos.x - player_pos.x, dy = cpos.y - player_pos.y, dz = cpos.z - player_pos.z;
                        if (dx * dx + dy * dy > 1.55f * 1.55f || std::fabs(dz) > 1.25f) continue;
                        const float pdist = std::sqrt(dx * dx + dy * dy + dz * dz);
                        auto consider_limb = [&](const BonePart* bp, float d2) {
                            if (bp->limb == game::Head) {
                                if (!((ct.cut | ct.blocked) & kHeadMask) && d2 < best_head_d2) {
                                    best_head_d2 = d2;
                                    head_slot = ci;
                                    head_bp = bp;
                                    head_dist = pdist;
                                }
                            } else if (bp->limb > 0) {
                                const uint64_t pb = partial_bit_for(bp->limb);
                                const bool waiting_finish = pb && (ct.mangled & pb);
                                float score = d2;
                                if (bp->bone == ct.last_melee_bone && !waiting_finish) score += 0.25f;
                                if (d2 <= 0.78f * 0.78f && score < best_limb_score) {
                                    best_limb_score = score;
                                    best_limb_d2 = d2;
                                    limb_slot = ci;
                                    limb_bp = bp;
                                    limb_dist = pdist;
                                }
                            }
                        };
                        for (uint32_t ref : kNearest) {
                            const BonePart* bp = part_of(ref);
                            if (!bp) continue;
                            if (bp->limb >= 0 && ((ct.cut | ct.blocked) & (1ull << bp->limb))) continue;
                            vise::Vec3 bpos{};
                            if (!bone_position(ch, ref, bpos)) continue;
                            const float bx = bpos.x - hand_pos.x, by = bpos.y - hand_pos.y, bz = bpos.z - hand_pos.z;
                            const float d2 = bx * bx + by * by + bz * bz;
                            if (bp->limb >= 0) {
                                consider_limb(bp, d2);
                            } else if (d2 < best_torso_d2) {
                                best_torso_d2 = d2;
                                torso_slot = ci;
                                torso_bp = bp;
                                torso_dist = pdist;
                            }
                        }
                        if (!((ct.cut | ct.blocked) & kHeadMask)) {
                            vise::Vec3 npos{};
                            if (const BonePart* nbp = part_of(joaat32("SKEL_Neck_1"));
                                nbp && bone_position(ch, joaat32("SKEL_Neck_1"), npos)) {
                                const float bx = npos.x - hand_pos.x, by = npos.y - hand_pos.y, bz = npos.z - hand_pos.z;
                                consider_limb(nbp, bx * bx + by * by + bz * bz);
                            }
                        }
                        struct MeleeLimbSeg { uint32_t a, b, target; };
                        static constexpr MeleeLimbSeg kMeleeLimbSegs[] = {
                            {joaat32("SKEL_L_UpperArm"), joaat32("SKEL_L_Forearm"), joaat32("SKEL_L_UpperArm")},
                            {joaat32("SKEL_L_Forearm"),  joaat32("SKEL_L_Hand"),    joaat32("SKEL_L_Forearm")},
                            {joaat32("SKEL_R_UpperArm"), joaat32("SKEL_R_Forearm"), joaat32("SKEL_R_UpperArm")},
                            {joaat32("SKEL_R_Forearm"),  joaat32("SKEL_R_Hand"),    joaat32("SKEL_R_Forearm")},
                            {joaat32("SKEL_L_Thigh"),    joaat32("SKEL_L_Calf"),    joaat32("SKEL_L_Thigh")},
                            {joaat32("SKEL_L_Calf"),     joaat32("SKEL_L_Foot"),    joaat32("SKEL_L_Calf")},
                            {joaat32("SKEL_R_Thigh"),    joaat32("SKEL_R_Calf"),    joaat32("SKEL_R_Thigh")},
                            {joaat32("SKEL_R_Calf"),     joaat32("SKEL_R_Foot"),    joaat32("SKEL_R_Calf")},
                        };
                        for (const MeleeLimbSeg& seg : kMeleeLimbSegs) {
                            const BonePart* bp = part_of(seg.target);
                            if (!bp || bp->limb < 0 || ((ct.cut | ct.blocked) & (1ull << bp->limb))) continue;
                            vise::Vec3 pa{}, pb{};
                            if (!bone_position(ch, seg.a, pa) || !bone_position(ch, seg.b, pb)) continue;
                            const float ldx = pb.x - pa.x, ldy = pb.y - pa.y, ldz = pb.z - pa.z;
                            if (ldx * ldx + ldy * ldy + ldz * ldz > 0.65f * 0.65f) continue;
                            for (float f : {0.33f, 0.67f}) {
                                const float mx = pa.x + ldx * f, my = pa.y + ldy * f, mz = pa.z + ldz * f;
                                const float bx = mx - hand_pos.x, by = my - hand_pos.y, bz = mz - hand_pos.z;
                                const float d2 = bx * bx + by * by + bz * bz;
                                consider_limb(bp, d2);
                            }
                        }
                    }
                    if (head_slot != UINT32_MAX || limb_slot != UINT32_MAX || torso_slot != UINT32_MAX) {
                        if (head_slot != UINT32_MAX) {
                            corpse_hit_slot = head_slot;
                            corpse_hit_part = head_bp;
                            corpse_hit_dist = head_dist;
                            corpse_hit_bone_err = std::sqrt(best_head_d2);
                        } else if (limb_slot != UINT32_MAX) {
                            corpse_hit_slot = limb_slot;
                            corpse_hit_part = limb_bp;
                            corpse_hit_dist = limb_dist;
                            corpse_hit_bone_err = std::sqrt(best_limb_d2);
                        } else {
                            corpse_hit_slot = torso_slot;
                            corpse_hit_part = torso_bp;
                            corpse_hit_dist = torso_dist;
                            corpse_hit_bone_err = std::sqrt(best_torso_d2);
                        }
                        if (corpse_hit_part) g_peds[corpse_hit_slot].last_melee_bone = corpse_hit_part->bone;
                        corpse_hit_weapon = swing_weapon;
                        corpse_hit_src = "melee-corpse";
                        corpse_melee_hit = true;
                        swing_hit_done = true;
                        next_melee_allowed = g_time + 0.45;
                    }
                }
            }
        }
    }
    // Precompute player's gameplay aim ray once per frame for Muzzle Awareness on downed NPCs.
    bool muzzle_ray_valid = false;
    vise::Vec3 muzzle_p{}, muzzle_f{};
    if (!settling && g_cfg.muzzle_awareness && g_cfg.suffering_overhaul && !g_cfg.pain_audition && player.valid() &&
        !g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, player, false)) {
        if (auto pw = vise::game::Weapon(g_inv).current_weapon(player)) {
            const int ptype = weapon_type(*pw);
            if (is_firearm_type(ptype) && ptype != TLauncher) {
                const auto cp = g_inv.call<vise::Vec3>(vise::natives::CAMERA::GET_GAMEPLAY_CAM_COORD);
                const auto cr = g_inv.call<vise::Vec3>(vise::natives::CAMERA::GET_GAMEPLAY_CAM_ROT, int32_t(2));
                if (std::isfinite(cp.x) && std::isfinite(cr.x) && std::isfinite(cr.z)) {
                    const float ccos = std::cos(cr.x);
                    muzzle_p = cp;
                    muzzle_f = {-std::sin(cr.z) * ccos, std::cos(cr.z) * ccos, std::sin(cr.x)};
                    muzzle_ray_valid = true;
                }
            }
        }
    }
    // Player's active vehicle (used by both peaceful ambient pet collision protection and corpse vehicle crush).
    const vise::NativeHandle player_veh =
        (player_in_veh && player.valid())
            ? g_inv.call<vise::NativeHandle>(vise::natives::PED::GET_VEHICLE_PED_IS_USING, player, false)
            : vise::NativeHandle{};
    float player_veh_mph = 0.f;
    float player_veh_weight = 1.0f;
    if (player_veh.valid()) {
        const float spd = g_inv.call<float>(vise::natives::ENTITY::GET_ENTITY_SPEED, player_veh);
        if (std::isfinite(spd) && spd >= 0.f) player_veh_mph = spd * 2.23694f;
        if (auto vcls = g_inv.try_call<int32_t>(vise::natives::VEHICLE::GET_VEHICLE_CLASS, player_veh))
            player_veh_weight = vehicle_crush_weight_from_class(*vcls);
    }
    const auto set_pet_protection = [&](const vise::NativeHandle& ph, bool on) {
        constexpr uint32_t kAllRagdollBlock = 0x001FFFFFu;
        g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_INVINCIBLE, ph, on);
        g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_PROOFS, ph, on ? int32_t(0xFF) : int32_t(0), on);
        g_inv.invoke_void(vise::natives::PED::SET_PED_CAN_RAGDOLL, ph, !on);
        g_inv.invoke_void(vise::natives::PED::SET_PED_CAN_RAGDOLL_FROM_PLAYER_IMPACT, ph, !on);
        g_inv.invoke_void(vise::natives::PED::_SET_PED_TO_DISABLE_RAGDOLL, ph, on);
        g_inv.invoke_void(vise::natives::PED::_SET_PED_RAGDOLL_ON_COLLISION, ph, !on);
        if (on) g_inv.invoke_void(vise::natives::PED::SET_RAGDOLL_BLOCKING_FLAGS, ph, kAllRagdollBlock);
        else    g_inv.invoke_void(vise::natives::PED::CLEAR_RAGDOLL_BLOCKING_FLAGS, ph, kAllRagdollBlock);
    };
    const auto maintain_protected_pet = [&](const vise::NativeHandle& ph, Tracked& pt, bool force = false) {
        // Disable player-vehicle collision every frame while the player is driving.
        if (player_veh.valid()) {
            g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_NO_COLLISION_ENTITY, ph, player_veh, true);
            g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_NO_COLLISION_ENTITY, player_veh, ph, true);
        }
        if (!force && g_time < pt.next_pet_check) return;
        pt.next_pet_check = g_time + 0.10;
        if (g_inv.call<bool>(vise::natives::FIRE::IS_ENTITY_ON_FIRE, ph)) {
            g_inv.invoke_void(vise::natives::FIRE::STOP_ENTITY_FIRE, ph);
        }
        // Heal any graze sustained on the exact stream-in frame before our scan saw the pet.
        if (pt.max_health > 0) {
            const int32_t hp_now = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, ph);
            if (hp_now > 0 && hp_now < pt.max_health) {
                g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, ph, pt.max_health, vise::NativeHandle{}, false, false);
            }
        }
        // Wipe any stock bullet/impact blood decals so invincible peaceful pets stay clean.
        if (g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED, ph) ||
            g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE, ph)) {
            g_inv.invoke_void(vise::natives::PED::CLEAR_PED_BLOOD_DAMAGE, ph);
            g_inv.invoke_void(vise::natives::ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY, ph);
        }
    };
    for (uint32_t i = 0; i < pool.capacity; ++i) {
        uint32_t id = 0;
        Tracked& t = g_peds[i];
        if (!game::pool_id(pool, i, id)) { t.id = 0; mortal::forbid(i); continue; }
        void* ent = reinterpret_cast<void*>(pool.storage + i * uintptr_t(pool.stride));
        vise::NativeHandle h{};
        if (t.id != id) { // new ped in this slot
            mortal::forget(i);
            wounds::forget(i);
            t = Tracked{};
            t.id = id;
            t.seen_at = g_time;
            if (!game::to_handle(ent, h)) { t.skip = true; continue; }
            const bool is_player = player.valid() && h.lo == player.lo && h.hi == player.hi;
            if (is_player) g_player_id = id;
            const bool is_human = g_inv.call<bool>(vise::natives::PED::IS_PED_HUMAN, h);
            uint64_t animal_mdl = 0;
            if (!is_player && !is_human) {
                animal_mdl = g_inv.call<uint64_t>(vise::natives::ENTITY::GET_ENTITY_MODEL, h);
                t.is_dog = is_dog_model(animal_mdl);
                t.is_animal = t.is_dog || is_cat_model(animal_mdl);
            }
            t.skip = is_player || !is_human;
            t.max_health = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_MAX_HEALTH, h);
            t.health = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, h);
            if (t.is_animal) {
                const int32_t pop_type = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_POPULATION_TYPE, h);
                const bool mission_ent = g_inv.call<bool>(vise::natives::ENTITY::IS_ENTITY_A_MISSION_ENTITY, h);
                // Only exclude mission/scripted DOGS (guard/police K9s); cats are never hostile enemies,
                // and harnessed scenario/ambient pet cats can carry mission or pop_type >= 7 flags.
                const bool is_mission = t.is_dog && (mission_ent || pop_type >= 7);
                const bool hostile =
                    (player.valid() && g_inv.call<bool>(vise::natives::PED::IS_PED_IN_COMBAT, h, player)) ||
                    g_inv.call<bool>(vise::natives::PED::IS_PED_IN_MELEE_COMBAT, h);
                if (is_mission || hostile) {
                    // Mission, scripted, guard, or police K9 dogs remain completely normal & hostile.
                    t.animal_was_hostile = true;
                    if (g_cfg.log && g_cfg.protect_animals) {
                        logf(VISE_LOG_INFO, "overkill: [%.2fs] skipped hostile/mission %s (model=0x%016llX, pop=%d, mission=%d, hostile=%d)",
                             g_time, t.is_dog ? "dog" : "cat", (unsigned long long)animal_mdl, pop_type, mission_ent ? 1 : 0, hostile ? 1 : 0);
                    }
                } else if (g_cfg.protect_animals) {
                    set_pet_protection(h, true);
                    t.animal_protected = true;
                    maintain_protected_pet(h, t, true);
                    if (g_cfg.log) {
                        logf(VISE_LOG_INFO, "overkill: [%.2fs] protected peaceful %s (model=0x%016llX, max_hp=%d, pop=%d, mission=%d)",
                             g_time, t.is_dog ? "dog" : "cat", (unsigned long long)animal_mdl, t.max_health, pop_type, mission_ent ? 1 : 0);
                    }
                }
            } else if (!is_player && !is_human && g_cfg.log && g_cfg.protect_animals && t.max_health >= 30 && t.max_health <= 120) {
                const int32_t pop_type = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_POPULATION_TYPE, h);
                const bool mission_ent = g_inv.call<bool>(vise::natives::ENTITY::IS_ENTITY_A_MISSION_ENTITY, h);
                logf(VISE_LOG_INFO, "overkill: [%.2fs] unprotected non-human (model=0x%016llX, max_hp=%d, pop=%d, mission=%d)",
                     g_time, (unsigned long long)animal_mdl, t.max_health, pop_type, mission_ent ? 1 : 0);
            }
            if (!t.skip) {
                t.is_spared = spared(h, partner, your_group);
                t.next_spared_at = g_time + 1.0;
                const float init_armour = g_inv.call<float>(vise::natives::PED::_GET_PED_TOTAL_ARMOUR, h);
                t.armour = (std::isfinite(init_armour) && init_armour > 0.f) ? init_armour : 0.f;
                t.next_armour_check = g_time + 1.0;
                mortal::set_armored(i, t.armour > 0.5f);
            }
            if (t.health <= 0) t.dead_at = g_time;
            continue;
        }
        if (t.is_animal) {
            mortal::forbid(i);
            if (!game::to_handle(ent, h)) continue;
            if (g_cfg.protect_animals && !t.animal_was_hostile) {
                if (!t.animal_protected) {
                    set_pet_protection(h, true);
                    t.animal_protected = true;
                }
                const bool pet_poll = (g_time >= t.next_pet_check);
                maintain_protected_pet(h, t, false);
                // If a peaceful ambient pet tries to aggro (e.g. its owner was caught in a firefight),
                // break its combat task and send it fleeing safely away instead of forcing the player to kill it.
                if (pet_poll && g_time >= t.pet_flee_cd) {
                    const bool trying_to_bite =
                        (player.valid() && g_inv.call<bool>(vise::natives::PED::IS_PED_IN_COMBAT, h, player)) ||
                        g_inv.call<bool>(vise::natives::PED::IS_PED_IN_MELEE_COMBAT, h);
                    if (trying_to_bite) {
                        t.pet_flee_cd = g_time + 1.5;
                        g_inv.invoke_void(vise::natives::TASK::CLEAR_PED_TASKS, h);
                        g_inv.invoke_void(vise::natives::TASK::TASK_FLEE_COORD, h, player_pos, int32_t(3), uint64_t(0));
                        if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: [%.2fs] peaceful ambient pet calmed -> fleeing safely", g_time);
                    }
                }
            } else if (t.animal_protected) {
                set_pet_protection(h, false);
                t.animal_protected = false;
            }
            continue;
        }
        if (t.skip) { mortal::forbid(i); continue; }
        if ((t.cut & game::burst_mask) == game::burst_mask && t.dead_at > 0) { mortal::forbid(i); continue; }
        if (!game::to_handle(ent, h)) continue;
        if (player.valid() && h.lo == player.lo && h.hi == player.hi) { g_player_id = id; t.skip = true; mortal::forbid(i); continue; }

        int32_t now = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, h);
        if (g_time >= t.next_spared_at) {
            t.is_spared = spared(h, partner, your_group);
            t.next_spared_at = g_time + 1.0;
        }
        // Keep mortal_hits armed on living non-burning peds: on standing peds (now > 49) it intercepts
        // non-vital killing blows into bleed-out; on downed peds (now <= 49) weigh() ONLY prevents hand/foot
        // shots from killing while letting every vital/core/limb finishing shot kill cleanly with zero sponge.
        if (t.burn_start > 0.0 || now <= 0) {
            mortal::forbid(i);
        } else if (g_time >= t.next_may) {
            t.next_may = g_time + 0.25;
            const bool may = g_cfg.mortal_hits && g_cfg.fatal_cuts && g_cfg.dying && !settling &&
                             !vehicle_impacts::seated(h) && !t.is_spared;
            mortal::allow(i, may, is_bleeding(h), os::ticks_ms());
        }
        const bool mortal_blow = (t.burn_start <= 0.0) && mortal::take(i) && now > 0;
        if (mortal_blow) {
            if (g_cfg.log) {
                logf(VISE_LOG_INFO, "overkill: [%.2fs] non-vital killing blow intercepted -> bleed-out (bone=0x%08X, weapon=0x%08X, hp=%d->%d)",
                     g_time, i < mortal::kSlots ? mortal::slots[i].bone.load() : 0u,
                     i < mortal::kSlots ? mortal::slots[i].weapon.load() : 0u, t.health, now);
            }
            start_bleeding(h, "mortally hit");
        }
        int32_t drop = mortal_blow ? (std::max)(t.health, int32_t(1)) : (t.health - now);
        if (drop > 0) {
            t.is_spared = spared(h, partner, your_group);
            t.next_spared_at = g_time + 1.0;
        }
        const float prev_armour = t.armour;
        float cur_armour = prev_armour;
        if (now > 0 && (drop > 0 || prev_armour > 0.5f || g_time >= t.next_armour_check)) {
            t.next_armour_check = g_time + 1.0;
            const float a = g_inv.call<float>(vise::natives::PED::_GET_PED_TOTAL_ARMOUR, h);
            cur_armour = (std::isfinite(a) && a > 0.f) ? a : 0.f;
            t.armour = cur_armour;
            mortal::set_armored(i, cur_armour > 0.5f);
        } else if (t.burn_start > 0.0 && g_cfg.burn_seconds <= 0.5f && now > 0) {
            // User lowered burn_seconds to 0 mid-burn: restore real HP/ragdoll state cleanly.
            g_inv.invoke_void(vise::natives::PED::SET_PED_CAN_RAGDOLL, h, true);
            g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_MAX_HEALTH, h, t.max_health);
            const int32_t rest_hp = std::clamp(t.burn_from, int32_t(1), t.max_health);
            g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, h, rest_hp, vise::NativeHandle{}, false, false);
            t.burn_start = 0.0;
            t.burn_drop_at = 0.0;
            t.burn_slumped = false;
            t.burn_suffocate = false;
            t.burn_downed = false;
            t.burn_flee_sent = false;
            t.burn_was_running = false;
            t.burn_stuck_since = 0.0;
            t.burn_gag_at = 0.0;
            now = rest_hp;
            t.health = rest_hp;
            drop = 0;
        } else if (now <= 0) {
            t.armour = 0.f;
            cur_armour = 0.f;
            mortal::set_armored(i, false);
        }
        const bool had_armour = (prev_armour > 0.5f);
        const float armour_drop = (prev_armour > cur_armour) ? (prev_armour - cur_armour) : 0.0f;

        // Extended burning death duration: hold burning NPCs at a high HP buffer across
        // g_cfg.burn_seconds (up to GTA VI's 13 s native fire-task cap) without using
        // SET_ENTITY_INVINCIBLE, so NPCs keep their proper fire panic/flailing AI.
        if (g_cfg.burn_seconds > 0.5f && !settling && g_time - t.seen_at >= 3.0 && now > 0 &&
            !t.is_spared && (t.burn_start > 0.0 || drop > 0 || g_time >= t.next_fire_check)) {
            t.next_fire_check = g_time + 0.10;
            const bool on_fire = g_inv.call<bool>(vise::natives::FIRE::IS_ENTITY_ON_FIRE, h);
            const bool fire_dmg = !on_fire && drop > 0 &&
                g_inv.call<bool>(vise::natives::FIRE::_IS_ENTITY_BEING_DAMAGED_BY_FIRE, h);
            if (on_fire || fire_dmg || t.burn_start > 0.0) {
                const int32_t burn_buf = (std::max)(t.max_health, int32_t(200)) + 1300;
                mortal::forbid(i);
                if (t.burn_start <= 0.0) {
                    t.burn_start = g_time;
                    t.burn_from = now;
                    t.burn_last_hp = burn_buf;
                    t.burn_slumped = false;
                    t.burn_suffocate = false;
                    t.burn_flee_sent = false;
                    t.burn_gag_at = 0.0;
                    t.burn_flee_retry = 0.0;
                    t.burn_stuck_since = 0.0;
                    t.burn_was_running = false;
                    t.burn_origin = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, h, true);
                    t.burn_flee_anchor = t.burn_origin;
                    const bool in_veh = g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, h, false);
                    const bool already_down = (now <= 49) || g_inv.call<bool>(IS_PED_DYING, h) ||
                                              is_bleeding(h) || g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h);
                    t.burn_downed = already_down;
                    // Stagger burn duration across 65%-93% of burn_seconds (capped at 12.1s under GTA VI's ~12.5s
                    // native fire expiry) so burning crowds never hitch/re-ignite or drop dead in unison.
                    const double base_dur = static_cast<double>(g_cfg.burn_seconds);
                    if (already_down) {
                        // Already downed/maimed when ignited: stay on the ground (never spring up to sprint),
                        // and give enough Phase 1 time (~4-5.5s) before slump (3.6s left) -> suffocation (2.7s left).
                        t.burn_style = 2;
                        t.burn_dur = (std::min)(base_dur * (0.58 + g_rng.next() * 0.14), 9.2);
                        t.burn_drop_at = 0.0;
                        // Clear any leftover gunshot moan so the fire scream starts immediately on ignition.
                        g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, false);
                        g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_SPEECH, h, int32_t(0));
                        g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH, h, int32_t(0));
                    } else {
                        // 3-way burn behavior variety driven by fire_runner_chance (default 85% frantic runner,
                        // splitting remainder between early ground-collapse and standing flail).
                        const float runner_p = std::clamp(g_cfg.fire_runner_chance * 0.01f, 0.f, 1.f);
                        const float early_p  = runner_p + (1.0f - runner_p) * 0.55f;
                        const float roll = g_rng.next();
                        t.burn_style = (roll < runner_p) ? 1 : (roll < early_p) ? 2 : 0;
                        t.burn_dur = (t.burn_style == 2)
                                   ? (std::min)(base_dur * (0.54 + g_rng.next() * 0.16), 8.8)
                                   : (std::min)(base_dur * (0.72 + g_rng.next() * 0.21), 12.1);
                        // Runners never get artificially dropped mid-sprint — they sprint frantically until
                        // burn_slumped (3.6s left) finally collapses them limp for suffocation.
                        t.burn_drop_at = (t.burn_style == 2) ? (g_time + 1.8 + g_rng.next() * 1.4) : 0.0;
                        if (t.burn_style == 1) t.burn_flee_retry = g_time + 0.45;
                    }
                    // Snap on-foot ambient scenario peds (e.g. selfie tourists) out of scripted scenario locks
                    // so GTA VI's native fire-panic/flailing AI takes over instead of staying frozen in place.
                    if (!in_veh && g_inv.call<bool>(vise::natives::PED::IS_PED_USING_ANY_SCENARIO, h)) {
                        g_inv.invoke_void(vise::natives::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, h, false);
                        g_inv.invoke_void(vise::natives::TASK::CLEAR_PED_TASKS_IMMEDIATELY, h);
                    }
                    bool seeking_water = false;
                    float water_err_deg = 0.0f;
                    if (!in_veh && t.burn_style == 1 && !already_down) {
                        vise::Vec3 water_pt{};
                        if (find_nearby_water(t.burn_origin, water_pt)) {
                            const float base_ang = std::atan2(water_pt.y - t.burn_origin.y, water_pt.x - t.burn_origin.x);
                            const float err = (g_rng.next() * 2.0f - 1.0f) * 0.384f;
                            t.burn_flee_anchor = {
                                t.burn_origin.x - std::cos(base_ang + err) * 18.0f,
                                t.burn_origin.y - std::sin(base_ang + err) * 18.0f,
                                t.burn_origin.z
                            };
                            seeking_water = true;
                            water_err_deg = err * 57.29578f;
                        }
                    }
                    if (!in_veh && already_down) {
                        drop_limp(h, 3500);
                    } else if (!in_veh && t.burn_style == 1 && !g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h)) {
                        g_inv.invoke_void(vise::natives::PED::SET_PED_CAN_RAGDOLL, h, false);
                        g_inv.invoke_void(vise::natives::TASK::TASK_FLEE_COORD, h, t.burn_flee_anchor, int32_t(3), uint64_t(0));
                        t.burn_flee_sent = true;
                    }
                    if (g_cfg.log) {
                        const char* st = already_down ? "downed-burn"
                                       : (t.burn_style == 1) ? "runner"
                                       : (t.burn_style == 2) ? "early-drop" : "flail";
                        if (seeking_water) {
                            logf(VISE_LOG_INFO, "overkill: [%.2fs] ped ignited (style=%s, dur=%.1fs, seeking water, err=%.0f deg)",
                                 g_time, st, t.burn_dur, water_err_deg);
                        } else {
                            logf(VISE_LOG_INFO, "overkill: [%.2fs] ped ignited (style=%s, dur=%.1fs)", g_time, st, t.burn_dur);
                        }
                    }
                    g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_MAX_HEALTH, h, burn_buf);
                    g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, h, burn_buf, vise::NativeHandle{}, false, false);
                    now = burn_buf;
                    t.health = burn_buf;
                    drop = 0;
                } else {
                    const double eff_dur = (t.burn_dur > 0.5) ? t.burn_dur : static_cast<double>(g_cfg.burn_seconds);
                    const double bt = (g_time - t.burn_start) / eff_dur;
                    const bool in_veh = g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, h, false);
                    bool in_real_water = false;
                    if (g_inv.call<bool>(vise::natives::ENTITY::IS_ENTITY_IN_WATER, h) &&
                        g_inv.call<float>(vise::natives::ENTITY::GET_ENTITY_SUBMERGED_LEVEL, h) >= 0.28f) {
                        const auto bpos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, h, true);
                        const float wdx = bpos.x - t.burn_origin.x, wdy = bpos.y - t.burn_origin.y;
                        in_real_water = (wdx * wdx + wdy * wdy >= 3.5f * 3.5f) ||
                                        (g_inv.call<float>(vise::natives::ENTITY::GET_ENTITY_SUBMERGED_LEVEL, h) >= 0.55f);
                    }
                    if (in_real_water) {
                        g_inv.invoke_void(vise::natives::FIRE::STOP_ENTITY_FIRE, h);
                        g_inv.invoke_void(vise::natives::PED::SET_PED_CAN_RAGDOLL, h, true);
                        g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, false);
                        clear_suffering_mood(h);
                        g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_MAX_HEALTH, h, t.max_health);
                        const int32_t lo_hp = (std::min)(int32_t(35), t.max_health);
                        const int32_t surv_hp = std::clamp(
                            t.burn_from - int32_t((g_time - t.burn_start) * 6.0), lo_hp, t.max_health);
                        g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, h, surv_hp, vise::NativeHandle{}, false, false);
                        t.burn_start = 0.0;
                        t.burn_drop_at = 0.0;
                        t.burn_slumped = false;
                        t.burn_suffocate = false;
                        t.burn_downed = false;
                        t.burn_flee_sent = false;
                        t.burn_was_running = false;
                        t.burn_stuck_since = 0.0;
                        t.burn_gag_at = 0.0;
                        now = surv_hp;
                        t.health = surv_hp;
                        drop = 0;
                        if (g_cfg.log) {
                            logf(VISE_LOG_INFO, "overkill: [%.2fs] burning ped reached water and extinguished (hp=%d)",
                                 g_time, surv_hp);
                        }
                    } else if (bt >= 1.0) {
                        // Keep slumped while waiting up to 1.8s for any active suffocation/scream clip to finish naturally.
                        if (!in_veh && !g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h)) {
                            drop_limp(h, 2500);
                        }
                        const bool still_speaking = g_inv.call<bool>(vise::natives::AUDIO::IS_ANY_SPEECH_PLAYING, h) ||
                                                    g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, h) != 0;
                        if (!still_speaking || g_time >= t.burn_start + eff_dur + 1.8) {
                            if (t.burn_suffocate) {
                                g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, false);
                                clear_suffering_mood(h);
                            }
                            if (t.burn_style == 1) {
                                g_inv.invoke_void(vise::natives::PED::SET_PED_CAN_RAGDOLL, h, true);
                            }
                            kill_now(h);
                            now = 0;
                            drop = t.health;
                            t.burn_start = 0.0;
                            t.burn_drop_at = 0.0;
                            t.burn_slumped = false;
                            t.burn_suffocate = false;
                            t.burn_downed = false;
                            t.burn_flee_sent = false;
                            t.burn_was_running = false;
                            t.burn_stuck_since = 0.0;
                            t.burn_gag_at = 0.0;
                        }
                    } else {
                        if (!t.burn_slumped && !t.burn_suffocate && !on_fire && (g_time - t.burn_start) < 11.5) {
                            g_inv.invoke_void(vise::natives::FIRE::START_ENTITY_FIRE, h);
                        }
                        if ((t.burn_slumped || t.burn_suffocate || t.burn_downed) && !in_veh &&
                            !g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h)) {
                            // Keep slumping / suffocating / already-downed burn victims limp so CTaskOnFire never reanimates them.
                            drop_limp(h, 3000);
                        }
                        const double rem_s = eff_dur - (g_time - t.burn_start);
                        // Phase 2a (~3.6s left): block NEW full-lung fire screams without chopping an
                        // already-playing scream mid-syllable, and slump the body limp first.
                        if (g_cfg.suffering_overhaul && !g_cfg.pain_audition && !t.burn_slumped && rem_s <= 3.6) {
                            t.burn_slumped = true;
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, true);
                            set_suffering_mood(h, 3);
                            if (t.burn_style == 1) {
                                g_inv.invoke_void(vise::natives::PED::SET_PED_CAN_RAGDOLL, h, true);
                            }
                            if (!in_veh) {
                                g_inv.invoke_void(vise::natives::TASK::CLEAR_PED_TASKS_IMMEDIATELY, h);
                                drop_limp(h, 4000);
                            }
                        }
                        // Phase 2b (~2.7s left): wait for any in-flight fire scream to finish naturally
                        // (up to rem_s <= 1.6s), then trigger seared-airway suffocation and immediately
                        // re-lock STOP_PED_SPEAKING(true) on the same tick so CTaskOnFire cannot sneak a
                        // new 0xB97176F0 scream in 50ms later and overwrite/chop it.
                        const uint32_t cur_burn_ctx = (t.burn_slumped && !t.burn_suffocate)
                            ? g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, h)
                            : 0u;
                        const bool burn_scream_playing = (cur_burn_ctx == 0xB97176F0u);
                        if (g_cfg.suffering_overhaul && !g_cfg.pain_audition && !t.burn_suffocate &&
                            rem_s <= 2.7 && (!burn_scream_playing || rem_s <= 1.6)) {
                            t.burn_suffocate = true;
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, false);
                            static constexpr uint32_t kBurnSuffocate[] = { 0x663765A1u, 0x3C21D384u, 0xDD462A9Du };
                            const int start_k = (g_rng.next() < 0.60f) ? 0 : 1;
                            uint32_t played = 0;
                            for (int k = 0; k < 3; ++k) {
                                const uint32_t sh = kBurnSuffocate[(start_k + k) % 3];
                                if (play_ambient_speech_hash(h, sh, true, false)) { played = sh; break; }
                            }
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, true);
                            t.burn_gag_at = g_time;
                            if (g_cfg.log) {
                                logf(VISE_LOG_INFO, "overkill: [%.2fs] burn suffocation (hash=0x%08X, rem=%.1fs)",
                                     g_time, played, rem_s);
                            }
                        } else if (t.burn_slumped) {
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, true);
                        }
                        if (t.burn_style == 1 && !t.burn_slumped && !t.burn_suffocate && !in_veh &&
                            t.burn_flee_retry > 0.0 && g_time >= t.burn_flee_retry) {
                            t.burn_flee_retry = 0.0;
                            // One follow-up sprint call if CTaskOnFire swallowed the initial sprint on ignition.
                            if (!g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h)) {
                                const float spd = g_inv.call<float>(vise::natives::ENTITY::GET_ENTITY_SPEED, h);
                                if (std::isfinite(spd) && spd < 1.5f) {
                                    g_inv.invoke_void(vise::natives::PED::SET_PED_CAN_RAGDOLL, h, false);
                                    g_inv.invoke_void(vise::natives::TASK::TASK_FLEE_COORD, h, t.burn_flee_anchor, int32_t(3), uint64_t(0));
                                }
                            }
                        }
                        if (t.burn_style == 1 && !t.burn_slumped && !t.burn_suffocate && !in_veh) {
                            if (!g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h)) {
                                const float spd = g_inv.call<float>(vise::natives::ENTITY::GET_ENTITY_SPEED, h);
                                if (std::isfinite(spd) && spd >= 2.2f) {
                                    t.burn_was_running = true;
                                    t.burn_stuck_since = 0.0;
                                } else if (t.burn_was_running && std::isfinite(spd) && spd < 0.45f) {
                                    if (t.burn_stuck_since <= 0.0) t.burn_stuck_since = g_time;
                                    if (g_time - t.burn_stuck_since >= 1.5) {
                                        t.burn_slumped = true;
                                        t.burn_stuck_since = 0.0;
                                        g_inv.invoke_void(vise::natives::PED::SET_PED_CAN_RAGDOLL, h, true);
                                        g_inv.invoke_void(vise::natives::TASK::CLEAR_PED_TASKS_IMMEDIATELY, h);
                                        drop_limp(h, 3500);
                                        t.burn_dur = (std::min)(t.burn_dur, (g_time - t.burn_start) + 3.4);
                                        if (g_cfg.log) {
                                            logf(VISE_LOG_INFO, "overkill: [%.2fs] fire runner stuck against obstacle -> early collapse", g_time);
                                        }
                                    }
                                } else {
                                    t.burn_stuck_since = 0.0;
                                }
                            }
                        }
                        if (t.burn_drop_at > 0.0 && g_time >= t.burn_drop_at) {
                            t.burn_drop_at = 0.0;
                            if (!g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, h, false) &&
                                !g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h)) {
                                drop_limp(h, 2800);
                            }
                        }
                        const bool hit_by_car = g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE, h);
                        const int32_t frame_dmg = (t.burn_last_hp > now) ? (t.burn_last_hp - now) : 0;
                        t.burn_last_hp = now;
                        if (hit_by_car || frame_dmg >= 10) {
                            // Real weapon / vehicle hit on a burning ped: deduct from real HP without
                            // per-frame SET_ENTITY_HEALTH writes (eliminates burn animation flickering/jolts).
                            if (t.burn_style == 1) {
                                g_inv.invoke_void(vise::natives::PED::SET_PED_CAN_RAGDOLL, h, true);
                            }
                            t.burn_from -= (std::max)(frame_dmg, int32_t(1));
                            if (t.burn_from <= 0) {
                                if (t.burn_suffocate) {
                                    g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, false);
                                    clear_suffering_mood(h);
                                }
                                kill_now(h);
                                now = 0;
                                drop = (std::max)(frame_dmg, int32_t(1));
                                t.burn_start = 0.0;
                                t.burn_drop_at = 0.0;
                                t.burn_slumped = false;
                                t.burn_suffocate = false;
                                t.burn_downed = false;
                                t.burn_flee_sent = false;
                                t.burn_was_running = false;
                                t.burn_stuck_since = 0.0;
                                t.burn_gag_at = 0.0;
                            } else {
                                t.health = now;
                                drop = frame_dmg; // let gunshot blood / limb dismemberment process normally
                            }
                        } else {
                            // Small fire tick: never rewrite health every frame (1500 HP cushion easily lasts 12s).
                            t.health = now;
                            drop = 0;
                        }
                    }
                }
            }
        } else if (t.burn_start > 0.0 && g_cfg.burn_seconds <= 0.5f && now > 0) {
            // User lowered burn_seconds to 0 mid-burn: restore real HP/ragdoll state cleanly.
            g_inv.invoke_void(vise::natives::PED::SET_PED_CAN_RAGDOLL, h, true);
            g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_MAX_HEALTH, h, t.max_health);
            const int32_t rest_hp = std::clamp(t.burn_from, int32_t(1), t.max_health);
            g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, h, rest_hp, vise::NativeHandle{}, false, false);
            t.burn_start = 0.0;
            t.burn_drop_at = 0.0;
            t.burn_slumped = false;
            t.burn_suffocate = false;
            t.burn_downed = false;
            t.burn_flee_sent = false;
            t.burn_was_running = false;
            t.burn_stuck_since = 0.0;
            t.burn_gag_at = 0.0;
            now = rest_hp;
            t.health = rest_hp;
            drop = 0;
        } else if (now <= 0) {
            if (t.burn_suffocate) {
                g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, false);
                clear_suffering_mood(h);
                t.burn_suffocate = false;
                t.burn_gag_at = 0.0;
            }
            t.burn_start = 0.0;
        }

        const bool just_died = t.health > 0 && now <= 0;
        if (just_died) {
            mortal::forbid(i);
            if (i < mortal::kSlots && mortal::slots[i].judged.exchange(0) && g_cfg.log) {
                logf(VISE_LOG_INFO, "overkill: [%.2fs] killed outright (bone=0x%08X, weapon=0x%08X)",
                     g_time, mortal::slots[i].bone.load(), mortal::slots[i].weapon.load());
            }
            if (t.down_suffering) {
                g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, false);
                t.down_suffering = false;
                t.down_stage1_pending = false;
            }
            uint32_t kb = 0;
            const BonePart* kp = hit_part(h, kb);
            slowmo::on_kill(h, player, is_bleeding(h), (t.cut & 1) || (kp && kp->limb == 0));
            t.dead_at = g_time;
            t.corpse_ready = false;
            // Dampen pre-death partial wounds so follow-through rounds as a ped drops don't immediately
            // melt limbs off the fresh corpse (corpse_impact already waits 0.45 s after dead_at,
            // so we don't set hold_until here or it would swallow the killing blow on this frame).
            for (float& d : t.limb_dmg) d *= 0.25f;
            for (uint8_t& c : t.chain_hits) c = 0;
            if (g_cfg.keep_corpses && !settling && g_time - t.seen_at >= 3.0 && !spared(h, partner, your_group))
                corpses::claim(h);
        }
        if (now > 0) t.dead_at = 0;
        t.health = now;
        // Walking wounded limp expiry / cleanup on toggle off (never touch downed/bleeding peds or min injury level).
        if (t.limp_until > 0.0) {
            if (now <= 49 || is_bleeding(h)) {
                g_inv.invoke_void(SET_PED_MOVE_RATE_OVERRIDE, h, 1.0f);
                t.limp_until = 0.0;
            } else if (!g_cfg.walking_wounded || g_time >= t.limp_until) {
                g_inv.invoke_void(FAKE_SET_PED_LOCO_INJURED, h, false, 0.0f);
                g_inv.invoke_void(SET_PED_MOVE_RATE_OVERRIDE, h, 1.0f);
                t.limp_until = 0.0;
            }
        }
        if (t.leg_unstable) {
            if (now <= 49 || is_bleeding(h) || (t.cut & kLegMask)) {
                t.leg_unstable = false;
                t.leg_weight_since = 0.0;
            } else if (g_time >= t.next_leg_snap_at &&
                       !g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, h, false) &&
                       !g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h) &&
                       !g_inv.call<bool>(IS_PED_DYING, h)) {
                const float spd = g_inv.call<float>(vise::natives::ENTITY::GET_ENTITY_SPEED, h);
                if (std::isfinite(spd) && spd >= 0.35f) {
                    if (t.leg_weight_since <= 0.0) t.leg_weight_since = g_time;
                    if (g_time - t.leg_weight_since >= 0.45) {
                        ++t.leg_snap_count;
                        t.leg_weight_since = 0.0;
                        drop_limp(h, 1500);
                        if (!g_inv.call<bool>(vise::natives::AUDIO::IS_ANY_SPEECH_PLAYING, h)) {
                            play_ambient_speech_hash(h, 0xBCF84976u, true, false);
                        }
                        const uint32_t leg_bone =
                            (t.mangled & (1ull << game::LThighPartial)) ? joaat32("SKEL_L_Thigh") :
                            (t.mangled & (1ull << game::RThighPartial)) ? joaat32("SKEL_R_Thigh") :
                            (t.mangled & (1ull << game::LCalfPartial))  ? joaat32("SKEL_L_Calf")  :
                                                                          joaat32("SKEL_R_Calf");
                        const float bi = effective_blood();
                        if (g_cfg.blood_pools && bi > 0.01f) {
                            trigger_bleeding_wound_vfx(h, leg_bone, 0.f, 0.f, std::clamp(0.70f * bi, 0.25f, 1.35f));
                        }
                        const bool stay_down = (t.leg_snap_count >= 2 && g_cfg.dying && g_cfg.fatal_cuts);
                        if (g_cfg.log) {
                            logf(VISE_LOG_INFO, "overkill: [%.2fs] mangled leg gave way (attempt #%u, spd=%.2f m/s%s)",
                                 g_time, unsigned(t.leg_snap_count), spd, stay_down ? ", down writhing" : "");
                        }
                        if (stay_down) {
                            t.leg_unstable = false;
                            start_bleeding(h, "shattered leg gave way", true, true, false, false, false, leg_bone);
                            t.health = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, h);
                        } else {
                            t.next_leg_snap_at = g_time + 2.8 + g_rng.next() * 1.4;
                        }
                    }
                } else {
                    t.leg_weight_since = 0.0;
                }
            }
        }
        // Muzzle awareness: a conscious downed/bleeding NPC notices you aiming a firearm directly at them (<8m).
        if (muzzle_ray_valid && now > 10 && t.burn_start <= 0.0 && g_time >= t.muzzle_cd_until &&
            (t.down_suffering || is_bleeding(h)) && g_inv.call<bool>(IS_PED_DYING, h)) {
            vise::Vec3 hpos{}, cpos{}, ppos{};
            const bool got_h = bone_position(h, joaat32("SKEL_Head"), hpos);
            const bool got_c = bone_position(h, joaat32("SKEL_Spine3"), cpos);
            const bool got_p = bone_position(h, joaat32("SKEL_Pelvis"), ppos);
            auto on_ray = [&](const vise::Vec3& pt) {
                const float rx = pt.x - muzzle_p.x, ry = pt.y - muzzle_p.y, rz = pt.z - muzzle_p.z;
                const float proj = rx * muzzle_f.x + ry * muzzle_f.y + rz * muzzle_f.z;
                if (proj < 0.5f || proj > 9.5f) return false;
                const float px = rx - muzzle_f.x * proj, py = ry - muzzle_f.y * proj, pz = rz - muzzle_f.z * proj;
                return (px * px + py * py + pz * pz) <= 0.70f * 0.70f;
            };
            const bool aimed = (got_h && on_ray(hpos)) || (got_c && on_ray(cpos)) || (got_p && on_ray(ppos));
            if (aimed) {
                if (t.muzzle_aim_since <= 0.0) t.muzzle_aim_since = g_time;
                if (g_time - t.muzzle_aim_since >= 0.25) {
                    t.muzzle_aim_since = 0.0;
                    t.muzzle_cd_until = g_time + 8.0;
                    set_suffering_mood(h, 1); // terror facial mood
                    const bool speaking = g_inv.call<bool>(vise::natives::AUDIO::IS_ANY_SPEECH_PLAYING, h) ||
                                          g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, h) != 0;
                    if (!speaking) {
                        g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, false);
                        const uint32_t mhash = (g_rng.next() < 0.60f) ? joaat32("SCREAM_TERROR") : 0x826E153Au;
                        play_ambient_speech_hash(h, mhash, true, false);
                        t.down_was_speaking = true;
                        t.down_gag_after = g_time + 0.30;
                        t.next_down_scream = (std::max)(t.next_down_scream, g_time + 4.0);
                        if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: [%.2fs] muzzle-aware reaction (hash=0x%08X)", g_time, mhash);
                    }
                }
            } else {
                t.muzzle_aim_since = 0.0;
            }
        } else {
            t.muzzle_aim_since = 0.0;
        }
        // Delayed blunt head-trauma blood: wait until the victim has landed AND their ragdoll has
        // stopped sliding, then pool directly under their settled SKEL_Head bone.
        if (t.head_blood_pending) {
            const double age = g_time - t.head_blood_at;
            if (age > 3.0) {
                t.head_blood_pending = false; // stayed standing or never settled; don't drop a phantom puddle
            } else if (age >= 0.55) {
                const float height = g_inv.call<float>(vise::natives::ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND, h);
                const auto vel = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_VELOCITY, h, int32_t(0));
                const float spd2 = vel.x * vel.x + vel.y * vel.y + vel.z * vel.z;
                if (std::isfinite(height) && height < 0.65f && spd2 < 0.35f * 0.35f) {
                    t.head_blood_pending = false;
                    if (g_cfg.blood_pools && effective_blood() > 0.01f) {
                        const auto ped_at = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, h, true);
                        vise::Vec3 hpos = ped_at;
                        bone_position(h, joaat32("SKEL_Head"), hpos);
                        const vise::Vec3 fl = floor_at_ped(h, hpos);
                        add_blood_pool_safe(fl);
                        const float a = g_rng.next() * 6.2831853f;
                        add_blood_pool_safe({fl.x + std::cos(a) * 0.16f, fl.y + std::sin(a) * 0.16f, fl.z});
                    }
                }
            }
        }
        // Zero-guesswork speech hash spy on any injured, burning, or dying/killed ped (logs both context & last-played).
        if (g_cfg.log && (drop > 0 || t.burn_start > 0 || (now > 0 && now <= 49))) {
            const uint32_t sp = g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_LAST_PLAYED_SPEECH_FOR_PED, h);
            const uint32_t ctx = g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, h);
            const uint32_t key = ctx ? ctx : sp;
            if (key != 0 && key != t.last_speech) {
                t.last_speech = key;
                logf(VISE_LOG_INFO, "overkill: [%.2fs] injured ped speech ctx=0x%08X last=0x%08X (hp=%d/%d, dying=%d, burn=%d)",
                     g_time, ctx, sp, now, t.max_health, g_inv.call<bool>(IS_PED_DYING, h) ? 1 : 0, t.burn_start > 0 ? 1 : 0);
            }
        }
        // Non-dismembered downed/bleeding-out suffering audio (IS_PED_DYING == 1 from gunfire/blades/etc.).
        // Leaves standing combat, burning screams, and recent fistfight knockouts 100% vanilla.
        if (g_cfg.suffering_overhaul && !g_cfg.pain_audition && !settling && g_time - t.seen_at >= 3.0) {
            const bool eligible_down = now > 0 && now <= 49 && t.burn_start <= 0.0 &&
                                       (g_time - t.last_melee_at > 2.5) && !is_bleeding(h) &&
                                       g_inv.call<bool>(IS_PED_DYING, h);
            if (eligible_down) {
                if (!t.down_suffering && !spared(h, partner, your_group)) {
                    t.down_suffering = true;
                    t.down_since = g_time;
                    t.down_from = std::clamp(now, int32_t(20), int32_t(48));
                    t.down_last_hp = now;
                    // Guarantee a realistic conscious writhing window before GTA VI's native bleedout KO (~11s stock).
                    g_inv.invoke_void(SET_PED_BLEEDOUT_TIME, h, (std::max)(g_cfg.bleed_seconds, 20.f));
                    const bool speaking = g_inv.call<bool>(vise::natives::AUDIO::IS_ANY_SPEECH_PLAYING, h) ||
                                          g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, h) != 0;
                    if (speaking) {
                        g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_SPEECH, h, int32_t(0));
                        g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH, h, int32_t(0));
                        t.down_stage1_pending = true;
                        t.next_down_scream = g_time + 0.04;
                        t.down_gag_after = g_time + 0.30;
                    } else {
                        play_suffering_scream(h, 1, false, false, true, t.chest_trauma, t.gut_trauma, "downed-shock");
                        t.down_was_speaking = true;
                        t.down_gag_after = g_time + 0.30;
                        t.next_down_scream = g_time + 3.5 + g_rng.next() * 2.0;
                    }
                }
                if (t.down_suffering) {
                    const double age = g_time - t.down_since;
                    const double down_dur = (std::max)(static_cast<double>(g_cfg.bleed_seconds), 20.0);
                    // Pace non-dismembered downed HP over down_dur against GTA VI's ~4 HP/s drain, then
                    // release at down_dur so GTA VI's natural unconscious transition (honor-safe) finishes on its own.
                    if (age < down_dur) {
                        if (t.down_last_hp > 0 && (now <= t.down_last_hp - 3 || drop >= 3)) {
                            const double rem = (std::max)(1.0 - age / down_dur, 0.05);
                            t.down_from = (std::min)(t.down_from, (std::max)(int32_t(2), int32_t(now / rem)));
                            t.down_last_hp = now;
                        } else if (drop <= 1) {
                            const int32_t target_hp = (std::max)(int32_t(2), int32_t(t.down_from * (1.0 - age / down_dur)));
                            if (now < target_hp && (t.down_last_hp <= 0 || target_hp <= t.down_last_hp)) {
                                g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, h, target_hp, vise::NativeHandle{}, false, false);
                                now = target_hp;
                                t.health = target_hp;
                            }
                            t.down_last_hp = now;
                        }
                    } else {
                        t.down_last_hp = now;
                    }
                    const float energy = t.down_motion.update(h);
                    const bool limp = (age >= 4.0) && (energy < 0.35f);
                    const bool terminal = (now <= 22) || (age >= 12.0) || limp;
                    const bool early = age < 6.0 && !limp;
                    const uint32_t cur_ctx = g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, h);
                    bool speaking = (cur_ctx != 0) || g_inv.call<bool>(vise::natives::AUDIO::IS_ANY_SPEECH_PLAYING, h);
                    // Fire Stage 4 death cry in their final ~1.5-2s (hp <= 3) while still alive so hp=0 doesn't swallow it.
                    if (!t.down_stage4_fired && now <= 3 && (!speaking || now <= 1)) {
                        t.down_stage4_fired = true;
                        g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, false);
                        if (speaking) {
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_SPEECH, h, int32_t(0));
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH, h, int32_t(0));
                        }
                        play_suffering_scream(h, 4, false, false, false, t.chest_trauma, t.gut_trauma, "downed-death", energy);
                        t.down_was_speaking = true;
                        t.down_prev_ctx = g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, h);
                    } else if (!t.down_stage4_fired) {
                        const bool newly_started = (cur_ctx != 0 && cur_ctx != t.down_prev_ctx);
                        // Kill non-pain casual/pleading lines immediately, and block NEW loud screams once in Stage 3
                        // (never chopping a Stage 2 scream that was already mid-playback when terminal flipped true).
                        if (!t.down_stage1_pending && cur_ctx != 0 &&
                            (!is_allowed_suffering_ctx(cur_ctx) || (terminal && newly_started && is_loud_suffering_ctx(cur_ctx)))) {
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_SPEECH, h, int32_t(0));
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH, h, int32_t(0));
                            speaking = false;
                            t.down_prev_ctx = 0;
                            // Wait 2 frames (0.06s) for RAGE's audio channel to clear without starving our Stage 3 timer.
                            t.next_down_scream = (std::max)(t.next_down_scream, g_time + 0.06);
                        } else {
                            t.down_prev_ctx = cur_ctx;
                        }
                        // Enforce real breathing-room silence AFTER any clip finishes (ours or vanilla).
                        if (!t.down_stage1_pending && t.down_was_speaking && !speaking) {
                            const double gap = terminal ? (6.0 + g_rng.next() * 3.5)
                                             : early    ? (3.5 + g_rng.next() * 2.0)
                                                        : (4.5 + g_rng.next() * 2.5);
                            t.next_down_scream = (std::max)(t.next_down_scream, g_time + gap);
                        }
                        t.down_was_speaking = speaking;
                        if (g_time >= t.next_down_scream) {
                            if (t.down_stage1_pending) {
                                t.down_stage1_pending = false;
                                play_suffering_scream(h, 1, false, false, true, t.chest_trauma, t.gut_trauma, "downed-shock", energy);
                                t.down_was_speaking = true;
                                t.down_gag_after = g_time + 0.30;
                                t.next_down_scream = g_time + 3.5 + g_rng.next() * 2.0;
                            } else if (!speaking) {
                                play_suffering_scream(h, terminal ? 3 : 2, false, false, early, t.chest_trauma, t.gut_trauma,
                                                      terminal ? (limp ? "downed-limp" : "downed-terminal") : "downed-agony", energy);
                                t.down_was_speaking = true;
                                t.down_gag_after = g_time + 0.30;
                                t.next_down_scream = g_time + (terminal ? (6.0 + g_rng.next() * 3.5) : (4.5 + g_rng.next() * 2.5));
                            }
                        } else if (g_time >= t.down_gag_after) {
                            // Re-gag immediately after the 0.30s start grace (blocks new dialogue without cutting active clip).
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, true);
                        }
                    }
                }
            } else if (t.down_suffering) {
                g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, false);
                clear_suffering_mood(h);
                t.down_suffering = false;
                t.down_stage1_pending = false;
                t.down_stage4_fired = false;
                t.down_was_speaking = false;
                t.down_prev_ctx = 0;
                t.down_motion.reset();
            }
        } else if (t.down_suffering) {
            g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, false);
            clear_suffering_mood(h);
            t.down_suffering = false;
            t.down_stage1_pending = false;
            t.down_stage4_fired = false;
            t.down_was_speaking = false;
            t.down_prev_ctx = 0;
            t.down_motion.reset();
        }
        if ((t.cut & game::burst_mask) == game::burst_mask) continue;
        if (t.max_health <= 0) t.max_health = (std::max)(now, 1);

        // A corpse loses no health, so a hit on it shows via either our bullet-impact bone match,
        // our player-vehicle contact check (since the engine stops firing vehicle damage flags on dead peds),
        // or engine ped/vehicle damage flags.
        bool corpse = false;
        bool corpse_veh_crush = false;
        bool corpse_world_slam = false;
        vise::NativeHandle corpse_crush_veh{};
        float corpse_crush_mph = 0.f;
        float corpse_crush_weight = 0.f;
        const bool corpse_impact = (i == corpse_hit_slot && corpse_hit_part != nullptr);
        if (corpse_impact) {
            corpse = (now <= 0);
            if (corpse_melee_hit && !corpse) {
                t.last_melee_at = g_time;
                if (drop <= 0) drop = (std::max)(int32_t(30), int32_t(t.max_health * 0.30f));
            }
        } else if (drop <= 0) {
            if (now > 0) {
                if (armour_drop >= 1.0f && !t.is_spared && !settling) {
                    const bool in_veh = g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, h, false);
                    const bool rag = g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h);
                    if (!in_veh && !rag && !g_inv.call<bool>(IS_PED_DYING, h)) {
                        if (armour_drop >= 25.f) {
                            drop_limp(h, 650);
                        } else if (g_time - t.last_flinch_at >= 0.35) {
                            vise::Vec3 fpos{};
                            if (!bone_position(h, joaat32("SKEL_Spine2"), fpos)) {
                                fpos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, h, true);
                            }
                            g_inv.invoke_void(TRIGGER_PED_FLINCH_AT_COORD, h, fpos, int32_t(0));
                            t.last_flinch_at = g_time;
                        }
                    }
                    if (g_cfg.log) {
                        logf(VISE_LOG_INFO, "overkill: [%.2fs] tactical vest absorbed %.0f dmg (armour %.0f->%.0f%s)",
                             g_time, armour_drop, prev_armour, cur_armour, cur_armour <= 0.5f ? ", VEST BROKEN" : "");
                    }
                }
                continue;
            }
            // Fast-flying dead ragdolls slamming into a wall/pole/pavement (e.g. 0.3 s after a 50 mph
            // car hit or explosion launch) bypass the 0.5 s corpse_ready gate so wall slams never miss.
            if (g_cfg.world_impact_damage &&
                vehicle_impacts::event_for(i) == vehicle_impacts::Event::World &&
                vehicle_impacts::impact_for(i) >= 8.0f) {
                corpse_world_slam = true;
                corpse = true;
            } else {
                if (t.dead_at <= 0 || g_time - t.dead_at < .5) continue;
                if (!t.corpse_ready) { // forget what killed them: only later hits count
                    g_inv.invoke_void(vise::natives::ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY, h);
                    t.corpse_ready = true;
                    continue;
                }
                if (g_time < t.next_corpse_poll) continue;
                t.next_corpse_poll = g_time + 0.05; // 20 Hz resting corpse polling
                const bool flagged =
                    g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED, h) ||
                    g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE, h);
                if (!flagged) {
                    if (g_cfg.vehicle_crush_dismember &&
                        g_time - t.last_corpse_veh_at >= 1.10 &&
                        g_time - t.last_veh_cut_at >= 0.75) {
                        const auto cat = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, h, true);
                        const float cdx = cat.x - player_pos.x, cdy = cat.y - player_pos.y, cdz = cat.z - player_pos.z;
                        const float pd2 = cdx * cdx + cdy * cdy + cdz * cdz;
                        if (player_veh.valid() && player_veh_weight > 0.001f && player_veh_mph >= 3.0f &&
                            pd2 <= 7.0f * 7.0f &&
                            g_inv.call<bool>(vise::natives::ENTITY::IS_ENTITY_TOUCHING_ENTITY, h, player_veh)) {
                            corpse_veh_crush = true;
                            corpse_crush_veh = player_veh;
                            corpse_crush_mph = player_veh_mph;
                            corpse_crush_weight = player_veh_weight;
                            t.last_corpse_veh_at = g_time;
                        } else if (g_time >= t.next_traffic_poll && pd2 <= 45.0f * 45.0f) {
                            t.next_traffic_poll = g_time + 0.10; // 10 Hz AI traffic spatial query
                            const auto cv = g_inv.call<vise::NativeHandle>(
                                vise::natives::VEHICLE::GET_CLOSEST_VEHICLE, cat, 4.5f, uint64_t(0), int32_t(71));
                            if (cv.valid() && !(player_veh.valid() && cv.lo == player_veh.lo && cv.hi == player_veh.hi)) {
                                const float cspd = g_inv.call<float>(vise::natives::ENTITY::GET_ENTITY_SPEED, cv);
                                const float cmph = std::isfinite(cspd) ? (cspd * 2.23694f) : 0.f;
                                if (cmph >= 4.0f) {
                                    const auto vcls = g_inv.try_call<int32_t>(vise::natives::VEHICLE::GET_VEHICLE_CLASS, cv);
                                    const float cwt = vcls ? vehicle_crush_weight_from_class(*vcls) : 0.f;
                                    if (cwt > 0.001f &&
                                        g_inv.call<bool>(vise::natives::ENTITY::IS_ENTITY_TOUCHING_ENTITY, h, cv)) {
                                        corpse_veh_crush = true;
                                        corpse_crush_veh = cv;
                                        corpse_crush_mph = cmph;
                                        corpse_crush_weight = cwt;
                                        t.last_corpse_veh_at = g_time;
                                    }
                                }
                            }
                        }
                    }
                    if (!corpse_veh_crush) continue;
                }
                corpse = true;
            }
        }
        const auto at = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, h, true);
        const float pdx = at.x - player_pos.x, pdy = at.y - player_pos.y, pdz = at.z - player_pos.z;
        const bool near_player_car = player_in_veh && (pdx * pdx + pdy * pdy + pdz * pdz <= 3.6f * 3.6f);
        const bool under_player_car = !corpse && near_player_car &&
            (g_time - t.last_veh_at <= 5.0 || g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h));
        if (!corpse && drop < kSmallestHit * t.max_health && !g_cfg.melee_training &&
            !under_player_car &&
            !g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE, h)) {
            // too small to matter: forget who did it, so an old hit can't vouch for a later health change
            // (vehicle damage & under-car wheel crushing exempt so 1-7 HP crush ticks still accumulate)
            g_inv.invoke_void(vise::natives::ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY, h);
            continue;
        }
        if (g_time < t.hold_until) continue; // a bite cut it just now: not cut twice
        if (settling || g_time - t.seen_at < 3.0) continue; // just spawned or reloaded: health being set, not damage
        if (spared(h, partner, your_group)) {
            if (g_cfg.log && !corpse) logf(VISE_LOG_INFO, "overkill: %d of %d health off your partner, a companion or a story character -> spared", drop, t.max_health);
            g_inv.invoke_void(vise::natives::ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY, h);
            continue;
        }

        // find out what did it, and with what
        auto fire_api = vise::game::Fire(g_inv);
        const bool molotov_blast =
            fire_api.is_explosion_in_sphere(vise::game::ExplosionTag::Molotov, at, g_cfg.explosion_radius) ||
            fire_api.is_explosion_in_sphere(vise::game::ExplosionTag::MolotovVolatile, at, g_cfg.explosion_radius);
        const bool blast = !molotov_blast &&
            fire_api.is_explosion_in_sphere(vise::game::ExplosionTag::DontCare, at, g_cfg.explosion_radius);
        const bool by_ped = corpse_impact ? true : (corpse_veh_crush || corpse_world_slam) ? false : g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED, h);
        const bool by_object = (corpse_impact || corpse_veh_crush || corpse_world_slam) ? false : g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_OBJECT, h);
        const auto veh_contact = (corpse_impact || corpse_veh_crush) ? vehicle_impacts::Event::None : vehicle_impacts::event_for(i);
        const float world_impact_ms = (veh_contact == vehicle_impacts::Event::World) ? vehicle_impacts::impact_for(i) : 0.f;
        const bool has_veh_contact = (veh_contact != vehicle_impacts::Event::None);
        // The engine drains HP via physics crush under tires without re-firing HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE
        // on every frame; credit continuing crush ticks while pinned under the player's car.
        const bool by_vehicle = (corpse_impact || corpse_world_slam) ? false
            : corpse_veh_crush ? true
            : (g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE, h) ||
               (under_player_car && !by_ped && !blast));
        Source src{};
        if (corpse_impact) {
            src.hash = corpse_hit_weapon;
            src.type = weapon_type(corpse_hit_weapon);
            src.weapon = weapon_index(corpse_hit_weapon);
            src.dist = corpse_hit_dist;
            src.by_player = true;
            if (corpse_melee_hit) src.is_melee = true;
        } else if (corpse_veh_crush) {
            src.type = TVehicle;
            src.by_player = player_veh.valid() && corpse_crush_veh.lo == player_veh.lo &&
                            corpse_crush_veh.hi == player_veh.hi;
            src.by = corpse_crush_veh;
            src.veh_mph = corpse_crush_mph;
            src.veh_crush_weight = corpse_crush_weight;
            src.dist = std::sqrt(pdx * pdx + pdy * pdy + pdz * pdz);
        } else if (corpse_world_slam) {
            src.type = TOther;
            src.weapon = -1;
            src.is_melee = false;
            src.by_player = false;
        } else {
            src = hit_source(i, h, player, at, blast, by_vehicle, (now <= 0 || mortal_blow) && !corpse);
        }
        if (has_veh_contact) vehicle_impacts::consume(i);
        // A Delta-V world/fall impact (not a blast or recent shot) must never inherit a held gun or blade.
        if (veh_contact == vehicle_impacts::Event::World && !blast &&
            (is_firearm_type(src.type) || src.type == TBlade) &&
            (!src.by_player || g_time - slowmo::last_shot > 0.35)) {
            src.type = TOther;
            src.weapon = -1;
            src.is_melee = false;
        }
        g_inv.invoke_void(vise::natives::ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY, h);
        if (corpse_veh_crush) {
            const float cshare = src.veh_mph < 18.f ? 0.32f
                               : src.veh_mph < 35.f ? 0.38f
                               : std::clamp(0.45f + (src.veh_mph - 35.f) * 0.006f, 0.45f, 0.90f);
            drop = int32_t(cshare * float(t.max_health) + .5f);
        } else if (corpse) {
            drop = int32_t(corpse_share(src) * float(t.max_health) + .5f);
        } else if (src.hash && !src.is_melee && (by_ped || by_vehicle)) {
            const float sample = std::clamp(float(drop) / float(t.max_health), 0.05f, 1.0f);
            auto it = g_share.find(src.hash);
            g_share[src.hash] = (it == g_share.end()) ? sample : (0.80f * it->second + 0.20f * sample);
        }
        if (!blast && !by_vehicle && !by_ped && !by_object && !has_veh_contact) {
            // health set by a script, or a short fall: nothing hit them
            if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: %d of %d health gone with nothing hitting them -> ignored", drop, t.max_health);
            continue;
        }
        if (mortal_blow && !corpse && src.by_player) {
            slowmo::on_kill(h, player, false, false);
        }

        uint32_t raw_bone = 0;
        const bool suppress_stale_bone = (veh_contact == vehicle_impacts::Event::Occupant || veh_contact == vehicle_impacts::Event::World) &&
                                         !by_ped && !blast;
        const BonePart* part = corpse_impact ? corpse_hit_part : suppress_stale_bone ? nullptr : hit_part(h, raw_bone);
        if (corpse_impact && part) raw_bone = part->bone;
        if (mortal_blow && part && part->limb == game::Head) {
            mortal::forbid(i);
            kill_now(h);
        }
        // Living aim-ray bone fallback: GTA VI often reports nullptr / SKEL_ROOT on multi-bullet bursts
        // to a living ped's legs/arms (swallowing the burst as "unknown part -> badly hurt").
        // Match the player's camera aim ray against this ped's bones so living limb sprays count.
        if (!corpse && (!part || raw_bone == joaat32("SKEL_ROOT")) && src.by_player &&
            is_firearm_type(src.type) && src.type != TLauncher && !src.is_melee) {
            const auto cam_p = g_inv.call<vise::Vec3>(vise::natives::CAMERA::GET_GAMEPLAY_CAM_COORD);
            const auto cam_r = g_inv.call<vise::Vec3>(vise::natives::CAMERA::GET_GAMEPLAY_CAM_ROT, int32_t(2));
            if (std::isfinite(cam_p.x) && std::isfinite(cam_r.x) && std::isfinite(cam_r.z)) {
                const float cp = std::cos(cam_r.x);
                const float fx = -std::sin(cam_r.z) * cp;
                const float fy =  std::cos(cam_r.z) * cp;
                const float fz =  std::sin(cam_r.x);
                const float abx = fx * 50.f, aby = fy * 50.f, abz = fz * 50.f;
                const float ab_len2 = abx * abx + aby * aby + abz * abz;
                float best_d2 = 0.24f * 0.24f;
                const BonePart* best_bp = nullptr;
                for (uint32_t ref : kNearest) {
                    const BonePart* bp = part_of(ref);
                    if (!bp) continue;
                    if (bp->limb >= 0 && (t.cut & (1ull << bp->limb))) continue;
                    vise::Vec3 bpos{};
                    if (!bone_position(h, ref, bpos)) continue;
                    const float apx = bpos.x - cam_p.x, apy = bpos.y - cam_p.y, apz = bpos.z - cam_p.z;
                    const float t_seg = std::clamp((apx * abx + apy * aby + apz * abz) / ab_len2, 0.f, 1.f);
                    if (t_seg <= 0.01f) continue;
                    const float cx = cam_p.x + abx * t_seg - bpos.x;
                    const float cy = cam_p.y + aby * t_seg - bpos.y;
                    const float cz = cam_p.z + abz * t_seg - bpos.z;
                    const float d2 = cx * cx + cy * cy + cz * cz;
                    if (d2 < best_d2) {
                        best_d2 = d2;
                        best_bp = bp;
                    }
                }
                if (best_bp && best_bp->limb >= 0) {
                    part = best_bp;
                    raw_bone = best_bp->bone;
                }
            }
        }

        // Brutal Fistfights: dynamic melee damage scaling, sparring mode, hit-stop, facial injuries, and blood.
        const bool is_fist_or_blunt = src.type == TBlunt || (src.unarmed && src.is_melee);
        const bool is_training_melee = g_cfg.melee_training && (is_fist_or_blunt || src.type == TBlade);
        if ((is_fist_or_blunt || is_training_melee) && src.by_player && !corpse) {
            const double reset_s = std::clamp(double(g_cfg.melee_reset_ms), 500.0, 10000.0) * 0.001;
            if (g_time - t.last_melee_at > reset_s) t.melee_hits = 0;
            ++t.melee_hits;
            t.last_melee_at = g_time;
            const int32_t raw_drop = drop;
            if (g_cfg.melee_training && now > 0 && raw_drop > 0) {
                // Sparring refund: keep ~10% of the blow, never healing above pre-hit health.
                const int32_t pre_hit = (std::min)(t.max_health, now + raw_drop);
                const int32_t keep = (std::max)(1, raw_drop / 10);
                const int32_t refund = raw_drop - keep;
                const int32_t restored = (std::min)(pre_hit, now + refund);
                if (restored > now) {
                    g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, h, restored, vise::NativeHandle{}, false, false);
                    t.health = restored;
                    drop = (std::max)(0, raw_drop - (restored - now));
                }
            } else if (g_cfg.brutal_fistfights && src.unarmed && src.is_melee && now > 0 && raw_drop > 0) {
                const float max_s = std::clamp(g_cfg.melee_max_pct * 0.01f, 0.01f, 1.0f);
                const float start_s = (std::min)(max_s, std::clamp(g_cfg.melee_start_scale, 0.0f, 1.0f));
                const float step_s = std::clamp(g_cfg.melee_step_pct * 0.01f, 0.0f, 1.0f);
                const float scale = (std::min)(max_s, start_s + step_s * float(t.melee_hits - 1));
                if (scale < 0.99f) {
                    const int32_t keep = int32_t(float(raw_drop) * scale + 0.5f);
                    const int32_t refund = raw_drop - keep;
                    if (refund > 0) {
                        const int32_t restored = (std::min)(t.max_health, now + refund);
                        g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, h, restored, vise::NativeHandle{}, false, false);
                        t.health = restored;
                        drop = keep;
                    }
                }
            }
            if (is_fist_or_blunt && g_cfg.melee_hitstop &&
                (!g_cfg.hitstop_strong_only || now <= 0 || float(raw_drop) >= g_cfg.hitstop_strong_threshold)) {
                const float hs_speed = std::clamp(g_cfg.hitstop_scale_pct * 0.01f, 0.05f, 0.90f);
                const float hs_dur = std::clamp(g_cfg.hitstop_duration_ms * 0.001f, 0.010f, 0.150f);
                const float hs_cd = std::clamp(g_cfg.hitstop_cooldown_ms * 0.001f, 0.0f, 2.0f);
                slowmo::trigger_hitstop(hs_speed, hs_dur, hs_cd);
            }
            if (is_fist_or_blunt) {
                const bool head_hit = (part && part->limb == 0);
                // Only actual cataloged blunt weapons (bat, hammer, crowbar, etc.) — excludes unarmed fists,
                // Brass Knuckles (0xE9578D10), and unknown-hash firearm pistol-whips/rifle-butts (src.weapon < 0).
                const bool heavy_blunt = (src.type == TBlunt && src.weapon >= 0 &&
                                          kWeapons[src.weapon].hash != 0xE9578D10u);
                if (g_cfg.melee_facial_injuries && head_hit) {
                    if (heavy_blunt || (t.melee_hits >= 2 && t.melee_hits <= 12 && (t.melee_hits % 2 == 0)))
                        apply_facial_injury(h, heavy_blunt ? (std::max)(t.melee_hits, 2) : t.melee_hits);
                }
                // Always defer floor blood pooling until the ragdoll settles (even when already downed,
                // since a bat strike knocks the body sliding across the ground).
                const float bi = effective_blood();
                if (g_cfg.blood_pools && bi > 0.01f && heavy_blunt && (now <= 0 || (head_hit && now <= 10))) {
                    t.head_blood_pending = true;
                    t.head_blood_at = g_time;
                }
            }
        }
        if (!corpse && drop < kSmallestHit * t.max_health) continue;

        // What comes off, by the tuning of the weapon (or its type) that did it:
        //  - an explosion right on top of the body, heavy enough for the torso: everything
        //  - a hit on a limb or the head that clears that part's threshold: only that part
        //  - a torso hit that clears the torso's threshold: nothing comes off, they go down to bleed out
        // Range falloff scales how much of the hit counts first.
        const int tp = part && part->limb >= 0 ? part_kind(part->limb) : TpTorso;
        const bool blunt = src.type == TBlunt || src.unarmed;
        const Tune& base = effective(src.type, src.weapon);
        Tune tune = base;
        if (blunt && g_cfg.melee_dismember && !base.cut && &base == &g_tune.types[src.type]) {
            // the built-in tuning of blunt weapons and fists cuts nothing: switched on, they hit like a heavy blunt
            // weapon (a weapon's own settings, and Simple, are left as they are)
            tune = class_tune(PcHeavyBlunt, true);
            tune.need[TpTorso] = base.need[TpTorso];
        }
        const bool is_bullet_gun_early = (src.type == TPistol || src.type == TRevolver || src.type == TCompactSmg ||
                                          src.type == TSmg || src.type == TShotgun || src.type == TRifle ||
                                          src.type == TRepeater || src.type == TSniper || src.type == TMg);
        if (is_bullet_gun_early) {
            if (g_cfg.gun_gore_scale >= 2.0f) {
                // Extreme preset / cranked gunfire slider: unlock full arcade dismemberment on all calibers (including 9mm/SMGs).
                if (tune.need[TpHead]     >= kNever) tune.need[TpHead]     = 2.6f;
                if (tune.need[TpHand]     >= kNever) tune.need[TpHand]     = 1.8f;
                if (tune.need[TpFoot]     >= kNever) tune.need[TpFoot]     = 1.8f;
                if (tune.need[TpForearm]  >= kNever) tune.need[TpForearm]  = 2.2f;
                if (tune.need[TpCalf]     >= kNever) tune.need[TpCalf]     = 2.2f;
                if (tune.need[TpUpperArm] >= kNever) tune.need[TpUpperArm] = 2.8f;
                if (tune.need[TpThigh]    >= kNever) tune.need[TpThigh]    = 2.8f;
            } else if (g_cfg.gun_gore_scale >= 1.40f) {
                // Heavy Action preset: allow 9mm/SMGs to sever forearms & calves with sustained fire.
                if (tune.need[TpForearm]  >= kNever) tune.need[TpForearm]  = 4.5f;
                if (tune.need[TpCalf]     >= kNever) tune.need[TpCalf]     = 4.5f;
            }
        }
        const float strength = tune.strength(src.dist);
        const int32_t pre_hp = corpse ? 0 : (std::min)(t.max_health, now + drop);
        float hit = float(drop) / float(t.max_health) * strength; // share of max health that counts (non-gun & torso)
        const bool is_molotov = src.hash == 0x517AB3F0u || molotov_blast;
        const bool explosive = !is_molotov && (src.type == TExplosion || src.type == TLauncher || src.type == TThrown);
        const bool is_bullet_gun = is_firearm_type(src.type) && !explosive && !is_molotov && !src.is_melee;
        if (!corpse && drop > 0 && (is_bullet_gun || src.type == TBlade || explosive)) {
            const uint32_t eff_bone = part ? part->bone : raw_bone;
            const bool chest_hit = is_chest_or_neck_bone(eff_bone);
            const bool torso_hit = chest_hit || (tp == TpTorso);
            if (chest_hit) {
                t.chest_trauma = true;
                for (auto& b : g_bleeders)
                    if (b.ped.lo == h.lo && b.ped.hi == h.hi) { b.chest_trauma = true; break; }
            } else if (tp == TpTorso) {
                t.gut_trauma = true;
                for (auto& b : g_bleeders)
                    if (b.ped.lo == h.lo && b.ped.hi == h.hi) { b.gut_trauma = true; break; }
            }
            // Growing bleed-out pool on lethal OR downed gunshot / blade wounds (full size neck/torso/thigh, 0.6x forearm/calf).
            if ((now <= 0 || now <= 49) && (is_bullet_gun || src.type == TBlade)) {
                const float pscale = (chest_hit || tp == TpTorso || tp == TpThigh || tp == TpHead) ? 1.0f
                                   : (tp == TpCalf || tp == TpForearm || tp == TpUpperArm) ? 0.6f
                                   : 0.0f;
                if (pscale > 0.f) growing_pools::queue(h, eff_bone, pscale);
            }
            // Downed scream breath-cutoff: a non-fatal follow-up firearm hit to the chest/torso of a
            // writhing NPC physically knocks the wind out of any active scream into stunned silence
            // (with an occasional rate-limited winded gasp on chest hits).
            if (g_cfg.suffering_overhaul && !g_cfg.pain_audition && is_bullet_gun && torso_hit && now > 0 &&
                (t.down_suffering || is_bleeding(h)) && t.burn_start <= 0.0) {
                const bool mid_scream = g_inv.call<bool>(vise::natives::AUDIO::IS_ANY_SPEECH_PLAYING, h) ||
                                        g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, h) != 0;
                if (mid_scream) {
                    g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_SPEECH, h, int32_t(0));
                    g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH, h, int32_t(0));
                    const double pause = 1.6 + g_rng.next() * 1.2;
                    t.next_down_scream = (std::max)(t.next_down_scream, g_time + pause);
                    t.down_was_speaking = false;
                    for (auto& b : g_bleeders) {
                        if (b.ped.lo == h.lo && b.ped.hi == h.hi) {
                            b.next_scream = (std::max)(b.next_scream, g_time + pause);
                            b.was_speaking = false;
                            break;
                        }
                    }
                    if (chest_hit && g_time - t.last_breath_cut >= 3.0 && g_rng.next() < 0.45f) {
                        t.last_breath_cut = g_time;
                        g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, false);
                        play_ambient_speech_hash(h, 0xD7A490C8u, true, false); // brief winded gasp
                    }
                }
            }
        }
        const bool direct_blast = false; // replaced by 4-shell radial blast engine below
        (void)direct_blast;
        const bool was_down_before_hit = (!corpse && pre_hp <= 49);
        // (Center-mass & upper-arm bullet realism floor is now applied natively inside mortal_hook::on_hit
        // so lethal hits always produce native red kill hitmarkers, negative honor, and kill audio.)
        // Anatomically sensible non-vital extremity HP softening: strictly hands & feet
        // (never padding upper arms, thighs, forearms, calves, or torso).
        if (g_cfg.non_vital_limb_dmg && !mortal_blow && !corpse && now > 0 && drop > 0 &&
            is_bullet_gun && !blast && !by_vehicle &&
            (tp == PartHand || tp == PartFoot)) {
            if (was_down_before_hit) {
                if (now > 10) {
                    const int32_t scaled_drop = (std::max)(int32_t(1), static_cast<int32_t>(std::lround(float(drop) * 0.45f)));
                    const int32_t ceiling = (std::min)(int32_t(48), (std::max)(int32_t(11), pre_hp - 1));
                    const int32_t restored = (std::min)(ceiling, now + (drop - scaled_drop));
                    if (restored > now) {
                        g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, h, restored, vise::NativeHandle{}, false, false);
                        now = restored;
                        t.health = restored;
                    }
                }
            } else {
                const bool now_down = (now <= 49) || g_inv.call<bool>(IS_PED_DYING, h);
                const int32_t scaled_drop = (std::max)(int32_t(1), static_cast<int32_t>(std::lround(float(drop) * 0.80f)));
                const int32_t max_allowed = now_down ? int32_t(48) : t.max_health;
                const int32_t ceiling = (std::min)(max_allowed, (std::max)(int32_t(1), pre_hp - 1));
                int32_t restored = (std::min)(ceiling, now + (drop - scaled_drop));
                if (now_down && restored < 42) {
                    restored = (std::min)(ceiling, int32_t(42));
                }
                if (restored > now) {
                    g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, h, restored, vise::NativeHandle{}, false, false);
                    now = restored;
                    t.health = restored;
                }
            }
        }
        // Walking wounded: non-lethal foot/calf/thigh firearm hits on standing non-story NPCs apply injured
        // locomotion ONLY via FAKE_SET_PED_LOCO_INJURED (NEVER SET_PED_MIN_INJURY_LEVEL, which locks GTA VI's
        // engine health floor at 50 HP and makes peds immortal!).
        if (!corpse && drop > 0 && g_cfg.walking_wounded && is_bullet_gun && now > 49 &&
            (tp == PartFoot || tp == PartCalf || tp == PartThigh) &&
            t.burn_start <= 0.0 && !is_bleeding(h) && !g_inv.call<bool>(IS_PED_DYING, h) &&
            !t.is_spared &&
            !g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, h, false)) {
            if (t.limp_until <= 0.0) {
                const auto vel = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_VELOCITY, h, int32_t(0));
                if (vel.x * vel.x + vel.y * vel.y > 16.0f && !g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h)) {
                    drop_limp(h, 1100);
                }
            }
            g_inv.invoke_void(FAKE_SET_PED_LOCO_INJURED, h, true, 1.0f);
            t.limp_until = g_time + 45.0 + g_rng.next() * 45.0;
            if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: [%.2fs] walking wounded limp applied (hp=%d)", g_time, now);
        }
        // Per-category gore intensity (>1 = easier/more gore, 0 = off) is the single source of truth.
        // Check explosive before is_firearm_type so launchers scale with explosion_gore, not gun_gore_scale.
        const float cat_gore =
            explosive ? g_cfg.explosion_gore
            : is_bullet_gun ? g_cfg.gun_gore_scale
            : (blunt || src.type == TBlade) ? g_cfg.melee_gore
            : 1.0f;
        const auto bar = [&](int p) {
            if (tune.need[p] >= kNever || cat_gore <= 0.001f) return kNever;
            return tune.need[p] / cat_gore;
        };
        const bool melee_blocked = (blunt && !g_cfg.melee_dismember) ||
                                   (src.type == TBlade && !g_cfg.blade_dismember);
        // 4-shell radial + blast-facing directional explosion engine (replaces binary 3m full-burst cutoff).
        // Uses 3D blast triangulation (find_blast) to rank each ped's limbs by proximity to the detonation
        // point and scale limb count + anatomical depth smoothly across 4 radial shells.
        const bool blast_qualifies = !melee_blocked && !is_molotov && tune.cut && blast && explosive &&
                                     g_cfg.explosion_gore > 0.001f;
        uint64_t limbs = 0;
        const char* what = "nothing";
        char blast_what[96]{};
        // Diagnostic state for upgraded gun verbose logging.
        bool gun_logged = false;
        float gun_step = 0.f, gun_accum = 0.f, gun_target = 0.f, gun_var = 1.f, gun_wmult = 1.f;
        int gun_hits = 0, gun_min_hits = 0;
        bool gun_held_min = false;
        if (blast_qualifies && g_time >= t.next_blast) {
            t.next_blast = g_time + 1.0;
            const float eg = g_cfg.explosion_gore;
            const bool heavy_blast = (src.type == TLauncher || src.type == TExplosion);
            cut_push::Vec centre{};
            const bool found_centre = find_blast(flat3(at), centre);
            float blast_dist = 0.f;
            if (found_centre) {
                blast_dist = cut_push::length(cut_push::minus(flat3(at), centre));
            } else {
                // Fallback radial probe if dual simultaneous blasts defeated triangulation.
                auto in_r = [&](float r) {
                    return vise::game::Fire(g_inv).is_explosion_in_sphere(vise::game::ExplosionTag::DontCare, at, r);
                };
                blast_dist = in_r(1.15f) ? 0.85f
                           : in_r(2.0f)  ? 1.6f
                           : in_r(3.0f)  ? 2.5f
                           : in_r(5.2f)  ? 4.1f : 6.4f;
            }
            // Sort all 4 limb chains by 3D distance from the blast center (closest / blast-facing first).
            struct BlastLimb { int dist_seg, mid_seg, prox_seg; uint32_t mid_bone; float gap; };
            BlastLimb order[4] = {
                {game::LHand, game::LForearm, game::LUpperArm, joaat32("SKEL_L_Forearm"), g_rng.next()},
                {game::RHand, game::RForearm, game::RUpperArm, joaat32("SKEL_R_Forearm"), g_rng.next()},
                {game::LFoot, game::LCalf,    game::LThigh,    joaat32("SKEL_L_Calf"),    g_rng.next()},
                {game::RFoot, game::RCalf,    game::RThigh,    joaat32("SKEL_R_Calf"),    g_rng.next()},
            };
            if (found_centre) {
                for (BlastLimb& bl : order) {
                    vise::Vec3 bp{};
                    if (bone_position(h, bl.mid_bone, bp))
                        bl.gap = cut_push::length(cut_push::minus(flat3(bp), centre));
                }
            }
            std::sort(order, order + 4, [](const BlastLimb& a, const BlastLimb& b) { return a.gap < b.gap; });
            auto pick_blast_depth = [&](const BlastLimb& bl, float p_prox, float p_mid) {
                const float r = g_rng.next();
                return r < p_prox ? bl.prox_seg : r < (p_prox + p_mid) ? bl.mid_seg : bl.dist_seg;
            };
            const float r_point_blank = heavy_blast ? 1.85f : 1.15f;
            const float r_inner       = heavy_blast ? 3.40f : 2.80f;
            const float r_mid         = heavy_blast ? 5.80f : 5.20f;
            // Cover / LOS attenuation: if solid geometry (wall, pillar, car) blocks the blast center,
            // step the victim down 1-2 shells (distance +1.8m, hit share *0.55) instead of full open-air trauma.
            const bool blast_los = !found_centre ||
                g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_CLEAR_LOS_TO_COORD, h,
                                 vise::Vec3{centre.x, centre.y, centre.z}, true, true);
            const float eff_blast_dist = blast_los ? blast_dist : (blast_dist + 1.80f);
            const float eff_blast_hit  = blast_los ? hit : (hit * 0.55f);
            const char* cover_tag = blast_los ? "" : ", cover";
            const char* shell_name = "outer";
            int severed_cnt = 0;

            if (eff_blast_dist <= r_point_blank && eff_blast_hit >= (0.80f / eg)) {
                // Shell 1 — Point-blank overpressure (standing virtually on top of the explosive).
                shell_name = "point-blank";
                const float full_p = std::clamp((heavy_blast ? 0.60f : 0.35f) * eg, 0.f, 0.95f);
                if (g_rng.next() < full_p) {
                    limbs = game::burst_mask;
                } else {
                    const float p_limb[4] = {
                        std::clamp(0.95f * eg, 0.f, 1.f),
                        std::clamp(0.80f * eg, 0.f, 1.f),
                        std::clamp(0.50f * eg, 0.f, 1.f),
                        std::clamp(0.25f * eg, 0.f, 1.f)
                    };
                    for (int k = 0; k < 4; ++k) {
                        if (g_rng.next() < p_limb[k]) {
                            limbs |= 1ull << pick_blast_depth(order[k], 0.65f, 0.25f);
                            ++severed_cnt;
                        }
                    }
                    if (!limbs) { limbs |= 1ull << order[0].prox_seg; ++severed_cnt; }
                    if (g_rng.next() < std::clamp((heavy_blast ? 0.40f : 0.25f) * eg, 0.f, 0.90f)) {
                        limbs |= 1ull << game::Head;
                        ++severed_cnt;
                    }
                }
            } else if (eff_blast_dist <= r_inner && eff_blast_hit >= (0.40f / eg)) {
                // Shell 2 — Inner blast zone: 1 to 3 blast-facing limbs (never automatic bare torso).
                shell_name = "inner";
                const float prox_bias = std::clamp(1.0f - (eff_blast_dist - r_point_blank) / (std::max)(0.5f, r_inner - r_point_blank), 0.f, 1.f);
                const float p_limb[3] = {
                    std::clamp((0.75f + 0.15f * prox_bias) * eg, 0.f, 0.98f),
                    std::clamp((0.35f + 0.25f * prox_bias) * eg, 0.f, 0.90f),
                    std::clamp((0.10f + 0.15f * prox_bias) * eg, 0.f, 0.70f)
                };
                for (int k = 0; k < 3; ++k) {
                    if (g_rng.next() < p_limb[k]) {
                        const float p_prox = 0.20f + 0.40f * prox_bias;
                        const float p_mid  = 0.45f;
                        limbs |= 1ull << pick_blast_depth(order[k], k == 0 ? p_prox : p_prox * 0.6f, p_mid);
                        ++severed_cnt;
                    }
                }
                if (eff_blast_dist <= 2.2f && eff_blast_hit >= (0.70f / eg) &&
                    g_rng.next() < std::clamp(0.12f * eg, 0.f, 0.50f)) {
                    limbs |= 1ull << game::Head;
                    ++severed_cnt;
                }
            } else if (eff_blast_dist <= r_mid && eff_blast_hit >= (0.25f / eg)) {
                // Shell 3 — Mid shrapnel / shockwave zone: 0 to 1 (rarely 2) distal/mid blast-facing extremities.
                shell_name = "mid";
                if (g_rng.next() < std::clamp(0.42f * eg, 0.f, 0.92f)) {
                    limbs |= 1ull << pick_blast_depth(order[0], 0.05f, 0.30f);
                    ++severed_cnt;
                }
                if (g_rng.next() < std::clamp(0.12f * eg, 0.f, 0.55f)) {
                    limbs |= 1ull << order[1].dist_seg;
                    ++severed_cnt;
                }
                if (!limbs && g_cfg.mangled_limbs && g_rng.next() < std::clamp(0.35f * eg, 0.f, 0.80f)) {
                    const uint64_t pbit = partial_bit_for(order[0].mid_seg);
                    if (pbit && !(t.mangled & pbit) && !(t.cut & (1ull << order[0].mid_seg))) {
                        limbs |= pbit;
                        std::snprintf(blast_what, sizeof blast_what, "blast compound fracture (%.1fm, %s%s)", blast_dist, shell_name, cover_tag);
                        what = blast_what;
                    }
                }
            } else if (eg >= 1.8f && eff_blast_dist <= 7.0f && eff_blast_hit >= (0.25f / eg)) {
                // Shell 4 — Outer fringe (Extreme preset only): rare distal shrapnel sever.
                shell_name = "outer-extreme";
                if (g_rng.next() < std::clamp(0.20f * (eg - 1.5f), 0.f, 0.45f)) {
                    limbs |= 1ull << order[0].dist_seg;
                    ++severed_cnt;
                }
            }
            if (limbs == game::burst_mask) {
                std::snprintf(blast_what, sizeof blast_what, "whole body (blast %.1fm, %s%s)", blast_dist, shell_name, cover_tag);
                what = blast_what;
            } else if (limbs && !blast_what[0]) {
                std::snprintf(blast_what, sizeof blast_what, "%d blast-facing limb(s) (%.1fm, %s%s)", severed_cnt, blast_dist, shell_name, cover_tag);
                what = blast_what;
            }
        } else if (g_cfg.vehicle_crush_dismember && src.type == TVehicle && tune.cut &&
                   veh_contact != vehicle_impacts::Event::Occupant &&
                   !(veh_contact == vehicle_impacts::Event::World && world_impact_ms >= 8.0f &&
                     !corpse_veh_crush && !near_player_car)) {
            // Speed-aware permutative vehicle trauma (checked BEFORE generic part->limb so ALL car
            // hits — pelvis, torso, thigh, calf, shoulder — feed into the speed & wheel-crush model).
            // Accumulate crush HP over a rolling window (4.5 s living, 12.0 s corpse so reversing over a body stacks).
            const double crush_window = corpse ? 12.0 : 4.5;
            if (g_time - t.last_veh_at > crush_window) {
                t.veh_dmg = 0.f;
                t.veh_hits = 0;
            }
            t.veh_dmg += hit;
            if (t.veh_hits < 250) ++t.veh_hits;
            t.last_veh_at = g_time;
            const float veh_hit = (std::max)(hit, t.veh_dmg);
            const float mph = src.veh_mph;
            const bool veh_cut_ready = (g_time - t.last_veh_cut_at >= 0.75);
            const auto pick_depth = [&](float energy, int dist_pt, int mid_pt, int prox_pt) {
                const float d = g_rng.next();
                const float p_prox = 0.08f + 0.62f * energy;
                const float p_mid  = 0.32f + 0.18f * energy;
                return d < p_prox ? prox_pt : d < (p_prox + p_mid) ? mid_pt : dist_pt;
            };
            const auto pick_fresh_mangle = [&]() -> uint64_t {
                const int leg_arm[8] = {
                    game::LCalf, game::RCalf, game::LThigh, game::RThigh,
                    game::LForearm, game::RForearm, game::LUpperArm, game::RUpperArm
                };
                // Bias 75% legs / 25% arms first, then scan for any un-mangled, uncut candidate.
                const float f = g_rng.next();
                const int preferred = f < 0.375f ? (g_rng.next() < 0.45f ? game::LThigh : game::LCalf)
                                    : f < 0.750f ? (g_rng.next() < 0.45f ? game::RThigh : game::RCalf)
                                    : f < 0.875f ? (g_rng.next() < 0.45f ? game::LUpperArm : game::LForearm)
                                                 : (g_rng.next() < 0.45f ? game::RUpperArm : game::RForearm);
                const uint64_t pref_bit = partial_bit_for(preferred);
                if (pref_bit && !(t.mangled & pref_bit) && !(t.cut & (1ull << preferred)) &&
                    !(partial_mask_blocked_by(t.cut) & pref_bit))
                    return pref_bit;
                for (int cand : leg_arm) {
                    const uint64_t pb = partial_bit_for(cand);
                    if (pb && !(t.mangled & pb) && !(t.cut & (1ull << cand)) &&
                        !(partial_mask_blocked_by(t.cut) & pb))
                        return pb;
                }
                return 0;
            };
            int air_cls = -1;
            bool main_rotor = false;
            if (veh_cut_ready && g_cfg.car_impact_gore > 0.001f && aircraft_blade_hit(src.by, at, air_cls, main_rotor)) {
                t.veh_dmg = 0.f;
                if (main_rotor && g_rng.next() < 0.35f) {
                    limbs = game::burst_mask;
                } else if (g_rng.next() < 0.60f) {
                    limbs = (1ull << game::Head) | (1ull << (g_rng.next() < 0.5f ? game::LUpperArm : game::RUpperArm));
                } else {
                    limbs = (1ull << game::Head) | (1ull << game::LForearm) | (1ull << game::RForearm);
                }
                what = (air_cls == 15) ? "helicopter rotor trauma" : "propeller trauma";
                if (effective_blood() > 0.01f) {
                    apply_trauma_pack(h, TraumaKind::BloodSoak, std::clamp(0.75f * effective_blood(), 0.25f, 1.0f), 1.0f);
                }
            }
            if (!limbs) {
            if (mph < 35.f) {
                const bool wall_pinned = (mph >= 2.5f) && is_wall_pinned(src.by, h, at);
                const float eff_crush = g_cfg.car_crush_gore * src.veh_crush_weight * (wall_pinned ? 1.85f : 1.0f);
                if (wall_pinned) {
                    apply_trauma_pack(h, TraumaKind::Vehicle, 0.75f, 1.0f);
                    if (effective_blood() > 0.01f) {
                        apply_trauma_pack(h, TraumaKind::BloodSoak, std::clamp(0.55f * effective_blood(), 0.20f, 1.0f), 1.0f);
                    }
                    if (g_cfg.blood_pools && effective_blood() > 0.01f && g_time - t.last_splat_at >= 0.35) {
                        t.last_splat_at = g_time;
                        add_blood_pool_safe(floor_at_ped(h, at));
                        trigger_bleeding_wound_vfx(h, joaat32("SKEL_Pelvis"), 0.f, 0.f,
                                                   std::clamp(0.90f * effective_blood(), 0.30f, 1.50f));
                    }
                    if (!corpse && now > 0 && mph >= 6.0f && drop < 35) {
                        const int32_t pin_dmg = std::clamp(int32_t(mph * 2.2f * src.veh_crush_weight), int32_t(18), int32_t(65));
                        g_inv.invoke_void(vise::natives::PED::APPLY_DAMAGE_TO_PED, h, pin_dmg, int32_t(0),
                                          src.by, false, joaat32("WEAPON_FALL"));
                    }
                }
                float tire_dist = 0.f;
                const bool allow_tire_head = corpse || was_down_before_hit || eff_crush >= 1.45f;
                const int wlimb = veh_cut_ready
                    ? closest_wheel_limb(src.by, h, t.cut, t.blocked, allow_tire_head, tire_dist)
                    : -1;
                const auto pick_tire_mangle = [&]() -> uint64_t {
                    if (wlimb >= 0) {
                        int ml = wlimb;
                        if (ml == game::LFoot) ml = game::LCalf;
                        else if (ml == game::RFoot) ml = game::RCalf;
                        else if (ml == game::LHand) ml = game::LForearm;
                        else if (ml == game::RHand) ml = game::RForearm;
                        const uint64_t pb = partial_bit_for(ml);
                        if (pb && !(t.mangled & pb) && !(t.cut & (1ull << ml)) &&
                            !(partial_mask_blocked_by(t.cut) & pb))
                            return pb;
                    }
                    return pick_fresh_mangle();
                };
                if (corpse) {
                    // Corpse wheel crush (<35 mph): sedans mangle on pass 1, sever on pass 2; heavy trucks crush faster.
                    const float crush_need = (mph < 18.f ? 0.55f : 0.65f);
                    if (veh_cut_ready && eff_crush > 0.001f && veh_hit >= (crush_need / eff_crush)) {
                        t.veh_dmg = 0.f;
                        if (wlimb >= 0) {
                            limbs = 1ull << wlimb;
                            std::snprintf(blast_what, sizeof blast_what, "wheel crush (tire %.2fm)", tire_dist);
                            what = blast_what;
                        } else {
                            const int prev_mangled = sever_limb_for_partial(t.mangled, t.cut);
                            if (prev_mangled >= 0) {
                                limbs = 1ull << prev_mangled;
                            } else {
                                const float depth_e = std::clamp(0.24f * eff_crush, 0.08f, 0.85f);
                                const float f = g_rng.next();
                                const int chosen = f < 0.375f ? pick_depth(depth_e, game::LFoot, game::LCalf, game::LThigh)
                                                 : f < 0.750f ? pick_depth(depth_e, game::RFoot, game::RCalf, game::RThigh)
                                                 : f < 0.875f ? pick_depth(depth_e * 0.7f, game::LHand, game::LForearm, game::LUpperArm)
                                                              : pick_depth(depth_e * 0.7f, game::RHand, game::RForearm, game::RUpperArm);
                                limbs = 1ull << chosen;
                            }
                            what = "wheel crush";
                        }
                    } else if (veh_cut_ready && g_cfg.mangled_limbs && eff_crush > 0.001f &&
                               veh_hit >= (0.45f * crush_need / eff_crush)) {
                        const uint64_t pbit = pick_tire_mangle();
                        if (pbit) {
                            limbs = pbit;
                            if (wlimb >= 0) {
                                std::snprintf(blast_what, sizeof blast_what, "wheel crush (compound fracture, tire %.2fm)", tire_dist);
                                what = blast_what;
                            } else {
                                what = "wheel crush (compound fracture)";
                            }
                        }
                    }
                } else if (mph < 18.f) {
                    // Living slow wheel crush (<18 mph): require the ped to actually be down/pinned under the
                    // wheels (2+ crush ticks, already downed/ragdolled, or a heavy truck/semi), so a single
                    // low-speed bumper bump knocks them over without blowing limbs off.
                    const bool pinned = wall_pinned || was_down_before_hit || t.veh_hits >= 2 || eff_crush >= 1.75f;
                    const float crush_need = 0.60f;
                    if (pinned && veh_cut_ready && eff_crush > 0.001f && veh_hit >= (crush_need / eff_crush)) {
                        const int prev_mangled = sever_limb_for_partial(t.mangled, t.cut);
                        uint64_t first_mangle = 0;
                        if (g_cfg.mangled_limbs && eff_crush < 1.75f && prev_mangled < 0 && wlimb != game::Head) {
                            first_mangle = pick_tire_mangle();
                        }
                        if (first_mangle) {
                            t.veh_dmg = 0.25f;
                            limbs = first_mangle;
                            if (wlimb >= 0) {
                                std::snprintf(blast_what, sizeof blast_what, "wheel crush (compound fracture, tire %.2fm)", tire_dist);
                                what = blast_what;
                            } else {
                                what = "wheel crush (compound fracture)";
                            }
                        } else {
                            t.veh_dmg = 0.f;
                            if (wlimb >= 0) {
                                limbs = 1ull << wlimb;
                                std::snprintf(blast_what, sizeof blast_what, "wheel crush (tire %.2fm)", tire_dist);
                                what = blast_what;
                            } else {
                                if (prev_mangled >= 0) {
                                    limbs = 1ull << prev_mangled;
                                } else {
                                    const float depth_e = std::clamp(0.24f * eff_crush, 0.08f, 0.85f);
                                    const float f = g_rng.next();
                                    const int chosen = f < 0.375f ? pick_depth(depth_e, game::LFoot, game::LCalf, game::LThigh)
                                                     : f < 0.750f ? pick_depth(depth_e, game::RFoot, game::RCalf, game::RThigh)
                                                     : f < 0.875f ? pick_depth(depth_e * 0.7f, game::LHand, game::LForearm, game::LUpperArm)
                                                                  : pick_depth(depth_e * 0.7f, game::RHand, game::RForearm, game::RUpperArm);
                                    limbs = 1ull << chosen;
                                }
                                what = "wheel crush";
                            }
                        }
                    } else if (pinned && veh_cut_ready && g_cfg.mangled_limbs && eff_crush > 0.001f &&
                               t.veh_hits >= 2 && veh_hit >= (0.50f * crush_need / eff_crush)) {
                        const uint64_t pbit = pick_tire_mangle();
                        if (pbit) {
                            limbs = pbit;
                            if (wlimb >= 0) {
                                std::snprintf(blast_what, sizeof blast_what, "wheel crush (compound fracture, tire %.2fm)", tire_dist);
                                what = blast_what;
                            } else {
                                what = "wheel crush (compound fracture)";
                            }
                        }
                    }
                } else if (mph >= 26.f && veh_cut_ready && g_cfg.mangled_limbs && eff_crush > 0.001f) {
                    // 18-34 mph living bumper hits never sever limbs at grounded tuning; only hard 26-34 mph
                    // impacts can occasionally cause a compound fracture.
                    if (veh_hit >= (0.75f / eff_crush) && g_rng.next() < std::clamp(0.35f * g_cfg.car_impact_gore, 0.f, 0.85f)) {
                        t.veh_dmg = 0.f;
                        const uint64_t pbit = pick_tire_mangle();
                        if (pbit) {
                            limbs = pbit;
                            if (wlimb >= 0) {
                                std::snprintf(blast_what, sizeof blast_what, "low-speed compound fracture (tire %.2fm)", tire_dist);
                                what = blast_what;
                            } else {
                                what = "low-speed compound fracture";
                            }
                        }
                    }
                }
                if (wall_pinned && veh_cut_ready && mph >= 22.f && eff_crush >= 2.4f && !limbs) {
                    limbs = (g_rng.next() < 0.35f) ? game::burst_mask : (1ull << game::LThigh) | (1ull << game::RThigh);
                    what = "wall-pin crush";
                }
                if (wall_pinned && limbs != 0) {
                    if (limbs & ~kPartialMask) {
                        std::snprintf(blast_what, sizeof blast_what, "wall-pin crush (%.0f mph)", mph);
                    } else {
                        std::snprintf(blast_what, sizeof blast_what, "wall-pin crush (compound fracture, %.0f mph)", mph);
                    }
                    what = blast_what;
                }
            } else if (veh_cut_ready && g_cfg.car_impact_gore > 0.001f && mph < 65.f) {
                // Medium speed (35-65 mph): cooldown-gated so one collision never double-triggers;
                // sever chance scales smoothly from 25% at 35 mph to 60% at 65 mph, with mangle fallback.
                const float ig = g_cfg.car_impact_gore * 0.80f;
                if (veh_hit >= (0.50f / ig)) {
                    t.veh_dmg = 0.f;
                    const float speed_t = std::clamp((mph - 35.f) / 30.f, 0.f, 1.f);
                    if (g_rng.next() < std::clamp((0.25f + 0.35f * speed_t) * ig, 0.f, 0.95f)) {
                        const float e = std::clamp(speed_t * 0.38f * ig, 0.f, 0.85f);
                        const float f = g_rng.next();
                        const int chosen = f < 0.35f ? pick_depth(e, game::LFoot, game::LCalf, game::LThigh)
                                         : f < 0.70f ? pick_depth(e, game::RFoot, game::RCalf, game::RThigh)
                                         : f < 0.85f ? pick_depth(e, game::LHand, game::LForearm, game::LUpperArm)
                                                     : pick_depth(e, game::RHand, game::RForearm, game::RUpperArm);
                        limbs = 1ull << chosen;
                        what = "medium-speed vehicle trauma";
                    } else if (g_cfg.mangled_limbs && g_rng.next() < std::clamp(0.55f * ig, 0.f, 0.90f)) {
                        const uint64_t pbit = pick_fresh_mangle();
                        if (pbit) {
                            limbs = pbit;
                            what = "medium-speed compound fracture";
                        }
                    }
                }
            } else if (veh_cut_ready && g_cfg.car_impact_gore > 0.001f && mph < 110.f) {
                // High speed (65-110 mph): 0.75x baked into 1.0 baseline.
                const float ig = g_cfg.car_impact_gore * 0.75f;
                if (veh_hit >= (0.35f / ig)) {
                    t.veh_dmg = 0.f;
                    const float e = std::clamp((mph - 65.f) / 45.f, 0.f, 1.f);
                    const float leg_p  = std::clamp((0.35f + 0.25f * e) * ig, 0.f, 0.98f);
                    const float arm_p  = std::clamp((0.20f + 0.25f * e) * ig, 0.f, 0.95f);
                    const float head_p = std::clamp((0.05f + 0.10f * e) * ig, 0.f, 0.80f);
                    const float depth_e = std::clamp((0.35f + 0.35f * e) * ig, 0.f, 1.f);
                    if (g_rng.next() < leg_p)  limbs |= 1ull << pick_depth(depth_e, game::LFoot, game::LCalf, game::LThigh);
                    if (g_rng.next() < leg_p)  limbs |= 1ull << pick_depth(depth_e, game::RFoot, game::RCalf, game::RThigh);
                    if (g_rng.next() < arm_p)  limbs |= 1ull << pick_depth(depth_e, game::LHand, game::LForearm, game::LUpperArm);
                    if (g_rng.next() < arm_p)  limbs |= 1ull << pick_depth(depth_e, game::RHand, game::RForearm, game::RUpperArm);
                    if (g_rng.next() < head_p) limbs |= 1ull << game::Head;
                    if (!limbs && veh_hit >= (0.60f / ig)) {
                        const float f = g_rng.next();
                        const int chosen = f < 0.35f ? pick_depth(depth_e, game::LFoot, game::LCalf, game::LThigh)
                                         : f < 0.70f ? pick_depth(depth_e, game::RFoot, game::RCalf, game::RThigh)
                                         : f < 0.85f ? pick_depth(depth_e, game::LHand, game::LForearm, game::LUpperArm)
                                                     : pick_depth(depth_e, game::RHand, game::RForearm, game::RUpperArm);
                        limbs = 1ull << chosen;
                    }
                    if (g_cfg.mangled_limbs && g_rng.next() < std::clamp(0.35f * ig, 0.f, 0.80f)) {
                        const int cand[4] = {game::LCalf, game::RCalf, game::LForearm, game::RForearm};
                        const int pick = cand[int(g_rng.next() * 4.f) & 3];
                        const uint64_t pbit = partial_bit_for(pick);
                        if (pbit && !(limbs & (1ull << pick)) && !(t.mangled & pbit) && !(t.cut & (1ull << pick))) {
                            limbs |= pbit;
                        }
                    }
                    what = (limbs & ~kPartialMask) ? "high-speed vehicle trauma" : "high-speed compound fracture";
                }
            } else if (veh_cut_ready && g_cfg.car_impact_gore > 0.001f) {
                // Extreme highway speed (110-150+ mph): 0.75x baked into 1.0 baseline.
                const float ig = g_cfg.car_impact_gore * 0.75f;
                if (veh_hit >= (0.30f / ig)) {
                    t.veh_dmg = 0.f;
                    const float e = std::clamp((mph - 110.f) / 45.f, 0.f, 1.f);
                    const float leg_p  = std::clamp((0.65f + 0.25f * e) * ig, 0.f, 1.f);
                    const float arm_p  = std::clamp((0.50f + 0.30f * e) * ig, 0.f, 1.f);
                    const float head_p = std::clamp((0.20f + 0.25f * e) * ig, 0.f, 0.95f);
                    const float depth_e = std::clamp((0.70f + 0.30f * e) * ig, 0.f, 1.f);
                    if (g_rng.next() < leg_p)  limbs |= 1ull << pick_depth(depth_e, game::LFoot, game::LCalf, game::LThigh);
                    if (g_rng.next() < leg_p)  limbs |= 1ull << pick_depth(depth_e, game::RFoot, game::RCalf, game::RThigh);
                    if (g_rng.next() < arm_p)  limbs |= 1ull << pick_depth(depth_e, game::LHand, game::LForearm, game::LUpperArm);
                    if (g_rng.next() < arm_p)  limbs |= 1ull << pick_depth(depth_e, game::RHand, game::RForearm, game::RUpperArm);
                    if (g_rng.next() < head_p) limbs |= 1ull << game::Head;
                    if (!limbs) limbs = (1ull << game::LThigh) | (1ull << game::RThigh);
                    what = "extreme-speed vehicle trauma";
                }
            }
            }
        } else if (veh_contact == vehicle_impacts::Event::World && g_cfg.world_impact_damage &&
                   world_impact_ms >= 8.0f && g_time - t.last_veh_cut_at >= 0.25) {
            // Enhanced flying ragdoll wall / pole / pavement impact trauma for both living and dead
            // flying ragdolls (2-sample sustained flight guarded in vehicle_impacts.hpp so low-speed
            // bridge shoves never trigger).
            const float imp_mph = world_impact_ms * 2.23694f;
            const float ig = g_cfg.car_impact_gore;
            apply_trauma_pack(h, TraumaKind::Vehicle, std::clamp((imp_mph - 18.f) / 30.f, 0.35f, 1.0f), 1.0f);
            wounds::apply_hit(i, pool.capacity, h, nullptr, (std::max)(drop, int32_t(t.max_health / 2)),
                              t.max_health, now, false, true, corpse ? "ragdoll-corpse" : "ragdoll-impact");
            if (g_cfg.blood_pools && effective_blood() > 0.01f && g_time - t.last_splat_at >= 0.40) {
                t.last_splat_at = g_time;
                const vise::Vec3 fl = floor_at_ped(h, at);
                add_blood_pool_safe(fl);
            }
            if (ig > 0.001f) {
                const int leg_arm[8] = {
                    game::LCalf, game::RCalf, game::LThigh, game::RThigh,
                    game::LForearm, game::RForearm, game::LUpperArm, game::RUpperArm
                };
                const auto pick_impact_mangle = [&]() -> uint64_t {
                    const int start = int(g_rng.next() * 8.f) & 7;
                    for (int k = 0; k < 8; ++k) {
                        const int cand = leg_arm[(start + k) & 7];
                        const uint64_t pb = partial_bit_for(cand);
                        if (pb && !(t.mangled & pb) && !(t.cut & (1ull << cand)) &&
                            !(partial_mask_blocked_by(t.cut) & pb))
                            return pb;
                    }
                    return 0;
                };
                if (imp_mph >= 42.f && g_rng.next() < std::clamp((0.25f + (imp_mph - 42.f) * 0.01f) * ig, 0.f, 0.65f)) {
                    const int chosen = leg_arm[int(g_rng.next() * 8.f) & 7];
                    limbs = 1ull << chosen;
                    std::snprintf(blast_what, sizeof blast_what, "ragdoll wall/pole impact (%.0f mph)", imp_mph);
                    what = blast_what;
                } else if (g_cfg.mangled_limbs) {
                    const float mp = imp_mph >= 36.f
                        ? std::clamp(0.70f * ig, 0.f, 0.92f)
                        : std::clamp((0.35f + (imp_mph - 22.f) * 0.015f) * ig, 0.f, 0.85f);
                    if (g_rng.next() < mp) {
                        const uint64_t pb = pick_impact_mangle();
                        if (pb) {
                            limbs = pb;
                            std::snprintf(blast_what, sizeof blast_what, "ragdoll impact fracture (%.0f mph)", imp_mph);
                            what = blast_what;
                        }
                    }
                }
            }
        } else if (!is_molotov && ((!melee_blocked && tune.cut) || (src.type == TBlunt && g_cfg.mangled_limbs && g_cfg.blunt_mangles && g_cfg.melee_gore > 0.001f)) &&
                   part && part->limb >= 0) {
            const int lidx = part->limb;
            if (lidx >= 0 && lidx < 15 && is_bullet_gun) {
                // Round-count ballistic wound model:
                // 1 damage event = 1 round on that limb, with bounded +/-15% weapon punch bonus,
                // deterministic +/-25% per-ped organic variance, 40% adjacent-segment spillover,
                // exponential decay (8 s normal, 12 s bolt sniper), and minimum chain-hit guards.
                const PClass cls = src.weapon >= 0 ? kWeapons[src.weapon].cls : kTypeClass[src.type];
                const float half_life = src.type == TSniper ? 12.0f : 8.0f;
                const double dt = (std::max)(0.0, g_time - t.last_limb_at);
                // Decay wounds over time on living peds only; structural damage on corpses is permanent.
                if (dt > 0.0 && now > 0) {
                    const float decay = std::pow(0.5f, static_cast<float>(dt) / half_life);
                    for (float& d : t.limb_dmg) d *= decay;
                    if (dt > 12.0) {
                        for (uint8_t& c : t.chain_hits) c = 0;
                    } else {
                        if (t.limb_dmg[game::Head] < 0.05f) t.chain_hits[0] = 0;
                        if (t.limb_dmg[game::LHand] < 0.05f && t.limb_dmg[game::LForearm] < 0.05f && t.limb_dmg[game::LUpperArm] < 0.05f) t.chain_hits[1] = 0;
                        if (t.limb_dmg[game::RHand] < 0.05f && t.limb_dmg[game::RForearm] < 0.05f && t.limb_dmg[game::RUpperArm] < 0.05f) t.chain_hits[2] = 0;
                        if (t.limb_dmg[game::LFoot] < 0.05f && t.limb_dmg[game::LCalf] < 0.05f && t.limb_dmg[game::LThigh] < 0.05f) t.chain_hits[3] = 0;
                        if (t.limb_dmg[game::RFoot] < 0.05f && t.limb_dmg[game::RCalf] < 0.05f && t.limb_dmg[game::RThigh] < 0.05f) t.chain_hits[4] = 0;
                    }
                }
                const float ref_dmg = class_ref_dmg(cls);
                const float gh = src.hash ? game_hit(src.hash) : -1.f;
                const float weapon_dmg = gh > 0.f ? (gh * 150.f) : float(drop);
                const float w_mult = std::clamp(weapon_dmg / ref_dmg, 0.85f, 1.15f);
                // Strict 1 tick = 1 hit (never estimate multiple bullets from HP drop, since GTA VI
                // deals 101 HP on a single first rifle hit to unalerted peds).
                // On motionless corpses, 0.72x tempers 100%-on-target full-auto bursts without making arms spongy.
                const bool heavy_one_shot = (cls == PcBuck || cls == PcSawn || cls == PcLongBuck || cls == PcFifty);
                const float corpse_scale = (corpse_impact && !heavy_one_shot) ? 0.72f : 1.0f;
                const float round_val = w_mult * strength * corpse_scale;
                const int chain = limb_chain(lidx);
                if (chain >= 0 && t.chain_hits[chain] < 250) ++t.chain_hits[chain];

                const auto add_progress = [&](int seg, float weight) {
                    const int stp = part_kind(seg);
                    if (stp < 0 || tune.need[stp] >= kNever) return 0.f;
                    const float step = weight / (std::max)(tune.need[stp], 0.1f);
                    t.limb_dmg[seg] += step;
                    return step;
                };
                gun_step = add_progress(lidx, round_val);
                // Limb chain sharing: 65% between Forearm<->UpperArm and Calf<->Thigh on living peds so a
                // burst walking across a moving leg pools cleanly; 35% on corpses (plus full chain reset on sever).
                const float limb_spill = round_val * (corpse_impact ? 0.35f : 0.65f);
                const float ext_spill  = round_val * (corpse_impact ? 0.25f : 0.40f);
                switch (lidx) {
                case game::LHand:     add_progress(game::LForearm, ext_spill); break;
                case game::LForearm:  add_progress(game::LHand, ext_spill); add_progress(game::LUpperArm, limb_spill); break;
                case game::LUpperArm: add_progress(game::LForearm, limb_spill); break;
                case game::RHand:     add_progress(game::RForearm, ext_spill); break;
                case game::RForearm:  add_progress(game::RHand, ext_spill); add_progress(game::RUpperArm, limb_spill); break;
                case game::RUpperArm: add_progress(game::RForearm, limb_spill); break;
                case game::LFoot:     add_progress(game::LCalf, ext_spill); break;
                case game::LCalf:     add_progress(game::LFoot, ext_spill); add_progress(game::LThigh, limb_spill); break;
                case game::LThigh:    add_progress(game::LCalf, limb_spill); break;
                case game::RFoot:     add_progress(game::RCalf, ext_spill); break;
                case game::RCalf:     add_progress(game::RFoot, ext_spill); add_progress(game::RThigh, limb_spill); break;
                case game::RThigh:    add_progress(game::RCalf, limb_spill); break;
                default: break;
                }
                t.last_limb_at = g_time;

                gun_var = ped_limb_variance(t.id, lidx);
                gun_wmult = w_mult;
                gun_accum = t.limb_dmg[lidx];
                gun_target = cat_gore > 0.001f ? (gun_var / cat_gore) : kNever;
                gun_hits = chain >= 0 ? int(t.chain_hits[chain]) : 1;
                if (cat_gore <= 1.25f) {
                    if (corpse_impact && !heavy_one_shot) {
                        gun_min_hits = (tp == PartHead) ? 5
                                     : (tp == PartUpperArm || tp == PartThigh) ? 4
                                     : (tp == PartForearm || tp == PartCalf) ? 3 : 3;
                    } else {
                        gun_min_hits = class_min_hits(cls, tp);
                    }
                } else {
                    gun_min_hits = 1;
                }
                gun_logged = true;

                if (tune.need[tp] < kNever && cat_gore > 0.001f && gun_accum >= gun_target) {
                    if (gun_hits >= gun_min_hits) {
                        int cut_limb = lidx;
                        what = part->name;
                        // Point-blank shotgun pellet spread: 25% chance a hand/foot hit also takes the forearm/calf.
                        const bool is_shotgun = (cls == PcBuck || cls == PcSawn || cls == PcLongBuck);
                        if (is_shotgun && src.dist <= 4.0f && (tp == PartHand || tp == PartFoot) &&
                            g_rng.next() < std::clamp(0.25f * cat_gore, 0.f, 0.75f)) {
                            if (lidx == game::LHand)      { cut_limb = game::LForearm; what = "left forearm (pellet spread)"; }
                            else if (lidx == game::RHand) { cut_limb = game::RForearm; what = "right forearm (pellet spread)"; }
                            else if (lidx == game::LFoot) { cut_limb = game::LCalf;    what = "left calf (pellet spread)"; }
                            else if (lidx == game::RFoot) { cut_limb = game::RCalf;    what = "right calf (pellet spread)"; }
                        }
                        limbs = 1ull << cut_limb;
                        // Geometric buckshot pellet cone: when a shotgun severs a limb within 9 m,
                        // check if the opposite leg/foot (or arm) also lies inside the physical spread
                        // cone around the player's aim ray (e.g. aligned/crossed legs -> double sever!).
                        if (is_shotgun && src.by_player && src.dist <= 9.0f) {
                            const auto cam_p = g_inv.call<vise::Vec3>(vise::natives::CAMERA::GET_GAMEPLAY_CAM_COORD);
                            const auto cam_r = g_inv.call<vise::Vec3>(vise::natives::CAMERA::GET_GAMEPLAY_CAM_ROT, int32_t(2));
                            if (std::isfinite(cam_p.x) && std::isfinite(cam_r.x) && std::isfinite(cam_r.z)) {
                                const float cp = std::cos(cam_r.x);
                                const float fx = -std::sin(cam_r.z) * cp;
                                const float fy =  std::cos(cam_r.z) * cp;
                                const float fz =  std::sin(cam_r.x);
                                const float cone_r = (0.09f + 0.035f * src.dist) * std::clamp(cat_gore, 0.5f, 1.5f);
                                const float cone_r2 = cone_r * cone_r;
                                const int hit_ch = limb_chain(cut_limb);
                                for (uint32_t ref : kNearest) {
                                    const BonePart* bp = part_of(ref);
                                    if (!bp || bp->limb < 0) continue;
                                    const int bch = limb_chain(bp->limb);
                                    // Only check opposite leg (3<->4) or opposite arm (1<->2) so chest/head don't accidentally pop.
                                    const bool opp_pair = (hit_ch == 3 && bch == 4) || (hit_ch == 4 && bch == 3) ||
                                                          (hit_ch == 1 && bch == 2) || (hit_ch == 2 && bch == 1);
                                    if (!opp_pair || (t.cut & (1ull << bp->limb))) continue;
                                    vise::Vec3 bpos{};
                                    if (!bone_position(h, ref, bpos)) continue;
                                    const float apx = bpos.x - cam_p.x, apy = bpos.y - cam_p.y, apz = bpos.z - cam_p.z;
                                    const float proj = apx * fx + apy * fy + apz * fz;
                                    if (proj <= 0.3f || proj > 15.f) continue;
                                    const float cx = cam_p.x + fx * proj - bpos.x;
                                    const float cy = cam_p.y + fy * proj - bpos.y;
                                    const float cz = cam_p.z + fz * proj - bpos.z;
                                    if (cx * cx + cy * cy + cz * cz <= cone_r2) {
                                        limbs |= (1ull << bp->limb);
                                        what = "double limb (buckshot cone)";
                                        break;
                                    }
                                }
                            }
                        }
                    } else {
                        gun_held_min = true;
                    }
                }
                // Intermediate gunfire compound fracture: when sustained rifle/magnum/sniper fire reaches
                // >=42% of the sever threshold (or is held by min_hits), mangle the bone first; the next 1-2
                // rounds cleanly escalate to a full sever. (9mm has need=kNever for arms/legs, so untouched.)
                if (!limbs && g_cfg.mangled_limbs && tune.need[tp] < kNever && cat_gore > 0.001f &&
                    (gun_held_min || gun_accum >= 0.42f * gun_target)) {
                    const uint64_t pbit = partial_bit_for(lidx);
                    if (pbit && !(t.mangled & pbit) && !(t.cut & (1ull << lidx))) {
                        limbs = pbit;
                        what = "compound fracture (mangled limb)";
                    }
                }
            } else if (corpse_impact && corpse_melee_hit && src.type == TBlade && g_cfg.blade_dismember && g_cfg.melee_gore > 0.001f) {
                if (part && part->limb >= 0 && part->limb < 15) {
                    if (t.corpse_chop_hits[part->limb] < 250) ++t.corpse_chop_hits[part->limb];
                    const uint8_t chops = t.corpse_chop_hits[part->limb];
                    const PClass mcls = (src.weapon >= 0) ? kWeapons[src.weapon].cls : kTypeClass[src.type];
                    if (mcls == PcHeavyBlade) {
                        if (tp == PartHand || tp == PartFoot || tp == PartForearm || tp == PartCalf) {
                            limbs = 1ull << part->limb;
                            what = part->name;
                        } else if (tp == PartHead) {
                            if (chops >= (g_cfg.melee_gore >= 1.75f ? 1 : 2)) {
                                limbs = 1ull << game::Head;
                                what = "head (ground decapitation)";
                            } else {
                                apply_trauma_pack(h, TraumaKind::Blade, 0.85f, 1.0f);
                                if (g_cfg.blood_pools && effective_blood() > 0.01f) {
                                    trigger_bleeding_wound_vfx(h, joaat32("SKEL_Head"), 0.f, 0.f,
                                                               std::clamp(1.10f * effective_blood(), 0.40f, 1.80f));
                                }
                            }
                        } else if (tp == PartUpperArm || tp == PartThigh) {
                            if (chops >= (g_cfg.melee_gore >= 1.5f ? 1 : 2)) {
                                limbs = 1ull << part->limb;
                                what = part->name;
                            } else if (g_cfg.mangled_limbs) {
                                const uint64_t pb = partial_bit_for(part->limb);
                                if (pb && !(t.mangled & pb) && !(t.cut & (1ull << part->limb))) {
                                    limbs = pb;
                                    what = "heavy blade chop (mangled)";
                                }
                            }
                        }
                    } else {
                        // Light blades / knives: sever corpse hands or feet after repeated hacking.
                        if ((tp == PartHand || tp == PartFoot) &&
                            chops >= (g_cfg.melee_gore >= 1.5f ? 2 : 3)) {
                            limbs = 1ull << part->limb;
                            what = "blade sever (repeated cuts)";
                        }
                    }
                }
            } else if (!corpse && src.type == TBlade && g_cfg.blade_dismember && g_cfg.melee_gore > 0.001f &&
                       part && part->limb == game::Head &&
                       (src.weapon >= 0 && kWeapons[src.weapon].cls == PcHeavyBlade) &&
                       (now <= 0 || t.melee_hits >= 2 || raw_bone == joaat32("SKEL_Neck_1") ||
                        raw_bone == joaat32("SKEL_Neck0") || raw_bone == joaat32("SKEL_Neck1"))) {
                // Machete/Cleaver decapitation on living neck strikes, killing head blows, or 2nd+ head chops
                // (uses clean Head bit 0; HeadBlast is already excluded for TBlade).
                if (now <= 0 || t.melee_hits >= 2) {
                    limbs = 1ull << game::Head;
                    what = "head (blade decapitation)";
                }
            } else if (src.type == TBlunt && g_cfg.mangled_limbs && g_cfg.blunt_mangles && g_cfg.melee_gore > 0.001f &&
                       part && partial_bit_for(part->limb) != 0 &&
                       src.weapon >= 0 && kWeapons[src.weapon].hash != 0xE9578D10u &&
                       (!corpse || (corpse_impact && corpse_melee_hit))) {
                // Heavy blunt weapons (bats/crowbars/hammers, excluding Brass Knuckles) cause compound limb
                // fractures after 2 limb hits on both living targets and corpses.
                if (part->limb >= 0 && part->limb < 15 && t.corpse_chop_hits[part->limb] < 250) {
                    ++t.corpse_chop_hits[part->limb];
                }
                const uint8_t b_hits = (part->limb >= 0 && part->limb < 15) ? t.corpse_chop_hits[part->limb] : 0;
                if (b_hits >= 2 || t.melee_hits >= 2) {
                    const uint64_t pb = partial_bit_for(part->limb);
                    if (pb && !(t.mangled & pb) && !(t.cut & (1ull << part->limb))) {
                        limbs = pb;
                        what = "blunt crush (compound fracture)";
                    }
                }
            } else if (!melee_blocked && tune.cut && tune.need[tp] < kNever && hit >= bar(tp)) {
                limbs = 1ull << part->limb;
                what = part->name;
            }
        }
        const bool vest_stopped_chest = (!corpse && had_armour && is_bullet_gun && tp == TpTorso &&
                                         (cur_armour > 0.5f || armour_drop >= 1.0f));
        if (vest_stopped_chest && g_cfg.log) {
            logf(VISE_LOG_INFO, "overkill: [%.2fs] tactical vest hit (armour %.0f->%.0f%s)",
                 g_time, prev_armour, cur_armour, cur_armour <= 0.5f ? ", VEST BROKEN" : "");
        }
        bool helmet_saved = false;
        if (!corpse && !t.props_knocked && is_bullet_gun && tp == PartHead) {
            const float head_armour = g_inv.call<float>(vise::natives::PED::_GET_PED_ARMOUR_ON_BODY_PART, h, int32_t(0));
            const PClass hcls = src.weapon >= 0 ? kWeapons[src.weapon].cls : kTypeClass[src.type];
            if (std::isfinite(head_armour) && head_armour > 0.5f &&
                (hcls == PcSmall || hcls == PcPistol || hcls == PcMagnum || (src.type == TShotgun && src.dist > 10.f))) {
                helmet_saved = true;
                t.props_knocked = true;
                g_inv.invoke_void(vise::natives::PED::KNOCK_OFF_PED_PROP, h, false, true, true, true);
                limbs &= ~kHeadMask;
                if (now > 0 && !g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h)) {
                    vise::Vec3 hpos = at;
                    bone_position(h, joaat32("SKEL_Head"), hpos);
                    g_inv.invoke_void(TRIGGER_PED_FLINCH_AT_COORD, h, hpos, int32_t(0));
                    t.last_flinch_at = g_time;
                }
                if (g_cfg.log) {
                    logf(VISE_LOG_INFO, "overkill: [%.2fs] helmet save: knocked helmet off (blocked low-caliber skull burst)", g_time);
                }
            }
        }
        const bool rolled_off = limbs && g_cfg.dismember_chance < 99.9f && g_rng.next() * 100.f >= g_cfg.dismember_chance;
        if (rolled_off) limbs = 0;
        const bool whole = limbs == game::burst_mask;
        const uint64_t wanted = limbs;
        limbs &= ~(t.cut | t.mangled | t.blocked | partial_mask_blocked_by(t.cut)); // already severed, mangled, or outfit-blocked parts skipped
        char by[112];
        if (src.weapon >= 0) {
            if (corpse_impact) std::snprintf(by, sizeof by, "%s (%s, %.0f m, %s %.2fm)", kWeapons[src.weapon].name, kTypeNames[src.type], src.dist, corpse_hit_src, corpse_hit_bone_err);
            else std::snprintf(by, sizeof by, "%s (%s, %.0f m%s)", kWeapons[src.weapon].name, kTypeNames[src.type], src.dist, corpse ? ", corpse" : "");
        } else {
            if (corpse_impact) std::snprintf(by, sizeof by, "%s (%.0f m, %s %.2fm)", kTypeNames[src.type], src.dist, corpse_hit_src, corpse_hit_bone_err);
            else std::snprintf(by, sizeof by, "%s (%.0f m%s)", kTypeNames[src.type], src.dist, corpse ? ", corpse" : "");
        }
        auto apply_bullet_wounds = [&](bool full_sever_coming) {
            if (!is_bullet_gun || is_molotov) return;
            if (vest_stopped_chest && cur_armour > 0.5f) return;
            const PClass bcls = src.weapon >= 0 ? kWeapons[src.weapon].cls : kTypeClass[src.type];
            float wmult = 1.15f;
            switch (bcls) {
            case PcSmall:        wmult = 0.95f; break;
            case PcPistol:       wmult = 1.10f; break;
            case PcIntermediate: wmult = 1.30f; break;
            case PcFull:
            case PcMagnum:       wmult = 1.45f; break;
            case PcBuck:
            case PcSawn:
            case PcLongBuck:
            case PcSniper:
            case PcFifty:        wmult = 1.55f; break;
            default:             wmult = 1.20f; break;
            }
            wounds::apply_hit(i, pool.capacity, h, part, (std::max)(drop, int32_t(1)), t.max_health, now,
                              false, false, corpse ? "corpse-gunshot" : "gunshot",
                              true, src.type == TShotgun, wmult);
            const float bi = effective_blood();
            if (bi > 0.01f && g_time - t.last_wound_vfx_at >= 0.10) {
                t.last_wound_vfx_at = g_time;
                if (!g_packs.gunshot.empty()) {
                    apply_trauma_pack(h, TraumaKind::Gunshot, 0.0f, std::clamp(wmult, 0.9f, 1.6f));
                }
                const bool heavy_cal = (src.type == TShotgun || src.type == TSniper || src.type == TMg ||
                                        bcls == PcFull || bcls == PcMagnum || bcls == PcIntermediate);
                if (heavy_cal || corpse) {
                    apply_trauma_pack(h, TraumaKind::BloodSoak, 0.0f, std::clamp(0.85f * bi, 0.70f, 1.40f));
                }
                if (!full_sever_coming && g_cfg.blood_pools && raw_bone != 0) {
                    const float base_vfx = (src.type == TShotgun || src.type == TSniper || tp == PartHead) ? 1.05f
                                         : (bcls == PcIntermediate || bcls == PcFull || bcls == PcMagnum) ? 0.78f
                                         : 0.58f;
                    const float vfx_scale = std::clamp(base_vfx * bi * g_cfg.gunshot_blood, 0.25f, 1.40f);
                    float bdx = 0.f, bdy = 0.f;
                    if (src.by_player) {
                        const float vx = at.x - player_pos.x, vy = at.y - player_pos.y;
                        const float vl = std::sqrt(vx * vx + vy * vy);
                        if (vl > 0.15f) { bdx = vx / vl; bdy = vy / vl; }
                    }
                    // Spread per-shot entry wounds across the outer bone surface instead of stacking at (0,0,0).
                    const float spread = (!part || part->limb < 0) ? 0.075f : 0.035f;
                    const vise::Vec3 off{
                        (g_rng.next() * 2.f - 1.f) * spread,
                        (g_rng.next() * 2.f - 1.f) * spread,
                        (g_rng.next() * 2.f - 1.f) * spread
                    };
                    trigger_bleeding_wound_vfx(h, raw_bone, bdx, bdy, vfx_scale, off);
                }
            }
        };
        auto apply_combat_maiming = [&](bool arm_shattered, bool leg_shattered) {
            if (!g_cfg.combat_maiming || corpse) return;
            // Hat, glasses, and helmet knockoff on head/neck hits, blasts, or heavy impacts.
            if (!t.props_knocked &&
                (tp == PartHead || explosive || src.type == TVehicle ||
                 veh_contact == vehicle_impacts::Event::World)) {
                t.props_knocked = true;
                g_inv.invoke_void(vise::natives::PED::KNOCK_OFF_PED_PROP, h, false, true, true, true);
                if (g_cfg.log) {
                    logf(VISE_LOG_INFO, "overkill: [%.2fs] combat maim: knocked off hat/props", g_time);
                }
            }
            if (now <= 0) return;
            const bool real_hit = is_bullet_gun || src.type == TBlade || explosive ||
                                  src.type == TVehicle || arm_shattered || leg_shattered ||
                                  (!src.unarmed && hit >= 0.18f);
            if (!real_hit) return;
            const bool in_veh = g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, h, false);
            const int l = part ? part->limb : -1;
            const bool arm_hit = arm_shattered || (l >= game::LHand && l <= game::RUpperArm);
            const bool leg_hit = leg_shattered || (l >= game::LFoot && l <= game::RThigh);
            if (arm_hit) {
                const bool hand_or_forearm = arm_shattered || l == game::LHand || l == game::RHand ||
                                             l == game::LForearm || l == game::RForearm;
                const uint8_t inc = hand_or_forearm ? 2 : 1;
                t.arm_maim = static_cast<uint8_t>((std::min)(3, int(t.arm_maim) + int(inc)));
                const int32_t acc = (t.arm_maim >= 3) ? 3 : (t.arm_maim == 2) ? 10 : 25;
                const int32_t rate = (t.arm_maim >= 3) ? 15 : (t.arm_maim == 2) ? 30 : 55;
                g_inv.invoke_void(vise::natives::PED::SET_PED_ACCURACY, h, acc);
                g_inv.invoke_void(vise::natives::PED::SET_PED_SHOOT_RATE, h, rate);
                bool dropped = false;
                if (!in_veh && g_inv.call<bool>(vise::natives::WEAPON::IS_PED_ARMED, h, int32_t(7))) {
                    const bool left_side = (l == game::LHand || l == game::LForearm || l == game::LUpperArm);
                    bool can_disarm = true;
                    if (left_side && !arm_shattered) {
                        auto cur_w = vise::game::Weapon(g_inv).current_weapon(h);
                        can_disarm = cur_w && g_inv.call<bool>(WEAPON_IS_TWO_HANDED, *cur_w);
                    }
                    if (can_disarm) {
                        const bool right_side = (l == game::RHand || l == game::RForearm);
                        const float drop_p = (arm_shattered || t.arm_maim >= 3) ? 1.0f
                                           : right_side ? 0.75f
                                           : hand_or_forearm ? 0.50f
                                           : 0.30f;
                        if (drop_p >= 0.999f || g_rng.next() < drop_p) {
                            g_inv.invoke_void(vise::natives::WEAPON::MAKE_PED_DROP_WEAPON, h, true, int32_t(0), false, false);
                            dropped = true;
                        }
                    }
                }
                if (g_cfg.log) {
                    logf(VISE_LOG_INFO, "overkill: [%.2fs] combat maim: arm hit (%s, lvl=%u, acc=%d, rate=%d%s)",
                         g_time, part ? part->name : "arm", unsigned(t.arm_maim), acc, rate,
                         dropped ? ", DROPPED WEAPON" : "");
                }
            }
            if (leg_hit) {
                if (t.leg_hits < 250) ++t.leg_hits;
                g_inv.invoke_void(FAKE_SET_PED_LOCO_INJURED, h, true, 1.0f);
                g_inv.invoke_void(SET_PED_MOVE_RATE_OVERRIDE, h, 0.65f);
                if (g_time + 45.0 > t.limp_until) t.limp_until = g_time + 45.0;
                const PClass lcls = is_bullet_gun
                    ? (src.weapon >= 0 ? kWeapons[src.weapon].cls : kTypeClass[src.type])
                    : PcNone;
                const bool heavy_leg = leg_shattered || explosive || src.type == TShotgun ||
                                       src.type == TSniper || src.type == TMg ||
                                       lcls == PcIntermediate || lcls == PcFull || lcls == PcMagnum ||
                                       t.leg_hits >= 2;
                if (heavy_leg && !in_veh && g_time - t.last_buckle_at >= 2.5 &&
                    !g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h) &&
                    !g_inv.call<bool>(IS_PED_DYING, h)) {
                    t.last_buckle_at = g_time;
                    drop_limp(h, 900);
                    if (g_cfg.log) {
                        logf(VISE_LOG_INFO, "overkill: [%.2fs] combat maim: leg buckle & limp (%s, hits=%u)",
                             g_time, part ? part->name : "leg", unsigned(t.leg_hits));
                    }
                }
            }
            if (!in_veh && !leg_hit && g_time - t.last_flinch_at >= 0.45 &&
                !g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h) &&
                !g_inv.call<bool>(IS_PED_DYING, h)) {
                vise::Vec3 flinch_pos = at;
                if (raw_bone != 0) bone_position(h, raw_bone, flinch_pos);
                g_inv.invoke_void(TRIGGER_PED_FLINCH_AT_COORD, h, flinch_pos, int32_t(0));
                t.last_flinch_at = g_time;
            }
        };
        if (!limbs) {
            // Non-dismemberment directional gunshot splatter (living + corpse bullet hits, throttled per ped).
            if ((!corpse || corpse_impact) && is_bullet_gun && !(vest_stopped_chest && cur_armour > 0.5f) &&
                g_time - t.last_splat_at >= 0.14) {
                t.last_splat_at = g_time;
                const PClass gcls = src.weapon >= 0 ? kWeapons[src.weapon].cls : kTypeClass[src.type];
                const vise::Vec3 shooter_pos = src.by_player ? player_pos : at;
                spill_gunshot(h, at, shooter_pos, src.type, int(gcls), tp == PartHead, now <= 0);
            }
            // Only genuinely penetrating / catastrophic trauma can trigger a fatal torso bleed-out
            // ("badly hurt" -> 4-stage growing blood pool + 30s bleed-out death). Never trigger on
            // unarmed fists, blunt melee, pistol-whips, falls/shoves, slow bumps, or non-lethal 10 HP KOs.
            const bool lethal_bleed_src = is_bullet_gun || src.type == TBlade || explosive ||
                                          (src.type == TVehicle && src.veh_mph >= 25.f);
            const bool unconscious_ko = (now > 0 && now <= 10) && !g_inv.call<bool>(IS_PED_DYING, h);
            const bool hurt = lethal_bleed_src && !blunt && !unconscious_ko && !(vest_stopped_chest && cur_armour > 0.5f) &&
                              tp == TpTorso && hit >= tune.need[TpTorso] && (!was_down_before_hit || is_bleeding(h));
            if (g_cfg.log) {
                if (gun_logged) {
                    char target_s[24];
                    if (tune.need[tp] >= kNever || gun_target >= kNever) std::snprintf(target_s, sizeof target_s, "never");
                    else std::snprintf(target_s, sizeof target_s, "%.2f", gun_target);
                    logf(VISE_LOG_INFO,
                         "overkill: [%.2fs] %s hp=%d->%d/%d (drop=%d) on %s: +%.2f -> %.2f/%s (hits=%d/%d, var=%.2f, w=%.2f, str=%.0f%%) -> %s",
                         g_time, by, pre_hp, now, t.max_health, drop, part ? part->name : "unknown",
                         gun_step, gun_accum, target_s, gun_hits, gun_min_hits, gun_var, gun_wmult, strength * 100.f,
                         rolled_off ? "rolled off" : wanted ? "already gone" : gun_held_min ? "held by min_hits" : "left intact");
                } else {
                    // a body hit that is no direct blast can only put them down, which is not scaled
                    const float need = tp == TpTorso && !direct_blast ? tune.need[tp] : bar(tp);
                    char needs[24];
                    if (need >= kNever || (!tune.cut && tp != TpTorso)) std::snprintf(needs, sizeof needs, "never");
                    else std::snprintf(needs, sizeof needs, "%.0f%%", need * 100.f);
                    logf(VISE_LOG_INFO, "overkill: [%.2fs] %s hp=%d->%d/%d (drop=%d) on %s (%.0f%% at %.0f%% str, needs %s) -> %s",
                         g_time, by, pre_hp, now, t.max_health, drop, part ? part->name : "unknown part", hit * 100.f, strength * 100.f, needs,
                         rolled_off ? "rolled off" : wanted ? "already gone" : hurt ? "badly hurt" : "left intact");
                }
            }
            // Apply per-shot bullet wounds on both living peds and shot corpses.
            if (is_bullet_gun && !unconscious_ko && (!corpse || corpse_impact)) {
                apply_bullet_wounds(false);
            }
            if (!unconscious_ko && !is_molotov) {
                apply_combat_maiming(false, false);
            }
            // Apply verified character trauma decals (road rash, blade lacerations, blast marks) and 7-zone
            // anatomical wounds on non-dismembering non-bullet hits (also enabled for corpse melee stabs/strikes).
            if ((!corpse || (corpse_impact && corpse_melee_hit)) && drop > 0 && !is_bullet_gun) {
                const bool veh_or_crash = (src.type == TVehicle) || has_veh_contact;
                if (veh_or_crash && hit >= 0.15f)
                    apply_trauma_pack(h, TraumaKind::Vehicle, std::clamp(hit * 1.4f, 0.30f, 1.0f), 1.0f);
                else if (src.type == TBlade && (hit >= 0.12f || corpse_melee_hit)) {
                    apply_trauma_pack(h, TraumaKind::Blade, 0.0f, 1.5f);
                    const float bi = effective_blood();
                    if (g_cfg.blood_pools && bi > 0.01f && (hit >= 0.25f || corpse_melee_hit) && g_time - t.last_splat_at >= 0.35) {
                        t.last_splat_at = g_time;
                        apply_trauma_pack(h, TraumaKind::BloodSoak, 0.0f, 1.35f);
                        const vise::Vec3 fl = floor_at_ped(h, at);
                        const float a = g_rng.next() * 6.2831853f;
                        const float r = 0.15f + 0.35f * g_rng.next();
                        add_blood_pool_safe({fl.x + std::cos(a) * r, fl.y + std::sin(a) * r, fl.z});
                        if (raw_bone != 0) {
                            trigger_bleeding_wound_vfx(h, raw_bone, 0.f, 0.f, std::clamp(0.85f * bi, 0.25f, 1.8f));
                        }
                    }
                }
                else if (src.type == TBlunt && src.weapon >= 0 && kWeapons[src.weapon].hash != 0xE9578D10u &&
                         (corpse_melee_hit || (tp == PartHead && (now <= 0 || t.melee_hits >= 2)))) {
                    apply_trauma_pack(h, TraumaKind::FaceBlunt, 0.0f, 1.3f);
                    const float bi = effective_blood();
                    if (g_cfg.blood_pools && bi > 0.01f && g_time - t.last_splat_at >= 0.35) {
                        t.last_splat_at = g_time;
                        const bool is_head = (tp == PartHead);
                        vise::Vec3 anchor = at;
                        const uint32_t bhash = is_head ? joaat32("SKEL_Head") : raw_bone;
                        if (bhash != 0) bone_position(h, bhash, anchor);
                        const vise::Vec3 fl = floor_at_ped(h, anchor);
                        if (is_head) {
                            apply_trauma_pack(h, TraumaKind::BloodSoak, 0.0f, 1.25f);
                            if (corpse_melee_hit) {
                                for (int p = 0; p < 3; ++p) {
                                    const float a = g_rng.next() * 6.2831853f;
                                    const float r = 0.06f + 0.26f * g_rng.next();
                                    add_blood_pool_safe({fl.x + std::cos(a) * r, fl.y + std::sin(a) * r, fl.z});
                                }
                            } else if (now <= 10) {
                                t.head_blood_pending = true;
                                t.head_blood_at = g_time;
                            }
                            trigger_bleeding_wound_vfx(h, joaat32("SKEL_Head"), 0.f, 0.f,
                                                       std::clamp(0.95f * bi, 0.35f, 1.70f));
                        } else {
                            add_blood_pool_safe(fl);
                        }
                    }
                }
                else if (explosive && hit >= 0.20f)
                    apply_trauma_pack(h, TraumaKind::Blast, std::clamp(hit * 1.3f, 0.35f, 1.0f), 1.0f);

                if ((!blunt || corpse_melee_hit) && !src.unarmed && !unconscious_ko && !is_molotov &&
                    veh_contact != vehicle_impacts::Event::World) {
                    const char* wtag = explosive ? "explosion"
                                     : veh_or_crash ? "impact"
                                     : src.type == TBlade ? (corpse ? "corpse-blade" : "blade")
                                     : corpse_melee_hit ? "corpse-blunt" : "hit";
                    wounds::apply_hit(i, pool.capacity, h, part, drop, t.max_health, now,
                                      explosive, veh_or_crash, wtag);
                }
            }
            // badly hurt in the body: down into the dying state
            if (hurt && now > 0 && g_cfg.fatal_cuts && g_cfg.dying) {
                start_bleeding(h, "badly hurt", false, false, false, t.chest_trauma, t.gut_trauma, raw_bone, src.by, src.hash);
            }
            if (!corpse) g_inv.invoke_void(vise::natives::ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY, h);
            continue;
        }

        // Directional limb impulse & spin (cut_push.hpp): away from shot/blast/car motion, grounded on drops/crushes.
        const bool fast_car = src.type == TVehicle && src.veh_mph >= 110.f;
        const bool falls = !whole && !fast_car && g_rng.next() < tune.drop;
        const cut_push::Push push = push_for(h, src, at, part, i, blast && explosive, whole,
                                             std::clamp(hit * strength, 0.f, 1.f), falls);
        const uint64_t pre_severed = limbs & ~kPartialMask;
        // For non-head, non-burst living full cuts on standing peds (dying=0), set dies-when-injured=false and
        // clamp HP <= 45 BEFORE game::submit() so the dismemberment pass doesn't kill them next frame.
        // Pure compound fractures (kPartialMask only) are natively non-fatal and don't force 45 HP.
        const bool pre_limb_protect = !corpse && now > 0 && g_cfg.fatal_cuts && g_cfg.dying &&
                                      pre_severed != 0 && !fatal_limb_loss(pre_severed, whole) && !is_bleeding(h);
        const int32_t pre_cut_hp = now;
        if (pre_limb_protect) {
            PendingCut* existing_pc = nullptr;
            for (auto& ep : g_pending_cuts) {
                if (ep.slot == i && ep.id == id) { existing_pc = &ep; break; }
            }
            const bool hf = (pre_severed & ~kSmallMask) == 0;
            if (!existing_pc) {
                enter_dying(h, hf, !hf);
                if (now > 49) {
                    const uint32_t dmg_wep = src.hash ? src.hash : joaat32("WEAPON_FALL");
                    g_inv.invoke_void(vise::natives::PED::APPLY_DAMAGE_TO_PED, h, int32_t(now - 45), int32_t(0),
                                      src.by, false, dmg_wep);
                    const int32_t post_hp = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, h);
                    if (post_hp > 45) {
                        g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, h, int32_t(45), vise::NativeHandle{}, false, false);
                    }
                } else if (now > 45) {
                    g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, h, int32_t(45), vise::NativeHandle{}, false, false);
                }
            }
            if (existing_pc || (pre_cut_hp > 49 && g_pending_cuts.size() < 16)) {
                float sdx = 0.f, sdy = 0.f;
                bool has_sdir = false;
                if (src.by_player) {
                    sdx = at.x - player_pos.x;
                    sdy = at.y - player_pos.y;
                    const float slen = std::sqrt(sdx * sdx + sdy * sdy);
                    if (slen > 0.15f) { sdx /= slen; sdy /= slen; has_sdir = true; }
                } else if (src.type == TVehicle) {
                    const auto vvel = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_VELOCITY, h, int32_t(0));
                    const float vlen = std::sqrt(vvel.x * vvel.x + vvel.y * vvel.y);
                    if (vlen > 0.5f) { sdx = vvel.x / vlen; sdy = vvel.y / vlen; has_sdir = true; }
                }
                const bool ped_burning = (t.burn_start > 0.0) ||
                                         g_inv.call<bool>(vise::natives::FIRE::IS_ENTITY_ON_FIRE, h);
                const uint32_t submit_effect = (g_cfg.charred_wounds && (explosive || ped_burning))
                                                   ? game::kEffectCharred
                                                   : 0u;
                if (existing_pc) {
                    existing_pc->limbs |= limbs;
                    existing_pc->whole = existing_pc->whole || whole;
                    existing_pc->chest_trauma = existing_pc->chest_trauma || t.chest_trauma;
                    existing_pc->gut_trauma = existing_pc->gut_trauma || t.gut_trauma;
                    if (submit_effect) existing_pc->submit_effect = submit_effect;
                } else {
                    PendingCut pc{};
                    pc.slot = i;
                    pc.id = id;
                    pc.ped = h;
                    pc.limbs = limbs;
                    pc.push = push;
                    pc.submit_effect = submit_effect;
                    pc.raw_bone = raw_bone;
                    pc.whole = whole;
                    pc.chest_trauma = t.chest_trauma;
                    pc.gut_trauma = t.gut_trauma;
                    pc.sdx = sdx;
                    pc.sdy = sdy;
                    pc.has_sdir = has_sdir;
                    pc.pre_cut_hp = pre_cut_hp;
                    pc.attacker = src.by;
                    pc.weapon_hash = src.hash;
                    pc.queued_at = g_time;
                    std::snprintf(pc.what, sizeof pc.what, "%s", what ? what : "limb");
                    std::snprintf(pc.by, sizeof pc.by, "%s", by);
                    g_pending_cuts.push_back(pc);
                }
                if (is_bullet_gun && (!corpse || corpse_impact)) {
                    apply_bullet_wounds(true);
                }
                {
                    constexpr uint64_t kArmAny = (0x3Full << 3) | (1ull << game::LUpperArmPartial) |
                                                 (1ull << game::LForearmPartial) | (1ull << game::RUpperArmPartial) |
                                                 (1ull << game::RForearmPartial);
                    constexpr uint64_t kLegAny = kLegMask | kPartialLegMask;
                    apply_combat_maiming((limbs & kArmAny) != 0, (limbs & kLegAny) != 0);
                }
                t.health = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, h);
                g_inv.invoke_void(vise::natives::ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY, h);
                continue;
            }
        }
        // Promote eligible heavy headshots, explosions, and high-speed impacts from clean Head (bit 0)
        // to engine HeadBlast (bit 1, skull burst), with automatic fallback to clean Head if an outfit rejects it.
        if (!helmet_saved && g_cfg.head_blast && (limbs & (1ull << game::Head)) && !(t.cut & kHeadMask) && src.type != TBlade) {
            bool use_head_blast = false;
            if (explosive) {
                use_head_blast = true;
            } else if (is_bullet_gun) {
                const PClass hcls = src.weapon >= 0 ? kWeapons[src.weapon].cls : kTypeClass[src.type];
                if (src.type == TShotgun || hcls == PcFull || hcls == PcMagnum ||
                    hcls == PcSniper || hcls == PcFifty || g_cfg.gun_gore_scale >= 2.0f) {
                    use_head_blast = true;
                } else if (hcls == PcIntermediate) {
                    use_head_blast = (src.dist <= 12.f || g_rng.next() < 0.65f);
                }
            } else if (src.type == TVehicle && src.veh_mph >= 55.f) {
                use_head_blast = true;
            }
            if (use_head_blast) {
                limbs = (limbs & ~(1ull << game::Head)) | (1ull << game::HeadBlast);
                if (limbs == (1ull << game::HeadBlast)) what = "head (HeadBlast)";
            }
        }
        const bool ped_burning = (t.burn_start > 0.0) ||
                                 g_inv.call<bool>(vise::natives::FIRE::IS_ENTITY_ON_FIRE, h);
        const uint32_t submit_effect = (g_cfg.charred_wounds && (explosive || ped_burning))
                                           ? game::kEffectCharred
                                           : 0u;
        int result = game::submit(id, g_player_id, limbs, push, false, submit_effect);
        // If an outfit/head mesh rejects HeadBlast (bit 1), fall back cleanly to standard Head (bit 0).
        if (result == 0 && (limbs & (1ull << game::HeadBlast))) {
            const uint64_t hfb = (limbs & ~(1ull << game::HeadBlast)) | (1ull << game::Head);
            const int hfb_res = game::submit(id, g_player_id, hfb, push, false, submit_effect);
            if (hfb_res == 1) {
                limbs = hfb;
                result = 1;
                if (limbs == (1ull << game::Head)) what = "head (decap fallback)";
            }
        }
        // On peds wearing long pants, sleeves, dresses, or skirts, the engine rejects mid-limb Calf/Forearm
        // cuts when the outfit mesh lacks that split. Try parent whole-limb first (hip/shoulder), then
        // distal ankle/wrist (foot/hand) for dress/skirt/coat outfits that only have extremity splits.
        if (result == 0 && !whole) {
            uint64_t fb = 0;
            for (int b = 0; b <= 22; ++b) {
                if (!(limbs & (1ull << b))) continue;
                int nb = b;
                if (b == game::LForearm) nb = game::LUpperArm;
                else if (b == game::RForearm) nb = game::RUpperArm;
                else if (b == game::LCalf) nb = game::LThigh;
                else if (b == game::RCalf) nb = game::RThigh;
                else if (b == game::LForearmPartial) nb = game::LUpperArmPartial;
                else if (b == game::RForearmPartial) nb = game::RUpperArmPartial;
                else if (b == game::LCalfPartial) nb = game::LThighPartial;
                else if (b == game::RCalfPartial) nb = game::RThighPartial;
                fb |= (1ull << nb);
            }
            fb &= ~(t.cut | t.mangled | t.blocked | partial_mask_blocked_by(t.cut));
            if (fb && fb != limbs) {
                const int fb_res = game::submit(id, g_player_id, fb, push, false, submit_effect);
                if (fb_res == 1) {
                    limbs = fb;
                    result = 1;
                    if (fb == (1ull << game::LUpperArm)) what = "left arm (whole-limb fallback)";
                    else if (fb == (1ull << game::RUpperArm)) what = "right arm (whole-limb fallback)";
                    else if (fb == (1ull << game::LThigh)) what = "left leg (whole-limb fallback)";
                    else if (fb == (1ull << game::RThigh)) what = "right leg (whole-limb fallback)";
                    else if (fb & kPartialMask) what = "compound fracture (whole-limb fallback)";
                }
            }
            // Second fallback: distal extremity (ankle/wrist) for dress/skirt/coat outfits that reject both mid & upper limb.
            if (result == 0 && !(limbs & kPartialMask)) {
                uint64_t dfb = 0;
                for (int b = 0; b < 15; ++b) {
                    if (!(limbs & (1ull << b))) continue;
                    int nb = -1;
                    if (b == game::LForearm || b == game::LUpperArm) nb = game::LHand;
                    else if (b == game::RForearm || b == game::RUpperArm) nb = game::RHand;
                    else if (b == game::LCalf || b == game::LThigh) nb = game::LFoot;
                    else if (b == game::RCalf || b == game::RThigh) nb = game::RFoot;
                    if (nb >= 0) dfb |= (1ull << nb);
                }
                dfb &= ~(t.cut | t.blocked);
                if (dfb && dfb != limbs) {
                    const int dfb_res = game::submit(id, g_player_id, dfb, push, false, submit_effect);
                    if (dfb_res == 1) {
                        limbs = dfb;
                        result = 1;
                        if (dfb == (1ull << game::LHand)) what = "left hand (outfit fallback)";
                        else if (dfb == (1ull << game::RHand)) what = "right hand (outfit fallback)";
                        else if (dfb == (1ull << game::LFoot)) what = "left foot (outfit fallback)";
                        else if (dfb == (1ull << game::RFoot)) what = "right foot (outfit fallback)";
                    }
                }
            }
        }
        if (result != 1) {
            if ((limbs & kPartialMask) && !(limbs & ~kPartialMask)) {
                // Outfit mesh lacks this partial drawable; mark attempted so follow-up shots don't retry it.
                t.mangled |= (limbs & kPartialMask);
            } else if (!whole && (limbs & ~kPartialMask)) {
                // Outfit mesh lacks stump geometry for this limb: record blocked so repeated bursts don't spam
                // submit(), and still emit blood splatter & wound soak so shots visibly chew up the limb.
                t.blocked |= (limbs & ~kPartialMask);
                if (g_cfg.blood_pools && effective_blood() > 0.01f && g_time - t.last_splat_at >= 0.20) {
                    t.last_splat_at = g_time;
                    if (is_bullet_gun) {
                        const PClass gcls = src.weapon >= 0 ? kWeapons[src.weapon].cls : kTypeClass[src.type];
                        spill_gunshot(h, at, src.by_player ? player_pos : at, src.type, int(gcls), tp == PartHead, now <= 0);
                    }
                    apply_trauma_pack(h, TraumaKind::BloodSoak, std::clamp(0.35f * effective_blood(), 0.20f, 1.0f), 1.0f);
                }
            }
        }
        if (pre_limb_protect && result != 1) {
            // Cut rejected by outfit mesh: restore pre-cut health & injury flags cleanly.
            g_inv.invoke_void(SET_PED_DIES_WHEN_INJURED, h, true);
            g_inv.invoke_void(SET_PED_MIN_INJURY_LEVEL, h, int32_t(0));
            if (pre_cut_hp > 45) {
                g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_HEALTH, h, pre_cut_hp, vise::NativeHandle{}, false, false);
            }
        }
        if (result == 1) {
            const uint64_t severed = limbs & ~kPartialMask;
            const uint64_t mangled_new = limbs & kPartialMask;
            const bool partial_only = (severed == 0 && mangled_new != 0);
            t.cut |= severed;
            if (severed & kHeadMask) t.cut |= kHeadMask;
            t.mangled |= mangled_new;
            if (src.type == TVehicle || veh_contact == vehicle_impacts::Event::World) t.last_veh_cut_at = g_time;
            if (severed != 0 && part && part->limb >= 0 && part->limb < 15) {
                // On distal hand/foot severs, keep 50% of parent forearm/calf progress so continuing to spray
                // up an arm or leg transitions smoothly; on full mid/proximal limb severs, reset the chain.
                const int ch = limb_chain(part->limb);
                const bool distal_only = (severed & ~kSmallMask) == 0;
                if (ch == 0) {
                    t.limb_dmg[game::Head] = 0.f;
                } else if (distal_only) {
                    if (ch == 1)      { t.limb_dmg[game::LHand] = 0.f; t.limb_dmg[game::LForearm] *= 0.5f; }
                    else if (ch == 2) { t.limb_dmg[game::RHand] = 0.f; t.limb_dmg[game::RForearm] *= 0.5f; }
                    else if (ch == 3) { t.limb_dmg[game::LFoot] = 0.f; t.limb_dmg[game::LCalf]    *= 0.5f; }
                    else if (ch == 4) { t.limb_dmg[game::RFoot] = 0.f; t.limb_dmg[game::RCalf]    *= 0.5f; }
                } else if (ch == 1) {
                    t.limb_dmg[game::LHand] = t.limb_dmg[game::LForearm] = t.limb_dmg[game::LUpperArm] = 0.f;
                } else if (ch == 2) {
                    t.limb_dmg[game::RHand] = t.limb_dmg[game::RForearm] = t.limb_dmg[game::RUpperArm] = 0.f;
                } else if (ch == 3) {
                    t.limb_dmg[game::LFoot] = t.limb_dmg[game::LCalf] = t.limb_dmg[game::LThigh] = 0.f;
                } else if (ch == 4) {
                    t.limb_dmg[game::RFoot] = t.limb_dmg[game::RCalf] = t.limb_dmg[game::RThigh] = 0.f;
                }
                if (ch >= 0) t.chain_hits[ch] = distal_only ? 1 : 0;
            }
            if (severed != 0 && (corpse || now <= 0)) {
                // Brief anti-double-pop cooldown without swallowing sustained full-auto sprays on corpses.
                t.hold_until = (std::max)(t.hold_until, g_time + 0.30);
            }
            // Mark distal segments gone too so severed stumps don't re-trigger distal bone matches.
            if (severed & (1ull << game::LUpperArm)) t.cut |= (1ull << game::LForearm) | (1ull << game::LHand);
            if (severed & (1ull << game::LForearm))  t.cut |= (1ull << game::LHand);
            if (severed & (1ull << game::RUpperArm)) t.cut |= (1ull << game::RForearm) | (1ull << game::RHand);
            if (severed & (1ull << game::RForearm))  t.cut |= (1ull << game::RHand);
            if (severed & (1ull << game::LThigh))    t.cut |= (1ull << game::LCalf) | (1ull << game::LFoot);
            if (severed & (1ull << game::LCalf))     t.cut |= (1ull << game::LFoot);
            if (severed & (1ull << game::RThigh))    t.cut |= (1ull << game::RCalf) | (1ull << game::RFoot);
            if (severed & (1ull << game::RCalf))     t.cut |= (1ull << game::RFoot);
            ++g_bursts;
            float sdx = 0.f, sdy = 0.f;
            bool has_sdir = false;
            if (src.by_player) {
                sdx = at.x - player_pos.x;
                sdy = at.y - player_pos.y;
                const float slen = std::sqrt(sdx * sdx + sdy * sdy);
                if (slen > 0.15f) { sdx /= slen; sdy /= slen; has_sdir = true; }
            } else if (src.type == TVehicle) {
                const auto vvel = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_VELOCITY, h, int32_t(0));
                const float vlen = std::sqrt(vvel.x * vvel.x + vvel.y * vvel.y);
                if (vlen > 0.5f) { sdx = vvel.x / vlen; sdy = vvel.y / vlen; has_sdir = true; }
            }
            if (severed != 0) {
                queue_aftermath(h, severed, whole, now > 0, sdx, sdy, has_sdir, t.chest_trauma, t.gut_trauma,
                                raw_bone ? raw_bone : bone_hash_for_limbs(severed), src.by, src.hash);
            } else if (partial_only && now > 0 && (mangled_new & kPartialLegMask) &&
                       !g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, h, false)) {
                // Mangled leg immediately buckles standing victims and leaves them visibly crippled.
                if (!g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h)) drop_limp(h, 1100);
                g_inv.invoke_void(FAKE_SET_PED_LOCO_INJURED, h, true, 1.0f);
                g_inv.invoke_void(SET_PED_MOVE_RATE_OVERRIDE, h, 0.65f);
                t.limp_until = g_time + 60.0;
                t.leg_unstable = true;
                t.leg_snap_count = 0;
                t.leg_weight_since = 0.0;
                t.next_leg_snap_at = g_time + 1.8;
            }
            // Apply per-shot bullet wounds on mangling/severing gunshots too (full severs keep their own arterial VFX).
            if (is_bullet_gun && (!corpse || corpse_impact)) {
                apply_bullet_wounds(!partial_only);
            }
            {
                constexpr uint64_t kArmAny = (0x3Full << 3) | (1ull << game::LUpperArmPartial) |
                                             (1ull << game::LForearmPartial) | (1ull << game::RUpperArmPartial) |
                                             (1ull << game::RForearmPartial);
                constexpr uint64_t kLegAny = kLegMask | kPartialLegMask;
                apply_combat_maiming((limbs & kArmAny) != 0, (limbs & kLegAny) != 0);
            }
            // Attach native active arterial bleeding wound VFX on full severs; keep compound fractures
            // (partial_only) grounded with a light blood-soak pack instead of an arterial blood geyser.
            const uint32_t vfx_bone = raw_bone ? raw_bone : game::bone_hash_for_limbs(limbs);
            if (g_cfg.blood_pools && effective_blood() > 0.01f && vfx_bone != 0) {
                if (!partial_only) {
                    const float vfx_scale = std::clamp(effective_blood() * g_cfg.bleed_trail_intensity *
                                                       (whole ? 1.5f : 1.0f), 0.2f, 2.5f);
                    trigger_bleeding_wound_vfx(h, vfx_bone, has_sdir ? sdx : 0.f, has_sdir ? sdy : 0.f, vfx_scale);
                }
                apply_trauma_pack(h, TraumaKind::BloodSoak, std::clamp((partial_only ? 0.22f : 0.45f) * effective_blood(), 0.15f, 1.0f), 1.0f);
            }
            if (src.type == TVehicle) apply_trauma_pack(h, TraumaKind::Vehicle, 0.85f, 1.0f);
            else if (src.type == TBlade) apply_trauma_pack(h, TraumaKind::Blade, 0.80f, 1.0f);
            else if (explosive) apply_trauma_pack(h, TraumaKind::Blast, 0.90f, 1.0f);
            if (now > 0) {
                // Sync tracked HP in case queue_aftermath entered start_bleeding().
                now = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, h);
                t.health = now;
            }
            if (!corpse) g_inv.invoke_void(vise::natives::ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY, h);
        }
        if (g_cfg.log) {
            const char* fx_tag = (submit_effect == game::kEffectCharred) ? " [charred]" : "";
            if (gun_logged) {
                logf(result >= 0 ? VISE_LOG_INFO : VISE_LOG_WARN,
                     "overkill: [%.2fs] %s hp=%d->%d/%d (drop=%d, bone=0x%08X) +%.2f -> %.2f/%.2f (hits=%d/%d, var=%.2f, w=%.2f) -> %s %s%s: %s",
                     g_time, by, pre_hp, now, t.max_health, drop, raw_bone,
                     gun_step, gun_accum, gun_target, gun_hits, gun_min_hits, gun_var, gun_wmult,
                     what, whole ? "" : falls ? "drops" : "blasted off", fx_tag,
                     result == 1 ? "accepted" : result == 0 ? "rejected" : result == -1 ? "unavailable" : "faulted (disabled)");
            } else {
                logf(result >= 0 ? VISE_LOG_INFO : VISE_LOG_WARN,
                     "overkill: [%.2fs] %s hp=%d->%d/%d (drop=%d, %.0f%%, mph=%.0f, bone=0x%08X) -> %s %s%s: %s",
                     g_time, by, pre_hp, now, t.max_health, drop, hit * 100.f, src.veh_mph, raw_bone, what,
                     whole ? "" : falls ? "drops" : "blasted off", fx_tag,
                     result == 1 ? "accepted" : result == 0 ? "rejected" : result == -1 ? "unavailable" : "faulted (disabled)");
            }
        }
    }
}

// ------------------------------------------------------------------ config

bool read_bool(const char* key, bool def)
{
    char v[16];
    os::ini_read(g_section, key, def ? "true" : "false", v, sizeof v, g_ini);
    return os::same_text(v, "true") || std::strcmp(v, "1") == 0 || os::same_text(v, "on");
}
float read_float(const char* key, float def, float lo, float hi)
{
    char v[32], d[32];
    std::snprintf(d, sizeof d, "%g", def);
    os::ini_read(g_section, key, d, v, sizeof v, g_ini);
    const float f = static_cast<float>(std::atof(v));
    return std::isfinite(f) ? std::clamp(f, lo, hi) : def;
}
// The tuning: Tuning, Simple, Type.<type>, Weapon.<weapon>. Missing keys get Rockstar Weapons; a missing Simple is
// made from 1.0's per-part keys (Cut<Part>, PartThresholds, HealthShare).
void read_tuning()
{
    char v[512];
    apply_style(true); // Per-caliber table (9mm/SMGs disabled; rifles/shotguns/cars tuned realistically)
    os::ini_read(g_section, "Tuning", kModeKeys[ModeWeapon], v, sizeof v, g_ini);
    for (int m = 0; m < 3; ++m) if (os::same_text(v, kModeKeys[m])) g_tune.mode = m;
    Tune simple{};
    os::ini_read(g_section, "Simple", "", v, sizeof v, g_ini);
    if (!parse_tune(v, simple)) {
        for (int k = 0; k < 7; ++k) simple.need[k] = g_cfg.part_thresholds ? g_cfg.part_share[k] : g_cfg.share;
        simple.need[TpTorso] = g_cfg.share;
    }
    simple.own = true;
    g_tune.simple = simple;
    for (int t = 0; t < kTypes; ++t) {
        os::ini_read(g_section, type_key(t).c_str(), "", v, sizeof v, g_ini);
        parse_tune(v, g_tune.types[t]);
    }
    for (int w = 0; w < kWeaponCount; ++w) {
        os::ini_read(g_section, weapon_key(w).c_str(), "", v, sizeof v, g_ini);
        parse_tune(v, g_tune.weapons[w]);
    }
}
void read_config()
{
    g_cfg.enabled = read_bool("Enabled", true);
    g_cfg.share = read_float("HealthShare", .5f, .05f, 1.f);
    g_cfg.explosion_radius = read_float("ExplosionRadius", 8.f, 1.f, 50.f);
    g_cfg.burst_radius = read_float("DirectBlastRadius", 3.f, 0.f, 50.f);
    g_cfg.fatal_cuts = read_bool("FatalCuts", true);
    g_cfg.bleed_seconds = read_float("BleedOutSeconds", 15.f, 2.f, 120.f);
    g_cfg.blood_pools = read_bool("BloodPools", true);
    g_cfg.blood_amount = int(read_float("BloodAmount", 6.f, 1.f, 20.f));
    g_cfg.dying = read_bool("DyingState", true);
    g_cfg.survive_small = read_float("SurviveHandFoot", 100.f, 0.f, 100.f);
    g_cfg.survive_large = read_float("SurviveLimb", 0.f, 0.f, 100.f);
    g_cfg.spare_companions = read_bool("SpareCompanions", true);
    g_cfg.spare_story = read_bool("SpareStoryCharacters", true);
    g_cfg.dying_level = int(read_float("DyingInjuryLevel", 5.f, 0.f, 6.f));
    g_cfg.slowmo_speed = read_float("KillSlowMoSpeed", .25f, .05f, .9f);
    g_cfg.slowmo_seconds = read_float("KillSlowMoSeconds", .65f, .1f, 3.f);
    g_cfg.slowmo_recover = read_float("KillSlowMoRecover", .25f, .05f, 2.f);
    g_cfg.slowmo_cooldown = read_float("KillSlowMoCooldown", 2.0f, 0.f, 30.f);
    g_cfg.kill_cam = read_bool("KillCam", false);
    g_cfg.killcam_range = read_float("KillCamRange", 60.f, 10.f, 2000.f);
    g_cfg.killcam_seconds = read_float("KillCamSeconds", 1.5f, .3f, 6.f);
    g_cfg.adv_long_from = read_float("KillCamLongShotDistance", 100.f, 0.f, 2000.f);
    g_cfg.adv_long_hold = read_float("KillCamLongShotHold", .45f, .1f, 2.f);
    g_cfg.adv_freeze = read_float("KillCamCloseUpFreeze", .8f, .1f, 3.f);
    g_cfg.adv_fly_speed = read_float("KillCamFlySpeed", 1.f, .25f, 4.f);
    {
        const Config d{};
        for (int k = 0; k < 5; ++k) {
            char key[48];
            std::snprintf(key, sizeof key, "KillCam%s", kKillKinds[k]);
            g_cfg.cam_on[k] = read_bool(key, d.cam_on[k]);
            std::snprintf(key, sizeof key, "KillCam%sChance", kKillKinds[k]);
            g_cfg.cam_chance[k] = read_float(key, d.cam_chance[k], 0.f, 100.f);
            std::snprintf(key, sizeof key, "KillCam%sSeconds", kKillKinds[k]);
            g_cfg.cam_seconds[k] = read_float(key, g_cfg.killcam_seconds, .3f, 6.f);
            std::snprintf(key, sizeof key, "KillCam%sAdvanced", kKillKinds[k]);
            g_cfg.cam_adv[k] = read_bool(key, d.cam_adv[k]);
            std::snprintf(key, sizeof key, "KillCam%sApproach", kKillKinds[k]);
            char v[16];
            os::ini_read(g_section, key, kApproachKeys[d.cam_approach[k]], v, sizeof v, g_ini);
            g_cfg.cam_approach[k] = d.cam_approach[k];
            for (int a = 0; a < 4; ++a) if (os::same_text(v, kApproachKeys[a])) g_cfg.cam_approach[k] = a;
        }
    }
    g_cfg.full_limbs = read_bool("FullLimbs", true);
    g_cfg.post_mortem = read_bool("PostMortem", true);
    g_cfg.bullet_chance = read_float("GunshotChance", 75.f, 0.f, 100.f);
    g_cfg.part_thresholds = read_bool("PartThresholds", true);
    {
        const Config d{};
        for (int k = 0; k < 7; ++k) {
            char key[32];
            std::snprintf(key, sizeof key, "Cut%s", kPartKeys[k]);
            g_cfg.part_share[k] = read_float(key, d.part_share[k], .01f, 1.f);
        }
    }
    read_tuning();
    g_cfg.log = read_bool("Logging", false);
    g_setup_done = read_bool("SetupDone", false);
    {
        char v[16];
        os::ini_read(g_section, "IniChanges", kIniChangesKeys[IniAsk], v, sizeof v, g_ini);
        g_cfg.ini_changes = IniAsk;
        for (int a = 0; a < 3; ++a) if (os::same_text(v, kIniChangesKeys[a])) g_cfg.ini_changes = a;
    }
}
// A host with its own settings page puts its values back over overkill.ini's here, each time the file is read.
void (*g_host_settings)() = nullptr;
void apply_host_settings() { if (g_host_settings) g_host_settings(); }
// overkill.ini's last write time, to tell hand edits from Overkill's own saves
uint64_t ini_stamp() { return os::file_stamp(g_ini); }
uint64_t g_ini_seen = 0;   // the stamp after Overkill last read or wrote it
bool g_ini_pending = false; // edited by hand, not applied yet (IniChanges=Ask)
// Every setting as ini key and text, through w(key, value).
template <class W> void emit_config(W&& w)
{
    auto f = [&](const char* k, float v) { char b[32]; std::snprintf(b, sizeof b, "%.2f", v); w(k, b); };
    w("Enabled", g_cfg.enabled ? "true" : "false");
    f("ExplosionRadius", g_cfg.explosion_radius);
    f("DirectBlastRadius", g_cfg.burst_radius);
    w("FatalCuts", g_cfg.fatal_cuts ? "true" : "false");
    f("BleedOutSeconds", g_cfg.bleed_seconds);
    w("BloodPools", g_cfg.blood_pools ? "true" : "false");
    { char b[16]; std::snprintf(b, sizeof b, "%d", g_cfg.blood_amount); w("BloodAmount", b); }
    w("DyingState", g_cfg.dying ? "true" : "false");
    f("SurviveHandFoot", g_cfg.survive_small);
    f("SurviveLimb", g_cfg.survive_large);
    w("SpareCompanions", g_cfg.spare_companions ? "true" : "false");
    w("SpareStoryCharacters", g_cfg.spare_story ? "true" : "false");
    { char b[16]; std::snprintf(b, sizeof b, "%d", g_cfg.dying_level); w("DyingInjuryLevel", b); }
    f("KillSlowMoSpeed", g_cfg.slowmo_speed);
    f("KillSlowMoSeconds", g_cfg.slowmo_seconds);
    f("KillSlowMoRecover", g_cfg.slowmo_recover);
    f("KillSlowMoCooldown", g_cfg.slowmo_cooldown);
    w("KillCam", g_cfg.kill_cam ? "true" : "false");
    f("KillCamRange", g_cfg.killcam_range);
    f("KillCamSeconds", g_cfg.killcam_seconds);
    f("KillCamLongShotDistance", g_cfg.adv_long_from);
    f("KillCamLongShotHold", g_cfg.adv_long_hold);
    f("KillCamCloseUpFreeze", g_cfg.adv_freeze);
    f("KillCamFlySpeed", g_cfg.adv_fly_speed);
    for (int k = 0; k < 5; ++k) {
        char key[48];
        std::snprintf(key, sizeof key, "KillCam%s", kKillKinds[k]);
        w(key, g_cfg.cam_on[k] ? "true" : "false");
        std::snprintf(key, sizeof key, "KillCam%sChance", kKillKinds[k]);
        f(key, g_cfg.cam_chance[k]);
        std::snprintf(key, sizeof key, "KillCam%sSeconds", kKillKinds[k]);
        f(key, g_cfg.cam_seconds[k]);
        std::snprintf(key, sizeof key, "KillCam%sAdvanced", kKillKinds[k]);
        w(key, g_cfg.cam_adv[k] ? "true" : "false");
        std::snprintf(key, sizeof key, "KillCam%sApproach", kKillKinds[k]);
        w(key, kApproachKeys[g_cfg.cam_approach[k]]);
    }
    w("FullLimbs", g_cfg.full_limbs ? "true" : "false");
    w("PostMortem", g_cfg.post_mortem ? "true" : "false");
    w("Logging", g_cfg.log ? "true" : "false");
    w("IniChanges", kIniChangesKeys[g_cfg.ini_changes]);
    w("Tuning", kModeKeys[g_tune.mode]);
    w("Simple", tune_text(g_tune.simple, false).c_str());
    for (int t = 0; t < kTypes; ++t) w(type_key(t).c_str(), tune_text(g_tune.types[t], true).c_str());
    for (int i = 0; i < kWeaponCount; ++i) w(weapon_key(i).c_str(), tune_text(g_tune.weapons[i], true).c_str());
}

void save_config()
{
    emit_config([](const char* k, const char* v) { os::ini_write(g_section, k, v, g_ini); });
    if (std::strcmp(g_section, "overkill") == 0) g_ini_seen = ini_stamp();
}
using ConfigText = std::vector<std::pair<std::string, std::string>>;
ConfigText config_text()
{
    ConfigText out;
    emit_config([&](const char* k, const char* v) { out.emplace_back(k, v); });
    return out;
}
// Write only the settings that differ from before: a menu change then never overwrites hand edits to other
// keys that are waiting to be applied.
void save_changed(const ConfigText& before)
{
    const ConfigText now = config_text();
    bool wrote = false;
    for (size_t i = 0; i < now.size() && i < before.size(); ++i)
        if (now[i].second != before[i].second) {
            os::ini_write("overkill", now[i].first.c_str(), now[i].second.c_str(), g_ini);
            wrote = true;
        }
    if (wrote && !g_ini_pending) g_ini_seen = ini_stamp(); // while edits wait, keep noticing them
}
// Re-read overkill.ini after a hand edit: everything applies at once, as a script reload would.
void apply_ini_edit()
{
    read_config();
    apply_host_settings();
    g_ini_seen = ini_stamp();
    g_ini_pending = false;
    if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: applied the edits to overkill.ini");
}

// Presets: numbered slots in overkill.ini ([preset1] ...), each a full copy of the settings. Logging stays as it is.
constexpr int kPresets = 3;
int g_preset_known[kPresets] = {-1, -1, -1}; // cached: -1 not checked yet, 0 empty, 1 saved
bool preset_saved(int slot)
{
    if (g_preset_known[slot] < 0) {
        char sec[32], v[8];
        std::snprintf(sec, sizeof sec, "preset%d", slot + 1);
        os::ini_read(sec, "Saved", "", v, sizeof v, g_ini);
        g_preset_known[slot] = v[0] != 0;
    }
    return g_preset_known[slot] == 1;
}
void save_preset(int slot)
{
    char sec[32];
    std::snprintf(sec, sizeof sec, "preset%d", slot + 1);
    g_section = sec;
    save_config();
    os::ini_write(sec, "Saved", "true", g_ini);
    g_section = "overkill";
    g_preset_known[slot] = 1;
    g_ini_seen = ini_stamp();
}
bool load_preset(int slot)
{
    if (!preset_saved(slot)) return false;
    char sec[32];
    std::snprintf(sec, sizeof sec, "preset%d", slot + 1);
    const bool log = g_cfg.log;
    g_section = sec;
    read_config();
    g_section = "overkill";
    g_cfg.log = log;
    save_config(); // the loaded preset becomes the live settings
    apply_host_settings();
    g_ini_pending = false;
    return true;
}

// ------------------------------------------------------------------ vise-menu page

struct MenuApi { // vise-menu public extension ABI v1
    uint32_t size; uint16_t major, minor;
    vise_status_t(VISE_CALL* submenu)(const char*, const char*, const char*, uint64_t*);
    vise_status_t(VISE_CALL* remove_submenu)(uint64_t);
    vise_status_t(VISE_CALL* action)(const char*, const char*, const char*, void(VISE_CALL*)(void*), void*, uint64_t*);
    vise_status_t(VISE_CALL* toggle)(const char*, const char*, const char*, int32_t, void(VISE_CALL*)(void*, int32_t), void*, uint64_t*);
    vise_status_t(VISE_CALL* remove_item)(uint64_t);
    vise_status_t(VISE_CALL* set_toggle)(uint64_t, int32_t);
    int32_t(VISE_CALL* is_open)();
};

namespace guide { bool available(); void open(); }

namespace menu {
enum Row { IniApply, IniAlwaysApply, IniStopAsking, Guide, Enabled, SurviveSmall, SurviveLarge, Dying, Spare, SpareStory, Blood, Logging, IniMode,
           KillCam, CamRange, SlowSpeed, Cooldown, CamKind, CamFirst, CamLast = CamFirst + 5 * 5 - 1, CamMore, AdvLongFrom, AdvHold, AdvFreeze, AdvFly,
           TMode, TType, TWeapon, TOwn, TCut, TPartFirst, TPartLast = TPartFirst + kTuneParts - 1, TFallTo, TFallFrom, TFallMin,
           TDrop, TuneRealism, TuneScaled, PresetSlot, PresetFirst, PresetLast = PresetFirst + 2 * kPresets - 1, Count };
// kill cam rows come in fives (on, advanced, approach, chance, length), in KillKind order
inline int cam_kind(int row) { return row >= CamFirst && row <= CamLast ? (row - CamFirst) / 5 : -1; }
inline bool cam_adv_row(int row) { return cam_kind(row) >= 0 && (row - CamFirst) % 5 == 1; }
inline bool cam_approach_row(int row) { return cam_kind(row) >= 0 && (row - CamFirst) % 5 == 2; }
inline bool cam_chance_row(int row) { return cam_kind(row) >= 0 && (row - CamFirst) % 5 == 3; }
inline bool cam_length_row(int row) { return cam_kind(row) >= 0 && (row - CamFirst) % 5 == 4; }
// preset rows come in pairs (save, load)
int sel_cam = 1;        // kill cam page: which kind of kill is shown (headshots first)
bool cam_more = false;  // kill cam page: the long-shot and fly-in rows shown
int sel_preset = 0;     // presets page: which slot is shown
inline int preset_slot(int row) { return row >= PresetFirst && row <= PresetLast ? (row - PresetFirst) / 2 : -1; }
constexpr const char* page_id = "overkill_settings";
constexpr const char* cam_page_id = "overkill_killcam"; // the kill cam rows, on their own page
const MenuApi* api = nullptr;
constexpr const char* tune_page_id = "overkill_tuning"; // what it takes to cut, per weapon type and weapon
constexpr const char* presets_page_id = "overkill_presets"; // save and load whole sets of settings
uint64_t page = 0, cam_page = 0, tune_page = 0, presets_page = 0;
inline const char* page_of(int row)
{
    return row >= KillCam && row <= AdvFly ? cam_page_id : row >= TMode && row <= TDrop ? tune_page_id
         : row >= TuneRealism && row <= PresetLast ? presets_page_id : page_id;
}

// ---- weapon tuning page: which tune is being edited
int sel_type = TPistol;
int sel_weapon = -1; // -1: the type itself
int sel_w() { return g_tune.mode == ModeWeapon ? sel_weapon : -1; }
Tune* target()
{
    if (g_tune.mode == ModeSimple) return &g_tune.simple;
    if (sel_w() >= 0) return &g_tune.weapons[sel_weapon];
    return &g_tune.types[sel_type];
}
// what the rows show: the target's own settings, or what it falls back on
const Tune& shown_tune()
{
    const Tune* t = target();
    if (g_tune.mode == ModeSimple || t->own) return *t;
    return inherited(sel_type, sel_w());
}
// the target, given its own settings (a copy of what it showed) before a change
Tune& edit_target()
{
    Tune* t = target();
    if (g_tune.mode != ModeSimple && !t->own) {
        *t = inherited(sel_type, sel_w());
        t->own = true;
    }
    return *t;
}
bool type_has_weapons(int type)
{
    for (int w = 0; w < kWeaponCount; ++w) if (listed_type(w) == type) return true;
    return false;
}
void next_weapon()
{
    for (int w = sel_weapon + 1; w < kWeaponCount; ++w)
        if (listed_type(w) == sel_type) { sel_weapon = w; return; }
    sel_weapon = -1;
}
// press: the next step up, wrapping round to the first
void cycle(float& v, std::initializer_list<float> steps)
{
    float next = *steps.begin();
    for (float st : steps) if (st > v + .001f) { next = st; break; }
    v = next;
}
bool s_own = false, s_cut = false; // toggle states of the tune's own and cut rows

std::array<uint64_t, Count> items{};
std::string shown;
double retry = 0;
std::mutex mutex;
std::vector<std::pair<int, int>> pending;

const MenuApi* resolve()
{
    auto get = reinterpret_cast<const MenuApi*(VISE_CALL*)()>(os::menu_getter());
    const MenuApi* a = get ? get() : nullptr;
    return a && a->major == 1 && a->submenu && a->toggle && a->action && a->remove_item && a->set_toggle ? a : nullptr;
}
bool* flag(int row)
{
    if (const int k = cam_kind(row); k >= 0) return (cam_chance_row(row) || cam_length_row(row) || cam_approach_row(row)) ? nullptr : cam_adv_row(row) ? &g_cfg.cam_adv[k] : &g_cfg.cam_on[k];
    if (preset_slot(row) >= 0) return nullptr;
    switch (row) {
    case Enabled: return &g_cfg.enabled;
    case TOwn: return &s_own;
    case TCut: return &s_cut;
    case Dying: return &g_cfg.dying;
    case KillCam: return &g_cfg.kill_cam;
    case Blood: return &g_cfg.blood_pools;
    case Spare: return &g_cfg.spare_companions;
    case SpareStory: return &g_cfg.spare_story;
    case Logging: return &g_cfg.log;
    default: return nullptr;
    }
}
void VISE_CALL on_toggle(void* user, int32_t on)
{
    std::lock_guard l(mutex);
    pending.push_back({int(reinterpret_cast<intptr_t>(user)) - 1, on});
}
void VISE_CALL on_action(void* user) { on_toggle(user, -1); }

std::array<std::string, Count> labels()
{
    std::array<std::string, Count> l;
    char b[96];
    if (guide::available()) l[Guide] = "Open the setup guide";
    l[Enabled] = "Overkill dismemberment";
    l[Dying] = "Maimed peds crawl and die slowly";
    std::snprintf(b, sizeof b, "   Lose a hand or a foot: %.0f%% live on, writhing (press to change)", g_cfg.survive_small);
    l[SurviveSmall] = b;
    std::snprintf(b, sizeof b, "   Lose a larger piece of a limb: %.0f%% live on (press to change)", g_cfg.survive_large);
    l[SurviveLarge] = b;
    if (!g_cfg.fatal_cuts) { l[SurviveSmall].clear(); l[SurviveLarge].clear(); l[Dying].clear(); } // FatalCuts off in the ini
    l[KillCam] = "Kill cam (slow motion and camera) on";
    std::snprintf(b, sizeof b, "   Kill cam range: %.0f m, gunshots any distance (press to change)", g_cfg.killcam_range);
    l[CamRange] = b;
    std::snprintf(b, sizeof b, "   Slow motion speed: %.0f%% (press to change)", g_cfg.slowmo_speed * 100);
    l[SlowSpeed] = b;
    std::snprintf(b, sizeof b, "   Time between kill cams: %.2g seconds (press to change)", g_cfg.slowmo_cooldown);
    l[Cooldown] = b;
    if (g_cfg.adv_long_from > 0) std::snprintf(b, sizeof b, "   Advanced, long shots: from %.0f m (press to change)", g_cfg.adv_long_from);
    else std::snprintf(b, sizeof b, "   Advanced, long shots: off (press to change)");
    l[AdvLongFrom] = b;
    std::snprintf(b, sizeof b, "   Advanced, long shots: zoom hold %.2g seconds (press to change)", g_cfg.adv_long_hold);
    l[AdvHold] = b;
    std::snprintf(b, sizeof b, "   Advanced, long shots: frozen close-up %.2g seconds (press to change)", g_cfg.adv_freeze);
    l[AdvFreeze] = b;
    std::snprintf(b, sizeof b, "   Advanced: fly-in speed x%.2g (press to change)", g_cfg.adv_fly_speed);
    l[AdvFly] = b;
    static const char* what[5] = {"Driving kills", "Headshots", "Other gunshot kills", "Explosion kills", "Bleed-outs"};
    std::snprintf(b, sizeof b, "   Settings for: %s (press for the next kind of kill)", what[sel_cam]);
    l[CamKind] = b;
    l[CamMore] = cam_more ? "   Hide long-shot and fly-in settings" : "   More: long-shot and fly-in settings";
    for (int k = 0; k < 5; ++k) {
        static const char* approach[4] = {"by distance", "fly", "zoom, then cut", "cut"};
        l[CamFirst + 5 * k] = std::string("      Kill cam on ") + what[k];
        l[CamFirst + 5 * k + 1] = "      Advanced kill cam (off: basic)";
        std::snprintf(b, sizeof b, "         Advanced: %s (press to change)", approach[g_cfg.cam_approach[k]]);
        l[CamFirst + 5 * k + 2] = b;
        std::snprintf(b, sizeof b, "      Chance: %.0f%% (press to change)", g_cfg.cam_chance[k]);
        l[CamFirst + 5 * k + 3] = b;
        std::snprintf(b, sizeof b, "      Length: %.2g seconds (press to change)", g_cfg.cam_seconds[k]);
        l[CamFirst + 5 * k + 4] = b;
        // only the chosen kind; its settings only while it is on; the approach only for the advanced kill cam
        if (k != sel_cam) for (int j = 0; j < 5; ++j) l[CamFirst + 5 * k + j].clear();
        else if (!g_cfg.cam_on[k]) for (int j = 1; j < 5; ++j) l[CamFirst + 5 * k + j].clear();
        else if (!g_cfg.cam_adv[k]) l[CamFirst + 5 * k + 2].clear();
    }
    if (!cam_more) for (int r = AdvLongFrom; r <= AdvFly; ++r) l[r].clear();
    else if (g_cfg.adv_long_from <= 0) { l[AdvHold].clear(); l[AdvFreeze].clear(); }
    if (!g_cfg.kill_cam) for (int r = CamRange; r <= AdvFly; ++r) l[r].clear(); // off: nothing else on the page
    l[Blood] = "Blood pools where they land";
    l[Spare] = "Spare your partner and companions";
    l[SpareStory] = "Spare story characters";
    if (g_ini_pending) {
        l[IniApply] = "overkill.ini was edited: apply the changes now";
        l[IniAlwaysApply] = "   Apply now, and always apply edits from now on";
        l[IniStopAsking] = "   Don't apply, and stop asking (reload scripts yourself)";
    }
    static const char* ini_mode[3] = {"ask first", "apply them straight away", "ignore them (reload scripts yourself)"};
    l[IniMode] = std::string("When overkill.ini is edited: ") + ini_mode[g_cfg.ini_changes] + " (press to change)";
    l[Logging] = "Log each burst to vise.log";
    // weapon tuning page
    static const char* modes[3] = {"Simple (one setting for every weapon)", "by weapon type",
                                   "by weapon type, and by weapon where set"};
    l[TMode] = std::string("Gore is tuned: ") + modes[g_tune.mode] + " (press to change)";
    const Tune& t = shown_tune();
    s_own = g_tune.mode == ModeSimple || target()->own;
    s_cut = t.cut;
    std::string who = "Every weapon";
    if (g_tune.mode != ModeSimple) {
        std::snprintf(b, sizeof b, "Weapon type: %s (press for the next)", kTypeNames[sel_type]);
        l[TType] = b;
        if (g_tune.mode == ModeWeapon && type_has_weapons(sel_type)) {
            if (sel_weapon >= 0) std::snprintf(b, sizeof b, "   Weapon: %s (press for the next)", kWeapons[sel_weapon].name);
            else std::snprintf(b, sizeof b, "   Weapon: the whole type (press to pick one)");
            l[TWeapon] = b;
        }
        if (sel_w() >= 0) {
            who = kWeapons[sel_weapon].name;
            std::snprintf(b, sizeof b, "   %s has its own settings (off: uses the %s settings)", kWeapons[sel_weapon].name,
                          g_tune.types[sel_type].own ? kTypeNames[sel_type] : "Simple");
        } else {
            who = kTypeNames[sel_type];
            std::snprintf(b, sizeof b, "   %s have their own settings (off: use the Simple settings)", kTypeNames[sel_type]);
        }
        l[TOwn] = b;
    }
    l[TCut] = "   " + who + ": can take body parts off";
    static const char* part_rows[kTuneParts] = {"Head", "Hand", "Forearm", "Whole arm (upper arm hit)", "Foot", "Calf",
                                                "Whole leg (thigh hit)", "Body"};
    for (int k = 0; k < kTuneParts; ++k) {
        if (k != TpTorso && !t.cut) continue; // nothing comes off: only the body row matters
        if (k == TpTorso) std::snprintf(b, sizeof b, "   Body hit: down to bleed out at %.0f%% of health in one hit", t.need[k] * 100);
        else if (t.need[k] >= kNever) std::snprintf(b, sizeof b, "   %s: never comes off", part_rows[k]);
        else std::snprintf(b, sizeof b, "   %s comes off at %.0f%% of health in one hit", part_rows[k], t.need[k] * 100);
        l[TPartFirst + k] = b;
    }
    if (t.fall_to > 0) {
        std::snprintf(b, sizeof b, "   Range falloff: weakest from %.0f m", t.fall_to);
        l[TFallTo] = b;
        std::snprintf(b, sizeof b, "      Full strength up to %.0f m", t.fall_from);
        l[TFallFrom] = b;
        if (t.fall_min <= .001f) std::snprintf(b, sizeof b, "      From %.0f m on: no strength left (can't cut there)", t.fall_to);
        else std::snprintf(b, sizeof b, "      From %.0f m on: %.0f%% of the hit counts", t.fall_to, t.fall_min * 100);
        l[TFallMin] = b;
    } else l[TFallTo] = "   Range falloff: off (every distance counts in full)";
    if (t.cut) {
        std::snprintf(b, sizeof b, "   Cut limbs drop away %.0f%% of the time (else blasted off)", t.drop * 100);
        l[TDrop] = b;
    }
    l[TuneRealism] = "Load the Realistic Weapons tuning";
    l[TuneScaled] = "Load the Scaled Weapons tuning (the default)";
    std::snprintf(b, sizeof b, "Your presets: slot %d of %d%s (press for the next)", sel_preset + 1, kPresets, preset_saved(sel_preset) ? "" : ", empty");
    l[PresetSlot] = b;
    for (int k = 0; k < kPresets; ++k) {
        if (k != sel_preset) continue;
        std::snprintf(b, sizeof b, "   Save current settings here%s", preset_saved(k) ? " (replaces it)" : "");
        l[PresetFirst + 2 * k] = b;
        if (preset_saved(k)) l[PresetFirst + 2 * k + 1] = "   Load these settings";
    }
    return l;
}
const char* describe(int row)
{
    if (row == Guide)
        return "A step-by-step guide through Overkill's main settings: what each one does, with the choice to change it as you go.";
    if (row >= TPartFirst && row < TPartLast)
        return "How much of a person's health one hit on this part must take (after range falloff) to take it off. Lower comes off easier; 'never' keeps it on. Changing it gives this weapon or type its own settings. Each press steps through 5, 10, 15, 20, 25, 30, 35, 40, 50, 60, 75, 90, 100% and never.";
    if (const int k = cam_kind(row); k >= 0) {
        static const char* on[5] = {
            "Kill cam for people you kill with a vehicle you are driving.",
            "Kill cam for your headshot kills.",
            "Kill cam for your other gunshot kills (not the head).",
            "Kill cam for people your explosions kill.",
            "Kill cam when a maimed ped finally bleeds out near you."};
        if (cam_approach_row(row))
            return "How the advanced kill cam gets from your view to the victim. By distance: it flies, and past the long-shot distance it first zooms down the line of fire while their area loads. Fly: it always flies from your view. Zoom, then cut: it zooms down the line of fire, then cuts to them. Cut: straight to the close-up. Kills past 200 m always zoom, then cut, whatever is chosen here.";
        if (cam_adv_row(row))
            return "Advanced kill cam: time freezes the moment they die, you included, the camera flies to them, then their death plays in slow motion before it speeds up and returns to you. Off: the basic one, a quicker slow-motion sweep round them.";
        if (cam_length_row(row))
            return "How long the kill cam stays on the victim for this kind of kill, before easing back to your view. Each press steps through 0.75, 1, 1.5, 2, 3, 4 and 5 seconds.";
        return cam_chance_row(row) ? "How likely the kill cam is for this kind of kill. Each press steps through 0, 10, 25, 50, 75, 90 and 100%." : on[k];
    }
    switch (row) {
    case IniApply: return "You edited overkill.ini while the game was running. Apply those changes now, as a script reload would. You'll be asked again next time.";
    case IniAlwaysApply: return "Apply the changes now, and from now on apply edits to overkill.ini as soon as they're saved, without asking. Change this later with 'When overkill.ini is edited' on this page.";
    case IniStopAsking: return "Leave the changes unapplied and stop asking. Edits to overkill.ini then wait until you reload scripts yourself. Change this later with 'When overkill.ini is edited' on this page.";
    case IniMode: return "What happens when overkill.ini is edited by hand while the game is running. Ask first: these rows appear at the top of this page. Apply them straight away: no asking. Ignore them: nothing happens until you reload scripts yourself. Settings changed in this menu always apply at once.";
    default: break;
    }
    if (const int k = preset_slot(row); k >= 0)
        return (row - PresetFirst) % 2 == 0
            ? "Saves every Overkill setting as it is now (all pages) to this preset slot in overkill.ini, replacing what was there."
            : "Loads every Overkill setting from this preset slot, replacing the current ones (logging stays as it is).";
    switch (row) {
    case Enabled: return "Peds hit hard enough lose body parts through the game's own dismemberment system.";
    case TMode: return "Simple: one set of settings for every weapon. By weapon type: each type (pistols, revolvers, shotguns...) has its own. By weapon: types, plus any weapon you give its own settings; the rest follow their type. Your settings in each are kept when you switch.";
    case TType: return "The weapon type to show and change below. Types are the game's own weapon groups; SMGs are split into compact (one-handed) and full-size. Explosions, Vehicles and Fists cover hits with no listed weapon.";
    case TWeapon: return "Pick one weapon of this type to give it its own settings, or the whole type. Weapons without their own settings follow their type.";
    case TOwn: return "On: the rows below are this weapon's (or type's) own. Off: it uses the settings of the layer above (its type, or Simple), shown below. Changing any row below turns this on.";
    case TCut: return "Off: this never takes a body part off; heavy body hits can still put people down to bleed out.";
    case TPartLast: return "How much of a person's health one hit to the body must take (after range falloff) to put them down to bleed out (with 'Maimed peds crawl and die slowly' on). Nothing comes off.";
    case TFallTo: return "Hits lose strength with distance. Past this distance they are at their weakest; in between they weaken steadily. Shotgun spread, small rounds and far shots count for less. Each press steps up through 8 m to 1000 m, then off.";
    case TFallFrom: return "Up to this distance a hit counts in full. Each press steps up through 0 m to 500 m (always short of the weakest distance).";
    case TFallMin: return "How much of a hit still counts at and past the weakest distance. 0%: nothing comes off out there (shotguns). Each press steps 0% to 100% in tens.";
    case TDrop: return "When a limb comes off, how often it just drops away instead of being blasted off. Each press steps 0% to 100% in tens.";
    case TuneRealism: return "Every weapon as close to its real-world counterpart as the game allows: most pistols and rifles never take a limb off, shotguns only up close, heavy rifles and explosives do. Replaces the weapon and type settings (Simple and the rest stay). Save a preset first to keep yours.";
    case TuneScaled: return "The default: the same order of power as Realistic Weapons, on top of the game's own weapon damage, so every gun can cut given a heavy enough hit, and shotguns still lose it all past close range. Replaces the weapon and type settings (Simple and the rest stay).";
    case CamKind: return "Which kind of kill the rows below are for: driving kills, headshots, other gunshot kills, explosion kills or bleed-outs. Each kind has its own kill cam settings.";
    case CamMore: return "Shows or hides the settings for long shots (how far counts as one, the zoom hold, the frozen close-up) and how fast the advanced kill cam flies in.";
    case PresetSlot: return "Which of your preset slots the rows below save to and load from. Each slot holds every Overkill setting.";
    case SurviveSmall: return "How likely someone who loses a hand or a foot lives on: down, bleeding and writhing, but never bled out. The rest bleed out like any other lost limb.";
    case SurviveLarge: return "How likely someone who loses a forearm, a calf, a whole arm or a whole leg lives on, down and writhing. The rest bleed out (BleedOutSeconds). A head or a whole-body burst always kills.";
    case Dying: return "On: maimed and badly hurt peds go into the game's own injured state (crawling, writhing) while they bleed out. Off: they lie limp.";
    case SlowSpeed: return "Game speed while the kill cam plays, as a share of normal speed. Each press steps through 5, 10, 15, 20, 25, 35 and 50%.";
    case Cooldown: return "How long after one kill cam ends before the next one can start. Each press steps through 0, 1, 2, 3, 5 and 10 seconds.";
    case AdvLongFrom: return "Advanced kill cam on kills at least this far away: their area loads in full detail, the close-up stays frozen longer, and with the by-distance approach the view first zooms down the line of fire to them, so their detailed model loads before the camera gets there. Each press steps through 50, 75, 100, 150 and 200 m, then off. Kills past 200 m always count as long shots.";
    case AdvHold: return "How long the zoom toward the victim holds before the camera flies or cuts to them. Farther shots hold longer, up to twice this. Shorter gets there sooner but gives their area less time to load. Each press steps through 0.2, 0.3, 0.45, 0.6, 0.8 and 1 second.";
    case AdvFreeze: return "After a long shot, how long time stays frozen on the close-up of the victim before their death plays in slow motion. Each press steps through 0.3, 0.5, 0.8, 1.2, 1.6 and 2 seconds.";
    case AdvFly: return "How fast the advanced kill cam flies from your view to the victim. Each press steps through x0.5, x0.75, x1, x1.5 and x2.";
    case CamRange: return "How far away a driving, explosion or bleed-out kill can be and still get the kill cam. Your gunshot kills (sniper kills too) count at any distance. Each press steps through 30, 60, 100, 200 and 500 m.";
    case KillCam: return "Your kills slow the game and cut to a camera on the victim as they die, then back to your view. Off: no slowdown and no camera. Choose below which kills set it off, basic or advanced, how often and for how long. Works in Focus too; held off while another mod changes game speed.";
    case Spare: return "On: your partner (Lucia or Jason, whoever you are not playing) and anyone in your group are left alone, like you: no cuts, no dying state, no bleeding out. They still take the game's own damage.";
    case SpareStory: return "On: the game's story characters (its persistent, named cast) and anyone the game won't let be hurt are left alone: no cuts, no dying state, no bleeding out. Off: only the game's own rules protect them.";
    case Blood: return "Bodies that burst or lose a limb leave pools of blood on the floor where they land. Whole-body bursts leave the most (BloodAmount in overkill.ini).";
    default: return "Writes one line per burst (and per ignored big hit) to vise.log for tuning.";
    }
}
void build()
{
    auto l = labels();
    std::string snap;
    for (auto& s : l) snap += s + '\n';
    if (snap == shown) {
        for (int r = 0; r < Count; ++r)
            if (bool* f = flag(r); f && items[r]) api->set_toggle(items[r], *f);
        return;
    }
    for (auto& it : items) if (it) api->remove_item(it);
    items.fill(0);
    for (int r = 0; r < Count; ++r) {
        if (l[r].empty()) continue; // hidden (the edit prompt when there is nothing to apply)
        void* user = reinterpret_cast<void*>(intptr_t(r + 1));
        if (bool* f = flag(r)) api->toggle(page_of(r), l[r].c_str(), describe(r), *f, on_toggle, user, &items[r]);
        else api->action(page_of(r), l[r].c_str(), describe(r), on_action, user, &items[r]);
    }
    shown = snap;
}
void tick()
{
    const MenuApi* now = resolve();
    if (now != api) { api = nullptr; page = 0; cam_page = 0; tune_page = 0; presets_page = 0; items.fill(0); shown.clear(); }
    if (!api && now && g_time >= retry) {
        if (now->submenu(page_id, "Overkill", "Heavy hits tear off the limb they land on; direct explosions tear peds apart.", &page) == VISE_OK &&
            now->submenu(cam_page_id, "Overkill: Kill cam", "Slow motion and a camera on your kills: which kills, basic or advanced, how often and how long.", &cam_page) == VISE_OK &&
            now->submenu(tune_page_id, "Overkill: Weapons and gore", "What it takes to cut, per weapon type and per weapon: each body part, range falloff, and whether limbs drop or fly.", &tune_page) == VISE_OK &&
            now->submenu(presets_page_id, "Overkill: Presets", "Load the built-in Realistic Weapons or Scaled Weapons tuning, or save all your Overkill settings to a preset slot and load them back.", &presets_page) == VISE_OK)
            api = now;
        else {
            if (page && now->remove_submenu) now->remove_submenu(page);
            if (cam_page && now->remove_submenu) now->remove_submenu(cam_page);
            if (tune_page && now->remove_submenu) now->remove_submenu(tune_page);
            if (presets_page && now->remove_submenu) now->remove_submenu(presets_page);
            page = cam_page = tune_page = presets_page = 0;
            retry = g_time + 2;
        }
    }
    // hand edits to overkill.ini, checked once a second
    static double next_check = 0;
    if (g_time >= next_check) {
        next_check = g_time + 1;
        const uint64_t st = ini_stamp();
        if (st && st != g_ini_seen) {
            g_ini_seen = st;
            if (g_cfg.ini_changes == IniAlways || (g_cfg.ini_changes == IniAsk && !os::kHasMenu)) apply_ini_edit();
            else if (g_cfg.ini_changes == IniAsk && !g_ini_pending) {
                g_ini_pending = true;
                logf(VISE_LOG_INFO, "overkill: overkill.ini was edited; apply it from the Overkill menu page");
            }
        }
    }
    std::vector<std::pair<int, int>> todo;
    { std::lock_guard l(mutex); todo.swap(pending); }
    for (auto [row, value] : todo) {
        // which tune is shown: nothing saved
        if (row == TType) { sel_type = (sel_type + 1) % kTypes; sel_weapon = -1; continue; }
        if (row == CamKind) { sel_cam = (sel_cam + 1) % 5; continue; }
        if (row == CamMore) { cam_more = !cam_more; continue; }
        if (row == PresetSlot) { sel_preset = (sel_preset + 1) % kPresets; continue; }
        if (row == Guide) { guide::open(); continue; }
        if (row == TWeapon) { next_weapon(); continue; }
        const ConfigText before = config_text();
        if (row == TMode) g_tune.mode = (g_tune.mode + 1) % 3;
        else if (row == TOwn) {
            if (value != 0) edit_target();
            else if (g_tune.mode != ModeSimple) target()->own = false;
        }
        else if (row == TCut) edit_target().cut = value != 0;
        else if (row >= TPartFirst && row <= TPartLast) {
            float& v = edit_target().need[row - TPartFirst];
            if (v >= kNever - .01f) v = .05f;
            else if (v >= .99f) v = row == TPartLast ? .05f : kNever; // the body always has a threshold
            else cycle(v, {.05f, .1f, .15f, .2f, .25f, .3f, .35f, .4f, .5f, .6f, .75f, .9f, 1.f});
        }
        else if (row == TFallTo) {
            Tune& t = edit_target();
            if (t.fall_to >= 999.f) t.fall_to = 0;
            else {
                do cycle(t.fall_to, {8.f, 10.f, 12.f, 15.f, 18.f, 20.f, 30.f, 45.f, 60.f, 80.f, 100.f, 150.f, 200.f, 300.f, 400.f, 500.f, 800.f, 1000.f});
                while (t.fall_to <= t.fall_from && t.fall_to < 999.f);
                if (t.fall_to <= t.fall_from) t.fall_from = 0;
            }
        }
        else if (row == TFallFrom) {
            Tune& t = edit_target();
            cycle(t.fall_from, {0.f, 2.f, 3.f, 5.f, 7.f, 10.f, 15.f, 20.f, 25.f, 30.f, 50.f, 75.f, 100.f, 150.f, 200.f, 300.f, 500.f});
            if (t.fall_from >= t.fall_to) t.fall_from = 0;
        }
        else if (row == TFallMin) {
            Tune& t = edit_target();
            if (t.fall_min >= .99f) t.fall_min = 0;
            else cycle(t.fall_min, {0.f, .1f, .2f, .3f, .4f, .5f, .6f, .7f, .8f, .9f, 1.f});
        }
        else if (row == TDrop) {
            Tune& t = edit_target();
            if (t.drop >= .99f) t.drop = 0;
            else cycle(t.drop, {0.f, .1f, .2f, .3f, .4f, .5f, .6f, .7f, .8f, .9f, 1.f});
        }
        else if (row == TuneRealism || row == TuneScaled) {
            apply_style(row == TuneScaled);
            if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: loaded the %s tuning", row == TuneScaled ? "Scaled Weapons" : "Realistic Weapons");
        }
        else if (row == SurviveSmall || row == SurviveLarge) {
            float& v = row == SurviveSmall ? g_cfg.survive_small : g_cfg.survive_large;
            cycle(v, {0.f, 10.f, 25.f, 50.f, 75.f, 90.f, 100.f});
        }
        else if (bool* f = flag(row)) *f = value != 0;
        else if (cam_chance_row(row)) {
            constexpr float steps[] = {0.f, 10.f, 25.f, 50.f, 75.f, 90.f, 100.f};
            float& c = g_cfg.cam_chance[cam_kind(row)];
            float next = steps[0];
            for (float st : steps) if (st > c + .01f) { next = st; break; }
            c = next;
        }
        else if (row == CamRange) {
            constexpr float steps[] = {30.f, 60.f, 100.f, 200.f, 500.f};
            float next = steps[0];
            for (float st : steps) if (st > g_cfg.killcam_range + .5f) { next = st; break; }
            g_cfg.killcam_range = next;
        }
        else if (row == SlowSpeed || row == Cooldown || (row >= AdvLongFrom && row <= AdvFly)) {
            // press: the next step up, wrapping round to the first
            auto cycle = [](float& v, std::initializer_list<float> steps) {
                float next = *steps.begin();
                for (float st : steps) if (st > v + .001f) { next = st; break; }
                v = next;
            };
            switch (row) {
            case SlowSpeed: cycle(g_cfg.slowmo_speed, {.05f, .1f, .15f, .2f, .25f, .35f, .5f}); break;
            case Cooldown: cycle(g_cfg.slowmo_cooldown, {0.f, 1.f, 2.f, 3.f, 5.f, 10.f}); break;
            case AdvLongFrom: // 50 .. 200, then off (0), then back to 50
                if (g_cfg.adv_long_from >= 199.f) g_cfg.adv_long_from = 0.f;
                else cycle(g_cfg.adv_long_from, {50.f, 75.f, 100.f, 150.f, 200.f});
                break;
            case AdvHold: cycle(g_cfg.adv_long_hold, {.2f, .3f, .45f, .6f, .8f, 1.f}); break;
            case AdvFreeze: cycle(g_cfg.adv_freeze, {.3f, .5f, .8f, 1.2f, 1.6f, 2.f}); break;
            case AdvFly: cycle(g_cfg.adv_fly_speed, {.5f, .75f, 1.f, 1.5f, 2.f}); break;
            }
        }
        else if (row == IniApply || row == IniAlwaysApply || row == IniStopAsking) {
            if (!g_ini_pending) continue; // already handled (a stale press)
            if (row == IniStopAsking) { g_cfg.ini_changes = IniOff; g_ini_pending = false; }
            else {
                apply_ini_edit();
                if (row == IniAlwaysApply) g_cfg.ini_changes = IniAlways;
            }
            os::ini_write("overkill", "IniChanges", kIniChangesKeys[g_cfg.ini_changes], g_ini);
            g_ini_seen = ini_stamp();
            continue; // only the choice is saved: the rest stays as edited
        }
        else if (row == IniMode) {
            g_cfg.ini_changes = (g_cfg.ini_changes + 1) % 3;
            if (g_cfg.ini_changes != IniAsk) g_ini_pending = false;
        }
        else if (cam_approach_row(row)) {
            int& a = g_cfg.cam_approach[cam_kind(row)];
            a = (a + 1) % 4;
        }
        else if (const int k = preset_slot(row); k >= 0) {
            if ((row - PresetFirst) % 2 == 0) save_preset(k);
            else if (load_preset(k)) { if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: loaded preset %d", k + 1); }
            shown.clear(); // labels and toggles change
            continue;      // already saved (or nothing to load)
        }
        else if (cam_length_row(row)) {
            constexpr float steps[] = {.75f, 1.f, 1.5f, 2.f, 3.f, 4.f, 5.f};
            float& len = g_cfg.cam_seconds[cam_kind(row)];
            float next = steps[0];
            for (float st : steps) if (st > len + .01f) { next = st; break; }
            len = next;
        }
        save_changed(before);
    }
    if (api) build();
}
} // namespace menu

#ifdef _WIN32
// ------------------------------------------------------------------ Kerosene menu
// Under Kerosene (no vise-menu), the same rows as Kerosene addon pages: every row made once, then its label,
// visibility and switch kept in step with the VISE rows' text each frame.
namespace kero {
const KeroseneApiV1* api = nullptr;
KeroMenu root = 0, cam = 0, tune = 0, presets = 0;
std::array<KeroItem, menu::Count> item{};
std::array<std::string, menu::Count> label;
std::array<int8_t, menu::Count> tog{}, vis{};
bool built = false;

void reset() { built = false; item.fill(0); root = cam = tune = presets = 0; }
void attach(const KeroseneApiV1* a)
{
    if (a && !KEROSENE_API_HAS(a, item_set_description)) {
        logf(VISE_LOG_WARN, "overkill: this Kerosene is too old for Overkill's pages (needs addon ABI 1.1, Kerosene 0.10 or later)");
        a = nullptr;
    }
    if (a != api) { api = a; reset(); }
}
std::string clip(const std::string& t) { return t.size() > 96 ? t.substr(0, 93) + "..." : t; }
const char* text_or(const char* t) { return t ? t : ""; }
KeroMenu page_menu(int r)
{
    const char* p = menu::page_of(r);
    return p == menu::cam_page_id ? cam : p == menu::tune_page_id ? tune : p == menu::presets_page_id ? presets : root;
}
void build()
{
    void* c = api->context;
    root = api->menu_create(c, "Overkill");
    cam = api->menu_create(c, "Overkill: Kill cam");
    tune = api->menu_create(c, "Overkill: Weapons and gore");
    presets = api->menu_create(c, "Overkill: Presets");
    if (!root || !cam || !tune || !presets) {
        logf(VISE_LOG_WARN, "overkill: Kerosene would not make Overkill's pages");
        api = nullptr;
        return;
    }
    const auto l = menu::labels();
    for (int r = 0; r < menu::Count; ++r) {
        void* user = reinterpret_cast<void*>(intptr_t(r + 1));
        const std::string text = clip(l[r].empty() ? std::string("-") : l[r]);
        if (bool* f = menu::flag(r)) {
            item[r] = api->add_toggle(c, page_menu(r), text.c_str(), text_or(menu::describe(r)), *f ? 1 : 0,
                                      reinterpret_cast<KeroToggleFn>(&menu::on_toggle), user);
            tog[r] = *f ? 1 : 0;
        } else {
            item[r] = api->add_action(c, page_menu(r), text.c_str(), text_or(menu::describe(r)),
                                      reinterpret_cast<KeroActionFn>(&menu::on_action), user);
        }
        label[r] = l[r];
        vis[r] = 1;
        if (l[r].empty() && item[r]) { api->item_set_visible(c, item[r], 0); vis[r] = 0; }
    }
    api->add_link(c, root, "Overkill: Kill cam", "Slow motion and a camera on your kills: which kills, basic or advanced, how often and how long.", cam);
    api->add_link(c, root, "Overkill: Weapons and gore", "What it takes to cut, per weapon type and per weapon: each body part, range falloff, and whether limbs drop or fly.", tune);
    api->add_link(c, root, "Overkill: Presets", "Load the built-in Realistic Weapons or Scaled Weapons tuning, or save all your Overkill settings to a preset slot and load them back.", presets);
    built = true;
    logf(VISE_LOG_INFO, "overkill: settings pages added to Kerosene (Addons > Overkill)");
}
void sync()
{
    if (!api) return;
    if (!built) { build(); if (!built) return; }
    void* c = api->context;
    const auto l = menu::labels();
    for (int r = 0; r < menu::Count; ++r) {
        if (!item[r]) continue;
        if (l[r] != label[r]) {
            if (!l[r].empty()) {
                api->item_set_label(c, item[r], clip(l[r]).c_str());
                api->item_set_description(c, item[r], text_or(menu::describe(r)));
            }
            label[r] = l[r];
        }
        const int8_t v = l[r].empty() ? 0 : 1;
        if (v != vis[r]) { api->item_set_visible(c, item[r], v); vis[r] = v; }
        if (bool* f = menu::flag(r)) {
            const int8_t t = *f ? 1 : 0;
            if (t != tog[r]) { api->item_set_toggle(c, item[r], t); tog[r] = t; }
        }
    }
}
} // namespace kero

// ------------------------------------------------------------------ setup guide
// A window over the game that walks through the main settings, one step at a time, using the menu's own rows
// (their text, explanation and press), so a choice here is the same as one in the menu. Opens by itself once,
// on the first run, and from the menu any time. Drawn with ViceHook's overlay (Kerosene's ViceHook, or VISE's
// ViceHook bridge). Keyboard: arrows, Enter, Backspace, Esc. Pad: d-pad, A, B.
namespace guide {
using namespace menu;
struct Step { const char* title; const char* text; std::vector<int> rows; };
const std::vector<Step>& steps()
{
    static const std::vector<Step> s = [] {
        std::vector<Step> v = {
            {"Welcome to Overkill",
             "Overkill makes heavy hits tear people apart, piece by piece, and gives your best kills a slow-motion kill cam. "
             "This guide goes through the main settings and says what each one does. Every choice is saved as you make it, "
             "and you can open this guide again from the Overkill menu.",
             {Enabled}},
            {"How easily limbs come off",
             "Every weapon has its own damage needed to take off each body part. Start from one of the two built-in tunings. "
             "You can fine-tune single weapons later on the Overkill: Weapons and gore page.",
             {TuneScaled, TuneRealism, TMode}},
            {"After a limb comes off",
             "Losing the head always kills. Someone who loses a hand, a foot or a bigger piece goes down in the game's injured "
             "state, conscious and writhing. These chances decide who lives on and who bleeds out.",
             {SurviveSmall, SurviveLarge, Dying, Blood}},
            {"Who is left alone",
             "Overkill can leave your partner, your group and the game's story characters alone. They still take the game's "
             "own damage.",
             {Spare, SpareStory}},
            {"Kill cam",
             "Your kills can get slow motion and a camera on the victim. Basic sweeps round them; advanced freezes time and "
             "flies the camera in to a close-up.",
             {KillCam, SlowSpeed, Cooldown, CamRange}},
            {"Kill cam for each kind of kill",
             "Driving, headshot, other gunshot, explosion and bleed-out kills each have their own kill cam settings. "
             "Pick a kind of kill, then set it up; pick the next kind to set that one.",
             {CamKind}},
            {"All set",
             "That's the main settings done. More are in the Overkill menu: long shots on Overkill: Kill cam, every weapon on "
             "Overkill: Weapons and gore, and three slots to save your setup on Overkill: Presets.",
             {IniMode}},
        };
        for (int r = CamFirst; r <= CamLast; ++r) v[5].rows.push_back(r);
        return v;
    }();
    return s;
}

bool is_open = false;
int step = 0, sel = 0;
bool auto_tried = false;
double flash_until = 0;
std::string flash;
enum Key { KUp, KDown, KLeft, KRight, KOk, KBack, KClose, KCount };
bool prev[KCount]{};
double next_repeat[KCount]{};
// Keys and pad buttons as ViceHook's key handler sees them: under ViceHook, blocking the game's keyboard (below)
// also hides it from GetAsyncKeyState, but the handler still gets every key, and pad buttons as VK_GAMEPAD_*.
bool g_key[256]{};
bool g_handler = false;
void on_key(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL, BOOL up)
{
    if (key < 256) g_key[key] = !up;
}
// The game's own controls, turned off each frame while the guide is open, as VISE's menu does while it is open
// (the same set, pads 0 and 2). Under Kerosene, ViceHook's blockGameInput also holds the keyboard and pad.
constexpr int32_t kControls[] = {-1860390754, 1141111167, -1384133541, 1710877787, 1138488863, 814057702, -69749786, -875187602, 285921746, 1662638961, 97156178, -1503741260, -558677229, -944425974, 359624985, 1840825903, 2080465600, 1291350480, -578604409, 1477198963, -824104112, -640622144, -1879280170, -822242784, -17122892, 130948705, -128997553, 559666674, 1925351654, -485697785, -1404316431, -1220818313, -719620017, -562475458, -197984200, -674562833, 1671483992, 1708280984};
void disable_controls()
{
    for (int32_t pad : {0, 2})
        for (int32_t c : kControls) g_inv.invoke_void(vise::natives::PAD::DISABLE_CONTROL_ACTION, pad, c, true);
}
void hook_keys(bool on)
{
    if (on == g_handler) return;
    if (on && vh::api.keyboardHandlerRegister) { vh::api.keyboardHandlerRegister(on_key); g_handler = true; }
    else if (!on && g_handler) {
        if (vh::api.keyboardHandlerUnregister) vh::api.keyboardHandlerUnregister(on_key);
        g_handler = false;
        std::memset(g_key, 0, sizeof g_key);
    }
}

bool available() { return vh::api.can_draw(); }
void open()
{
    if (!available()) return;
    is_open = true;
    step = 0;
    sel = 0;
    for (bool& p : prev) p = true; // the key that opened it does not act at once
    hook_keys(true);
}
void close()
{
    is_open = false;
    hook_keys(false);
    if (!g_setup_done) {
        g_setup_done = true;
        os::ini_write("overkill", "SetupDone", "true", g_ini);
        g_ini_seen = ini_stamp();
    }
}

// a row's menu text without the menu's "(press ...)" hints, and with its switch state
std::string shown_text(int r, const std::string& l)
{
    std::string t = l;
    for (size_t p; (p = t.find(" (press")) != std::string::npos;) {
        const size_t e = t.find(')', p);
        t.erase(p, e == std::string::npos ? std::string::npos : e - p + 1);
    }
    const size_t b = t.find_first_not_of(' ');
    t = b == std::string::npos ? std::string() : t.substr(b);
    if (bool* f = flag(r)) t += *f ? ":  On" : ":  Off";
    return t;
}

struct Entry { int row; int kind; std::string text; }; // kind 0 row, 1 next/finish, 2 back, 3 close
std::vector<Entry> entries(const std::array<std::string, Count>& l)
{
    std::vector<Entry> e;
    const Step& s = steps()[step];
    for (int r : s.rows) if (!l[r].empty()) e.push_back({r, 0, shown_text(r, l[r])});
    const bool last = step + 1 == int(steps().size());
    e.push_back({-1, 1, last ? "Finish" : "Next"});
    if (step > 0) e.push_back({-1, 2, "Back"});
    if (!last) e.push_back({-1, 3, "Close the guide"});
    return e;
}

bool focused()
{
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}
void poll(bool down[KCount])
{
    const bool f = focused();
    auto k = [f](int vk) { return g_key[vk] || (f && (GetAsyncKeyState(vk) & 0x8000) != 0); };
    down[KUp] = k(VK_UP) || g_key[0xCB] || g_key[0xD3];    // VK_GAMEPAD_DPAD_UP, left stick up
    down[KDown] = k(VK_DOWN) || g_key[0xCC] || g_key[0xD4];
    down[KLeft] = k(VK_LEFT) || g_key[0xCD] || g_key[0xD6];
    down[KRight] = k(VK_RIGHT) || g_key[0xCE] || g_key[0xD5];
    down[KOk] = k(VK_RETURN) || g_key[0xC3];               // VK_GAMEPAD_A
    down[KBack] = k(VK_BACK) || g_key[0xC4];               // VK_GAMEPAD_B
    down[KClose] = k(VK_ESCAPE);
    VhPad p{};
    if (vh::api.getPadState && vh::api.getPadState(&p)) {
        down[KUp] |= (p.buttons & 0x0001) != 0 || p.thumbLY > 16000;
        down[KDown] |= (p.buttons & 0x0002) != 0 || p.thumbLY < -16000;
        down[KLeft] |= (p.buttons & 0x0004) != 0 || p.thumbLX < -16000;
        down[KRight] |= (p.buttons & 0x0008) != 0 || p.thumbLX > 16000;
        down[KOk] |= (p.buttons & 0x1000) != 0;   // A / cross
        down[KBack] |= (p.buttons & 0x2000) != 0; // B / circle
    }
}
// pressed this frame, with repeats while up/down/left/right are held
bool pressed(int k, const bool down[KCount])
{
    const double now = GetTickCount64() / 1000.0;
    bool hit = false;
    if (down[k] && !prev[k]) { hit = true; next_repeat[k] = now + .4; }
    else if (down[k] && k <= KRight && now >= next_repeat[k]) { hit = true; next_repeat[k] = now + .12; }
    return hit;
}

void press_row(int r)
{
    void* user = reinterpret_cast<void*>(intptr_t(r + 1));
    if (bool* f = flag(r)) on_toggle(user, *f ? 0 : 1);
    else on_action(user);
    if (r == TuneScaled || r == TuneRealism) {
        flash = r == TuneScaled ? "Scaled Weapons tuning loaded" : "Realistic Weapons tuning loaded";
        flash_until = g_time + 2.5;
    }
}
void go(int to)
{
    if (to >= int(steps().size())) { close(); return; }
    step = (std::max)(0, to);
    sel = 0;
}

float text_width(const std::string& t, float size)
{
    const float w = vh::api.getTextWidth ? vh::api.getTextWidth(t.c_str(), size) : 0.f;
    return w > 0.f ? w : float(t.size()) * size * .3f;
}
std::vector<std::string> wrap(const std::string& text, float size, float max_w)
{
    std::vector<std::string> out;
    std::string line, word;
    auto flush_word = [&] {
        if (word.empty()) return;
        const std::string tryline = line.empty() ? word : line + " " + word;
        if (!line.empty() && text_width(tryline, size) > max_w) { out.push_back(line); line = word; }
        else line = tryline;
        word.clear();
    };
    for (char ch : text) {
        if (ch == ' ') flush_word();
        else word += ch;
    }
    flush_word();
    if (!line.empty()) out.push_back(line);
    return out;
}

void draw(const std::vector<Entry>& e)
{
    auto& d = vh::api;
    const float x = .27f, w = .46f, y = .13f, h = .74f, pad = .02f, inner = w - 2 * pad;
    d.drawRect(x, y, w, h, 0x0C0E13EEu);
    d.drawRect(x, y, w, .006f, 0xB3202AFFu);
    char head[64];
    std::snprintf(head, sizeof head, "OVERKILL SETUP   %d / %d", step + 1, int(steps().size()));
    d.drawText(head, x + pad, y + .022f, .015f, 0x8A909CFFu, 0);
    const Step& s = steps()[step];
    d.drawText(s.title, x + pad, y + .045f, .03f, 0xFFFFFFFFu, 0);
    float cy = y + .095f;
    for (const auto& line : wrap(s.text, .018f, inner)) { d.drawText(line.c_str(), x + pad, cy, .018f, 0xD2D6DEFFu, 0); cy += .025f; }
    cy += .02f;
    for (int i = 0; i < int(e.size()); ++i) {
        const bool on = i == sel;
        const float rh = .036f;
        if (e[i].kind != 0 && (i == 0 || e[i - 1].kind == 0)) cy += .012f; // a gap before the buttons
        if (on) {
            d.drawRect(x + pad - .006f, cy - .006f, inner + .012f, rh, 0x2A303CFFu);
            d.drawRect(x + pad - .006f, cy - .006f, .003f, rh, 0xB3202AFFu);
        }
        const uint32_t col = e[i].kind == 0 ? (on ? 0xFFFFFFFFu : 0xC8CCD4FFu) : (on ? 0xFFFFFFFFu : 0x9CA3B0FFu);
        d.drawText(e[i].text.c_str(), x + pad + .006f, cy, .02f, col, 0);
        cy += rh + .004f;
    }
    // what the chosen row does
    const char* about = nullptr;
    if (sel < int(e.size())) {
        if (e[sel].kind == 0) about = describe(e[sel].row);
        else if (e[sel].kind == 1) about = step + 1 == int(steps().size()) ? "Close the guide. Open it again from the Overkill menu." : "On to the next step.";
        else if (e[sel].kind == 2) about = "Back to the previous step.";
        else about = "Close the guide; everything you set so far is kept. Open it again from the Overkill menu.";
    }
    float ay = y + h - .155f;
    if (about) {
        int n = 0;
        for (const auto& line : wrap(about, .016f, inner)) {
            if (++n > 4) break;
            d.drawText(line.c_str(), x + pad, ay, .016f, 0xA7AEBBFFu, 0);
            ay += .022f;
        }
    }
    if (g_time < flash_until) d.drawText(flash.c_str(), x + w - pad, y + .022f, .015f, 0x7CD992FFu, 2);
    d.drawText("Up/Down: choose   Enter or Left/Right: change   Backspace: back   Esc: close   (pad: d-pad, A, B)",
               x + w / 2, y + h - .032f, .014f, 0x707786FFu, 1);
}

void tick()
{
    if (!is_open && !g_setup_done && !auto_tried && g_time > 20 && !slowmo::active && available()) {
        // the first run: open once the player is in the world, not on a loading screen
        const auto player = vise::game::Player::local(g_inv).ped_handle();
        if (player.valid() && !g_inv.call<bool>(vise::natives::CAMERA::IS_SCREEN_FADED_OUT) &&
            !g_inv.call<bool>(vise::natives::DLC::GET_IS_LOADING_SCREEN_ACTIVE)) {
            auto_tried = true;
            open();
            if (vh::api.showNotification) vh::api.showNotification("Overkill: first-time setup. Esc closes it; it's also in the Overkill menu.");
        }
    }
    if (!is_open) return;
    if (!available()) { is_open = false; hook_keys(false); return; }
    if (vh::api.blockGameInput) vh::api.blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV);
    disable_controls();
    const auto l = labels();
    auto e = entries(l);
    sel = std::clamp(sel, 0, int(e.size()) - 1);
    bool down[KCount]{};
    poll(down);
    bool hit[KCount];
    for (int k = 0; k < KCount; ++k) hit[k] = pressed(k, down);
    for (int k = 0; k < KCount; ++k) prev[k] = down[k];
    if (hit[KClose]) { close(); return; }
    if (hit[KUp]) sel = (sel + int(e.size()) - 1) % int(e.size());
    if (hit[KDown]) sel = (sel + 1) % int(e.size());
    const Entry cur = e[sel];
    if (hit[KBack]) { if (step > 0) go(step - 1); else { close(); return; } }
    else if (hit[KOk] || hit[KLeft] || hit[KRight]) {
        if (cur.kind == 0) press_row(cur.row);
        else if (hit[KLeft] && !hit[KOk]) { if (step > 0) go(step - 1); }
        else if (cur.kind == 1) { go(step + 1); if (!is_open) return; }
        else if (cur.kind == 2) go(step - 1);
        else if (hit[KOk]) { close(); return; }
    }
    draw(entries(l));
}
} // namespace guide
#else
// Kerosene and the ViceHook overlay the guide is drawn with are Windows only.
namespace guide {
bool available() { return false; }
void open() {}
} // namespace guide
#endif

// ------------------------------------------------------------------ lifecycle

bool g_started = false;
bool g_bundled = false;
bool g_deferring = false;   // bundled copy standing down for the standalone plugin
double g_defer_check = -1;
bool g_own_timer = false;   // this copy lifts the engine's minimum slowed step itself (standalone, or a bundling
                            // host that does not do it)
double g_timer_retry = 0;

#ifdef _WIN32
constexpr wchar_t kStandaloneMarker[] = L"OVERKILL_STANDALONE_ACTIVE";
// Which bundled copy runs when the standalone plugin is absent: the first to claim it (its module address).
constexpr wchar_t kBundledMarker[] = L"OVERKILL_BUNDLED_ACTIVE";

HMODULE own_module()
{
    HMODULE m = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&g_started), &m);
    return m;
}
// True if this bundled copy holds (or now takes) the claim; false if another loaded copy holds it.
bool claim_bundled()
{
    wchar_t v[32]{}, mine[32];
    std::swprintf(mine, 32, L"%llX", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(own_module())));
    if (GetEnvironmentVariableW(kBundledMarker, v, 32) > 0 && std::wcscmp(v, mine) != 0) {
        // held by another copy: still loaded? (a module that went without releasing it leaves a stale claim)
        HMODULE other = nullptr;
        const auto addr = static_cast<uintptr_t>(std::wcstoull(v, nullptr, 16));
        if (addr && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                       reinterpret_cast<LPCWSTR>(addr), &other) &&
            reinterpret_cast<uintptr_t>(other) == addr)
            return false;
    }
    SetEnvironmentVariableW(kBundledMarker, mine);
    return true;
}
void release_bundled()
{
    wchar_t v[32]{}, mine[32];
    std::swprintf(mine, 32, L"%llX", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(own_module())));
    if (GetEnvironmentVariableW(kBundledMarker, v, 32) > 0 && std::wcscmp(v, mine) == 0)
        SetEnvironmentVariableW(kBundledMarker, nullptr);
}
bool standalone_active()
{
    wchar_t v[4];
    return GetEnvironmentVariableW(kStandaloneMarker, v, 4) > 0;
}
void mark_standalone(bool on) { SetEnvironmentVariableW(kStandaloneMarker, on ? L"1" : nullptr); }
#else
// No other Linux mod builds Overkill in: the one copy always runs.
bool claim_bundled() { return true; }
void release_bundled() {}
bool standalone_active() { return false; }
void mark_standalone(bool) {}
#endif

void drop_menu()
{
    if (menu::api) {
        for (auto it : menu::items) if (it) menu::api->remove_item(it);
        if (menu::page && menu::api->remove_submenu) menu::api->remove_submenu(menu::page);
        if (menu::cam_page && menu::api->remove_submenu) menu::api->remove_submenu(menu::cam_page);
        if (menu::tune_page && menu::api->remove_submenu) menu::api->remove_submenu(menu::tune_page);
        if (menu::presets_page && menu::api->remove_submenu) menu::api->remove_submenu(menu::presets_page);
    }
    menu::api = nullptr;
    menu::page = 0;
    menu::cam_page = 0;
    menu::tune_page = 0;
    menu::presets_page = 0;
    menu::items.fill(0);
    menu::shown.clear();
}

// The bite, in the copy that is running.
int64_t bite_here(const vise::NativeHandle& ped, const vise::NativeHandle& attacker, const vise::Vec3& at, float radius,
                  uint32_t flags)
{
    if (!g_cfg.enabled) return 0;
    if (!game::available) return -1;
    if (!ped.valid() || !(radius > 0.f) || !std::isfinite(radius) || !std::isfinite(at.x) || !std::isfinite(at.y) ||
        !std::isfinite(at.z))
        return 0;
    const auto player = vise::game::Player::local(g_inv).ped_handle();
    if (player.valid() && ped.lo == player.lo && ped.hi == player.hi) return 0;
    if (!g_inv.call<bool>(vise::natives::ENTITY::DOES_ENTITY_EXIST, ped) || !g_inv.call<bool>(vise::natives::PED::IS_PED_HUMAN, ped))
        return 0;
    if (spared(ped)) return 0; // your partner, your group, story characters
    // the ped's (and the attacker's) pool ids: the dismemberment request takes those
    game::Pool pool{};
    if (!game::read_pool(pool)) return -1;
    if (g_peds.size() < pool.capacity) g_peds.resize(pool.capacity);
    uint32_t index = 0, id = game::invalid_ped, by = game::invalid_ped;
    for (uint32_t i = 0; i < pool.capacity && (id == game::invalid_ped || (attacker.valid() && by == game::invalid_ped)); ++i) {
        uint32_t pid = 0;
        if (!game::pool_id(pool, i, pid)) continue;
        vise::NativeHandle h{};
        if (!game::to_handle(reinterpret_cast<void*>(pool.storage + i * uintptr_t(pool.stride)), h)) continue;
        if (h.lo == ped.lo && h.hi == ped.hi) { index = i; id = pid; }
        if (attacker.valid() && h.lo == attacker.lo && h.hi == attacker.hi) by = pid;
    }
    if (id == game::invalid_ped) return 0;
    Tracked& t = g_peds[index];
    if (t.id != id) { // not seen by the scan yet
        t = Tracked{};
        t.id = id;
        t.max_health = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_MAX_HEALTH, ped);
        t.health = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, ped);
    }
    // in reach: the torso means the whole body; otherwise every listed part whose bone is close
    uint64_t limbs = 0;
    bool whole = false;
    const float r2 = radius * radius;
    for (const auto& b : kBones) {
        vise::Vec3 p{};
        if (!bone_position(ped, b.bone, p)) continue;
        const float dx = p.x - at.x, dy = p.y - at.y, dz = p.z - at.z;
        if (dx * dx + dy * dy + dz * dz > r2) continue;
        if (b.limb < 0) whole = true;
        else limbs |= 1ull << b.limb;
    }
    if (whole) limbs = game::burst_mask;
    else {
        // a whole arm or leg in reach takes its lower parts with it; a forearm or calf its hand or foot
        auto covers = [&](int upper, int a, int b) { if (limbs & (1ull << upper)) limbs &= ~((1ull << a) | (1ull << b)); };
        covers(game::LUpperArm, game::LHand, game::LForearm);
        covers(game::RUpperArm, game::RHand, game::RForearm);
        covers(game::LThigh, game::LFoot, game::LCalf);
        covers(game::RThigh, game::RFoot, game::RCalf);
        covers(game::LForearm, game::LHand, game::LHand);
        covers(game::RForearm, game::RHand, game::RHand);
        covers(game::LCalf, game::LFoot, game::LFoot);
        covers(game::RCalf, game::RFoot, game::RFoot);
    }
    limbs &= ~t.cut;
    t.hold_until = g_time + 1.5;
    if (!limbs) {
        if (g_cfg.log) logf(VISE_LOG_INFO, "overkill: bite (%.2f m): nothing (more) in reach", radius);
        return 0;
    }
    const int32_t health = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, ped);
    const int result = game::submit(id, by, limbs, cut_push::make({}, whole ? 4.8f : 3.2f, .2f));
    if (g_cfg.log)
        logf(result >= 0 ? VISE_LOG_INFO : VISE_LOG_WARN, "overkill: bite (%.2f m): limbs 0x%llX%s: %s", radius,
             static_cast<unsigned long long>(limbs), whole ? " (whole body)" : "",
             result == 1 ? "accepted" : result == 0 ? "rejected" : result == -1 ? "unavailable" : "faulted (disabled)");
    if (result != 1) return result < 0 ? result : 0;
    t.cut |= limbs;
    ++g_bursts;
    const bool alive = health > 0;
    queue_aftermath(ped, limbs, whole, alive);
    if ((flags & OVERKILL_BITE_KILL) && alive) {
        // as fatal cuts do: a tick after the cut, once the dismemberment request has gone through
        if (!g_falls.empty() && g_falls.back().ped.lo == ped.lo && g_falls.back().ped.hi == ped.hi) g_falls.back().kill = true;
        else kill_now(ped);
    }
    return static_cast<int64_t>(limbs);
}
int64_t VISE_CALL bite_abi(const OverkillHandle* ped, const OverkillHandle* attacker, const OverkillVec3* at, float radius,
                           uint32_t flags)
{
    if (!ped || !at) return 0;
    return bite_here(vise::NativeHandle{ped->lo, ped->hi}, vise::NativeHandle{attacker ? attacker->lo : 0, attacker ? attacker->hi : 0},
                     vise::Vec3{at->x, at->y, at->z}, radius, flags);
}
const OverkillGoreV1 g_gore_table{sizeof(OverkillGoreV1), 1, &bite_abi};

} // namespace

#ifdef _WIN32
// plugins\overkill.ini beside the given module (the .asi that hosts Overkill)
inline void ini_beside(HMODULE module, char* out, size_t size)
{
    wchar_t wpath[MAX_PATH * 2];
    const DWORD n = GetModuleFileNameW(module, wpath, MAX_PATH * 2);
    std::wstring p(wpath, n);
    p = p.substr(0, p.find_last_of(L"\\/") + 1) + L"overkill.ini";
    WideCharToMultiByte(CP_ACP, 0, p.c_str(), -1, out, static_cast<int>(size), nullptr, nullptr);
}
#endif

// image_base 0: find the game's image. Returns false (and logs why) if Overkill cannot run.
// bundled: a plugin that builds this file in. host_owns_timer: that host lifts the engine's minimum slowed step
// itself, asking kill_cam_running(); otherwise the running copy does it.
inline bool start(const vise_host_api_v1* host, uintptr_t image_base, const char* ini_path, bool bundled,
                  bool host_owns_timer = true)
{
    g_host = vise::Host(host);
    g_inv.bind(host);
    g_bundled = bundled;
    std::snprintf(g_ini, sizeof g_ini, "%s", ini_path);
    read_config();
    if (!ini_stamp()) save_config();
    apply_host_settings();
    g_ini_seen = ini_stamp();
    const char* who = bundled ? "overkill (bundled)" : "overkill";
    g_base = image_base ? image_base : game::find_image_base();
    if (!g_base) {
        logf(VISE_LOG_ERROR, "%s: game image not found; disabled", who);
        return false;
    }
    if (!game::verify()) {
        logf(VISE_LOG_ERROR, "%s: game code differs from 1.0.2.1 (dismemberment signatures); disabled", who);
        return false;
    }
    if (!bundled) mark_standalone(true);
    g_own_timer = !bundled || !host_owns_timer;
    if (!bundled) fine_time::install();
    g_started = true;
    discover_damage_packs();
    logf(VISE_LOG_INFO, "%s %s: dismemberment signatures verified; tuning=%s kill_cam=%d dying=%d",
         who, kVersion, kModeKeys[g_tune.mode], g_cfg.kill_cam, g_cfg.dying);
    return true;
}

// Isolated In-Game Voice Audition Studio (dev/tuning):
// Eliminates all GTA gameplay interference while pain_audition is ON:
//   1. Zero Aggro: SET_EVERYONE_IGNORE_PLAYER + SET_POLICE_IGNORE_PLAYER + combat task clear.
//   2. Zero Ambient Chatter: STOP_PED_SPEAKING(true) gags all nearby NPCs except the active speaker,
//      and holds the nearest subject still (TASK_STAND_STILL) so they don't wander away.
//   3. Zero 5-Second Cooldown & Zero Random Dice-Roll Rejections: resets SpeechContext +0x20/+0x30 directly.
//   4. Auto-Skips Dead Hashes + Player Self-Voice Fallback: works anywhere (even with 0 NPCs nearby),
//      never stops on a silent `none` slot, and lets you cycle voice actors with D-Pad UP!
//   5. Live Hot-Reloadable `audition.txt`: edit audition.txt on disk without ever restarting GTA VI.
void audition_tick()
{
    struct DynEntry { std::string label; uint32_t hash; };
    static std::vector<DynEntry> s_entries;
    static uint64_t s_file_stamp = UINT64_MAX;
    static bool s_was_active = false;
    static double s_next_calm_refresh = 0;
    static double s_next_stand_still = 0;
    static vise::NativeHandle s_active_speaker{};
    static uint32_t s_last_resolved_ctx = 0;
    static int32_t s_idx = -1;
    static int32_t s_actor_slot = 0; // 0 = nearest NPC, 1..N-1 = other nearby NPCs / Player
    static int s_pending_frames = 0;
    static int s_step_dir = 0; // +1 next, -1 prev, 0 replay/actor-switch

    auto player_obj = vise::game::Player::local(g_inv);
    const auto player = player_obj.ped_handle();

    if (!g_cfg.pain_audition) {
        if (s_was_active) {
            s_was_active = false;
            s_pending_frames = 0;
            s_active_speaker = {};
            if (player.valid()) {
                player_obj.set_everyone_ignore(false);
                player_obj.set_police_ignore(false);
                const auto ppos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, player, true);
                game::Pool pool{};
                if (game::read_pool(pool)) {
                    const uint32_t cap = (std::min)(pool.capacity, static_cast<uint32_t>(g_peds.size()));
                    for (uint32_t i = 0; i < cap; ++i) {
                        const Tracked& t = g_peds[i];
                        if (t.id == 0 || t.skip || t.dead_at > 0) continue;
                        uint32_t cur_id = 0;
                        if (!game::pool_id(pool, i, cur_id) || cur_id != t.id) continue;
                        void* ent = reinterpret_cast<void*>(pool.storage + i * uintptr_t(pool.stride));
                        vise::NativeHandle h{};
                        if (!game::to_handle(ent, h)) continue;
                        const auto pos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, h, true);
                        const float dx = pos.x - ppos.x, dy = pos.y - ppos.y, dz = pos.z - ppos.z;
                        if (dx * dx + dy * dy + dz * dz < 35.0f * 35.0f) {
                            g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, false);
                            g_inv.invoke_void(vise::natives::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, h, false);
                        }
                    }
                }
            }
        }
        return;
    }

    if (!player.valid()) return;

    auto reload_entries_if_needed = [&](bool notify) {
        std::string txt_path;
        if (g_ini[0]) {
            std::string base(g_ini);
            const auto slash = base.find_last_of("/\\");
            txt_path = (slash == std::string::npos ? std::string(".") : base.substr(0, slash)) + "/audition.txt";
        }
        const uint64_t stamp = txt_path.empty() ? 0 : os::file_stamp(txt_path.c_str());
        if (!s_entries.empty() && stamp == s_file_stamp) return;
        s_file_stamp = stamp;
        std::vector<DynEntry> loaded;
        if (stamp != 0) {
            if (FILE* f = std::fopen(txt_path.c_str(), "r")) {
                char line[256]{};
                while (std::fgets(line, sizeof line, f)) {
                    char* p = line;
                    while (*p == ' ' || *p == '\t') ++p;
                    if (!*p || *p == '#' || *p == ';' || *p == '\r' || *p == '\n') continue;
                    char lbl[128]{}, hstr[64]{};
                    if (std::sscanf(p, "%127s %63s", lbl, hstr) == 2) {
                        uint32_t hv = 0;
                        if (hstr[0] == '0' && (hstr[1] == 'x' || hstr[1] == 'X'))
                            hv = static_cast<uint32_t>(std::strtoul(hstr, nullptr, 16));
                        else
                            hv = joaat32(hstr);
                        if (hv != 0) loaded.push_back({lbl, hv});
                    }
                }
                std::fclose(f);
            }
        }
        if (loaded.empty()) {
            static const struct { const char* l; uint32_t h; } kDefaults[] = {
                {"CONF_0x35CC810F",         0x35CC810Fu},
                {"SCREAM_TERROR",           joaat32("SCREAM_TERROR")},
                {"SCREAM_SHOCKED",          joaat32("SCREAM_SHOCKED")},
                {"PAIN_HIGH",               joaat32("PAIN_HIGH")},
                {"DYING_MOAN",              joaat32("DYING_MOAN")},
                {"GENERIC_FRIGHTENED_HIGH", joaat32("GENERIC_FRIGHTENED_HIGH")},
                {"GENERIC_SHOCKED_HIGH",    joaat32("GENERIC_SHOCKED_HIGH")},
                {"FIRE_A_663765A1",         0x663765A1u},
                {"FIRE_B_3C21D384",         0x3C21D384u},
                {"DEATH_1A_38C1A0D7",       0x38C1A0D7u},
                {"DEATH_1B_FFDEE02B",       0xFFDEE02Bu},
                {"DEATH_1C_3A64C454",       0x3A64C454u},
                {"DEATH_1D_A7781B6D",       0xA7781B6Du},
                {"DEATH_2A_D436CCF3",       0xD436CCF3u},
                {"DEATH_2B_275DD821",       0x275DD821u},
                {"DEATH_2C_B959905D",       0xB959905Du},
                {"DEATH_2D_F9B7C1B1",       0xF9B7C1B1u},
                {"DEATH_2E_4FAE2225",       0x4FAE2225u},
                {"DEATH_3_3BD03BA7",        0x3BD03BA7u},
                {"DEATH_T1_47DCB760",       0x47DCB760u},
                {"DEATH_T2_D257A8E1",       0xD257A8E1u},
                {"PAIN_C5_F42FFC2B",        0xF42FFC2Bu},
                {"PAIN_C6A_C01C695A",       0xC01C695Au},
                {"PAIN_C6B_1C697DB4",       0x1C697DB4u},
                {"PAIN_C6C_5A3A62C6",       0x5A3A62C6u},
                {"PAIN_C6D_82BDD6BA",       0x82BDD6BAu},
                {"PAIN_C6E_033E7A87",       0x033E7A87u},
                {"PAIN_C7A_97938E13",       0x97938E13u},
                {"PAIN_C7B_AA3D1DD9",       0xAA3D1DD9u},
                {"PAIN_C7C_6F1F1F54",       0x6F1F1F54u},
                {"PAIN_C7D_6ECAD571",       0x6ECAD571u},
                {"PAIN_C7E_1A36C006",       0x1A36C006u},
                {"PAIN_C8A_2CAE1D0A",       0x2CAE1D0Au},
                {"PAIN_C8B_90EA7A87",       0x90EA7A87u},
                {"PAIN_C8C_95B60677",       0x95B60677u},
                {"PAIN_C8D_722AD92F",       0x722AD92Fu},
                {"PAIN_C9_D1905115",        0xD1905115u},
                {"PAIN_C10_06E9A759",       0x06E9A759u},
                {"PAIN_C11A_DFD54480",      0xDFD54480u},
                {"PAIN_C11B_A7D97ADB",      0xA7D97ADBu},
                {"PAIN_C11C_48E55EA1",      0x48E55EA1u},
                {"PAIN_C14_C6E0C121",       0xC6E0C121u},
                {"PAIN_C15_277CE144",       0x277CE144u},
                {"PAIN_C16_163B43A3",       0x163B43A3u},
                {"PAIN_C17_92507DC1",       0x92507DC1u},
                {"PAIN_C18_C6F3EA13",       0xC6F3EA13u},
            };
            for (const auto& d : kDefaults) loaded.push_back({d.l, d.h});
        }
        const bool changed = !s_entries.empty();
        s_entries = std::move(loaded);
        if (s_idx >= static_cast<int32_t>(s_entries.size())) s_idx = 0;
        if (notify && changed) {
            logf(VISE_LOG_INFO, "overkill: [%.2fs] AUDITION hot-reloaded audition.txt (%zu entries)", g_time, s_entries.size());
        }
    };

    reload_entries_if_needed(false);

    // 1. Enforce zero aggro, silence all background chatter, and keep nearest mannequin still
    if (!s_was_active || g_time >= s_next_calm_refresh) {
        s_was_active = true;
        s_next_calm_refresh = g_time + 0.5;
        player_obj.set_everyone_ignore(true);
        player_obj.set_police_ignore(true);
    }
    g_inv.invoke_void(vise::natives::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS_FOR_AMBIENT_PEDS_THIS_FRAME);

    struct Actor { vise::NativeHandle h{}; float d2 = 1e9f; bool is_player = false; };
    Actor actors[5]{};
    int n_actors = 0;
    const auto ppos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, player, true);
    game::Pool pool{};
    if (game::read_pool(pool)) {
        const uint32_t cap = (std::min)(pool.capacity, static_cast<uint32_t>(g_peds.size()));
        for (uint32_t i = 0; i < cap; ++i) {
            const Tracked& t = g_peds[i];
            if (t.id == 0 || t.skip || t.dead_at > 0) continue;
            uint32_t cur_id = 0;
            if (!game::pool_id(pool, i, cur_id) || cur_id != t.id) continue;
            void* ent = reinterpret_cast<void*>(pool.storage + i * uintptr_t(pool.stride));
            vise::NativeHandle h{};
            if (!game::to_handle(ent, h)) continue;
            if (h.lo == player.lo && h.hi == player.hi) continue;
            const auto pos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, h, true);
            const float dx = pos.x - ppos.x, dy = pos.y - ppos.y, dz = pos.z - ppos.z;
            const float d2 = dx * dx + dy * dy + dz * dz;
            if (d2 < 25.0f * 25.0f) {
                g_inv.invoke_void(vise::natives::PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, h, true);
                if (g_inv.call<bool>(vise::natives::PED::IS_PED_IN_COMBAT, h, player))
                    g_inv.invoke_void(vise::natives::TASK::CLEAR_PED_TASKS, h);
                const bool is_cur_speaking = s_active_speaker.valid() &&
                    h.lo == s_active_speaker.lo && h.hi == s_active_speaker.hi &&
                    (s_pending_frames > 0 || g_inv.call<bool>(vise::natives::AUDIO::IS_ANY_SPEECH_PLAYING, h));
                if (!is_cur_speaking)
                    g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, h, true);
            }
            if (d2 < 20.0f * 20.0f) {
                if (n_actors < 4) {
                    actors[n_actors++] = {h, d2, false};
                } else if (d2 < actors[3].d2) {
                    actors[3] = {h, d2, false};
                }
                for (int k = n_actors - 1; k > 0 && actors[k].d2 < actors[k - 1].d2; --k)
                    std::swap(actors[k], actors[k - 1]);
            }
        }
    }
    // Always append Player ped at the end so auditioning works anywhere (even with 0 NPCs around!)
    actors[n_actors++] = {player, 0.f, true};

    // Keep the selected NPC subject standing calmly next to you instead of walking off
    const int sel_preview = std::clamp(s_actor_slot, int32_t(0), int32_t(n_actors - 1));
    if (!actors[sel_preview].is_player && actors[sel_preview].d2 < 12.0f * 12.0f && g_time >= s_next_stand_still) {
        s_next_stand_still = g_time + 0.9;
        if (!g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, actors[sel_preview].h))
            g_inv.invoke_void(vise::natives::TASK::TASK_STAND_STILL, actors[sel_preview].h, int32_t(1200));
    }

    if (g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, player, false)) return;

    const bool next = g_inv.call<bool>(vise::natives::PAD::IS_CONTROL_JUST_PRESSED, int32_t(0), joaat32("INPUT_GAME_MENU_RIGHT"));
    const bool prev = g_inv.call<bool>(vise::natives::PAD::IS_CONTROL_JUST_PRESSED, int32_t(0), joaat32("INPUT_GAME_MENU_LEFT"));
    const bool replay = g_inv.call<bool>(vise::natives::PAD::IS_CONTROL_JUST_PRESSED, int32_t(0), joaat32("INPUT_GAME_MENU_DOWN"));
    const bool switch_actor = g_inv.call<bool>(vise::natives::PAD::IS_CONTROL_JUST_PRESSED, int32_t(0), joaat32("INPUT_GAME_MENU_UP"));

    if (next || prev || replay || switch_actor) {
        reload_entries_if_needed(true);
        const int32_t total = static_cast<int32_t>(s_entries.size());
        if (total <= 0) return;

        if (switch_actor) {
            s_actor_slot = (s_actor_slot + 1) % n_actors;
            if (s_idx < 0) s_idx = 0;
            s_step_dir = 0;
        } else if (s_idx < 0) {
            s_idx = prev ? (total - 1) : 0;
            s_step_dir = prev ? -1 : 1;
        } else if (next) {
            s_idx = (s_idx + 1) % total;
            s_step_dir = 1;
        } else if (prev) {
            s_idx = (s_idx + total - 1) % total;
            s_step_dir = -1;
        } else {
            s_step_dir = 0;
        }

        // Stop any currently playing line on all candidate actors (including Player) right now;
        // fire the new zero-cooldown sound 2 frames (~20 ms) later once the audio thread clears ctx.
        for (int c = 0; c < n_actors; ++c) {
            g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, actors[c].h, false);
            g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_SPEECH, actors[c].h, int32_t(0));
            g_inv.invoke_void(vise::natives::AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH, actors[c].h, int32_t(0));
        }
        if (s_last_resolved_ctx) reset_speech_cooldown(s_last_resolved_ctx);
        s_pending_frames = 2;
        return;
    }

    if (s_pending_frames <= 0) return;
    if (--s_pending_frames > 0) return;
    const int32_t total = static_cast<int32_t>(s_entries.size());
    if (total <= 0) return;
    if (s_idx < 0 || s_idx >= total) s_idx = 0;
    if (s_actor_slot >= n_actors) s_actor_slot = 0;

    // Try playing starting at s_idx on the preferred actor (with fallback to other actors),
    // and AUTO-SKIP any genuinely empty/unsupported hashes when stepping Right/Left so every tap makes sound!
    const int max_tries = (s_step_dir != 0) ? total : 1;
    bool ok = false;
    int chosen_actor = s_actor_slot;
    int skipped = 0;

    for (int attempt = 0; attempt < max_tries; ++attempt) {
        const DynEntry& e = s_entries[s_idx];
        if (s_last_resolved_ctx) reset_speech_cooldown(s_last_resolved_ctx);
        for (int a = 0; a < n_actors; ++a) {
            const int ci = (s_actor_slot + a) % n_actors;
            g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, actors[ci].h, false);
            if (play_ambient_speech_hash(actors[ci].h, e.hash, true, true)) {
                ok = true;
                chosen_actor = ci;
                break;
            }
        }
        if (ok) break;
        logf(VISE_LOG_INFO, "overkill: [%.2fs] AUDITION auto-skipped [%d/%d] %s (0x%08X) -> no clip on %d actor(s)",
             g_time, s_idx + 1, total, e.label.c_str(), e.hash, n_actors);
        if (s_step_dir == 0) break;
        ++skipped;
        s_idx = (s_idx + (s_step_dir > 0 ? 1 : (total - 1))) % total;
    }

    // Re-gag all non-chosen NPCs so nobody interrupts the line we just started
    for (int a = 0; a < n_actors; ++a) {
        if (a != chosen_actor && !actors[a].is_player)
            g_inv.invoke_void(vise::natives::AUDIO::STOP_PED_SPEAKING, actors[a].h, true);
    }

    const DynEntry& final_e = s_entries[s_idx];
    const Actor& act = actors[chosen_actor];
    s_active_speaker = ok ? act.h : vise::NativeHandle{};
    const uint32_t ctx = g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, act.h);
    const uint32_t last_sp = g_inv.call<uint32_t>(vise::natives::AUDIO::_GET_LAST_PLAYED_SPEECH_FOR_PED, act.h);
    if (ctx) s_last_resolved_ctx = ctx;

    char actor_tag[32]{};
    if (act.is_player) std::snprintf(actor_tag, sizeof actor_tag, "Player");
    else std::snprintf(actor_tag, sizeof actor_tag, "NPC#%d %.1fm", chosen_actor + 1, std::sqrt(act.d2));

    logf(VISE_LOG_INFO, "overkill: [%.2fs] AUDITION [%d/%d] %s (0x%08X) -> %s on %s (skipped=%d, ctx=0x%08X last=0x%08X)",
         g_time, s_idx + 1, total, final_e.label.c_str(), final_e.hash, ok ? "OK" : "none", actor_tag, skipped, ctx, last_sp);

    char msg[160]{};
    std::snprintf(msg, sizeof msg, "[%d/%d] %s (%s) -> %s",
                  s_idx + 1, total, final_e.label.c_str(), act.is_player ? "You" : "NPC", ok ? "PLAYING" : "no clip");
#ifndef _WIN32
    if (pengvin::host && pengvin::host->toast) {
        pengvin::host->toast(pengvin::host->ctx, {msg, std::strlen(msg)}, 2600);
    }
#endif
}

// Keeps the game's loaded core_blood loose-gore PTFX at the wanted lifetime (gore_life.hpp).
inline void loose_gore_tick(int seconds, bool now = false)
{
    static gore_life::State state;
    static double next = 0;
    static int code = -1;
    if (code < 0) {
        if (!g_base || (!seconds && !now)) return;
        code = gore_life::verify(g_base) ? 1 : 0;
        if (!code) logf(VISE_LOG_WARN, "overkill: loose gore lifetime unavailable: game code differs");
    }
    if (!code || (!now && g_time < next)) return;
    next = g_time + 0.5;
    if (!seconds && !state.seconds) return;
    const uintptr_t before = state.file;
    state.look(gore_life::find_file(g_base));
    if (state.file && state.file != before)
        logf(VISE_LOG_INFO, state.usable ? "overkill: loose gore effects found (%d values)"
                                         : "overkill: loose gore effects layout unexpected; left alone (%d)",
             int(state.edits.size()));
    if (state.usable && state.seconds != float(seconds)) {
        state.set(float(seconds));
        logf(VISE_LOG_INFO, seconds ? "overkill: loose gore stays %d s"
                                    : "overkill: loose gore restored to stock lifetime (%d)",
             seconds);
    }
}

inline void tick(double dt)
{
    if (!g_started) return;
    // Clamp dt <= 0.10s so loading hitches or pause spikes never drain bleed-outs or burns in one frame.
    dt = std::clamp(dt, 0.0, 0.10);
    g_time += dt;
    // Teleport / cutscene jump guard: if player jumps > 100m in a single tick, reset slow-mo and active growing pools.
    {
        static vise::Vec3 s_prev_pl{};
        static bool s_has_pl = false;
        const auto pl = vise::game::Player::local(g_inv).ped_handle();
        if (pl.valid()) {
            const auto cur_pl = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, pl, true);
            if (std::isfinite(cur_pl.x) && std::isfinite(cur_pl.y) && std::isfinite(cur_pl.z)) {
                if (s_has_pl) {
                    const float jx = cur_pl.x - s_prev_pl.x, jy = cur_pl.y - s_prev_pl.y, jz = cur_pl.z - s_prev_pl.z;
                    if (jx * jx + jy * jy + jz * jz > 100.f * 100.f) {
                        slowmo::stop();
                        growing_pools::clear();
                        vehicle_impacts::clear();
                    }
                }
                s_prev_pl = cur_pl;
                s_has_pl = true;
            }
        } else {
            s_has_pl = false;
        }
    }
    if (g_bundled && g_time >= g_defer_check) {
        // one copy runs: the standalone plugin if loaded, else the first bundled copy to claim it
        g_defer_check = g_time + 1;
        const bool standalone = standalone_active();
        const bool defer = standalone || !claim_bundled();
        static bool reported = false;
        if (defer != g_deferring || !reported) {
            reported = true;
            if (defer != g_deferring) {
                g_deferring = defer;
                if (defer) { drop_menu(); fine_time::remove(); }
            }
            logf(VISE_LOG_INFO, !defer ? "overkill (bundled): running (no other copy of Overkill is)"
                 : standalone ? "overkill (bundled): standalone overkill.asi is loaded; the bundled copy stands down"
                              : "overkill (bundled): another plugin's copy of Overkill is running; this copy stands down");
        }
    }
    if (g_own_timer && !g_deferring && !fine_time::ready && g_time >= g_timer_retry) {
        g_timer_retry = g_time + 5; // another copy may still hold the sites for a moment
        fine_time::install();
    }
    {
        // The game's own gore switches follow Enabled, FullLimbs, PostMortem, and the player's
        // currently equipped weapon caliber: holding a .22 or 9mm pistol/SMG automatically turns
        // FullLimbs and PostMortem off so low calibers can never bypass our caliber rules on
        // living peds or corpses, while rifles/shotguns/snipers/magnums get full limb & corpse cuts.
        static bool on = false, limbs = false, late = false;
        static float chance = -1.f;
        const bool want = !g_deferring && g_cfg.enabled && game::available;
        bool low_cal = false;
        if (want) {
            const auto pl = vise::game::Player::local(g_inv).ped_handle();
            if (pl.valid()) {
                if (auto w = vise::game::Weapon(g_inv).current_weapon(pl)) {
                    const int wi = weapon_index(*w);
                    const PClass cls = wi >= 0 ? kWeapons[wi].cls : kTypeClass[weapon_type(*w)];
                    low_cal = (cls == PcSmall || cls == PcPistol || cls == PcNone);
                }
            }
        }
        const bool want_limbs = g_cfg.full_limbs && !low_cal;
        // PostMortem only lifts the engine's >10s-after-death refusal so our unified corpse impact
        // model can sever limbs on corpses of any age (including 9mm hands/feet).
        const bool want_late = g_cfg.post_mortem;
        if (want && (!on || chance != bullet_roll() || limbs != want_limbs || late != want_late)) {
            if (on) native_gore::disable();
            limbs = want_limbs;
            late = want_late;
            native_gore::enable(limbs, late, bullet_roll());
            chance = bullet_roll();
            on = true;
        } else if (!want && on) {
            native_gore::disable();
            on = false;
            chance = -1.f;
        }
        if (want && g_cfg.mortal_hits && g_cfg.fatal_cuts && g_cfg.dying) mortal_hook::enable();
        else mortal_hook::disable();
        static bool no_comp_shotgun = false;
        const bool want_no_comp = want && g_cfg.anatomical_wounds;
        if (want_no_comp != no_comp_shotgun) {
            g_inv.invoke_void(vise::natives::GRAPHICS::DISABLE_COMPOSITE_SHOTGUN_DECALS, want_no_comp);
            no_comp_shotgun = want_no_comp;
        }
    }
    if (g_deferring) return;
    menu::tick();
#ifdef _WIN32
    kero::sync();
    guide::tick();
#endif
    if (!g_cfg.enabled || !game::available) {
        g_pending_cuts.clear();
        ground_stab::restore();
        loose_gore_tick(0, true);
        restore_speech_cooldowns();
        vehicle_impacts::clear();
        wounds::clear();
        slowmo::stop();
        fine_time::sync_idle();
        corpses::release_all();
        if (g_training_applied) {
            g_inv.invoke_void(vise::natives::PED::RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER);
            g_training_applied = false;
        }
        return;
    }
    {
        static double next_training_refresh = 0;
        if (g_cfg.melee_training) {
            if (!g_training_applied || g_time >= next_training_refresh) {
                g_inv.invoke_void(vise::natives::PED::SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER, 0.15f);
                g_training_applied = true;
                next_training_refresh = g_time + 2.0;
            }
        } else if (g_training_applied) {
            g_inv.invoke_void(vise::natives::PED::RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER);
            g_training_applied = false;
        }
    }
    loose_gore_tick(static_cast<int>(g_cfg.gore_seconds + 0.5f));
    slowmo::tick();
    corpses::tick();
    aftermath_tick();
    growing_pools::tick();
    spy_damage_pack_queue();
    vehicle_impacts::tick();
    scan();
    bleed_tick();
    audition_tick();
}

#ifdef _WIN32
// Kerosene's addon table (kerosene_addon_init), or NULL when it goes (kerosene_addon_shutdown).
inline void kerosene_attach(const KeroseneApiV1* api) { kero::attach(api); }
#endif

// For a host that bundles Overkill and owns the engine's minimum slowed step: true while the kill cam runs,
// when that minimum should be made tiny so the slowed world moves every frame.
inline bool kill_cam_running() { return g_started && !g_deferring && slowmo::active; }

inline void stop()
{
    loose_gore_tick(0, true);
    restore_speech_cooldowns();
    mortal_hook::disable();
    ground_stab::restore();
    g_inv.invoke_void(vise::natives::GRAPHICS::DISABLE_COMPOSITE_SHOTGUN_DECALS, false);
    vehicle_impacts::clear();
    wounds::clear();
    native_gore::disable();
    slowmo::stop();
    corpses::release_all();
    if (g_training_applied) {
        g_inv.invoke_void(vise::natives::PED::RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER);
        g_training_applied = false;
    }
    fine_time::remove();
    drop_menu();
#ifdef _WIN32
    guide::is_open = false;
    guide::hook_keys(false);
    kero::reset();
#endif
    g_falls.clear();
    g_pending_cuts.clear();
    g_bleeders.clear();
    if (g_started && !g_bundled) mark_standalone(false);
    if (g_started && g_bundled) release_bundled();
    g_started = false;
}

// This copy's gore table if it is the one running, else NULL (see OVERKILL_EXPORT_GORE_API).
inline const OverkillGoreV1* gore_table() { return g_started && !g_deferring ? &g_gore_table : nullptr; }

// Bite through whichever copy of Overkill is running: this one, or another module's (standalone overkill.asi or
// another plugin that bundles it). Returns as OverkillGoreV1::bite; -1 if no copy is running. Game thread only.
inline int64_t bite(const vise::NativeHandle& ped, const vise::NativeHandle& attacker, const vise::Vec3& at, float radius,
                    uint32_t flags = 0)
{
    if (g_started && !g_deferring) return bite_here(ped, attacker, at, radius, flags);
#ifdef _WIN32
    const HMODULE self = own_module();
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE) return -1;
    const OverkillGoreV1* api = nullptr;
    MODULEENTRY32W me{};
    me.dwSize = sizeof me;
    for (BOOL ok = Module32FirstW(snap, &me); ok && !api; ok = Module32NextW(snap, &me)) {
        if (me.hModule == self) continue;
        const auto get = reinterpret_cast<OverkillGoreGetV1>(GetProcAddress(me.hModule, "overkill_gore_get_v1"));
        const OverkillGoreV1* t = get ? get() : nullptr;
        if (t && t->version >= 1 && t->size >= sizeof(OverkillGoreV1) && t->bite) api = t;
    }
    CloseHandle(snap);
    if (!api) return -1;
    const OverkillHandle p{ped.lo, ped.hi}, a{attacker.lo, attacker.hi};
    const OverkillVec3 w{at.x, at.y, at.z};
    return api->bite(&p, &a, &w, radius, flags);
#else
    return -1;
#endif
}

} // namespace overkill

// Put this once, at file scope, in the .cpp of every plugin that builds Overkill in, so other plugins can find
// the running copy's gore table.
#define OVERKILL_EXPORT_GORE_API()                                                                                    \
    extern "C" VISE_PLUGIN_EXPORT const OverkillGoreV1* VISE_CALL overkill_gore_get_v1() { return overkill::gore_table(); }
