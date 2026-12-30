# Tuning & Settings Guide

All **44 settings** update live inside **Pause → Settings → PengVIn → Mods → Dynamic Overkill** — no game restart or file editing required.

**Jump to:** [Quick-Start Recipes](#quick-start-recipes) · [Key Mechanics](#key-mechanics) · [Gore](#1-gore) · [Blood](#2-blood) · [Aftermath](#3-aftermath) · [Corpses](#4-corpses) · [Melee](#5-melee) · [Slow-Mo & Kill Cam](#6-slow-mo--kill-cam) · [Safety](#7-safety--diagnostics)

---

## Quick-Start Recipes

Starting points using the exact labels shown in PengVIn's Mod Settings menu:

| PengVIn Menu Setting | Subtle (Vanilla+) | **Grounded Realism (Default)** | Heavy Action | Extreme Carnage |
| :--- | :---: | :---: | :---: | :---: |
| `[Gore] Gunfire sensitivity` | `0.75` | **`1.0`** | `1.6` | `2.5 – 3.0` |
| `[Gore] Car impact sensitivity` | `0.65` | **`1.0`** | `1.6` | `2.5` |
| `[Gore] Car wheel-crush sensitivity` | `0.60` | **`1.0`** | `1.5` | `2.5` |
| `[Gore] Explosion sensitivity` | `0.75` | **`1.0`** | `1.6` | `2.5` |
| `[Gore] Melee / blade sensitivity` | `0.75` | **`1.0`** | `1.5` | `2.5` |
| `[Gore] Blunt / pistol-whip dismemberment` | Off | **Off** | Off | On |
| `[Blood] Global intensity` | `0.8` | **`1.5`** | `2.0` | `2.5 – 3.0` |
| `[Blood] Gunshot splatter` | `0.8` | **`1.25`** | `1.75` | `2.5` |
| `[Blood] Bleed-out trails and stump VFX` | `0.8` | **`1.25`** | `1.75` | `2.5` |
| `[Aftermath] Bleed-out duration (s)` | `15` | **`30`** | `30` | `45` |
| `[Aftermath] Burn death duration (s)` | `10` | **`13`** | `13` | `13` |
| `[Corpses] Max retained corpses` | `8` | **`12`** | `16` | `24` |
| `[Corpses] Retention duration (s)` | `120` | **`180`** | `240` | `360` |
| `[Slow-Mo] Seamless slow-mo chance (%)` | `20%` | **`45%`** | `65%` | `80%` |
| `[Slow-Mo] Kill Cam` | Off | **Off** | Optional | Optional |

---

## Key Mechanics

1. **The `1.25` gunfire realism threshold:**
   - At **`0.05 – 1.25`**, caliber minimum chain-hit guards stay active (9mm/SMGs need `2+` hits on hands/feet; intermediate rifles need `2–5` hits depending on limb thickness; shotguns/.50 cal/snipers sever cleanly in `1–2`).
   - Above **`1.25`** (`1.30 – 3.0`), the multi-hit guard unlocks (`min_hits = 1`) and damage thresholds divide down directly for fast action-movie dismemberment.
2. **Blood sliders stack:** `[Blood] Gunshot splatter` and `[Blood] Bleed-out trails and stump VFX` both **multiply with `[Blood] Global intensity`**. Tune Global intensity first (`1.5` hits the exact realistic pool-radius and soak sweet spot under the `64/s` decal cap; `2.0–3.0` pushes splatter and trail density higher).
3. **Vehicle crush scales with vehicle mass:** Under `35 mph`, wheel-crush force is automatically multiplied by vehicle class — motorcycles `0.0×` (never crush), sedans/sports `1.0×`, SUVs/vans `1.35×`, semis/heavy trucks `2.0×`.

---

## 1. Gore

*Sensitivity sliders: `0.0` = off · `< 1.0` = harder · `1.0` = baseline · `> 1.0` = easier / more frequent.*

| PengVIn Menu Setting | Default | Range | Notes & Sweet Spots |
| :--- | :---: | :---: | :--- |
| **Enable Dynamic Overkill** (`enabled`) | On | On / Off | Master switch for the entire mod. |
| **[Gore] Gunfire sensitivity** (`gun_gore_scale`) | `1.0` | `0.0 – 3.0` | `0.75–1.25` realistic multi-shot · `1.5–3.0` unlocks 1-hit action/extreme gore. |
| **[Gore] Car impact sensitivity** (`car_impact_gore`) | `1.0` | `0.0 – 3.0` | Scales medium (`35–65 mph`), high (`65–110 mph`), and highway (`110+ mph`) impact permutations. |
| **[Gore] Car wheel-crush sensitivity** (`car_crush_gore`) | `1.0` | `0.0 – 3.0` | Scales low-speed (`< 35 mph`) wheel crush alongside vehicle weight class (`< 18 mph` slow roll crushes easier than `18–34 mph` taps). |
| **[Gore] Explosion sensitivity** (`explosion_gore`) | `1.0` | `0.0 – 3.0` | Scales blast dismemberment within `8 m` (`<= 3 m` direct blasts can burst the whole body). |
| **[Gore] Melee / blade sensitivity** (`melee_gore`) | `1.0` | `0.0 – 3.0` | Scales machete/knife cuts (and heavy blunt severs if enabled below). |
| **[Gore] Blade dismemberment** (`blade_dismember`) | On | On / Off | Allows knives, machetes, and bladed weapons to sever limbs. |
| **[Gore] Blunt / pistol-whip dismemberment** (`melee_dismember`) | Off | On / Off | Off prevents fists, bats, and pistol-whips from popping heads. Turn On for heavy blunt dismemberment. |
| **[Gore] Vehicle trauma dismemberment** (`vehicle_crush_dismember`) | On | On / Off | Master toggle for both vehicle impact and wheel-crush dismemberment. |

---

## 2. Blood

| PengVIn Menu Setting | Default | Range | Notes & Sweet Spots |
| :--- | :---: | :---: | :--- |
| **[Blood] Enable blood overhaul** (`blood_pools`) | On | On / Off | Master switch for extra pools, growing bleed-out pools, splatter, trails, and stump VFX. |
| **[Blood] Global intensity** (`blood_intensity`) | `1.5` | `0.0 – 3.0` | `0.0` stock only · `0.8–1.0` subtle · **`1.5`** full pool radius & soak · `2.0–3.0` heavier splatter/trails. |
| **[Blood] Gunshot splatter** (`gunshot_blood`) | `1.25` | `0.0 – 3.0` | Directional exit splatter on non-dismembering bullet hits (multiplies with Global intensity). |
| **[Blood] Bleed-out trails and stump VFX** (`bleed_trail_intensity`) | `1.25` | `0.0 – 3.0` | Crawling drag smears and active bleeding stump particles (multiplies with Global intensity). |

---

## 3. Aftermath

| PengVIn Menu Setting | Default | Range | Notes & Sweet Spots |
| :--- | :---: | :---: | :--- |
| **[Aftermath] Suffering overhaul** (`suffering_overhaul`) | On | On / Off | 4-stage anatomical agony audio, motion-energy matching, gunshot breath-cutoff, muzzle awareness, and pain facial moods. |
| **[Aftermath] Non-vital limb damage reduction** (`non_vital_limb_dmg`) | On | On / Off | Standing extremity shots take reduced damage (2–4 foot shots drop targets into writhing); downed hand/foot hits soften to `20%`. |
| **[Aftermath] Fatal cuts** (`fatal_cuts`) | On | On / Off | Head/burst severs kill instantly; limb losses enter writhing or bleed-out. |
| **[Aftermath] Injured dying state** (`dying_state`) | On | On / Off | Maimed and severely injured targets collapse into conscious crawling/writhing instead of going limp. |
| **[Aftermath] Walking wounded (leg limp)** (`walking_wounded`) | On | On / Off | Non-lethal calf/thigh gunshots cause standing NPCs to limp and trip sprinters (`> 4 m/s`). Skips story characters. |
| **[Aftermath] Bleed-out duration (s)** (`bleed_out_seconds`) | `30` | `2 – 120` | `15 s` brisk · **`25–35 s`** realistic conscious pacing · `45–90 s` prolonged aftermath. |
| **[Aftermath] Burn death duration (s)** (`burn_seconds`) | `13` | `0 – 13` | `0` vanilla timing · **`13 s`** full panic-runner + 2-beat slump-to-suffocation arc (engine max). |

---

## 4. Corpses

| PengVIn Menu Setting | Default | Range | Notes & Sweet Spots |
| :--- | :---: | :---: | :--- |
| **[Corpses] Keep ambient corpses** (`keep_corpses`) | On | On / Off | Holds nearby ambient bodies longer before engine cleanup. |
| **[Corpses] Max retained corpses** (`max_corpses`) | `12` | `1 – 32` | **`12`** keeps downtown pedestrian spawns healthy; `16–24` for large gunfight scenes. |
| **[Corpses] Retention duration (s)** (`corpse_seconds`) | `180` | `10 – 900` | `120 s` quick cleanup · **`180 s`** (3 min) default · `300–600 s` extended aftermath. |
| **[Corpses] Retention range (m)** (`corpse_range`) | `110` | `40 – 250` | Distance before retained corpses release so distant blocks keep spawning normally (`90–120 m` recommended). |

---

## 5. Melee

| PengVIn Menu Setting | Default | Range | Notes & Sweet Spots |
| :--- | :---: | :---: | :--- |
| **[Melee] Progressive facial injuries** (`melee_facial_injuries`) | On | On / Off | Stacks verified bruising decals on head strikes during fistfights and blunt melee. |
| **[Melee] Impact hit-stop** (`melee_hitstop`) | On | On / Off | Brief micro-slowdown on landed melee blows without interrupting controls. |
| **[Melee] Hit-stop strong hits only** (`hitstop_strong_only`) | On | On / Off | Fires hit-stop only on heavy/killing hits rather than light jabs. |
| **[Melee] Strong hit threshold** (`hitstop_strong_threshold`) | `20` | `1 – 100` | Minimum raw melee damage needed when `Strong hits only` is On (`15–25` recommended). |
| **[Melee] Hit-stop duration (ms)** (`hitstop_duration_ms`) | `30` | `10 – 150` | `20–35 ms` snappy punch · `50–80 ms` heavy cinematic impact. |
| **[Melee] Hit-stop speed (%)** (`hitstop_scale_pct`) | `25%` | `5 – 90%` | Lower = harder freeze frame (`15–30%` recommended). |
| **[Melee] Hit-stop cooldown (ms)** (`hitstop_cooldown_ms`) | `400` | `0 – 2000` | Minimum gap between hit-stop pulses (`300–500 ms` keeps combos fluid). |

---

## 6. Slow-Mo & Kill Cam

| PengVIn Menu Setting | Default | Range | Notes & Sweet Spots |
| :--- | :---: | :---: | :--- |
| **[Slow-Mo] Seamless kill slow-mo** (`seamless_slowmo`) | On | On / Off | Smooth kill slowdown without moving your camera (active while Kill Cam is Off). |
| **[Slow-Mo] Seamless slow-mo chance (%)** (`seamless_slowmo_chance`) | `45%` | `0 – 100%` | `20–30%` subtle · **`45%`** balanced · `70–100%` frequent action slow-mo. |
| **[Slow-Mo] Kill Cam** (`kill_cam`) | Off | On / Off | Cinematic camera pan / long-shot fly-in on qualifying kills. |
| **[Slow-Mo] Kill Cam while driving** (`kill_cam_driving`) | Off | On / Off | Keep Off so driving kills don't pull the camera away while steering. |
| **[Slow-Mo] Speed** (`kill_slowmo_speed`) | `0.25` | `0.05 – 1.0` | `0.15–0.25` dramatic · `0.35–0.50` lighter tactical dip. |
| **[Slow-Mo] Duration (s)** (`slowmo_seconds`) | `0.65` | `0.10 – 3.0` | Hold time before easing back (`0.4–0.8 s` feels tight). |
| **[Slow-Mo] Recovery (s)** (`slowmo_recover`) | `0.25` | `0.05 – 2.0` | Smooth ramp back to normal speed (`0.20–0.35 s` feels seamless). |
| **[Slow-Mo] Cooldown (s)** (`slowmo_cooldown`) | `2.0` | `0 – 30` | Delay after recovery before another slow-mo can trigger. |
| **[Slow-Mo] Range (m)** (`killcam_range`) | `60` | `10 – 200` | Max distance for driving, explosion, and bleed-out slow-mo (gunshots have no range limit). |

---

## 7. Safety & Diagnostics

| PengVIn Menu Setting | Default | Notes |
| :--- | :---: | :--- |
| **[Safety] Spare companions** (`spare_companions`) | On | Protects Lucia, Jason, and group companions from mod dismemberment and bleed-outs. |
| **[Safety] Spare story characters** (`spare_story`) | On | Protects persistent story/mission characters. Recommended On for story play. |
| **[Safety] Protect pets and owners** (`protect_animals`) | On | **Optional.** Shields peaceful ambient pets (dogs, cats) and uninjured non-hostile owners within `2.2 m` (invincible, fireproof, no-ragdoll). Hostile predators, guard/police K9s, and mission animals stay normal. Turn Off anytime for full vanilla behavior. |
| **[Safety] Verbose logging** (`logging`) | Off | Writes detailed hit, audio, fire, and bleed-out logs to PengVIn's mod log. Keep Off during normal play; enable only when debugging. |
