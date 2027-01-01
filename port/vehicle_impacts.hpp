// Adapted from Overkill VI 2.0.0 (GPL-3.0-only) for Dynamic Overkill v1.1.0.
// Included inside namespace overkill, after g_peds and spared().
// Human-only 20 Hz Delta-V vehicle cabin crash, world/fall impact, and bailout momentum helper.
// Never touches animals, protected pet owners, or story/companion NPCs.
#pragma once

namespace vehicle_impacts {
enum class Event { None, Occupant, World, VehicleStrike };
struct State {
    uint32_t id = 0;
    vise::NativeHandle ped{}, vehicle{};
    vise::Vec3 velocity{}, car_velocity{}, position{}, before{};
    float body_health = 1.f;
    float prev_speed = 0.f;
    int health = 0;
    bool seated = false, airborne = false, sampled = false;
    bool ped_collided = false, car_collided = false, ragdoll = false;
    int recent_native_damage = 0;
    double damaged_at = -100.0;
    double sampled_at = 0.0, event_until = 0.0;
    double bowl_cd_until = 0.0;
    double scrape_cd_until = 0.0;
    impact_rules::Cooldowns cooldown;
    Event event = Event::None;
    float event_impact = 0.f;
    bool event_vehicle_bone = false;
};
std::vector<State> states;
double next_sample = 0.0;
float previous_scale = 1.f;

inline bool same(vise::NativeHandle a, vise::NativeHandle b) { return a.lo == b.lo && a.hi == b.hi; }
inline impact_rules::Vector vector(vise::Vec3 v) { return {v.x, v.y, v.z}; }
inline bool seated(vise::NativeHandle h) { return g_inv.call<bool>(vise::natives::PED::IS_PED_SITTING_IN_ANY_VEHICLE, h); }
inline void clear() { states.clear(); next_sample = 0.0; }

inline Event event_for(uint32_t slot)
{
    return slot < states.size() && g_time <= states[slot].event_until ? states[slot].event : Event::None;
}
inline vise::Vec3 motion_before(uint32_t slot)
{
    return slot < states.size() && g_time <= states[slot].event_until ? states[slot].before : vise::Vec3{};
}
inline void consume(uint32_t slot) { if (slot < states.size()) states[slot].event = Event::None; }
inline bool vehicle_bone(uint32_t slot) { return slot < states.size() && states[slot].event_vehicle_bone; }
inline float impact_for(uint32_t slot)
{
    return slot < states.size() && g_time <= states[slot].event_until ? states[slot].event_impact : 0.f;
}

inline void tick()
{
    if (!g_cfg.exit_momentum && !g_cfg.world_impact_damage) {
        if (!states.empty()) clear();
        return;
    }
    if (g_time < next_sample) return;
    next_sample = g_time + 0.05; // 20 Hz; collision policy uses velocity changes, not frame-rate acceleration.
    if (g_time < g_settle_until || g_inv.call<bool>(vise::natives::DLC::GET_IS_LOADING_SCREEN_ACTIVE) ||
        g_inv.call<bool>(vise::natives::CAMERA::IS_SCREEN_FADED_OUT)) {
        clear();
        return;
    }
    float scale = 1.f;
    slowmo::read_scale(scale);
    const bool resample = scale < 0.02f || std::fabs(scale - previous_scale) > 0.05f;
    previous_scale = scale;
    game::Pool pool{};
    if (!game::read_pool(pool)) return;
    if (states.size() < pool.capacity) states.resize(pool.capacity);
    const auto player = vise::game::Player::local(g_inv).ped_handle();
    vise::NativeHandle partner{}, your_group{};
    if (g_cfg.spare_companions) {
        partner = vise::game::Protagonist(g_inv).get_partner_ped();
        if (player.valid()) your_group = vise::game::Ped(g_inv, player).get_ped_group_index();
    }
    struct Bowler { uint32_t slot; vise::NativeHandle ped; vise::Vec3 pos, vel; float spd; };
    std::vector<Bowler> bowlers;
    for (uint32_t i = 0; i < pool.capacity; ++i) {
        State& s = states[i];
        uint32_t id = 0;
        if (!game::pool_id(pool, i, id)) { s = {}; continue; }
        if (s.id != id) s = {};
        if (i < g_peds.size() && g_peds[i].id == id) {
            const Tracked& gt = g_peds[i];
            const bool is_cached_player = (g_player_id != game::invalid_ped && id == g_player_id);
            if (gt.is_animal || gt.animal_protected || (gt.skip && !is_cached_player) || gt.is_spared) {
                s.sampled = false;
                continue;
            }
        }
        vise::NativeHandle h{};
        if (!game::to_handle(reinterpret_cast<void*>(pool.storage + i * uintptr_t(pool.stride)), h)) continue;
        const bool is_player = player.valid() && same(h, player);
        if (is_player) g_player_id = id;
        const bool has_cached = (i < g_peds.size() && g_peds[i].id == id);
        // Human-only; track living peds, lethal cabin crashes, AND fast-moving/flying dead ragdolls
        // so a ped killed by a high-speed car launch or blast still gets wall/pole slam trauma.
        if (!has_cached && !g_inv.call<bool>(vise::natives::PED::IS_PED_HUMAN, h)) {
            s.sampled = false;
            continue;
        }
        if (!is_player && !has_cached && spared(h, partner, your_group)) { s.sampled = false; continue; }
        const int health = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, h);
        const bool in_seat = seated(h);
        auto velocity = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_VELOCITY, h, int32_t(0));
        const float cur_spd = impact_rules::length(vector(velocity));
        // Fast path: unseated, non-ragdolled standing peds moving < 3 m/s skip coords/air/collision/vehicle queries.
        if (!in_seat && !s.seated && !s.ragdoll && !s.airborne && s.prev_speed < 3.0f && health > 0 && cur_spd < 3.0f) {
            s.id = id;
            s.ped = h;
            s.velocity = velocity;
            s.prev_speed = cur_spd;
            s.health = health;
            s.seated = false;
            s.sampled_at = g_time;
            s.sampled = !resample;
            continue;
        }
        const bool ragdoll = !in_seat && g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h);
        if (health <= 0 && !(s.sampled && s.seated)) {
            if (!ragdoll || (cur_spd < 4.0f && s.prev_speed < 4.0f && !s.airborne)) {
                s.health = health;
                s.sampled = false;
                continue;
            }
        }
        s.id = id;
        s.ped = h;
        const auto vehicle = in_seat ? g_inv.call<vise::NativeHandle>(vise::natives::PED::GET_VEHICLE_PED_IS_USING, h, false)
                                     : vise::NativeHandle{};
        const auto position = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, h, true);
        const bool airborne = g_inv.call<bool>(vise::natives::ENTITY::IS_ENTITY_IN_AIR, h);
        const bool ped_collided = !in_seat && g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING, h);
        vise::Vec3 car_velocity{};
        float body_health = 1.f;
        bool car_collided = false;
        if (in_seat && vehicle.valid()) {
            car_velocity = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_VELOCITY, vehicle, int32_t(0));
            body_health = g_inv.call<float>(vise::natives::VEHICLE::GET_VEHICLE_BODY_HEALTH, vehicle);
            car_collided = g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING, vehicle);
        }
        const double dt = g_time - s.sampled_at;
        const float moved = impact_rules::speed_change(vector(s.position), vector(position));
        const bool continuous = s.sampled && !resample && dt > 0.0 && dt <= 0.25 &&
                                impact_rules::finite(vector(velocity)) &&
                                moved < 10.f + impact_rules::length(vector(s.velocity)) * float(dt) * 2.f;
        if (!continuous || g_time - s.damaged_at > 0.25) s.recent_native_damage = 0;
        if (continuous && s.health > health) {
            s.recent_native_damage += s.health - health;
            s.damaged_at = g_time;
        }
        // Ordinary bailout momentum preservation (only once truly outside an existing vehicle, before first
        // contact; skips distant despawning traffic whose vehicle handle has already disappeared).
        const bool in_any_veh = in_seat || g_inv.call<bool>(vise::natives::PED::IS_PED_IN_ANY_VEHICLE, h, false);
        const bool prev_car_alive = s.vehicle.valid() && g_inv.call<bool>(vise::natives::ENTITY::DOES_ENTITY_EXIST, s.vehicle);
        bool near_for_exit = is_player;
        if (!near_for_exit && player.valid() && prev_car_alive) {
            const auto ppos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, player, true);
            const float dx = position.x - ppos.x, dy = position.y - ppos.y, dz = position.z - ppos.z;
            near_for_exit = (dx * dx + dy * dy + dz * dz <= 65.f * 65.f);
        }
        if (continuous && !in_any_veh && !ragdoll && prev_car_alive && near_for_exit && g_cfg.exit_momentum &&
            impact_rules::inherit_motion(s.seated, ped_collided, vector(s.car_velocity), vector(velocity))) {
            g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_VELOCITY, h, s.car_velocity);
            velocity = s.car_velocity;
            if (g_cfg.log) {
                logf(VISE_LOG_INFO, "overkill: [%.2fs] vehicle exit preserved %.1f m/s momentum%s",
                     g_time, impact_rules::length(vector(s.car_velocity)), is_player ? " (player)" : "");
            }
        }
        const bool allow_crash_dmg = g_cfg.world_impact_damage && (!is_player || g_cfg.player_crash_trauma);
        if (allow_crash_dmg && continuous && s.cooldown.ready(in_seat, g_time)) {
            bool hit = false;
            float impact = 0.f, strength = 0.f;
            Event event = Event::None;
            if (in_seat && s.seated && same(vehicle, s.vehicle)) {
                const bool collided = impact_rules::new_contact(car_collided, s.car_collided);
                hit = impact_rules::hard_crash(vector(s.car_velocity), vector(car_velocity), collided,
                                               s.body_health - body_health, g_cfg.impact_min_speed);
                impact = impact_rules::speed_change(vector(s.car_velocity), vector(car_velocity));
                strength = g_cfg.occupant_impact_strength;
                event = Event::Occupant;
            } else if (!in_seat) {
                // Unarmored flying ragdolls slamming into concrete/poles trigger at 80% of cabin-crash
                // min speed (~9.6 m/s / 21.5 mph at default 12 m/s) while keeping 2-sample sustained
                // flight so low-speed bridge shoves (1-4 m/s) can never falsely fire.
                // Check ped_collided directly (not just rising-edge new_contact) so ragdolls that
                // scraped a hood or skimmed asphalt before hitting a pole dead-stop still register.
                const float ragdoll_min = (std::max)(8.0f, g_cfg.impact_min_speed * 0.80f);
                const bool collided = ped_collided;
                const bool landed = s.airborne && !airborne;
                const auto before = s.seated ? s.car_velocity : s.velocity;
                const bool sustained_motion = s.seated || s.prev_speed >= ragdoll_min * 0.65f;
                hit = sustained_motion &&
                      impact_rules::world_impact(vector(before), vector(velocity), collided, landed, ragdoll_min);
                impact = impact_rules::lost_speed(vector(before), vector(velocity));
                strength = g_cfg.world_impact_strength;
                // A ped already flying freely as a fast ragdoll who suddenly loses >= ragdoll_min in 50 ms
                // just slammed into a wall, pole, barrier, or pavement — even if HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE
                // is still lingering from the car that launched them 0.4 s earlier.
                const bool already_flying_ragdoll = s.ragdoll && s.prev_speed >= ragdoll_min * 0.65f;
                event = (!already_flying_ragdoll &&
                         g_inv.call<bool>(vise::natives::ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_VEHICLE, h))
                            ? Event::VehicleStrike
                            : Event::World;
            }
            if (hit) {
                // Never burn the world-impact cooldown on VehicleStrike so a follow-up wall/pole slam
                // 0.3 s after a car launch is never blocked.
                if (event != Event::VehicleStrike) s.cooldown.mark(in_seat, g_time);
                s.event = event;
                s.event_impact = impact;
                s.event_until = g_time + 0.25;
                s.before = s.seated ? s.car_velocity : s.velocity;
                const int max_health = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_MAX_HEALTH, h);
                const int already_taken = s.recent_native_damage;
                s.recent_native_damage = 0;
                s.event_vehicle_bone = (event == Event::VehicleStrike && already_taken > 0);
                // Do not inject extra damage on vehicle strikes when our 5-tier TVehicle model already handles them;
                // apply supplemental Delta-V damage on cabin crashes and high-speed world/ejection impacts.
                if (event != Event::VehicleStrike) {
                    if (health > 0) {
                        const int wanted = impact_rules::damage(impact, max_health, strength);
                        const int add = impact_rules::supplement(wanted, already_taken);
                        if (add > 0) {
                            g_inv.invoke_void(vise::natives::PED::APPLY_DAMAGE_TO_PED, h, int32_t(add), int32_t(0),
                                              vise::NativeHandle{}, false, joaat32("WEAPON_FALL"));
                        }
                        if (g_cfg.log) {
                            logf(VISE_LOG_INFO, "overkill: [%.2fs] %s impact %.1f m/s (native=%d, added=%d%s)",
                                 g_time, event == Event::Occupant ? "cabin crash" : "ragdoll/world",
                                 impact, already_taken, add, is_player ? ", player" : "");
                        }
                    } else if (g_cfg.log) {
                        logf(VISE_LOG_INFO, "overkill: [%.2fs] ragdoll wall/pole impact %.1f m/s (corpse)",
                             g_time, impact);
                    }
                    const int32_t post_hp = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, h);
                    if (event == Event::Occupant && impact >= 13.0f) {
                        const float imp_mph = impact * 2.23694f;
                        const float bi = effective_blood();
                        apply_trauma_pack(h, TraumaKind::FaceBlunt, std::clamp((imp_mph - 20.f) / 22.f, 0.65f, 1.0f), 1.0f);
                        if (bi > 0.01f) {
                            apply_trauma_pack(h, TraumaKind::BloodSoak, std::clamp(0.75f * bi, 0.40f, 1.0f), 1.0f);
                        }
                        apply_facial_injury(h, imp_mph >= 40.f ? 6 : 4);
                        g_inv.invoke_void(vise::natives::PED::KNOCK_OFF_PED_PROP, h, false, true, true, true);
                        if (g_cfg.blood_pools && bi > 0.01f) {
                            trigger_bleeding_wound_vfx(h, joaat32("SKEL_Head"), 0.f, 0.f,
                                                       std::clamp(1.15f * bi, 0.45f, 1.80f));
                        }
                        const char* gore_tag = "";
                        if (!is_player && post_hp <= 0 && g_cfg.car_impact_gore > 0.001f && g_cfg.mangled_limbs &&
                            impact >= 17.5f && i < g_peds.size() && g_peds[i].id == id) {
                            Tracked& pt = g_peds[i];
                            const int cand[4] = {game::LForearmPartial, game::RForearmPartial,
                                                 game::LUpperArmPartial, game::RUpperArmPartial};
                            const int pick = cand[int(g_rng.next() * 4.f) & 3];
                            const uint64_t cl = (1ull << pick) & ~pt.mangled;
                            if (cl && game::submit(id, g_player_id, cl, {}, false, 0u) == 1) {
                                pt.mangled |= cl;
                                gore_tag = ", cabin arm fracture";
                            }
                        }
                        if (g_cfg.log) {
                            logf(VISE_LOG_INFO, "overkill: [%.2fs] cabin crash gore (%.0f mph, hp=%d%s)",
                                 g_time, imp_mph, post_hp, gore_tag);
                        }
                    } else if (event == Event::World && s.before.z <= -11.0f) {
                        const float fall_vz = -s.before.z;
                        const float bi = effective_blood();
                        apply_trauma_pack(h, TraumaKind::Vehicle, std::clamp((fall_vz - 9.f) / 10.f, 0.55f, 1.0f), 1.0f);
                        if (fall_vz >= 15.0f) {
                            apply_trauma_pack(h, TraumaKind::FaceBlunt, std::clamp((fall_vz - 12.f) / 8.f, 0.45f, 1.0f), 1.0f);
                        }
                        if (bi > 0.01f) {
                            apply_trauma_pack(h, TraumaKind::BloodSoak, std::clamp(0.65f * bi, 0.30f, 1.0f), 1.0f);
                        }
                        apply_facial_injury(h, fall_vz >= 16.0f ? 6 : 3);
                        g_inv.invoke_void(vise::natives::PED::KNOCK_OFF_PED_PROP, h, false, true, true, true);
                        if (g_cfg.blood_pools && bi > 0.01f) {
                            const vise::Vec3 fl = floor_at_ped(h, position);
                            const int pools = (fall_vz >= 22.0f) ? 6 : (fall_vz >= 16.0f ? 5 : 3);
                            for (int p = 0; p < pools; ++p) {
                                const float ang = g_rng.next() * 6.2831853f;
                                const float rad = 0.12f + g_rng.next() * (fall_vz >= 16.0f ? 0.90f : 0.55f);
                                add_blood_pool_safe({fl.x + std::cos(ang) * rad, fl.y + std::sin(ang) * rad, fl.z});
                            }
                            trigger_bleeding_wound_vfx(h, joaat32("SKEL_Pelvis"), 0.f, 0.f,
                                                       std::clamp(0.85f * bi, 0.30f, 1.50f));
                            if (fall_vz >= 15.0f) {
                                trigger_bleeding_wound_vfx(h, joaat32("SKEL_Head"), 0.f, 0.f,
                                                           std::clamp(1.05f * bi, 0.35f, 1.70f));
                            }
                        }
                        const char* fall_tag = "";
                        uint64_t fall_cut = 0;
                        if (!is_player && g_cfg.car_impact_gore > 0.001f && i < g_peds.size() && g_peds[i].id == id) {
                            Tracked& pt = g_peds[i];
                            if (post_hp <= 0 && fall_vz >= 22.0f) {
                                // Extreme drop (50+ mph): strongly favor multi-limb severs (legs + arms);
                                // HeadBlast is rare (~18%) and paired with a leg sever so limbs remain primary.
                                const int leg_pool[4] = {game::LThigh, game::RThigh, game::LCalf, game::RCalf};
                                const int other_pool[6] = {game::LThigh, game::RThigh, game::LCalf, game::RCalf,
                                                           game::LForearm, game::RForearm};
                                const int first = leg_pool[int(g_rng.next() * 4.f) & 3];
                                int second = other_pool[int(g_rng.next() * 6.f) % 6];
                                if (second == first) second = (first == game::LThigh || first == game::LCalf) ? game::RThigh : game::LThigh;
                                uint64_t fl_limbs = ((1ull << first) | (1ull << second)) & ~(pt.cut | pt.blocked);
                                bool did_limbs = false;
                                if (fl_limbs && game::submit(id, g_player_id, fl_limbs, {}, false, 0u) == 1) {
                                    pt.cut |= fl_limbs;
                                    fall_cut |= fl_limbs;
                                    did_limbs = true;
                                }
                                bool did_head = false;
                                if (g_cfg.head_blast && g_rng.next() < 0.18f && !(pt.cut & 3ull)) {
                                    if (game::submit(id, g_player_id, (1ull << game::HeadBlast), {}, false, 0u) == 1) {
                                        pt.cut |= 3ull;
                                        fall_cut |= (1ull << game::HeadBlast);
                                        did_head = true;
                                    }
                                }
                                if (did_limbs && did_head) fall_tag = ", multi-limb sever + head burst";
                                else if (did_limbs) fall_tag = ", multi-limb sever";
                                else if (did_head) fall_tag = ", head burst";
                            } else if (post_hp <= 0 && fall_vz >= 16.0f) {
                                // Heavy drop (36-49 mph): guaranteed limb sever (75% leg, 25% arm), no HeadBlast.
                                const int leg_pool[4] = {game::LCalf, game::RCalf, game::LThigh, game::RThigh};
                                const int arm_pool[4] = {game::LForearm, game::RForearm, game::LUpperArm, game::RUpperArm};
                                const int pick = (g_rng.next() < 0.75f)
                                                     ? leg_pool[int(g_rng.next() * 4.f) & 3]
                                                     : arm_pool[int(g_rng.next() * 4.f) & 3];
                                uint64_t fl_limbs = (1ull << pick) & ~(pt.cut | pt.blocked);
                                if (fl_limbs && game::submit(id, g_player_id, fl_limbs, {}, false, 0u) == 1) {
                                    pt.cut |= fl_limbs;
                                    fall_cut |= fl_limbs;
                                    fall_tag = ", fall limb sever";
                                }
                                if (g_cfg.mangled_limbs && g_rng.next() < 0.55f) {
                                    const int mp[4] = {game::LCalfPartial, game::RCalfPartial,
                                                       game::LThighPartial, game::RThighPartial};
                                    const uint64_t pb = (1ull << mp[int(g_rng.next() * 4.f) & 3]) & ~pt.mangled;
                                    if (pb && game::submit(id, g_player_id, pb, {}, false, 0u) == 1) {
                                        pt.mangled |= pb;
                                        fall_cut |= pb;
                                    }
                                }
                            } else if (post_hp <= 0 && fall_vz >= 14.0f && g_rng.next() < 0.45f) {
                                // Moderate fatal drop (31-36 mph): chance of lower-leg/foot sever.
                                const int low[4] = {game::LCalf, game::RCalf, game::LFoot, game::RFoot};
                                const uint64_t fl_limbs = (1ull << low[int(g_rng.next() * 4.f) & 3]) & ~(pt.cut | pt.blocked);
                                if (fl_limbs && game::submit(id, g_player_id, fl_limbs, {}, false, 0u) == 1) {
                                    pt.cut |= fl_limbs;
                                    fall_cut |= fl_limbs;
                                    fall_tag = ", lower-leg sever";
                                }
                            } else if (g_cfg.mangled_limbs && (fall_vz >= 13.0f || g_rng.next() < 0.65f)) {
                                const int legs[4] = {game::LCalfPartial, game::RCalfPartial,
                                                     game::LThighPartial, game::RThighPartial};
                                const int pick = legs[int(g_rng.next() * 4.f) & 3];
                                const uint64_t pb = (1ull << pick) & ~pt.mangled;
                                if (pb && game::submit(id, g_player_id, pb, {}, false, 0u) == 1) {
                                    pt.mangled |= pb;
                                    fall_cut |= pb;
                                    fall_tag = ", compound leg fracture";
                                }
                            }
                        }
                        if (post_hp <= 0 && g_cfg.blood_pools && bi > 0.01f) {
                            queue_aftermath(h, fall_cut, fall_cut != 0, false, 0.f, 0.f, false, true, false,
                                            joaat32("SKEL_Pelvis"));
                        }
                        if (g_cfg.log) {
                            logf(VISE_LOG_INFO, "overkill: [%.2fs] high-fall impact (vz=%.1f m/s, hp=%d%s)",
                                 g_time, fall_vz, post_hp, fall_tag);
                        }
                    }
                }
            }
        }
        s.vehicle = vehicle;
        s.prev_speed = continuous ? impact_rules::length(vector(s.velocity)) : 0.f;
        s.velocity = velocity;
        s.car_velocity = car_velocity;
        s.position = position;
        s.body_health = body_health;
        s.health = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, h);
        s.seated = in_seat;
        s.airborne = airborne;
        s.sampled_at = g_time;
        s.sampled = !resample;
        s.ped_collided = ped_collided;
        s.car_collided = car_collided;
        s.ragdoll = ragdoll;
        if (g_cfg.world_impact_damage && (!is_player || g_cfg.player_crash_trauma) &&
            ragdoll && !in_seat && !airborne && cur_spd >= 10.0f &&
            g_time >= s.scrape_cd_until) {
            s.scrape_cd_until = g_time + 1.0;
            apply_trauma_pack(h, TraumaKind::Vehicle, std::clamp((cur_spd - 8.f) / 14.f, 0.35f, 1.0f), 1.0f);
            g_inv.invoke_void(vise::natives::PED::KNOCK_OFF_PED_PROP, h, false, true, true, true);
        }
        if (g_cfg.world_impact_damage && ragdoll && !in_seat && cur_spd >= 7.5f && std::isfinite(position.x)) {
            bowlers.push_back(Bowler{i, h, position, velocity, cur_spd});
        }
    }
    if (!bowlers.empty()) {
        for (Bowler& b : bowlers) {
            for (uint32_t j = 0; j < pool.capacity; ++j) {
                if (j == b.slot) continue;
                State& ts = states[j];
                if (ts.id == 0 || !ts.ped.valid() || ts.seated || ts.ragdoll || ts.health <= 0 || g_time < ts.bowl_cd_until)
                    continue;
                if (!g_cfg.player_crash_trauma && player.valid() && same(ts.ped, player)) continue;
                if (j < g_peds.size() && g_peds[j].id == ts.id &&
                    (g_peds[j].is_animal || g_peds[j].animal_protected || g_peds[j].is_spared ||
                     (g_peds[j].skip && g_peds[j].id != g_player_id)))
                    continue;
                const auto tpos = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS, ts.ped, true);
                const float dx = tpos.x - b.pos.x, dy = tpos.y - b.pos.y, dz = tpos.z - b.pos.z;
                if (dx * dx + dy * dy <= 1.25f * 1.25f && std::fabs(dz) <= 1.35f) {
                    ts.bowl_cd_until = g_time + 1.5;
                    drop_limp(ts.ped, 1600);
                    const vise::Vec3 push_v{b.vel.x * 0.55f, b.vel.y * 0.55f, (std::max)(b.vel.z * 0.35f, 1.2f)};
                    g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_VELOCITY, ts.ped, push_v);
                    g_inv.invoke_void(vise::natives::PED::KNOCK_OFF_PED_PROP, ts.ped, false, true, true, true);
                    const int32_t dmg = std::clamp(int32_t((b.spd - 5.5f) * 3.8f), int32_t(15), int32_t(55));
                    g_inv.invoke_void(vise::natives::PED::APPLY_DAMAGE_TO_PED, ts.ped, dmg, int32_t(0),
                                      vise::NativeHandle{}, false, joaat32("WEAPON_FALL"));
                    b.vel = {b.vel.x * 0.72f, b.vel.y * 0.72f, b.vel.z * 0.72f};
                    b.spd *= 0.72f;
                    g_inv.invoke_void(vise::natives::ENTITY::SET_ENTITY_VELOCITY, b.ped, b.vel);
                    if (g_cfg.log) {
                        logf(VISE_LOG_INFO, "overkill: [%.2fs] ragdoll bowling: %.1f m/s flying ped bowled over bystander (dmg=%d)",
                             g_time, b.spd / 0.72f, dmg);
                    }
                    if (b.spd < 6.0f) break;
                }
            }
        }
    }
}
} // namespace vehicle_impacts
