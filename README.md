# Dynamic Overkill

**A dynamic, live-tunable gore, trauma, suffering audio, fire, and combat aftermath overhaul for PengVIn (Linux).**

Dial it from **subtle, grounded realism** all the way up to **extreme over-the-top brutality** on the fly — every pillar is driven by **44 live PengVIn sliders and toggles** (no restarts, no INI editing required), backed by dynamic multi-shot ballistics, motion-matched suffering audio, expanding blood pools, and reactive fire behavior.

---

## Why "Dynamic"?

- **Tune from grounded to extreme in real time:** Independent live sensitivity sliders (`0.0×` to `3.0×`) for **gunfire, car impacts, wheel crush, explosions, blades/melee, global blood, bullet exit splatter, and bleed-out trails/stump VFX**, plus live sliders for bleed-out duration (`2–120 s`), burn duration (`0–13 s`), corpse retention (`1–32` corpses / `10–900 s`), hit-stop, and slow-mo.
- **Dynamic combat & aftermath systems:** Every encounter reacts to caliber, anatomical hit zone, vehicle weight, movement energy, and sustained damage rather than static one-shot scripts.

> **See the full [Tuning & Settings Guide (TUNING.md)](TUNING.md)** for ready-made presets (Subtle, Grounded Realism, Heavy Cinematic, Extreme Carnage, Performance) and exact references for all 44 parameters.

---

## How Dynamic Overkill Compares

| Feature | Vanilla | Stock Overkill | **Dynamic Overkill** |
| :--- | :--- | :--- | :--- |
| **Live customization** | None | INI / basic toggles | **44 live PengVIn sliders & toggles** — scale from subtle realism to extreme brutality (`0–3.0×`) on the fly |
| **Ballistic dismemberment** | Rare / scripted | Single-hit % threshold | **Caliber round-count model** (pistols/SMGs chew limbs over multiple shots, shotguns/heavy rifles sever cleanly, organic per-ped variance, living + post-mortem) |
| **Limb & bleed-out aftermath** | Quick death / silent pass-out | Basic writhing | **30 s conscious writhing HP pacing**, walking-wounded leg limping, sprinter trips, and muzzle-awareness terror reactions |
| **Suffering audio & faces** | Stock casual barks mixed in | Vanilla audio | **4-stage anatomical agony audio** (chest/gut/limb-aware), motion-energy degradation, gunshot breath-cutoff, and pain facial moods |
| **Blood & trauma** | Basic decals | Static floor pools | **4-stage growing bleed-out pools**, directional gunshot splatter, crawling arterial drag trails, active stump VFX, and verified trauma packs |
| **Fire & Molotovs** | Drop in place & wiggle | Vanilla fire | **Panic fire runners**, staggered crowd timing, and 2-beat slump-to-suffocation burnout |
| **Vehicles** | Standard ragdoll | High-speed trauma | **Weight-class wheel-crush model** (under 35 mph) + grounded highway impact dismemberment |
| **Fistfights & blunt melee** | Non-lethal KOs | Blunt hits can blow off heads | **No pistol-whip / fist explosions** (optional blunt dismemberment toggle), progressive facial bruising, impact hit-stop, and **honor-safe non-lethal KOs** |
| **Optional safety toggles** | None | Story / companions | Story & companion protection + **optional** toggle to shield peaceful ambient pets and non-hostile owners |

---

## Key Features

### Live-Tunable Gore & Ballistics (Subtle to Extreme)
- **Independent `0.0×–3.0×` sensitivity sliders:** Tune gunfire, blade/melee, explosion, car-impact, and wheel-crush dismemberment independently — keep defaults for grounded multi-shot realism, dial down for subtle trauma, or crank up for heavy cinematic carnage.
- **Unified living + post-mortem round-count model:** 9mm/SMG rounds accumulate structural limb trauma across adjacent segments instead of popping limbs on a stray hit; shotguns, battle rifles, and snipers deliver decisive anatomical trauma.
- **Dedicated blade & blunt controls:** Machetes and knives lacerate and sever cleanly with blood soak and wound VFX; pistol-whips and punches won't accidentally explode heads (with an optional blunt-dismemberment toggle if you want heavy bats/hammers to sever).
- **Non-vital extremity balancing:** Standing hand, foot, forearm, and calf shots reduce lethality so 2–4 foot shots drop targets into writhing incapacitation instead of instant death; already-downed hand/foot shots soften cleanly.

