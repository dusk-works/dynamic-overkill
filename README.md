# Dynamic Overkill

**A dynamic gore, trauma, suffering audio, fire, and combat aftermath overhaul for PengVIn (Linux).**

Designed to replace static, repetitive gore triggers with **systemic variation**: caliber-based multi-shot ballistics with organic per-ped variance, a 4-shell radial blast engine, a 5-tier vehicle crash & injury-permutation engine, directional severed-limb physics, 7-zone anatomical wounds, motion-reactive 4-stage suffering audio, persistent loose gore & expanding blood pools, and frantic fire runners — all tunable live in-game via **one-click presets** and **52 PengVIn sliders and toggles** from subtle realism to extreme carnage.

---

## Why "Dynamic"?

Most gore mods rely on rigid single-hit thresholds — cross a number, get the exact same canned result every time. **Dynamic Overkill** drives every subsystem from live physical context so no two encounters play out identically:

- **Caliber & durability dynamics:** Weapons follow per-class ballistic tables with `±25%` per-ped limb durability variance, adjacent-segment structural spillover, wound decay on living targets, and geometric shotgun spread cones that can catch aligned limbs at close range.
- **4-shell radial blast physics:** Explosions triangulate the exact 3D detonation center, sort each target's limbs by blast proximity, and progress organically from point-blank overpressure to directional inner-shell limb loss, mid-range distal shrapnel, and outer-fringe concussion — with separate profiles for grenades/sticky bombs vs. RPGs and car blasts.
- **Vehicle crash, bailout & injury permutations:** Impacts evaluate **five speed tiers**, **vehicle weight class** (bikes, sedans, SUVs/vans, heavy semis), **20 Hz Delta-V cabin/world trauma**, **bailout momentum preservation**, and an energy-weighted anatomical depth generator that rolls distinct limb/head combinations rather than binary outcomes.
- **Engine-level bleed-out & motion-reactive audio:** Non-vital lethal hits (legs, arms, lower gut) are intercepted at the engine level into 30 s conscious screaming bleed-outs (while head, neck, and upper-chest shots kill crisply with zero sponginess). Suffering audio tracks real physical bone movement energy, cuts breath mid-scream on follow-up torso hits, and reacts to close-range muzzle aim.
- **Staggered crowd fire behavior:** Burning crowds de-synchronize naturally, launching frantic **fire runners** (`85%`) alongside staggered collapses that fade through a 2-beat slump-to-suffocation arc.
- **One-click presets & live tuning (subtle to extreme):** Pick a built-in preset (*Subtle*, *Grounded Realism*, *Heavy Action*, *Extreme*) or fine-tune all **52 sliders and toggles** live inside PengVIn with no restart or INI edits.

> **See [TUNING.md](TUNING.md)** for preset breakdowns, key mechanics, and exact references for all 52 parameters.

---

## How Dynamic Overkill Compares

| Feature | Vanilla | Stock Overkill | **Dynamic Overkill (`v1.1.0`)** |
| :--- | :--- | :--- | :--- |
| **Ballistic dismemberment** | Rare / scripted | Single-hit % threshold | **Caliber round-count engine** with per-ped variance, adjacent-segment spillover, shotgun spread cones, and living + post-mortem parity |
| **Explosions & blasts** | Ragdoll / intact | Basic burst / partial | **4-shell radial + blast-facing engine** with 3D blast triangulation, per-limb proximity sorting, and grenade vs. heavy-blast profiles |
| **Vehicle crashes & crush** | Standard ragdoll | High-speed / Delta-V | **5-tier speed & weight-class engine** + anatomical depth permutations + **bailout momentum & 20 Hz Delta-V cabin/world trauma** |
| **Non-vital bleed-out & aftermath** | Quick death / silent pass-out | Basic writhing / 5 s hold | **Zero-sponge engine bleed-out hook (`120 ms`)**, 30 s conscious writhing HP pacing, walking-wounded limps, and muzzle-awareness terror |
| **Suffering audio & faces** | Stock casual barks mixed in | Vanilla audio | **Motion-energy-matched 4-stage agony audio** (chest/gut/limb-aware), gunshot breath-cutoff, and pain facial moods |
| **Blood, wounds & loose gore** | Basic decals / short PTFX | Static pools / loose gore | **7-zone anatomical wounds**, **4-stage growing bleed-out pools**, directional splatter, crawling trails, stump VFX, and **persistent loose gore (`0–600 s`)** |
| **Fire & Molotovs** | Drop in place & wiggle | Vanilla fire | **Panic fire runners (`85%`)**, staggered crowd timing, and 2-beat slump-to-suffocation burnout |
| **Fistfights & blunt melee** | Non-lethal KOs | Blunt hits can blow off heads | **No pistol-whip / fist explosions** (optional blunt toggle), progressive facial bruising, impact hit-stop, and **honor-safe non-lethal KOs** |
| **Live customization** | None | INI / basic toggles | **One-click PengVIn presets** + **52 live sliders & toggles** (`0–3.0×`) without restarting |
| **Optional safety toggles** | None | Story / companions | Story & companion protection + **optional** toggle for peaceful ambient pets and bonded non-hostile owners |

