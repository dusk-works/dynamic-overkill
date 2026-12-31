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
    for (uint32_t i = 0; i < pool.capacity; ++i) {
        State& s = states[i];
        uint32_t id = 0;
        if (!game::pool_id(pool, i, id)) { s = {}; continue; }
        if (s.id != id) s = {};
        if (i < g_peds.size() && g_peds[i].id == id && (g_peds[i].is_animal || g_peds[i].animal_protected)) {
            s.sampled = false;
            continue;
        }
        vise::NativeHandle h{};
        if (!game::to_handle(reinterpret_cast<void*>(pool.storage + i * uintptr_t(pool.stride)), h)) continue;
        const int health = g_inv.call<int32_t>(vise::natives::ENTITY::GET_ENTITY_HEALTH, h);
        // Human-only; track living peds, lethal cabin crashes, AND fast-moving/flying dead ragdolls
        // so a ped killed by a high-speed car launch or blast still gets wall/pole slam trauma.
        if (!g_inv.call<bool>(vise::natives::PED::IS_PED_HUMAN, h)) {
            s.sampled = false;
            continue;
        }
        const bool is_player = player.valid() && same(h, player);
        if (!is_player && spared(h, partner, your_group)) { s.sampled = false; continue; }
        const bool in_seat = seated(h);
        const bool ragdoll = !in_seat && g_inv.call<bool>(vise::natives::PED::IS_PED_RAGDOLL, h);
        auto velocity = g_inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_VELOCITY, h, int32_t(0));
        if (health <= 0 && !(s.sampled && s.seated)) {
            const float cur_spd = impact_rules::length(vector(velocity));
            if (!ragdoll || (cur_spd < 4.0f && s.prev_speed < 4.0f && !s.airborne)) {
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
    }
}
} // namespace vehicle_impacts
