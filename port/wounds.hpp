// Adapted from Overkill VI 2.0.0 (GPL-3.0-only) for Dynamic Overkill v1.1.0.
// Included inside namespace overkill, after vehicle_impacts.hpp.
// Human-only 7-zone anatomical damage packs (vfxbloodinfo, title build 1.0.2.1), invoked directly from
// scan() without a second CPed pool loop and guarded against unarmed/blunt KOs and protected pets/owners.
#pragma once

namespace wounds {
enum Area { HeadNeck, LeftChest, RightChest, LeftArm, RightArm, LeftLeg, RightLeg, kAreas };
constexpr const char* kNames[kAreas] = {"head", "left chest", "right chest", "left arm", "right arm", "left leg", "right leg"};
constexpr uint32_t kPacks[kAreas] = {0xCE0CA3B7, 0xDF2265B3, 0xFCAB007B, 0xB07D2348, 0xCF08606E, 0x670BF1B6, 0xF54F8E33};
constexpr double kGap = 0.30;    // seconds before the same zone is marked again
constexpr int kMost = 4;         // max marks per zone before resting
constexpr double kForget = 20.0; // seconds without hits before zone count resets
constexpr float kKnock = 0.15f;  // share of max health on crash/vehicle before 1 zone marks
constexpr float kSmash = 0.35f;  // share of max health on crash/vehicle before 2 zones mark
constexpr double kOneCrash = 1.0;

inline Area area_of(const BonePart* part, float roll)
{
    if (!part || part->limb < 0) return roll < 0.5f ? LeftChest : RightChest;
    const int l = part->limb;
    if (l == game::Head) return HeadNeck;
    if (l >= game::LHand && l <= game::LUpperArm) return LeftArm;
    if (l >= game::RHand && l <= game::RUpperArm) return RightArm;
    if (l >= game::LFoot && l <= game::LThigh) return LeftLeg;
    if (l >= game::RFoot && l <= game::RThigh) return RightLeg;
    return roll < 0.5f ? LeftChest : RightChest;
}

struct Mark { double at = -100.0; int times = 0; };
struct Slot {
    Mark marks[kAreas];
    double crash_at = -100.0;
    int crash_taken = 0, crash_marks = 0;
};
std::vector<Slot> slots;

inline void clear() { slots.clear(); }
inline void forget(uint32_t slot) { if (slot < slots.size()) slots[slot] = Slot{}; }

// Apply 7-zone anatomical wound pack(s) for a verified non-KO human hit inside scan().
inline void apply_hit(uint32_t slot, uint32_t pool_cap, const vise::NativeHandle& h,
                      const BonePart* part, int32_t drop, int32_t max_health, int32_t now,
                      bool blast, bool vehicle_or_impact, const char* cause_tag)
{
    if (!g_cfg.anatomical_wounds || drop <= 0) return;
    if (slots.size() < pool_cap) slots.resize(pool_cap);
    if (slot >= slots.size()) return;
    Slot& s = slots[slot];

    bool hit[kAreas]{};
    auto any = [] { return (std::min)(int(g_rng.next() * float(kAreas)), kAreas - 1); };
    if (blast) {
        hit[LeftChest] = hit[RightChest] = true;
        for (bool& a : hit) if (g_rng.next() < 0.5f) a = true;
    } else if (vehicle_or_impact) {
        if (g_time - s.crash_at > kOneCrash) s.crash_taken = s.crash_marks = 0;
        s.crash_at = g_time;
        s.crash_taken += drop;
        const int full = (std::max)(1, int(max_health));
        const float share = float(s.crash_taken) / float(full);
        const int most = share >= kSmash ? 2 : (share >= kKnock || now <= 1) ? 1 : 0;
        if (s.crash_marks < most) hit[part ? int(area_of(part, g_rng.next())) : any()] = true;
        if (s.crash_marks + 1 < most) hit[any()] = true;
        s.crash_marks = (std::max)(s.crash_marks, most);
    } else {
        hit[part ? int(area_of(part, g_rng.next())) : any()] = true;
    }

    for (int a = 0; a < kAreas; ++a) {
        Mark& m = s.marks[a];
        if (g_time - m.at > kForget) m.times = 0;
        if (!hit[a] || g_time - m.at < kGap || m.times >= kMost) continue;
        m.at = g_time;
        ++m.times;
        g_inv.invoke_void(vise::natives::PED::APPLY_PED_DAMAGE_PACK, h, kPacks[a], 0.0f, 1.0f);
        if (g_cfg.log) {
            logf(VISE_LOG_INFO, "overkill: [%.2fs] anatomical wound on %s (%s)", g_time, kNames[a], cause_tag);
        }
    }
}
} // namespace wounds