---

## Key Features

### Dynamic Ballistics, Directional Limb Physics & Blades
- **Caliber round-count model (living + post-mortem):** Pistols and SMGs chew structural durability across adjacent limb segments over multiple hits (`±25%` organic per-ped variance and `8–12 s` wound decay on living targets), while shotguns, battle rifles, and snipers deliver decisive anatomical trauma.
- **Directional limb impulse & spin:** Severed limbs fly and tumble in world space along the actual shot line, car velocity, or triangulated blast vector — while blade cuts and low-speed wheel crushes drop cleanly at the cut.
- **Geometric shotgun spread:** Point-blank buckshot (`<= 4 m`) can carry into adjacent forearm/calf segments, and within `9 m` checks whether a second aligned limb sits inside the physical aim-ray spread cone.
- **Dedicated blade & blunt controls:** Machetes and knives lacerate and sever cleanly with blood soak and wound VFX; pistol-whips and punches won't accidentally explode heads (with an optional blunt-dismemberment toggle).
- **Scale from realistic to extreme:** Keeping `Gunfire sensitivity <= 1.25` preserves realistic multi-shot caliber guards; raising it above `1.25` unlocks single-hit action/arcade dismemberment up to `3.0×`.

### 4-Shell Radial + Blast-Facing Explosion Engine
- Triangulates the exact 3D blast origin and ranks every ped's 4 limbs by physical proximity to the detonation:
  - **Point-blank (`<= 1.15 m` grenades/stickies · `<= 1.85 m` RPGs/car blasts):** Catastrophic multi-limb loss or full-body burst only when standing right on top of the charge.
  - **Inner shell (`1.15–2.8 m` / `1.85–3.4 m`):** Severs `1–3` blast-facing limbs with distance-weighted depth instead of automatic bare-torso vaporization; survivors drop into screaming bleed-out.
  - **Mid shell (`2.8–5.2 m` / `3.4–5.8 m`):** Organic mix of distal blast-facing extremity losses (feet/hands/calves/forearms) and intact shrapnel-wounded survivors.
  - **Outer fringe (`> 5.2 m`):** Knockdown, blast marks, and 7-zone wounds without dismemberment at default `1.0`.

### Vehicle Trauma, Bailout Momentum & Delta-V Crash Engine
- **Weight-class wheel crush (`< 35 mph`):** Low-speed run-overs scale crush force by vehicle mass — motorcycles/bicycles never crush (`0.0×`), sedans/sports sit at `1.0×`, SUVs/vans/pickups crush at `1.35×`, and semis/heavy trucks crush at `2.0×`, with stricter guards on `18–34 mph` bumper taps.
- **Multi-tier impact physics (`35–65`, `65–110`, `110+ mph`):** Energy-weighted anatomical depth permutations roll distinct combinations across proximal, mid, and distal limb segments plus head trauma at highway speeds.
- **Bailout momentum & cabin/fall trauma:** Preserves real horizontal car velocity when bailing from a moving vehicle before ground contact, and applies 20 Hz Delta-V cabin crash and high-speed ejection/fall trauma for human NPCs (player crash trauma off by default for mission safety, opt-in via toggle).

### Engine-Level Bleed-Out, Suffering Audio, Walking Wounded & Muzzle Awareness
- **Zero-sponge non-vital bleed-out hook:** Intercepts non-vital killing blows (legs, arms, lower gut) at the engine level so shotgun foot/leg blasts drop targets into 30 s screaming bleed-out instead of instant engine death — using a tight `120 ms` pellet-spread grace window while keeping head, neck, and upper-chest (`Spine2`/`Spine3`) kills crisp and immediate.
- **4-stage anatomical suffering overhaul:** Silences out-of-place casual barks on maimed/bleeding NPCs and drives chest-, gut-, arterial-, and limb-aware agony audio matched to live bone movement energy, paired with pain facial moods and **gunshot breath-cutoff** on follow-up torso hits.
- **Walking wounded & muzzle awareness:** Non-lethal calf/thigh gunshots make standing NPCs visibly limp (and trip sprinters); aiming a firearm directly at a conscious downed NPC at close range triggers a terror reaction.

