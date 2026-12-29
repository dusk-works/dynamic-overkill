# Dynamic Overkill — Tuning & Settings Guide

All **44 settings** are adjusted live inside **Pause → Settings → PengVIn → Mods → Dynamic Overkill** — changes take effect immediately with no game restart.

---

## Quick-Start Recipes

Use these as starting points and tweak individual sliders to taste:

| Setting | Subtle / Vanilla+ | **Grounded Realism (Default)** | Heavy Action / Cinematic | Extreme Carnage | Performance / Dense Crowds |
| :--- | :---: | :---: | :---: | :---: | :---: |
| `gun_gore_scale` | `0.75` | **`1.0`** | `1.6` | `2.5–3.0` | `1.0` |
| `car_impact_gore` | `0.65` | **`1.0`** | `1.6` | `2.5` | `1.0` |
| `car_crush_gore` | `0.6` | **`1.0`** | `1.5` | `2.5` | `1.0` |
| `explosion_gore` | `0.75` | **`1.0`** | `1.6` | `2.5` | `1.0` |
| `melee_gore` | `0.75` | **`1.0`** | `1.5` | `2.5` | `1.0` |
| `melee_dismember` *(blunt/fists)* | `false` | **`false`** | `false` | `true` | `false` |
| `blood_intensity` | `0.8` | **`1.5`** | `2.0` | `2.5–3.0` | `1.0` |
| `gunshot_blood` | `0.8` | **`1.25`** | `1.75` | `2.5` | `0.9` |
| `bleed_trail_intensity` | `0.8` | **`1.25`** | `1.75` | `2.5` | `0.8` |
| `bleed_out_seconds` | `15` | **`30`** | `30` | `45` | `20` |
| `burn_seconds` | `10` | **`13`** | `13` | `13` | `10` |
| `max_corpses` | `8` | **`12`** | `16` | `24` | `6` |
| `corpse_seconds` | `120` | **`180`** | `240` | `360` | `90` |
| `corpse_range` | `90` | **`110`** | `130` | `150` | `75` |
| `seamless_slowmo_chance` | `20%` | **`45%`** | `65%` | `80%` | `35%` |
| `kill_cam` | `false` | **`false`** | `true` *(optional)* | `true` *(optional)* | `false` |

---

## 1. Core Gore Sensitivities

> **How sensitivity sliders work:** `0.0` disables dismemberment for that category, `1.0` is the balanced realistic baseline, values `< 1.0` require heavier trauma, and values `> 1.0` lower thresholds proportionally (`effective_threshold = base / slider`).

### `[Gore] Gunfire sensitivity` (`gun_gore_scale`)
- **Default:** `1.0` | **Range:** `0.0 – 3.0` (step `0.05`)
- **Recommended:** `0.75 – 1.25` (realistic) | `1.5 – 3.0` (action / extreme)
- **Important threshold at `1.25`:**
  - **`0.05 – 1.25` (Realistic Multi-Shot Mode):** Enforces caliber-accurate minimum chain-hit guards so light rounds cannot 1-shot limbs:
    - *9mm pistols / light SMGs:* Hands & feet require `2+` hits; heavy limbs/heads resist light calibers.
    - *Magnums:* `2–3` hits depending on limb thickness.
    - *Intermediate rifles (5.56 / 7.62×39):* `2` (hand/foot), `3` (forearm/calf), `4` (upper arm/thigh), `5` (head).
    - *Full-power rifles:* `2–4` hits.
    - *Snipers / .50 cal / Shotguns:* `1–2` hits (point-blank buckshot within `4 m` also has a spread chance to take the forearm/calf, scaling with `gun_gore_scale`).
  - **`1.30 – 3.00` (Action / Extreme Mode):** Unlocks the minimum-hit guard (`min_hits = 1`) and scales trauma thresholds down directly — at `1.6–2.0`, rifles and heavy pistols start blowing limbs off aggressively; at `2.5–3.0`, almost any decisive limb shot severs immediately.

