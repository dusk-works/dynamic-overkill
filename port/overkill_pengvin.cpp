// Modified by dusk-works, 2027-01-01: Dynamic Overkill v1.3.0 live PengVIn settings and presets (GPL-3.0-only).
// Previously modified by gw1337x, 2026-12-21: Brutal Overkill's settings registered with PengVIn and applied live.
//
// Overkill as a native Linux mod for PengVIn. All logic is in overkill_core.hpp, which talks to a VISE host:
// this file is that host, over PengVIn's mod ABI.
#include "overkill_core.hpp"

#include <filesystem>

namespace {
namespace pv = overkill::pengvin;

struct Callbacks {
    uint32_t size;
    uintptr_t user;
    void (*tick)(uintptr_t user, uint32_t frame, double dt, bool player_ready);
    uintptr_t overlay, on_key, on_mouse, on_gamepad;
    void (*shutdown)(uintptr_t user);
};
static_assert(offsetof(Callbacks, tick) == 16 && sizeof(Callbacks) == 64);

void write_log(void*, vise_log_level_t level, vise_str_view_t message)
{
    const uint8_t to = level >= VISE_LOG_ERROR ? 0 : level == VISE_LOG_WARN ? 1 : level == VISE_LOG_INFO ? 2 : 3;
    pv::host->log(pv::host->ctx, to, {message.data, message.len});
}

vise_status_t query_capability(void*, vise_str_view_t name, int32_t* present)
{
    *present = vise::view(name) == "natives" || vise::view(name) == "script_tick";
    return VISE_OK;
}

vise_status_t invoke_native(void*, uint64_t hash, vise_native_ctx_v1* call)
{
    if (!call || call->arg_count > VISE_NATIVE_MAX_ARGS) return VISE_ERR_INVALID_ARG;
    call->return_count = 0;
    if (!pv::host->natives.invoke(hash, call->args, call->arg_count, call->returns, VISE_NATIVE_MAX_RETURNS))
        return VISE_ERR_UNAVAILABLE;
    call->return_count = VISE_NATIVE_MAX_RETURNS;
    return VISE_OK;
}

vise_host_api_v1 g_vise{};
std::string g_ini_path;

struct HostConfigIds {
    uint32_t preset = 0;
    uint32_t enabled = 0;
    uint32_t melee_dismember = 0;
    uint32_t blade_dismember = 0;
    uint32_t mangled_limbs = 0;
    uint32_t blunt_mangles = 0;
    uint32_t head_blast = 0;
    uint32_t charred_wounds = 0;
    uint32_t combat_maiming = 0;
    uint32_t corpse_melee = 0;
    uint32_t non_vital_limb_dmg = 0;
    uint32_t gun_gore_scale = 0;
    uint32_t car_impact_gore = 0;
    uint32_t car_crush_gore = 0;
    uint32_t explosion_gore = 0;
    uint32_t melee_gore = 0;
    uint32_t melee_facial_injuries = 0;
    uint32_t melee_hitstop = 0;
    uint32_t hitstop_strong_only = 0;
    uint32_t hitstop_strong_threshold = 0;
    uint32_t hitstop_duration_ms = 0;
    uint32_t hitstop_scale_pct = 0;
    uint32_t hitstop_cooldown_ms = 0;
    uint32_t seamless_slowmo = 0;
    uint32_t seamless_slowmo_chance = 0;
    uint32_t kill_cam = 0;
    uint32_t kill_cam_driving = 0;
    uint32_t kill_slowmo_speed = 0;
    uint32_t slowmo_seconds = 0;
    uint32_t slowmo_recover = 0;
    uint32_t slowmo_cooldown = 0;
    uint32_t fatal_cuts = 0;
    uint32_t mortal_hits = 0;
    uint32_t hand_foot_fatal = 0;
    uint32_t muzzle_awareness = 0;
    uint32_t dying_state = 0;
    uint32_t walking_wounded = 0;
    uint32_t blood_pools = 0;
    uint32_t anatomical_wounds = 0;
    uint32_t suffering_overhaul = 0;
    uint32_t blood_intensity = 0;
    uint32_t gunshot_blood = 0;
    uint32_t bleed_trail_intensity = 0;
    uint32_t exit_momentum = 0;
    uint32_t world_impact_damage = 0;
    uint32_t player_crash_trauma = 0;
    uint32_t impact_min_speed = 0;
    uint32_t crash_impact_strength = 0;
    uint32_t keep_corpses = 0;
    uint32_t corpse_seconds = 0;
    uint32_t max_corpses = 0;
    uint32_t corpse_range = 0;
    uint32_t gore_seconds = 0;
    uint32_t spare_companions = 0;
    uint32_t spare_story = 0;
    uint32_t protect_animals = 0;
    uint32_t bleed_out_seconds = 0;
    uint32_t burn_seconds = 0;
    uint32_t fire_runner_chance = 0;
    uint32_t killcam_range = 0;
    uint32_t logging = 0;
} g_cfg_ids;

inline pv::Text tv(std::string_view s) { return {s.data(), s.size()}; }

bool g_applying_preset = false;
uint32_t g_preset_applied_ms = 0;

struct PresetValues {
    double gun_gore, car_impact, car_crush, explosion_gore, melee_gore;
    double blood_int, gunshot_blood, bleed_trail;
    double crash_strength;
    double max_corpses, corpse_sec, gore_sec;
    double slowmo_chance;
    bool kill_cam;
    bool blunt_mangles;
};

constexpr PresetValues kPresets[4] = {
    // 1: Subtle
    {0.65, 0.70, 0.60, 0.80, 0.60, 0.80, 0.80, 0.80, 0.65, 8.0, 120.0, 120.0, 20.0, false, false},
    // 2: Grounded Realism (shipped default)
    {1.00, 1.00, 1.00, 1.00, 1.00, 1.50, 1.25, 1.25, 0.85, 12.0, 180.0, 180.0, 45.0, false, false},
    // 3: Heavy Action
    {1.50, 1.40, 1.30, 1.50, 1.40, 1.80, 1.50, 1.50, 1.15, 16.0, 240.0, 240.0, 60.0, false, true},
    // 4: Extreme
    {2.50, 2.00, 2.00, 2.20, 2.00, 2.50, 2.00, 2.00, 1.50, 24.0, 300.0, 300.0, 75.0, false, true},
};

bool matches_preset(uint32_t idx)
{
    if (idx < 1 || idx > 4) return false;
    const PresetValues& p = kPresets[idx - 1];
    auto eq = [](float a, double b) { return std::fabs(double(a) - b) < 1e-2; };
    return eq(overkill::g_cfg.gun_gore_scale, p.gun_gore) &&
           eq(overkill::g_cfg.car_impact_gore, p.car_impact) &&
           eq(overkill::g_cfg.car_crush_gore, p.car_crush) &&
           eq(overkill::g_cfg.explosion_gore, p.explosion_gore) &&
           eq(overkill::g_cfg.melee_gore, p.melee_gore) &&
           eq(overkill::g_cfg.blood_intensity, p.blood_int) &&
           eq(overkill::g_cfg.gunshot_blood, p.gunshot_blood) &&
           eq(overkill::g_cfg.bleed_trail_intensity, p.bleed_trail) &&
           eq(overkill::g_cfg.occupant_impact_strength, p.crash_strength) &&
           eq(overkill::g_cfg.max_corpses, p.max_corpses) &&
           eq(overkill::g_cfg.corpse_seconds, p.corpse_sec) &&
           eq(overkill::g_cfg.gore_seconds, p.gore_sec) &&
           eq(overkill::g_cfg.seamless_slowmo_chance, p.slowmo_chance) &&
           overkill::g_cfg.kill_cam == p.kill_cam &&
           overkill::g_cfg.blunt_mangles == p.blunt_mangles;
}

void mark_preset_custom()
{
    if (g_applying_preset || !g_cfg_ids.preset || !pv::host || !pv::host->config.get_choice || !pv::host->config.set_choice)
        return;
    // Ignore synchronous/asynchronous PengVIn echoes right after applying a preset, or whenever
    // the live config values still match the currently selected named preset.
    if (g_preset_applied_ms != 0 && (overkill::os::ticks_ms() - g_preset_applied_ms) < 600u)
        return;
    const auto ctx = pv::host->config.ctx;
    const uint32_t cur = pv::host->config.get_choice(ctx, g_cfg_ids.preset);
    if (cur != 0 && !matches_preset(cur))
        pv::host->config.set_choice(ctx, g_cfg_ids.preset, 0);
}

void apply_preset_values(uint32_t idx)
{
    // 0 = Custom (leave all sliders untouched)
    // 1 = Subtle, 2 = Grounded Realism (default), 3 = Heavy Action, 4 = Extreme
    if (idx == 0 || idx > 4 || !pv::host || !pv::host->config.set_float || !pv::host->config.set_bool) return;
    const PresetValues& p = kPresets[idx - 1];
    const auto ctx = pv::host->config.ctx;
    g_applying_preset = true;
    auto sf = [&](uint32_t id, float& dst, double v) {
        dst = static_cast<float>(v);
        if (id) pv::host->config.set_float(ctx, id, v);
    };
    auto sb = [&](uint32_t id, bool& dst, bool v) {
        dst = v;
        if (id) pv::host->config.set_bool(ctx, id, v);
    };
    sf(g_cfg_ids.gun_gore_scale, overkill::g_cfg.gun_gore_scale, p.gun_gore);
    sf(g_cfg_ids.car_impact_gore, overkill::g_cfg.car_impact_gore, p.car_impact);
    sf(g_cfg_ids.car_crush_gore, overkill::g_cfg.car_crush_gore, p.car_crush);
    sf(g_cfg_ids.explosion_gore, overkill::g_cfg.explosion_gore, p.explosion_gore);
    sf(g_cfg_ids.melee_gore, overkill::g_cfg.melee_gore, p.melee_gore);
    sf(g_cfg_ids.blood_intensity, overkill::g_cfg.blood_intensity, p.blood_int);
    sf(g_cfg_ids.gunshot_blood, overkill::g_cfg.gunshot_blood, p.gunshot_blood);
    sf(g_cfg_ids.bleed_trail_intensity, overkill::g_cfg.bleed_trail_intensity, p.bleed_trail);
    sf(g_cfg_ids.crash_impact_strength, overkill::g_cfg.occupant_impact_strength, p.crash_strength);
    overkill::g_cfg.world_impact_strength = overkill::g_cfg.occupant_impact_strength;
    sf(g_cfg_ids.max_corpses, overkill::g_cfg.max_corpses, p.max_corpses);
    sf(g_cfg_ids.corpse_seconds, overkill::g_cfg.corpse_seconds, p.corpse_sec);
    sf(g_cfg_ids.gore_seconds, overkill::g_cfg.gore_seconds, p.gore_sec);
    sf(g_cfg_ids.seamless_slowmo_chance, overkill::g_cfg.seamless_slowmo_chance, p.slowmo_chance);
    sb(g_cfg_ids.kill_cam, overkill::g_cfg.kill_cam, p.kill_cam);
    sb(g_cfg_ids.blunt_mangles, overkill::g_cfg.blunt_mangles, p.blunt_mangles);
    g_preset_applied_ms = overkill::os::ticks_ms();
    if (g_preset_applied_ms == 0) g_preset_applied_ms = 1;
    g_applying_preset = false;
}

void on_choice_change(uintptr_t user, uint32_t, uint32_t value)
{
    if (user == 0) apply_preset_values(value);
}

bool ini_bool(const char* key, bool def)
{
    char buf[32]{};
    overkill::os::ini_read("overkill", key, def ? "true" : "false", buf, sizeof(buf), g_ini_path.c_str());
    return overkill::os::same_text(buf, "true") || overkill::os::same_text(buf, "1") ||
           overkill::os::same_text(buf, "yes") || overkill::os::same_text(buf, "on");
}

double ini_float(const char* key, double def, double lo, double hi)
{
    char buf[64]{};
    overkill::os::ini_read("overkill", key, "", buf, sizeof(buf), g_ini_path.c_str());
    if (!buf[0]) return def;
    char* end = nullptr;
    double v = std::strtod(buf, &end);
    if (end == buf || !std::isfinite(v)) return def;
    return std::clamp(v, lo, hi);
}

void on_bool_change(uintptr_t user, uint32_t, bool value)
{
    switch (user) {
    case 0: overkill::g_cfg.enabled = value; break;
    case 1: overkill::g_cfg.kill_cam = value; mark_preset_custom(); break;
    case 2: overkill::g_cfg.fatal_cuts = value; break;
    case 3: overkill::g_cfg.dying = value; break;
    case 4: overkill::g_cfg.blood_pools = value; break;
    // these two change the game's code: overkill::tick puts them in place on its next run, on the game thread
    case 5: overkill::g_cfg.full_limbs = value; break;
    case 6: overkill::g_cfg.post_mortem = value; break;
    case 7: overkill::g_cfg.spare_companions = value; break;
    case 8: overkill::g_cfg.spare_story = value; break;
    case 9: overkill::g_cfg.log = value; break;
    case 10: overkill::g_cfg.melee_dismember = value; break;
    case 11: overkill::g_cfg.blade_dismember = value; break;
    case 12: overkill::g_cfg.seamless_slowmo = value; break;
    case 14: overkill::g_cfg.melee_hitstop = value; break;
    case 16: overkill::g_cfg.melee_facial_injuries = value; break;
    case 17: overkill::g_cfg.hitstop_strong_only = value; break;
    case 18: overkill::g_cfg.keep_corpses = value; break;
    case 20: overkill::g_cfg.non_vital_limb_dmg = value; break;
    case 21: overkill::g_cfg.suffering_overhaul = value; break;
    case 22: overkill::g_cfg.protect_animals = value; break;
    case 23: overkill::g_cfg.cam_on[overkill::KillDriving] = value; break;
    case 24: overkill::g_cfg.walking_wounded = value; break;
    case 25: overkill::g_cfg.anatomical_wounds = value; break;
    case 26: overkill::g_cfg.mortal_hits = value; break;
    case 27: overkill::g_cfg.exit_momentum = value; break;
    case 28: overkill::g_cfg.world_impact_damage = value; break;
    case 29: overkill::g_cfg.player_crash_trauma = value; break;
    case 30: overkill::g_cfg.muzzle_awareness = value; break;
    case 31: overkill::g_cfg.hand_foot_fatal = value; break;
    case 32: overkill::g_cfg.mangled_limbs = value; break;
    case 33: overkill::g_cfg.head_blast = value; break;
    case 34: overkill::g_cfg.charred_wounds = value; break;
    case 35: overkill::g_cfg.combat_maiming = value; break;
    case 36: overkill::g_cfg.corpse_melee = value; break;
    case 37: overkill::g_cfg.blunt_mangles = value; mark_preset_custom(); break;
    default: break;
    }
}

void on_float_change(uintptr_t user, uint32_t, double value)
{
    if (!std::isfinite(value)) return;
    switch (user) {
    case 0: overkill::g_cfg.explosion_radius = static_cast<float>(std::clamp(value, 1.0, 30.0)); break;
    case 1: overkill::g_cfg.bleed_seconds = static_cast<float>(std::clamp(value, 2.0, 120.0)); break;
    case 2: overkill::g_cfg.killcam_range = static_cast<float>(std::clamp(value, 10.0, 200.0)); break;
    case 3: overkill::g_cfg.slowmo_speed = static_cast<float>(std::clamp(value, 0.05, 1.0)); break;
    case 4: overkill::g_cfg.dismember_chance = static_cast<float>(std::clamp(value, 0.0, 100.0)); break;
    case 10: overkill::g_cfg.hitstop_duration_ms = static_cast<float>(std::clamp(value, 10.0, 150.0)); break;
    case 11: overkill::g_cfg.hitstop_scale_pct = static_cast<float>(std::clamp(value, 5.0, 90.0)); break;
    case 12: overkill::g_cfg.hitstop_cooldown_ms = static_cast<float>(std::clamp(value, 0.0, 2000.0)); break;
    case 13: overkill::g_cfg.hitstop_strong_threshold = static_cast<float>(std::clamp(value, 1.0, 100.0)); break;
    case 14: overkill::g_cfg.seamless_slowmo_chance = static_cast<float>(std::clamp(value, 0.0, 100.0)); mark_preset_custom(); break;
    case 15: overkill::g_cfg.slowmo_seconds = static_cast<float>(std::clamp(value, 0.10, 3.0)); break;
    case 16: overkill::g_cfg.slowmo_recover = static_cast<float>(std::clamp(value, 0.05, 2.0)); break;
    case 17: overkill::g_cfg.slowmo_cooldown = static_cast<float>(std::clamp(value, 0.0, 30.0)); break;
    case 18: overkill::g_cfg.corpse_seconds = static_cast<float>(std::clamp(value, 10.0, 900.0)); mark_preset_custom(); break;
    case 19: overkill::g_cfg.max_corpses = static_cast<float>(std::clamp(value, 1.0, 32.0)); mark_preset_custom(); break;
    case 20: overkill::g_cfg.burn_seconds = static_cast<float>(std::clamp(value, 0.0, 13.0)); break;
    case 21: overkill::g_cfg.blood_intensity = static_cast<float>(std::clamp(value, 0.0, 3.0)); mark_preset_custom(); break;
    case 22: overkill::g_cfg.gun_gore_scale = static_cast<float>(std::clamp(value, 0.0, 3.0)); mark_preset_custom(); break;
    case 23: overkill::g_cfg.car_impact_gore = static_cast<float>(std::clamp(value, 0.0, 3.0)); mark_preset_custom(); break;
    case 24: overkill::g_cfg.car_crush_gore = static_cast<float>(std::clamp(value, 0.0, 3.0)); mark_preset_custom(); break;
    case 25: overkill::g_cfg.explosion_gore = static_cast<float>(std::clamp(value, 0.0, 3.0)); mark_preset_custom(); break;
    case 26: overkill::g_cfg.melee_gore = static_cast<float>(std::clamp(value, 0.0, 3.0)); mark_preset_custom(); break;
    case 27: overkill::g_cfg.gunshot_blood = static_cast<float>(std::clamp(value, 0.0, 3.0)); mark_preset_custom(); break;
    case 28: overkill::g_cfg.bleed_trail_intensity = static_cast<float>(std::clamp(value, 0.0, 3.0)); mark_preset_custom(); break;
    case 29: overkill::g_cfg.corpse_range = static_cast<float>(std::clamp(value, 40.0, 250.0)); break;
    case 30: overkill::g_cfg.gore_seconds = static_cast<float>(std::clamp(value, 0.0, 600.0)); mark_preset_custom(); break;
    case 31: overkill::g_cfg.impact_min_speed = static_cast<float>(std::clamp(value, 6.0, 25.0)); break;
    case 32: {
        const float s = static_cast<float>(std::clamp(value, 0.25, 2.0));
        overkill::g_cfg.occupant_impact_strength = s;
        overkill::g_cfg.world_impact_strength = s;
        mark_preset_custom();
        break;
    }
    case 33: overkill::g_cfg.fire_runner_chance = static_cast<float>(std::clamp(value, 0.0, 100.0)); break;
    default: break;
    }
}

// PengVIn's values over overkill.ini's: at the start, and after each re-read of the file while the game runs.
void apply_host_config()
{
    if (!pv::host || !pv::host->config.get_bool || !pv::host->config.get_float) return;
    const auto ctx = pv::host->config.ctx;
    if (g_cfg_ids.enabled) overkill::g_cfg.enabled = pv::host->config.get_bool(ctx, g_cfg_ids.enabled);
    if (g_cfg_ids.melee_dismember) overkill::g_cfg.melee_dismember = pv::host->config.get_bool(ctx, g_cfg_ids.melee_dismember);
    if (g_cfg_ids.blade_dismember) overkill::g_cfg.blade_dismember = pv::host->config.get_bool(ctx, g_cfg_ids.blade_dismember);
    if (g_cfg_ids.mangled_limbs) overkill::g_cfg.mangled_limbs = pv::host->config.get_bool(ctx, g_cfg_ids.mangled_limbs);
    if (g_cfg_ids.blunt_mangles) overkill::g_cfg.blunt_mangles = pv::host->config.get_bool(ctx, g_cfg_ids.blunt_mangles);
    if (g_cfg_ids.head_blast) overkill::g_cfg.head_blast = pv::host->config.get_bool(ctx, g_cfg_ids.head_blast);
    if (g_cfg_ids.charred_wounds) overkill::g_cfg.charred_wounds = pv::host->config.get_bool(ctx, g_cfg_ids.charred_wounds);
    if (g_cfg_ids.combat_maiming) overkill::g_cfg.combat_maiming = pv::host->config.get_bool(ctx, g_cfg_ids.combat_maiming);
    if (g_cfg_ids.corpse_melee) overkill::g_cfg.corpse_melee = pv::host->config.get_bool(ctx, g_cfg_ids.corpse_melee);
    if (g_cfg_ids.non_vital_limb_dmg) overkill::g_cfg.non_vital_limb_dmg = pv::host->config.get_bool(ctx, g_cfg_ids.non_vital_limb_dmg);
    if (g_cfg_ids.seamless_slowmo) overkill::g_cfg.seamless_slowmo = pv::host->config.get_bool(ctx, g_cfg_ids.seamless_slowmo);
    // Internal engine-patch & model invariants (locked behind the scenes for unified behavior).
    overkill::g_cfg.brutal_fistfights = false;
    overkill::g_cfg.melee_training = false;
    overkill::g_cfg.pain_audition = false;
    overkill::g_cfg.full_limbs = false;
    overkill::g_cfg.post_mortem = true;
    overkill::g_cfg.dismember_chance = 100.0f;
    overkill::g_cfg.explosion_radius = 8.0f;
    if (g_cfg_ids.melee_facial_injuries) overkill::g_cfg.melee_facial_injuries = pv::host->config.get_bool(ctx, g_cfg_ids.melee_facial_injuries);
    if (g_cfg_ids.melee_hitstop) overkill::g_cfg.melee_hitstop = pv::host->config.get_bool(ctx, g_cfg_ids.melee_hitstop);
    if (g_cfg_ids.hitstop_strong_only) overkill::g_cfg.hitstop_strong_only = pv::host->config.get_bool(ctx, g_cfg_ids.hitstop_strong_only);
    if (g_cfg_ids.kill_cam) overkill::g_cfg.kill_cam = pv::host->config.get_bool(ctx, g_cfg_ids.kill_cam);
    if (g_cfg_ids.kill_cam_driving) overkill::g_cfg.cam_on[overkill::KillDriving] = pv::host->config.get_bool(ctx, g_cfg_ids.kill_cam_driving);
    if (g_cfg_ids.fatal_cuts) overkill::g_cfg.fatal_cuts = pv::host->config.get_bool(ctx, g_cfg_ids.fatal_cuts);
    if (g_cfg_ids.mortal_hits) overkill::g_cfg.mortal_hits = pv::host->config.get_bool(ctx, g_cfg_ids.mortal_hits);
    if (g_cfg_ids.hand_foot_fatal) overkill::g_cfg.hand_foot_fatal = pv::host->config.get_bool(ctx, g_cfg_ids.hand_foot_fatal);
    if (g_cfg_ids.muzzle_awareness) overkill::g_cfg.muzzle_awareness = pv::host->config.get_bool(ctx, g_cfg_ids.muzzle_awareness);
    if (g_cfg_ids.dying_state) overkill::g_cfg.dying = pv::host->config.get_bool(ctx, g_cfg_ids.dying_state);
    if (g_cfg_ids.walking_wounded) overkill::g_cfg.walking_wounded = pv::host->config.get_bool(ctx, g_cfg_ids.walking_wounded);
    if (g_cfg_ids.blood_pools) overkill::g_cfg.blood_pools = pv::host->config.get_bool(ctx, g_cfg_ids.blood_pools);
    if (g_cfg_ids.anatomical_wounds) overkill::g_cfg.anatomical_wounds = pv::host->config.get_bool(ctx, g_cfg_ids.anatomical_wounds);
    if (g_cfg_ids.exit_momentum) overkill::g_cfg.exit_momentum = pv::host->config.get_bool(ctx, g_cfg_ids.exit_momentum);
    if (g_cfg_ids.world_impact_damage) overkill::g_cfg.world_impact_damage = pv::host->config.get_bool(ctx, g_cfg_ids.world_impact_damage);
    if (g_cfg_ids.player_crash_trauma) overkill::g_cfg.player_crash_trauma = pv::host->config.get_bool(ctx, g_cfg_ids.player_crash_trauma);
    if (g_cfg_ids.suffering_overhaul) overkill::g_cfg.suffering_overhaul = pv::host->config.get_bool(ctx, g_cfg_ids.suffering_overhaul);
    if (g_cfg_ids.keep_corpses) overkill::g_cfg.keep_corpses = pv::host->config.get_bool(ctx, g_cfg_ids.keep_corpses);
    if (g_cfg_ids.spare_companions) overkill::g_cfg.spare_companions = pv::host->config.get_bool(ctx, g_cfg_ids.spare_companions);
    if (g_cfg_ids.spare_story) overkill::g_cfg.spare_story = pv::host->config.get_bool(ctx, g_cfg_ids.spare_story);
    if (g_cfg_ids.protect_animals) overkill::g_cfg.protect_animals = pv::host->config.get_bool(ctx, g_cfg_ids.protect_animals);
    if (g_cfg_ids.logging) overkill::g_cfg.log = pv::host->config.get_bool(ctx, g_cfg_ids.logging);
    if (g_cfg_ids.hitstop_duration_ms)
        overkill::g_cfg.hitstop_duration_ms = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.hitstop_duration_ms), 10.0, 150.0));
    if (g_cfg_ids.hitstop_scale_pct)
        overkill::g_cfg.hitstop_scale_pct = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.hitstop_scale_pct), 5.0, 90.0));
    if (g_cfg_ids.hitstop_cooldown_ms)
        overkill::g_cfg.hitstop_cooldown_ms = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.hitstop_cooldown_ms), 0.0, 2000.0));
    if (g_cfg_ids.hitstop_strong_threshold)
        overkill::g_cfg.hitstop_strong_threshold = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.hitstop_strong_threshold), 1.0, 100.0));
    if (g_cfg_ids.seamless_slowmo_chance)
        overkill::g_cfg.seamless_slowmo_chance = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.seamless_slowmo_chance), 0.0, 100.0));
    if (g_cfg_ids.kill_slowmo_speed)
        overkill::g_cfg.slowmo_speed = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.kill_slowmo_speed), 0.05, 1.0));
    if (g_cfg_ids.slowmo_seconds)
        overkill::g_cfg.slowmo_seconds = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.slowmo_seconds), 0.10, 3.0));
    if (g_cfg_ids.slowmo_recover)
        overkill::g_cfg.slowmo_recover = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.slowmo_recover), 0.05, 2.0));
    if (g_cfg_ids.slowmo_cooldown)
        overkill::g_cfg.slowmo_cooldown = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.slowmo_cooldown), 0.0, 30.0));
    if (g_cfg_ids.corpse_seconds)
        overkill::g_cfg.corpse_seconds = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.corpse_seconds), 10.0, 900.0));
    if (g_cfg_ids.max_corpses)
        overkill::g_cfg.max_corpses = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.max_corpses), 1.0, 32.0));
    if (g_cfg_ids.corpse_range)
        overkill::g_cfg.corpse_range = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.corpse_range), 40.0, 250.0));
    if (g_cfg_ids.gore_seconds)
        overkill::g_cfg.gore_seconds = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.gore_seconds), 0.0, 600.0));
    if (g_cfg_ids.impact_min_speed)
        overkill::g_cfg.impact_min_speed = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.impact_min_speed), 6.0, 25.0));
    if (g_cfg_ids.crash_impact_strength) {
        const float s = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.crash_impact_strength), 0.25, 2.0));
        overkill::g_cfg.occupant_impact_strength = s;
        overkill::g_cfg.world_impact_strength = s;
    }
    if (g_cfg_ids.bleed_out_seconds)
        overkill::g_cfg.bleed_seconds = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.bleed_out_seconds), 2.0, 120.0));
    if (g_cfg_ids.burn_seconds)
        overkill::g_cfg.burn_seconds = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.burn_seconds), 0.0, 13.0));
    if (g_cfg_ids.fire_runner_chance)
        overkill::g_cfg.fire_runner_chance = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.fire_runner_chance), 0.0, 100.0));
    if (g_cfg_ids.blood_intensity)
        overkill::g_cfg.blood_intensity = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.blood_intensity), 0.0, 3.0));
    if (g_cfg_ids.gunshot_blood)
        overkill::g_cfg.gunshot_blood = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.gunshot_blood), 0.0, 3.0));
    if (g_cfg_ids.bleed_trail_intensity)
        overkill::g_cfg.bleed_trail_intensity = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.bleed_trail_intensity), 0.0, 3.0));
    if (g_cfg_ids.gun_gore_scale)
        overkill::g_cfg.gun_gore_scale = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.gun_gore_scale), 0.0, 3.0));
    if (g_cfg_ids.car_impact_gore)
        overkill::g_cfg.car_impact_gore = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.car_impact_gore), 0.0, 3.0));
    if (g_cfg_ids.car_crush_gore)
        overkill::g_cfg.car_crush_gore = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.car_crush_gore), 0.0, 3.0));
    if (g_cfg_ids.explosion_gore)
        overkill::g_cfg.explosion_gore = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.explosion_gore), 0.0, 3.0));
    if (g_cfg_ids.melee_gore)
        overkill::g_cfg.melee_gore = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.melee_gore), 0.0, 3.0));
    if (g_cfg_ids.killcam_range)
        overkill::g_cfg.killcam_range = static_cast<float>(std::clamp(pv::host->config.get_float(ctx, g_cfg_ids.killcam_range), 10.0, 200.0));
}