### 7-Zone Wounds, Multi-Layer Blood, Persistent Loose Gore & Corpses
- **7-zone anatomical wounds:** Applies verified per-zone body wounds (head/neck, left/right chest, arms, legs) across bullets, blades, blasts, and heavy impacts while strictly skipping fists and non-lethal KOs.
- **Independent blood sliders (`0.0×–3.0×`):** Tune global intensity, directional bullet exit splatter, and crawling bleed trails / active stump VFX independently, paired with **4-stage growing bleed-out pools**.
- **Persistent loose gore & corpse retention:** Detached gore pieces (fingers, toes, eyes, brain, bones, muscle, chunks) remain on the ground for `180 s` by default (up to `600 s`), alongside up to `12` retained street corpses (`180 s` / `110 m`, tunable up to `32` / `900 s`).

### Fire & Molotov Overhaul
- Burning NPCs dynamically roll into frantic **panic fire runners (`85%`)** with staggered crowd timing so ignited crowds never animate in unison, followed by a **2-beat slump-to-suffocation** burnout arc (`0–13 s` tunable).

### Melee Trauma, Hit-Stop, Slow-Mo & Safety
- Progressive melee facial bruising decals, crisp impact hit-stop, and **honor-safe non-lethal KOs** (unarmed/blunt KOs stay at `10 HP` with no blood puddles or murder honor penalties).
- **Seamless Kill Slow-Mo** on by default (no camera hijack), plus optional cinematic **Kill Cam** with a **Kill Cam while driving** toggle.
- Automatically spares Lucia, Jason, group companions, and persistent story characters.
- **Optional ambient pet toggle (`Protect pets and owners`):** Shields peaceful ambient pets (dogs, cats) and bonded non-hostile owners (`2.2 m` bond persisting up to `25 m` if they flee gunfire), leaving hostile predators, guard/police K9s, and mission animals completely normal. Toggle off anytime in one click.

---

## Installation (PengVIn on Linux)

> **Important:** Disable stock **Overkill VI** and **Brutal Overkill** before enabling **Dynamic Overkill** so two dismemberment mods do not run side by side.

### Option 1 — Install Directly Inside PengVIn (Recommended)
1. Open PengVIn → **Mods → Browse → Sources**.
2. Add this repository URL:
   ```text
   https://github.com/dusk-works/dynamic-overkill
   ```
3. Install and enable **Dynamic Overkill** (requires `g++` for C++20 compilation).

### Option 2 — Manual Prebuilt Release Zip (No Compiler Needed)
1. Download `dynamic-overkill-v1.1.0-linux-x86_64.zip` from the [Releases](https://github.com/dusk-works/dynamic-overkill/releases) page.
2. Extract the `dynamic-overkill/` folder into your PengVIn mods directory (`~/.local/share/PengVIn/mods/dynamic-overkill/`).
3. Enable **Dynamic Overkill** in PengVIn → **Mods**, launch the game, and tune via **Pause → Settings → PengVIn → Mods → Dynamic Overkill** — pick a one-click preset or adjust any of the 52 live settings. See [TUNING.md](TUNING.md) for the full reference.

### Requirements
- **Title build `1.0.2.1`**
- **PengVIn `0.3.x`** (Mod ABI `1.x`, Linux `x86_64`)

---

## Roadmap (Planned / Exploring for `v1.2+`)

- **Heartbeat Arterial Spurting:** Rhythmic bleeding-wound VFX pulses and micro-spatter tied to a slowing heartbeat cadence (`0.5 s → 1.2 s`) as downed victims bleed out.
- **Tracked Blood Footprints:** Walking through fresh blood pools wets shoes briefly, leaving fading directional blood tracks down the pavement.
- **Civilian Aftermath Reactions:** Lightweight bystander shock/flee reactions to severe violence and discovered corpses (strictly excluding mission/scenario NPCs).
- **Adaptive Frame-Time Governor:** Automatic decal/corpse budget shedding during massive firefights to protect smooth frame pacing.

> **Scope note:** Dynamic Overkill focuses strictly on human combat and trauma systems. Upstream animal dismemberment / animal gore features will not be ported or accepted as feature requests.

---

## Credits & License

**Dynamic Overkill** is licensed under **GPL-3.0-only** — see [LICENSE](LICENSE) and [CREDITS.md](CREDITS.md).

- Based on **[Overkill VI](https://github.com/WinterMeat/OverkillVI)** (v1.3.0 & selective v2.0.0-pengvin.1 modules, GPL-3.0-only) by **WinterMeat**
- Built on **[Brutal Overkill](https://github.com/gw1337x/pengvin-brutal-overkill)** (v1.1.2, GPL-3.0-only) by **gw1337x**
- See [CREDITS.md](CREDITS.md) for full upstream attribution (VISE, QuicksilverVI, bbc-mods, GoreVI, Kerosene, ViceHook).