### `[Gore] Car impact sensitivity` (`car_impact_gore`)
- **Default:** `1.0` | **Range:** `0.0 – 3.0` (step `0.05`)
- **Recommended:** `0.75 – 1.25` (grounded) | `1.5 – 2.5` (cinematic)
- Controls dismemberment across three speed tiers:
  - **35–65 mph (medium impact):** Occasional single-limb sever on hard hits.
  - **65–110 mph (high speed):** Higher probability of multi-limb trauma.
  - **110+ mph (highway smash):** Severe high-energy multi-limb dismemberment.
- At `0.5`, only high-speed highway collisions regularly sever limbs. At `2.0+`, 40+ mph impacts become reliably brutal.

### `[Gore] Car wheel-crush sensitivity` (`car_crush_gore`)
- **Default:** `1.0` | **Range:** `0.0 – 3.0` (step `0.05`)
- **Recommended:** `0.8 – 1.25` (grounded) | `1.5 – 2.5` (brutal)
- Governs low-speed run-overs **under 35 mph**, multiplied automatically by vehicle weight class:
  - Motorcycles / bicycles: `0.0×` (never wheel-crush)
  - Sedans / sports cars: `1.0×`
  - SUVs / vans / pickups: `1.35×`
  - Semis / heavy trucks / armored vehicles: `2.0×`
- Under `18 mph` (rolling slowly over a downed target) crushes more easily than `18–34 mph` bumper taps.

### `[Gore] Explosion sensitivity` (`explosion_gore`)
- **Default:** `1.0` | **Range:** `0.0 – 3.0` (step `0.05`)
- **Recommended:** `0.8 – 1.25` (grounded) | `1.5 – 3.0` (heavy)
- Scales blast dismemberment for grenades, launchers, and world explosions within the `8 m` blast radius (`<= 3 m` direct blasts can tear apart the whole body).

### `[Gore] Melee / blade sensitivity` (`melee_gore`)
- **Default:** `1.0` | **Range:** `0.0 – 3.0` (step `0.05`)
- **Recommended:** `0.8 – 1.25` (grounded) | `1.5 – 2.5` (arcade)
- Scales how easily machetes, knives, and (if `melee_dismember` is enabled) heavy blunt weapons sever limbs.

### Gore Feature Toggles
| Setting | Key | Default | Notes |
| :--- | :--- | :---: | :--- |
| `[Gore] Enable Dynamic Overkill` | `enabled` | `true` | Master on/off switch for the entire mod. |
| `[Gore] Blade dismemberment` | `blade_dismember` | `true` | Allows knives, machetes, and bladed weapons to sever limbs. |
| `[Gore] Blunt / pistol-whip dismemberment` | `melee_dismember` | `false` | Keep `false` for realism (prevents punches, bats, and pistol-whips from popping heads). Turn `true` if you want heavy blunt strikes (bats, hammers) to sever limbs. |
| `[Gore] Vehicle trauma dismemberment` | `vehicle_crush_dismember` | `true` | Master toggle for both high-speed vehicle impacts and low-speed wheel crushes. |

---

## 2. Blood Overhaul

> **Important stacking rule:** `gunshot_blood` and `bleed_trail_intensity` **multiply with `blood_intensity`**. Adjust `blood_intensity` first for the overall look, then fine-tune bullet splatter or bleed trails individually.

### `[Blood] Enable blood overhaul` (`blood_pools`)
- **Default:** `true` — Master switch for all extra mod blood pools, expanding bleed-out pools, gunshot splatter, trails, and active stump VFX.

### `[Blood] Global intensity` (`blood_intensity`)
- **Default:** `1.5` | **Range:** `0.0 – 3.0` (step `0.05`)
- **How values map to internal engine scaling:**
  - `0.0` — Stock game blood only.
  - `0.75 – 1.0` — Restrained / subtle pools (`~42` decals/s budget, `1.0×` pool radius, partial blood-soak decals).
  - **`1.5` *(Default sweet spot)*** — Hits the exact top of the realistic growing-pool radius (`1.5×`) and full BloodSoak saturation while staying just under the `64/s` decal rate cap.
  - `2.0 – 3.0` — Growing pool radius and decal budget stay cleanly capped for stability, while pushing directional gunshot splatter and arterial drag-trail frequency toward their upper ceiling (`5.0`).

### `[Blood] Gunshot splatter` (`gunshot_blood`)
- **Default:** `1.25` | **Range:** `0.0 – 3.0` (step `0.05`)
- Controls directional bullet exit splatter on non-dismembering shots.
- **Recommended:** `0.75 – 1.0` (clean/subtle) | `1.25` (default) | `1.75 – 2.5` (heavy shootout walls/floors).