void register_host_config(const pv::Host* host)
{
    if (!host || !host->config.register_bool || !host->config.register_float) return;
    const auto ctx = host->config.ctx;
    auto reg_b = [&](std::string_view key, std::string_view label, std::string_view desc, bool def, uintptr_t slot) {
        return host->config.register_bool(ctx, tv(key), tv(label), tv(desc), def, on_bool_change, slot);
    };
    auto reg_f = [&](std::string_view key, std::string_view label, std::string_view desc, double def,
                     double lo, double hi, double step, uintptr_t slot) {
        return host->config.register_float(ctx, tv(key), tv(label), tv(desc), def, lo, hi, step, on_float_change, slot);
    };
    // --- Master & Core Gore Intensity ---
    g_cfg_ids.enabled = reg_b("enabled", "Enable Dynamic Overkill", "Master switch for dismemberment, blood, suffering, and trauma overhaul.", ini_bool("Enabled", true), 0);
    if (host->config.register_choice) {
        const pv::Text opts[5] = {tv("Custom"), tv("Subtle"), tv("Grounded Realism"), tv("Heavy Action"), tv("Extreme")};
        g_applying_preset = true;
        g_cfg_ids.preset = host->config.register_choice(
            ctx, tv("preset"), tv("[Presets] Tuning preset"),
            tv("Apply a tuned profile across gore, blood, corpse, and slow-mo sliders (reopen menu to see updated numbers; moving any slider switches back to Custom)."),
            opts, 5, 2, on_choice_change, 0);
        g_applying_preset = false;
    }
    g_cfg_ids.gun_gore_scale = reg_f("gun_gore_scale", "[Gore] Gunfire sensitivity", "How easily gunfire severs limbs (0 = off, 1 = default, higher = more sensitive).", 1.0, 0.0, 3.0, 0.05, 22);
    g_cfg_ids.car_impact_gore = reg_f("car_impact_gore", "[Gore] Car impact sensitivity", "How easily medium and high-speed car impacts sever limbs (0 = off, 1 = default, higher = more sensitive).", 1.0, 0.0, 3.0, 0.05, 23);
    g_cfg_ids.car_crush_gore = reg_f("car_crush_gore", "[Gore] Car wheel-crush sensitivity", "How easily low-speed (under 35 mph) wheel crushes sever limbs, scaled by vehicle weight (0 = off, 1 = default).", 1.0, 0.0, 3.0, 0.05, 24);
    g_cfg_ids.explosion_gore = reg_f("explosion_gore", "[Gore] Explosion sensitivity", "How easily explosions sever limbs (0 = off, 1 = default, higher = more sensitive).", 1.0, 0.0, 3.0, 0.05, 25);
    g_cfg_ids.melee_gore = reg_f("melee_gore", "[Gore] Melee / blade sensitivity", "How easily blades and melee strikes sever limbs (0 = off, 1 = default, higher = more sensitive).", 1.0, 0.0, 3.0, 0.05, 26);
    g_cfg_ids.mangled_limbs = reg_b("mangled_limbs", "[Gore] Mangled limbs (compound fractures)", "Car wheel crushes, medium vehicle impacts, blasts, and sustained gunfire can shatter and bend limbs before full severing.", true, 32);
    g_cfg_ids.blunt_mangles = reg_b("blunt_mangles", "[Gore] Blunt compound fractures", "Allow heavy blunt weapons (bats, crowbars, hammers) to cause exposed-bone limb fractures after repeated limb hits.", false, 37);
    g_cfg_ids.head_blast = reg_b("head_blast", "[Gore] Head explosion (HeadBlast)", "Use skull-burst head explosions on shotguns, heavy rifles, snipers, magnums, blasts, and extreme vehicle impacts instead of clean decapitation.", true, 33);
    g_cfg_ids.charred_wounds = reg_b("charred_wounds", "[Gore] Charred blast & fire wounds", "Apply scorched/charred dismemberment visuals on explosions and burning victims.", true, 34);
    g_cfg_ids.blade_dismember = reg_b("blade_dismember", "[Gore] Blade dismemberment", "Allow knives and bladed weapons to sever limbs.", true, 11);
    g_cfg_ids.melee_dismember = reg_b("melee_dismember", "[Gore] Blunt / pistol-whip dismemberment", "Off stops punches, bats, and pistol-whips from blowing off heads.", false, 10);
    g_cfg_ids.combat_maiming = reg_b("combat_maiming", "[Gore] Functional combat maiming", "Arm/hand hits force weapon drops and ruin aim; leg hits cause buckling staggers and limping; head/blast hits knock off hats and glasses.", true, 35);
    g_cfg_ids.corpse_melee = reg_b("corpse_melee", "[Gore] Downed & corpse melee chops", "Allow blades, knives, and heavy blunt weapons to chop, stab, and strike downed and dead human peds.", true, 36);
    // --- Blood Overhaul ---
    g_cfg_ids.blood_pools = reg_b("blood_pools", "[Blood] Enable blood overhaul", "Master toggle for all extra mod blood pools, splatter, trails, and stump VFX.", ini_bool("BloodPools", true), 4);
    g_cfg_ids.blood_intensity = reg_f("blood_intensity", "[Blood] Global intensity", "Master multiplier for ALL mod blood: cut pools, gunshot splatter, bleed trails, and stump VFX (0 = stock only, 1.5 = default).", 1.5, 0.0, 3.0, 0.05, 21);
    g_cfg_ids.gunshot_blood = reg_f("gunshot_blood", "[Blood] Gunshot splatter", "Extra scale for directional bullet exit splatter on non-dismembering shots (multiplies with Global intensity, 1.25 = default).", 1.25, 0.0, 3.0, 0.05, 27);
    g_cfg_ids.bleed_trail_intensity = reg_f("bleed_trail_intensity", "[Blood] Bleed-out trails and stump VFX", "Extra scale for crawling blood trails and active stump bleeding VFX (multiplies with Global intensity, 1.25 = default).", 1.25, 0.0, 3.0, 0.05, 28);
    // --- Vehicle & World Impacts ---
    g_cfg_ids.world_impact_damage = reg_b("world_impact_damage", "[Vehicles] Crash and fall trauma", "Apply Delta-V trauma and wounds on hard cabin crashes, ejections, and high-speed falls for human NPCs.", true, 28);
    g_cfg_ids.crash_impact_strength = reg_f("crash_impact_strength", "[Vehicles] Crash trauma strength", "Intensity multiplier for Delta-V cabin crash and ejection/fall impact damage (0.25-2.0, default 0.85).", 0.85, 0.25, 2.0, 0.05, 32);
    g_cfg_ids.player_crash_trauma = reg_b("player_crash_trauma", "[Vehicles] Crash trauma on player", "Also apply cabin crash and fall impact damage to the player character (off by default for mission safety).", false, 29);
    // --- Suffering & Aftermath ---
    g_cfg_ids.suffering_overhaul = reg_b("suffering_overhaul", "[Aftermath] Suffering overhaul", "4-stage anatomical agony/bleed-out audio, motion-energy matching, and pain facial moods.", true, 21);
    g_cfg_ids.hand_foot_fatal = reg_b("hand_foot_fatal", "[Aftermath] Hand/foot loss bleed-out", "When On, losing a hand or foot also bleeds out fatally instead of leaving the victim writhing indefinitely.", false, 31);
    g_cfg_ids.bleed_out_seconds = reg_f("bleed_out_seconds", "[Aftermath] Bleed-out duration (s)", "Seconds a maimed ped takes to bleed out.", ini_float("BleedOutSeconds", 30.0, 2.0, 120.0), 2.0, 120.0, 1.0, 1);
    g_cfg_ids.burn_seconds = reg_f("burn_seconds", "[Aftermath] Burn death duration (s)", "Seconds burning NPCs take to die (0 = vanilla, max 13 s engine cap).", ini_float("BurnSeconds", 13.0, 0.0, 13.0), 0.0, 13.0, 1.0, 20);
    g_cfg_ids.fire_runner_chance = reg_f("fire_runner_chance", "[Aftermath] Fire runner chance (%)", "Chance that an upright burning NPC sprints frantically instead of collapsing or flailing in place (0-100%, default 75%).", 75.0, 0.0, 100.0, 5.0, 33);
    // --- Corpse Retention ---
    g_cfg_ids.keep_corpses = reg_b("keep_corpses", "[Corpses] Keep ambient corpses", "Retain nearby ambient street corpses longer before engine cleanup.", true, 18);
    g_cfg_ids.max_corpses = reg_f("max_corpses", "[Corpses] Max retained corpses", "Maximum ambient corpses retained at once (1-32; 12 recommended for dense crowds).", 12.0, 1.0, 32.0, 1.0, 19);
    g_cfg_ids.corpse_seconds = reg_f("corpse_seconds", "[Corpses] Retention duration (s)", "Seconds to retain ambient corpses within range (10-900 s).", 180.0, 10.0, 900.0, 15.0, 18);
    // --- Melee Feel ---
    g_cfg_ids.melee_facial_injuries = reg_b("melee_facial_injuries", "[Melee] Progressive facial injuries", "Stack verified bruising decals on head hits during melee.", true, 16);
    g_cfg_ids.melee_hitstop = reg_b("melee_hitstop", "[Melee] Impact hit-stop", "Brief slow-mo punch/bat impact without losing control.", true, 14);
    // --- Kill Slow-Mo ---
    g_cfg_ids.seamless_slowmo = reg_b("seamless_slowmo", "[Slow-Mo] Kill slow-mo", "Enable brief slow-motion on qualifying kills.", true, 12);
    g_cfg_ids.seamless_slowmo_chance = reg_f("seamless_slowmo_chance", "[Slow-Mo] Kill slow-mo chance (%)", "Chance for qualifying kills to trigger slow-motion (0-100%).", 45.0, 0.0, 100.0, 5.0, 14);
    g_cfg_ids.kill_cam = reg_b("kill_cam", "[Slow-Mo] Kill slow-mo camera pan", "When On, detaches and pans the camera over to the victim during kill slow-mo.", ini_bool("KillCam", false), 1);
    g_cfg_ids.kill_cam_driving = reg_b("kill_cam_driving", "[Slow-Mo] Kill slow-mo camera pan while driving", "Allow kill slow-mo camera pan to trigger while inside a vehicle.", false, 23);
    // --- Safety ---
    g_cfg_ids.spare_companions = reg_b("spare_companions", "[Safety] Spare companions", "Protect companions and group members.", ini_bool("SpareCompanions", true), 7);
    g_cfg_ids.spare_story = reg_b("spare_story", "[Safety] Spare story characters", "Protect persistent story characters.", ini_bool("SpareStoryCharacters", true), 8);
    g_cfg_ids.protect_animals = reg_b("protect_animals", "[Safety] Protect peaceful pets", "Optional (Off by default): shields peaceful ambient dogs and cats (invincible, fireproof, no-ragdoll, flee safely if startled) while leaving mission/guard/K9 dogs, wildlife predators, and all humans normal.", false, 22);
    // --- Advanced Tuning & Diagnostics ---
    g_cfg_ids.anatomical_wounds = reg_b("anatomical_wounds", "[Advanced] Anatomical 7-zone wounds", "Apply verified per-zone body wounds on gunshots, blades, blasts, and heavy impacts (excludes fists and non-lethal KOs).", true, 25);
    g_cfg_ids.mortal_hits = reg_b("mortal_hits", "[Advanced] Non-vital fatal bleed-out hook", "Intercept non-vital killing blows (legs, arms, gut) at the engine level so victims drop into screaming bleed-out instead of instant death.", true, 26);
    g_cfg_ids.non_vital_limb_dmg = reg_b("non_vital_limb_dmg", "[Advanced] Non-vital limb damage reduction", "Standing extremity hits take reduced HP so 2-4 foot shots drop NPCs into writhing instead of insta-killing; downed hand/foot hits soften to 20%.", true, 20);
    g_cfg_ids.fatal_cuts = reg_b("fatal_cuts", "[Advanced] Fatal cuts", "Losing a head kills instantly; losing a limb causes bleed-out.", ini_bool("FatalCuts", true), 2);
    g_cfg_ids.dying_state = reg_b("dying_state", "[Advanced] Injured dying state", "Maimed peds collapse, crawl, and writhe instead of going limp.", ini_bool("DyingState", true), 3);
    g_cfg_ids.walking_wounded = reg_b("walking_wounded", "[Advanced] Walking wounded (leg limp)", "Non-lethal calf and thigh gunshots make standing NPCs visibly limp (skips story characters).", true, 24);
    g_cfg_ids.muzzle_awareness = reg_b("muzzle_awareness", "[Advanced] Muzzle awareness", "Aiming a firearm closely at a conscious downed NPC triggers a terror reaction.", true, 30);
    g_cfg_ids.exit_momentum = reg_b("exit_momentum", "[Advanced] Preserve bailout momentum", "Preserve vehicle velocity when exiting a moving car before first ground contact.", true, 27);
    g_cfg_ids.impact_min_speed = reg_f("impact_min_speed", "[Advanced] Impact min speed (m/s)", "Minimum sudden speed loss (m/s) before crash or fall trauma triggers (12 m/s is about 27 mph).", 12.0, 6.0, 25.0, 1.0, 31);
    g_cfg_ids.corpse_range = reg_f("corpse_range", "[Advanced] Corpse retention range (m)", "Distance in metres before retained corpses release to keep spawns healthy (40-250 m).", 110.0, 40.0, 250.0, 10.0, 29);
    g_cfg_ids.gore_seconds = reg_f("gore_seconds", "[Advanced] Loose gore duration (s)", "How long detached gore pieces (fingers, toes, skull, bones, tissue) remain on the ground (0 = stock, up to 600 s).", 180.0, 0.0, 600.0, 30.0, 30);
    g_cfg_ids.hitstop_strong_only = reg_b("hitstop_strong_only", "[Advanced] Hit-stop strong hits only", "Trigger hit-stop only when raw melee hit meets threshold.", true, 17);
    g_cfg_ids.hitstop_strong_threshold = reg_f("hitstop_strong_threshold", "[Advanced] Hit-stop strong threshold", "Minimum raw melee damage for strong hit-stop (1-100).", 20.0, 1.0, 100.0, 5.0, 13);
    g_cfg_ids.hitstop_duration_ms = reg_f("hitstop_duration_ms", "[Advanced] Hit-stop duration (ms)", "Hold length before brief ease-out (10-150 ms).", 30.0, 10.0, 150.0, 5.0, 10);
    g_cfg_ids.hitstop_scale_pct = reg_f("hitstop_scale_pct", "[Advanced] Hit-stop speed (%)", "Simulation speed during melee hit-stop (5-90%).", 25.0, 5.0, 90.0, 5.0, 11);
    g_cfg_ids.hitstop_cooldown_ms = reg_f("hitstop_cooldown_ms", "[Advanced] Hit-stop cooldown (ms)", "Minimum time between melee hit-stop pulses (0-2000 ms).", 400.0, 0.0, 2000.0, 25.0, 12);
    g_cfg_ids.kill_slowmo_speed = reg_f("kill_slowmo_speed", "[Advanced] Slow-mo speed", "Time scale during kill slow motion (0.05-1.0).", ini_float("KillSlowMoSpeed", 0.25, 0.05, 1.0), 0.05, 1.0, 0.05, 3);
    g_cfg_ids.slowmo_seconds = reg_f("slowmo_seconds", "[Advanced] Slow-mo duration (s)", "Seconds held in kill slow-mo before easing back (0.1-3.0 s).", ini_float("KillSlowMoSeconds", 0.65, 0.10, 3.0), 0.10, 3.0, 0.05, 15);
    g_cfg_ids.slowmo_recover = reg_f("slowmo_recover", "[Advanced] Slow-mo recovery (s)", "Seconds to ease smoothly back to normal speed (0.05-2.0 s).", ini_float("KillSlowMoRecover", 0.25, 0.05, 2.0), 0.05, 2.0, 0.05, 16);
    g_cfg_ids.slowmo_cooldown = reg_f("slowmo_cooldown", "[Advanced] Slow-mo cooldown (s)", "Delay after recovery before another kill slow-mo (0-30 s).", ini_float("KillSlowMoCooldown", 2.0, 0.0, 30.0), 0.0, 30.0, 0.25, 17);
    g_cfg_ids.killcam_range = reg_f("killcam_range", "[Advanced] Slow-mo range (m)", "Max distance for driving, explosion, and bleed-out slow-mo.", ini_float("KillCamRange", 60.0, 10.0, 200.0), 10.0, 200.0, 5.0, 2);
    g_cfg_ids.logging = reg_b("logging", "[Advanced] Verbose logging", "Log cuts, slow-mo, and bleed-outs to the mod log.", ini_bool("Logging", false), 9);
}