### 4-Stage Suffering Audio, Walking Wounded & Muzzle Awareness
- **Anatomical suffering overhaul:** Silences out-of-place casual barks on maimed/bleeding NPCs and drives 4-stage agony audio (chest, gut, arterial, and limb-aware) that degrades organically as physical motion energy drops, paired with native pain facial moods.
- **Gunshot breath-cutoff:** Follow-up torso gunshots physically knock the wind out of an active scream into stunned silence.
- **Walking wounded:** Non-lethal calf and thigh gunshots force standing NPCs into an injured limp (and trip sprinting targets cleanly).
- **Muzzle awareness:** Aiming a firearm directly at a conscious downed NPC at close range triggers a terror reaction.

### Blood Overhaul & Corpse Retention
- **Multi-layer blood sliders (`0.0×–3.0×`):** Tune global blood intensity, bullet exit splatter, and crawling bleed trails / active stump VFX independently — from clean stock visuals to heavy drenched firefights.
- **4-stage growing bleed-out pools:** Settled gunshot, blade, and bleed-out victims expand realistic pools beneath the wound over 24 seconds.
- **Verified trauma packs:** Applies authentic road rash, blade lacerations, blast marks, blood soak, and facial bruising.
- **Ambient corpse retention:** Keeps up to 12 nearby street corpses by default (`180 s` / `110 m`), tunable live up to `32` corpses and `900 s`.

### Fire & Molotov Overhaul
- Burning NPCs have a high chance to **sprint in panic while on fire** before collapsing, with staggered crowd timing and a **2-beat slump-to-suffocation** progression over a tunable burnout window (`0–13 s`).

### Vehicle Weight-Class Wheel Crush
- Low-speed run-overs (under 35 mph) scale crush probability by vehicle weight class (heavy trucks/SUVs vs. compact cars), paired with tunable high-speed impact physics.

### Melee Trauma, Hit-Stop & Honor-Safe KOs
- Progressive melee facial bruising decals, crisp tunable impact hit-stop (`30 ms` at `25%` speed on strong hits by default), and strict guards ensuring unarmed/blunt knockouts stay non-lethal (`10 HP` KO) without spawning arterial puddles or triggering murder honor penalties.

### Seamless Slow-Mo & Optional Kill Cam
- Smooth **Seamless Kill Slow-Mo** on by default (no camera hijack), with live chance, speed, duration, recovery, and cooldown sliders — plus an optional cinematic **Kill Cam** (with a dedicated **Kill Cam while driving** toggle).

### Story, Companion & Optional Ambient Pet Safety
- Automatically spares Lucia, Jason, group companions, and persistent story characters (toggleable).
- **Optional ambient pet toggle (`Protect pets and owners`):** Available for players who want to avoid accidental collateral damage to peaceful ambient pets (dogs, cats) and uninjured non-hostile owners nearby (`2.2 m`), while leaving hostile wildlife predators, guard/police K9s, and mission animals completely normal. Can be turned off anytime in one click.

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
1. Download `dynamic-overkill-v1.0.0-linux-x86_64.zip` from the [Releases](https://github.com/dusk-works/dynamic-overkill/releases) page.
2. Extract the `dynamic-overkill/` folder into your PengVIn mods directory (`~/.local/share/PengVIn/mods/dynamic-overkill/`).
3. Enable **Dynamic Overkill** in PengVIn and tune any of the 44 live sliders under **Pause → Settings → PengVIn → Mods → Dynamic Overkill** — see [TUNING.md](TUNING.md) for recommended values and preset recipes.

### Requirements
- **Title build `1.0.2.1`**
- **PengVIn `0.3.x`** (Mod ABI `1.x`, Linux `x86_64`)

---

## Credits & License

**Dynamic Overkill** is licensed under **GPL-3.0-only** — see [LICENSE](LICENSE) and [CREDITS.md](CREDITS.md).

- Based on **[Overkill VI](https://github.com/WinterMeat/OverkillVI)** (v1.3.0, GPL-3.0-only) by **WinterMeat**
- Built on **[Brutal Overkill](https://github.com/gw1337x/pengvin-brutal-overkill)** (v1.1.2, GPL-3.0-only) by **gw1337x**
- See [CREDITS.md](CREDITS.md) for full upstream attribution (VISE, QuicksilverVI, bbc-mods, GoreVI, Kerosene, ViceHook).