### `[Blood] Bleed-out trails and stump VFX` (`bleed_trail_intensity`)
- **Default:** `1.25` | **Range:** `0.0 – 3.0` (step `0.05`)
- Controls crawling arterial drag smears behind writhing targets and active bleeding particle VFX on severed stumps.
- **Recommended:** `0.75 – 1.0` (light) | `1.25` (default) | `1.75 – 2.5` (intense arterial spraying/trails).

---

## 3. Suffering & Aftermath

| Setting | Key | Default | Range | Guide / Sweet Spots |
| :--- | :--- | :---: | :---: | :--- |
| `[Aftermath] Suffering overhaul` | `suffering_overhaul` | `true` | bool | Enables 4-stage anatomical agony audio, motion-energy degradation, gunshot breath-cutoff, muzzle awareness, and pain facial moods. |
| `[Aftermath] Non-vital limb damage reduction` | `non_vital_limb_dmg` | `true` | bool | Reduces lethality on standing extremity hits so 2–4 foot shots drop targets into writhing instead of instant death; already-downed hand/foot hits soften to 20%. Turn `false` for vanilla limb lethality. |
| `[Aftermath] Fatal cuts` | `fatal_cuts` | `true` | bool | Head/burst severs kill immediately; limb losses enter bleed-out (hands/feet can survive writhing; major limbs bleed out). |
| `[Aftermath] Injured dying state` | `dying_state` | `true` | bool | Maimed and badly injured targets collapse into conscious crawling/writhing instead of going limp instantly. |
| `[Aftermath] Walking wounded (leg limp)` | `walking_wounded` | `true` | bool | Non-lethal calf/thigh gunshots make standing NPCs visibly limp and trip sprinters (`> 4 m/s`). Automatically skips story characters. |
| `[Aftermath] Bleed-out duration (s)` | `bleed_out_seconds` | `30.0` | `2 – 120` | `12–15 s` = fast firefight pacing · **`25–35 s`** = realistic conscious bleed-out pacing · `45–90 s` = prolonged aftermath. |
| `[Aftermath] Burn death duration (s)` | `burn_seconds` | `13.0` | `0 – 13` | `0` = vanilla fire timing · `8–10 s` = brisk burnout · **`13 s`** = full panic-runner + 2-beat slump-to-suffocation arc (13 s is the engine cap). |

---

## 4. Corpse Retention

> **Crowd-spawning tip:** The game shares an engine ped budget between living ambient spawns and retained corpses. Higher corpse counts look great after a shootout, while lower counts keep dense downtown streets lively.

| Setting | Key | Default | Range | Guide / Sweet Spots |
| :--- | :--- | :---: | :---: | :--- |
| `[Corpses] Keep ambient corpses` | `keep_corpses` | `true` | bool | Prevents instant engine cleanup of nearby ambient bodies. |
| `[Corpses] Max retained corpses` | `max_corpses` | `12` | `1 – 32` | `6–8` = dense downtown / performance · **`12`** = balanced default · `16–24` = big battlefields · `25–32` = maximum retention (may thin nearby pedestrian spawns in busy areas). |
| `[Corpses] Retention duration (s)` | `corpse_seconds` | `180` | `10 – 900` | `90–120 s` = quick cleanup · **`180 s` (3 min)** = default · `300–600 s` = long aftermath inspection. |
| `[Corpses] Retention range (m)` | `corpse_range` | `110` | `40 – 250` | Distance before retained bodies release back to the engine. **`90–120 m`** keeps spawns healthy as you drive away. |

---

## 5. Melee Trauma & Impact Feel