// Once the player is in the world: the first time Overkill may call the game.
void on_tick(uintptr_t, uint32_t, double dt, bool player_ready)
{
    static enum { Waiting, Running, Off } state = Waiting;
    if (state == Waiting && player_ready) {
        state = overkill::start(&g_vise, 0, g_ini_path.c_str(), false) ? Running : Off;
        if (state == Off) {
            constexpr std::string_view why = "Overkill is off: see its log";
            pv::host->toast(pv::host->ctx, {why.data(), why.size()}, 6000);
        }
    }
    if (state == Running) overkill::tick(dt);
}

void on_shutdown(uintptr_t) { overkill::stop(); }

// Resolve overkill.ini inside PengVIn's persistent host->data_dir so mod updates never wipe user edits.
// Null-safe fallback to host->mod_dir, with one-time copy from mod_dir/overkill.ini if data_dir has none yet.
std::string resolve_ini_path(const pv::Host* host)
{
    const bool has_data = host->data_dir.data && host->data_dir.len > 0;
    const bool has_mod = host->mod_dir.data && host->mod_dir.len > 0;
    std::error_code ec;
    if (has_data) {
        const std::filesystem::path data_dir(std::string_view(host->data_dir.data, host->data_dir.len));
        std::filesystem::create_directories(data_dir, ec);
        if (!ec) {
            const std::filesystem::path target = data_dir / "overkill.ini";
            if (!std::filesystem::exists(target, ec) && has_mod) {
                const std::filesystem::path legacy =
                    std::filesystem::path(std::string_view(host->mod_dir.data, host->mod_dir.len)) / "overkill.ini";
                if (std::filesystem::exists(legacy, ec)) {
                    std::filesystem::copy_file(legacy, target, std::filesystem::copy_options::skip_existing, ec);
                }
            }
            return target.string();
        }
    }
    if (has_mod) {
        return (std::filesystem::path(std::string_view(host->mod_dir.data, host->mod_dir.len)) / "overkill.ini").string();
    }
    return "overkill.ini";
}
} // namespace

extern "C" VISE_PLUGIN_EXPORT bool pengvin_mod_entry(const pv::Host* host, Callbacks* callbacks)
{
    if (!host || !callbacks || host->abi_version != pv::kAbiVersion || host->size < sizeof(pv::Host) ||
        callbacks->size < sizeof(Callbacks))
        return false;
    pv::host = host;
    g_ini_path = resolve_ini_path(host);
    register_host_config(host);
    overkill::g_host_settings = apply_host_config; // PengVIn's settings win over overkill.ini's
    g_vise.size = sizeof g_vise;
    g_vise.abi_major = VISE_ABI_MAJOR;
    g_vise.abi_minor = VISE_ABI_MINOR;
    g_vise.log = write_log;
    g_vise.query_capability = query_capability;
    g_vise.invoke_native = invoke_native;
    callbacks->tick = on_tick;
    callbacks->shutdown = on_shutdown;
    return true;
}
