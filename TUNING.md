# Tuning & Settings Guide

All **56 settings** update live inside **Pause → Settings → PengVIn → Mods → Dynamic Overkill** — no game restart or file editing required.

**Jump to:** [Built-In Presets](#built-in-presets) · [Key Mechanics](#key-mechanics) · [Gore](#1-gore) · [Blood](#2-blood) · [Vehicles](#3-vehicles) · [Aftermath](#4-aftermath) · [Corpses](#5-corpses) · [Melee](#6-melee) · [Slow-Mo & Kill Cam](#7-slow-mo--kill-cam) · [Safety](#8-safety--diagnostics)

---

## Built-In Presets

Select **`[Presets] Tuning preset`** at the top of the settings page to switch styles in one click. Changes apply immediately in-game *(back out and reopen the mod page to see updated slider numbers)*. Moving any preset-controlled slider switches the dropdown back to **`Custom`** without losing your edits.

> **Recommended:** **`Grounded Realism`** is the default and primary playtested balance. **`Subtle`**, **`Heavy Action`**, and **`Extreme`** are provided as scaled convenience starting points with lighter playtesting — treat them as quick baselines and adjust individual sliders to taste.

| PengVIn Menu Setting | Subtle | **Grounded Realism (Default & Recommended)** | Heavy Action | Extreme |
| :--- | :---: | :---: | :---: | :---: |
| `[Gore] Gunfire sensitivity` | `0.65` | **`1.0`** | `1.5` | `2.5` |
| `[Gore] Car impact sensitivity` | `0.70` | **`1.0`** | `1.4` | `2.0` |
| `[Gore] Car wheel-crush sensitivity` | `0.60` | **`1.0`** | `1.3` | `2.0` |
| `[Gore] Explosion sensitivity` | `0.80` | **`1.0`** | `1.5` | `2.2` |
| `[Gore] Melee / blade sensitivity` | `0.60` | **`1.0`** | `1.4` | `2.0` |
| `[Blood] Global intensity` | `0.80` | **`1.5`** | `1.8` | `2.5` |
| `[Blood] Gunshot splatter` | `0.80` | **`1.25`** | `1.5` | `2.0` |
| `[Blood] Bleed-out trails and stump VFX` | `0.80` | **`1.25`** | `1.5` | `2.0` |
| `[Corpses] Max retained corpses` | `8` | **`12`** | `16` | `24` |
| `[Corpses] Retention duration (s)` | `120` | **`180`** | `240` | `300` |
| `[Corpses] Loose gore duration (s)` | `120` | **`180`** | `240` | `300` |
| `[Slow-Mo] Seamless slow-mo chance (%)` | `20%` | **`45%`** | `60%` | `75%` |
| `[Slow-Mo] Kill Cam` | Off | **Off** | Off | Off |

*(Presets never overwrite your safety toggles, vehicle crash settings, or verbose logging state.)*

---

## Key Mechanics

1. **The `1.25` gunfire realism threshold:**
   - At **`0.05 – 1.25`**, caliber minimum chain-hit guards stay active (9mm/SMGs need `2+` hits on hands/feet; intermediate rifles need `2–5` hits depending on limb thickness; shotguns/.50 cal/snipers sever cleanly in `1–2`).
   - Above **`1.25`** (`1.30 – 3.0`), the multi-hit guard unlocks (`min_hits = 1`) and damage thresholds divide down directly for fast action-movie dismemberment.
2. **Blood sliders stack:** `[Blood] Gunshot splatter` and `[Blood] Bleed-out trails and stump VFX` both **multiply with `[Blood] Global intensity`**. Tune Global intensity first (`1.5` hits the exact realistic pool-radius and soak sweet spot under the `64/s` decal cap; `2.0–3.0` pushes splatter and trail density higher).
3. **4-shell radial explosions:** `[Gore] Explosion sensitivity` scales limb probability and severity across 4 distance shells from the triangulated 3D blast center — point-blank (`<= 1.15 m` grenades/stickies · `<= 1.85 m` RPGs/cars), inner blast (`1–3` blast-facing limbs), mid shrapnel (`0–1` distal extremities), and outer fringe (wounds/knockdown only at `1.0`).
4. **Vehicle crush scales with mass:** Under `35 mph`, wheel-crush force multiplies by vehicle class — motorcycles `0.0×` (never crush), sedans/sports `1.0×`, SUVs/vans `1.35×`, semis/heavy trucks `2.0×`.

---

## 1. Gore

*Sensitivity sliders: `0.0` = off · `< 1.0` = harder · `1.0` = baseline · `> 1.0` = easier / more frequent.*

| PengVIn Menu Setting | Default | Range | Notes & Sweet Spots |
| :--- | :---: | :---: | :--- |
| **Enable Dynamic Overkill** (`enabled`) | On | On / Off | Master switch for the entire mod. |
| **[Presets] Tuning preset** (`preset`) | Grounded Realism | 5 choices | One-click profile switcher (`Custom`, `Subtle`, `Grounded Realism`, `Heavy Action`, `Extreme`). |
| **[Gore] Gunfire sensitivity** (`gun_gore_scale`) | `1.0` | `0.0 – 3.0` | `0.65–1.25` realistic multi-shot · `1.5–3.0` unlocks 1-hit action/extreme gore. |
| **[Gore] Car impact sensitivity** (`car_impact_gore`) | `1.0` | `0.0 – 3.0` | Scales medium (`35–65 mph`), high (`65–110 mph`), and highway (`110+ mph`) impact permutations. |
| **[Gore] Car wheel-crush sensitivity** (`car_crush_gore`) | `1.0` | `0.0 – 3.0` | Scales low-speed (`< 35 mph`) wheel crush alongside vehicle weight class (`< 18 mph` slow roll crushes easier than `18–34 mph` taps). |
| **[Gore] Explosion sensitivity** (`explosion_gore`) | `1.0` | `0.0 – 3.0` | Scales the 4-shell radial blast engine (point-blank, inner, mid, and outer-extreme shells). |
| **[Gore] Melee / blade sensitivity** (`melee_gore`) | `1.0` | `0.0 – 3.0` | Scales machete/knife cuts (and heavy blunt severs if enabled below). |
| **[Gore] Blade dismemberment** (`blade_dismember`) | On | On / Off | Allows knives, machetes, and bladed weapons to sever limbs. |
| **[Gore] Blunt / pistol-whip dismemberment** (`melee_dismember`) | Off | On / Off | Off prevents fists, bats, and pistol-whips from popping heads. Turn On for heavy blunt dismemberment. |
| **[Gore] Vehicle trauma dismemberment** (`vehicle_crush_dismember`) | On | On / Off | Master toggle for both vehicle impact and wheel-crush dismemberment. |

---

## 2. Blood

| PengVIn Menu Setting | Default | Range | Notes & Sweet Spots |
| :--- | :---: | :---: | :--- |
| **[Blood] Enable blood overhaul** (`blood_pools`) | On | On / Off | Master switch for extra pools, growing bleed-out pools, splatter, trails, and stump VFX. |
| **[Blood] Anatomical 7-zone wounds** (`anatomical_wounds`) | On | On / Off | Verified per-zone body wounds (head/neck, left/right chest, arms, legs) on gunshots, blades, blasts, and heavy impacts. Skips fists and non-lethal KOs. |
| **[Blood] Global intensity** (`blood_intensity`) | `1.5` | `0.0 – 3.0` | `0.0` stock only · `0.8–1.0` subtle · **`1.5`** full pool radius & soak · `2.0–3.0` heavier splatter/trails. |
| **[Blood] Gunshot splatter** (`gunshot_blood`) | `1.25` | `0.0 – 3.0` | Directional exit splatter on non-dismembering bullet hits (multiplies with Global intensity). |
| **[Blood] Bleed-out trails and stump VFX** (`bleed_trail_intensity`) | `1.25` | `0.0 – 3.0` | Crawling drag smears and active bleeding stump particles (multiplies with Global intensity). |

---

## 3. Vehicles

| PengVIn Menu Setting | Default | Range | Notes & Sweet Spots |
| :--- | :---: | :---: | :--- |
| **[Vehicles] Preserve bailout momentum** (`exit_momentum`) | On | On / Off | Preserves real vehicle speed when bailing from a moving car before first ground contact. |
| **[Vehicles] Crash and fall trauma** (`world_impact_damage`) | On | On / Off | 20 Hz Delta-V cabin crash, ejection, and high-speed fall trauma for human NPCs. |
| **[Vehicles] Crash trauma on player** (`player_crash_trauma`) | Off | On / Off | Opt-in: also applies cabin crash and fall trauma to Jason/Lucia (kept Off by default so missions and stunts stay safe). |
| **[Vehicles] Impact min speed (m/s)** (`impact_min_speed`) | `12` | `6 – 25` | Sudden speed loss needed to trigger crash/fall trauma (`12 m/s` ≈ `27 mph`; lower = more sensitive, higher = only severe crashes). |
| **[Vehicles] Crash trauma strength** (`crash_impact_strength`) | `0.85` | `0.25 – 2.0` | Scales Delta-V cabin crash and ejection/fall impact damage (`0.4–0.6` mild bruising · **`0.85`** balanced · `1.4–2.0` lethal high-speed wrecks). |

---

## 4. Aftermath

| PengVIn Menu Setting | Default | Range | Notes & Sweet Spots |
| :--- | :---: | :---: | :--- |
| **[Aftermath] Suffering overhaul** (`suffering_overhaul`) | On | On / Off | 4-stage anatomical agony audio, motion-energy matching, gunshot breath-cutoff, and pain facial moods. |
| **[Aftermath] Muzzle awareness** (`muzzle_awareness`) | On | On / Off | Aiming a firearm closely at a conscious downed NPC triggers a terror reaction. |
| **[Aftermath] Non-vital fatal bleed-out hook** (`mortal_hits`) | On | On / Off | Engine-level hook that routes non-vital killing blows (legs, arms, lower gut) into screaming bleed-out instead of instant death (`120 ms` pellet-spread grace; head, neck, and upper chest still kill crisply). |
| **[Aftermath] Non-vital limb damage reduction** (`non_vital_limb_dmg`) | On | On / Off | Standing extremity shots take reduced damage (2–4 foot shots drop targets into writhing); downed hand/foot hits soften to `20%`. |
| **[Aftermath] Fatal cuts** (`fatal_cuts`) | On | On / Off | Head/burst severs kill instantly; limb losses enter writhing or bleed-out. |
| **[Aftermath] Hand/foot loss bleed-out** (`hand_foot_fatal`) | Off | On / Off | When On, losing a hand or foot also bleeds out fatally over `Bleed-out duration` instead of leaving the victim writhing indefinitely. |
| **[Aftermath] Injured dying state** (`dying_state`) | On | On / Off | Maimed and severely injured targets collapse into conscious crawling/writhing instead of going limp. |
| **[Aftermath] Walking wounded (leg limp)** (`walking_wounded`) | On | On / Off | Non-lethal calf/thigh gunshots cause standing NPCs to limp and trip sprinters (`> 4 m/s`). Skips story characters. |
| **[Aftermath] Bleed-out duration (s)** (`bleed_out_seconds`) | `30` | `2 – 120` | `15 s` brisk · **`25–35 s`** realistic conscious pacing · `45–90 s` prolonged aftermath. |
| **[Aftermath] Burn death duration (s)** (`burn_seconds`) | `13` | `0 – 13` | `0` vanilla timing · **`13 s`** full panic-runner + 2-beat slump-to-suffocation arc (engine max). |
| **[Aftermath] Fire runner chance (%)** (`fire_runner_chance`) | `85%` | `0 – 100%` | Probability an upright burning NPC sprints frantically (`0%` = collapse/flail only · **`85%`** default · `100%` = all upright burn victims run). |

---

## 5. Corpses

| PengVIn Menu Setting | Default | Range | Notes & Sweet Spots |
| :--- | :---: | :---: | :--- |
| **[Corpses] Keep ambient corpses** (`keep_corpses`) | On | On / Off | Holds nearby ambient bodies longer before engine cleanup. |
| **[Corpses] Max retained corpses** (`max_corpses`) | `12` | `1 – 32` | **`12`** keeps downtown pedestrian spawns healthy; `16–24` for large gunfight scenes. |
| **[Corpses] Retention duration (s)** (`corpse_seconds`) | `180` | `10 – 900` | `120 s` quick cleanup · **`180 s`** (3 min) default · `300–600 s` extended aftermath. |
| **[Corpses] Retention range (m)** (`corpse_range`) | `110` | `40 – 250` | Distance before retained corpses release so distant blocks keep spawning normally (`90–120 m` recommended). |
| **[Corpses] Loose gore duration (s)** (`gore_seconds`) | `180` | `0 – 600` | How long detached gore pieces (fingers, toes, eyes, brain, bones, muscle, chunks) stay on the ground (`0` = stock lifetime, **`180 s`** matches corpse retention). |

---

## 6. Melee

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

## 7. Slow-Mo & Kill Cam

| PengVIn Menu Setting | Default | Range | Notes & Sweet Spots |
| :--- | :---: | :---: | :--- |
| **[Slow-Mo] Seamless kill slow-mo** (`seamless_slowmo`) | On | On / Off | Smooth kill slowdown without moving your camera (active while Kill Cam is Off). |
| **[Slow-Mo] Seamless slow-mo chance (%)** (`seamless_slowmo_chance`) | `45%` | `0 – 100%` | `20–30%` subtle · **`45%`** balanced · `60–80%` frequent action slow-mo. |
| **[Slow-Mo] Kill Cam** (`kill_cam`) | Off | On / Off | Cinematic camera pan / long-shot fly-in on qualifying kills. |
| **[Slow-Mo] Kill Cam while driving** (`kill_cam_driving`) | Off | On / Off | Keep Off so driving kills don't pull the camera away while steering. |
| **[Slow-Mo] Speed** (`kill_slowmo_speed`) | `0.25` | `0.05 – 1.0` | `0.15–0.25` dramatic · `0.35–0.50` lighter tactical dip. |
| **[Slow-Mo] Duration (s)** (`slowmo_seconds`) | `0.65` | `0.10 – 3.0` | Hold time before easing back (`0.4–0.8 s` feels tight). |
| **[Slow-Mo] Recovery (s)** (`slowmo_recover`) | `0.25` | `0.05 – 2.0` | Smooth ramp back to normal speed (`0.20–0.35 s` feels seamless). |
| **[Slow-Mo] Cooldown (s)** (`slowmo_cooldown`) | `2.0` | `0 – 30` | Delay after recovery before another slow-mo can trigger. |
| **[Slow-Mo] Range (m)** (`killcam_range`) | `60` | `10 – 200` | Max distance for driving, explosion, and bleed-out slow-mo (gunshots have no range limit). |

---

## 8. Safety & Diagnostics

| PengVIn Menu Setting | Default | Notes |
| :--- | :---: | :--- |
| **[Safety] Spare companions** (`spare_companions`) | On | Protects Lucia, Jason, and group companions from mod dismemberment, wounds, and bleed-outs. |
| **[Safety] Spare story characters** (`spare_story`) | On | Protects persistent story/mission characters. Recommended On for story play. |
| **[Safety] Protect peaceful pets** (`protect_animals`) | Off | **Optional (Off by default).** Shields peaceful ambient dogs and cats (invincible, fireproof, no-ragdoll, and sent fleeing safely if startled during nearby chaos). Never makes human NPCs invincible and leaves hostile predators, guard/police K9s, and mission animals completely normal. |
| **[Safety] Verbose logging** (`logging`) | Off | Writes detailed hit, blast, wound, audio, fire, and bleed-out logs to PengVIn's mod log. Keep Off during normal play; enable only when debugging. |