| Setting | Key | Default | Range | Guide / Sweet Spots |
| :--- | :--- | :---: | :---: | :--- |
| `[Melee] Progressive facial injuries` | `melee_facial_injuries` | `true` | bool | Stacks verified bruising decals on head hits during fistfights and blunt melee. |
| `[Melee] Impact hit-stop` | `melee_hitstop` | `true` | bool | Brief micro-slowdown on landed melee blows without losing camera/input control. |
| `[Melee] Hit-stop strong hits only` | `hitstop_strong_only` | `true` | bool | Triggers hit-stop only on heavy blows or killing strikes instead of light jabs. |
| `[Melee] Strong hit threshold` | `hitstop_strong_threshold` | `20` | `1 – 100` | Minimum raw melee HP drop required when `Strong hits only` is on (`15–25` catches heavy hooks/bats cleanly). |
| `[Melee] Hit-stop duration (ms)` | `hitstop_duration_ms` | `30` | `10 – 150` | `20–35 ms` = snappy & responsive · `50–80 ms` = heavy cinematic crunch. |
| `[Melee] Hit-stop speed (%)` | `hitstop_scale_pct` | `25` | `5 – 90` | Lower = harder freeze frame (`15–30%` feels crispest). |
| `[Melee] Hit-stop cooldown (ms)` | `hitstop_cooldown_ms` | `400` | `0 – 2000` | Prevents rapid combo punches from chaining hit-stops back-to-back (`300–500 ms` recommended). |

---

## 6. Kill Slow-Mo & Kill Cam

- **Seamless Slow-Mo (default):** Smooth time slowdown on kills *without* moving your camera (`Kill Cam = false`, `Seamless kill slow-mo = true`).
- **Kill Cam (optional):** Enable `Kill Cam = true` to switch to cinematic victim framing (including long-shot fly-in).

| Setting | Key | Default | Range | Guide / Sweet Spots |
| :--- | :--- | :---: | :---: | :--- |
| `[Slow-Mo] Seamless kill slow-mo` | `seamless_slowmo` | `true` | bool | Smooth combat slowdown without hijacking the camera. |
| `[Slow-Mo] Seamless slow-mo chance (%)` | `seamless_slowmo_chance` | `45` | `0 – 100` | `20–30%` = occasional accent · **`40–50%`** = frequent punch · `75–100%` = cinematic action movie. |
| `[Slow-Mo] Kill Cam` | `kill_cam` | `false` | bool | Enables cinematic victim camera on qualifying kills. |
| `[Slow-Mo] Kill Cam while driving` | `kill_cam_driving` | `false` | bool | Keep `false` so driving kills don't yank your steering view away from the road. |
| `[Slow-Mo] Speed` | `kill_slowmo_speed` | `0.25` | `0.05 – 1.0` | `0.15–0.25` = dramatic · `0.35–0.50` = subtle tactical dip. |
| `[Slow-Mo] Duration (s)` | `slowmo_seconds` | `0.65` | `0.10 – 3.0` | Hold time before easing back (`0.4–0.8 s` feels tight in gunfights). |
| `[Slow-Mo] Recovery (s)` | `slowmo_recover` | `0.25` | `0.05 – 2.0` | Smooth ramp back to `1.0×` speed (`0.20–0.35 s` feels seamless). |
| `[Slow-Mo] Cooldown (s)` | `slowmo_cooldown` | `2.0` | `0 – 30` | Minimum wait after recovery before another slow-mo can trigger (`2–5 s` avoids fatigue in big fights). |
| `[Slow-Mo] Range (m)` | `killcam_range` | `60` | `10 – 200` | Max distance for driving, explosion, and bleed-out slow-mo (gunshot kills work at any range). |

---

## 7. Safety & Diagnostics

| Setting | Key | Default | Notes |
| :--- | :--- | :---: | :--- |
| `[Safety] Spare companions` | `spare_companions` | `true` | Protects Lucia, Jason, and active group companions from mod dismemberment/bleed-outs. |
| `[Safety] Spare story characters` | `spare_story` | `true` | Protects persistent story/mission NPCs. Strongly recommended to keep `true` for story play. |
| `[Safety] Protect pets and owners` | `protect_animals` | `true` | **Optional toggle.** Shields peaceful ambient pets (dogs, cats) and uninjured non-hostile owners within `2.2 m` (invincible, fireproof, no-ragdoll). Hostile wildlife predators, guard/police K9s, and mission animals remain completely normal. Turn `false` anytime if you prefer full vanilla behavior. |
| `[Safety] Verbose logging` | `logging` | `false` | Writes detailed per-hit, audio, fire, and bleed-out diagnostics to PengVIn's mod log. Keep `false` during normal play; enable only when reporting a bug or tuning. |
