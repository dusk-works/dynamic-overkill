# Dynamic Overkill

**A grounded realism, gore, trauma, suffering audio, and combat aftermath overhaul for PengVIn (Linux).**

Built for believable physical consequences rather than arcade splatter: caliber-based multi-shot dismemberment, 30-second conscious bleed-outs with motion-matched suffering audio, realistic fire runners, honor-safe non-lethal fistfights, and **100% peaceful pet safety (zero animal gore)**.

---

## How Dynamic Overkill Compares

| Feature | Vanilla | Stock Overkill | **Dynamic Overkill** |
| :--- | :--- | :--- | :--- |
| **Ballistic dismemberment** | Rare / scripted | Single-hit % threshold | **Caliber round-count model** (pistols/SMGs chew limbs over multiple shots, shotguns/heavy rifles sever cleanly, organic per-ped variance, living + post-mortem) |
| **Limb & bleed-out aftermath** | Quick death / silent pass-out | Basic writhing | **30 s conscious writhing HP pacing**, walking-wounded leg limping, sprinter trips, and muzzle-awareness terror reactions |
| **Suffering audio & faces** | Stock casual barks mixed in | Vanilla audio | **4-stage anatomical agony audio** (chest/gut/limb-aware), motion-energy degradation, gunshot breath-cutoff, and pain facial moods |
| **Blood & trauma** | Basic decals | Static floor pools | **4-stage growing bleed-out pools**, directional gunshot splatter, crawling arterial drag trails, active stump VFX, and verified trauma packs |
| **Fire & Molotovs** | Drop in place & wiggle | Vanilla fire | **Panic fire runners**, staggered crowd animations, and 2-beat slump-to-suffocation burnout |
| **Vehicles** | Standard ragdoll | High-speed trauma | **Weight-class wheel-crush model** (under 35 mph) + grounded highway impact dismemberment |
| **Fistfights & blunt melee** | Non-lethal KOs | Blunt hits can blow off heads | **No pistol-whip / fist explosions**, progressive facial bruising, impact hit-stop, and **honor-safe non-lethal KOs** |
| **Pets & animals** | Collateral damage | Animal gore in 2.x | **Zero animal gore** + peaceful ambient pets & non-hostile owners protected (invincible, fireproof, no-ragdoll) |
| **Configuration** | None | INI / VISE menu | **44 live PengVIn Mod Settings** (no restart required) |

---

## Key Features

### Caliber-Based Ballistic & Blade Dismemberment
- **Unified living + post-mortem round-count model:** 9mm/SMG rounds accumulate structural limb trauma across adjacent segments instead of popping limbs on a stray single shot; heavy shotguns, battle rifles, and snipers deliver decisive anatomical trauma.
- **Dedicated blade tuning:** Machetes and knives reliably lacerate and sever limbs with blood soak and wound VFX, while pistol-whips, punches, and blunt melee never accidentally explode heads.
- **Non-vital extremity balancing:** Standing hand, foot, forearm, and calf shots reduce lethality so 2–4 foot shots drop targets into writhing incapacitation instead of instant death; already-downed hand/foot shots soften cleanly.

### 4-Stage Suffering Audio, Walking Wounded & Muzzle Awareness
- **Anatomical suffering overhaul:** Silences out-of-place casual barks on maimed/bleeding NPCs and drives 4-stage agony audio (chest, gut, arterial, and limb-aware) that degrades organically as physical motion energy drops, paired with native pain facial moods.
- **Gunshot breath-cutoff:** Follow-up torso gunshots physically knock the wind out of an active scream into stunned silence.
- **Walking wounded:** Non-lethal calf and thigh gunshots force standing NPCs into an injured limp (and trip sprinting targets cleanly).
- **Muzzle awareness:** Aiming a firearm directly at a conscious downed NPC at close range triggers a terror reaction.

### Blood Overhaul & Corpse Retention
- **4-stage growing bleed-out pools:** Settled gunshot, blade, and bleed-out victims expand realistic pools beneath the wound over 24 seconds.
- **Directional gunshot splatter, crawling arterial drag trails, active stump VFX, and verified trauma packs** (road rash, blade lacerations, blast marks, facial bruising).
- **Ambient corpse retention:** Keeps up to 12 nearby street corpses (`180 s` / `110 m` default, tunable up to 32 corpses / 900 s) without breaking ambient spawning.

### Fire & Molotov Overhaul
- Burning NPCs have a high chance to **sprint in panic while on fire** before collapsing, with staggered crowd timing and a realistic **2-beat slump-to-suffocation** progression over a configurable burnout window (up to 13 s).

### Vehicle Weight-Class Wheel Crush
- Low-speed run-overs (under 35 mph) scale crush probability by vehicle weight class (heavy trucks/SUVs vs. compact cars), paired with grounded high-speed impact physics.

### Melee Trauma, Hit-Stop & Honor-Safe KOs
- Progressive melee facial bruising decals, crisp tunable impact hit-stop (`30 ms` at `25%` speed on strong hits), and strict guards ensuring unarmed/blunt knockouts stay non-lethal (`10 HP` KO) without spawning arterial puddles or triggering murder/psycho honor penalties.

### Seamless Slow-Mo & Optional Kill Cam
- Smooth **Seamless Kill Slow-Mo** on by default (no camera hijack), plus an optional cinematic **Kill Cam** (with a dedicated **Kill Cam while driving** toggle, off by default).

### Story, Companion & Peaceful Pet Protection
- Automatically spares Lucia, Jason, group companions, and persistent story characters.
- **Protect pets and owners (on by default):** Makes peaceful ambient pets (dogs, cats) and uninjured non-hostile owners within `2.2 m` invincible, fireproof, and no-ragdoll — while leaving hostile wildlife predators, K9 guard dogs, and scripted mission animals untouched. **Zero animal gore.**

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
3. Enable **Dynamic Overkill** in PengVIn and tune any of the 44 live sliders under **Pause → Settings → PengVIn → Mods → Dynamic Overkill**.

### Requirements
- **Title build `1.0.2.1`**
- **PengVIn `0.3.x`** (Mod ABI `1.x`, Linux `x86_64`)

---

## Credits & License

**Dynamic Overkill** is licensed under **GPL-3.0-only** — see [LICENSE](LICENSE) and [CREDITS.md](CREDITS.md).

- Based on **[Overkill VI](https://github.com/WinterMeat/OverkillVI)** (v1.3.0, GPL-3.0-only) by **WinterMeat**
- Built on **[Brutal Overkill](https://github.com/gw1337x/pengvin-brutal-overkill)** (v1.1.2, GPL-3.0-only) by **gw1337x**
- See [CREDITS.md](CREDITS.md) for full upstream attribution (VISE, QuicksilverVI, bbc-mods, GoreVI, Kerosene, ViceHook).
