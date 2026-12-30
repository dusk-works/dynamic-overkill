# Dynamic Overkill

**A dynamic gore, trauma, suffering audio, fire, and combat aftermath overhaul for PengVIn (Linux).**

Designed to replace static, repetitive gore triggers with **systemic variation**: caliber-based multi-shot ballistics with organic per-ped variance, a multi-tier vehicle crash & injury-permutation engine, motion-reactive 4-stage suffering audio, expanding blood pools, and reactive fire runners — all tunable live in-game across **44 PengVIn sliders and toggles** from subtle realism to extreme carnage.

---

## Why "Dynamic"?

Most gore mods rely on rigid single-hit thresholds — hit a number, get the exact same canned result every time. **Dynamic Overkill** drives every subsystem from live physical context so no two encounters play out identically:

- **Caliber & durability dynamics:** Weapons follow per-class ballistic tables with `±25%` per-ped limb durability variance, adjacent-segment structural spillover, wound decay on living targets, and geometric shotgun spread cones that can catch aligned limbs at close range.
- **Vehicle crash & injury permutations:** Impacts evaluate **five speed tiers**, **vehicle weight class** (bikes, sedans, SUVs/vans, heavy semis), and an energy-weighted anatomical depth generator that rolls distinct limb/head trauma combinations rather than binary ragdoll-or-explode outcomes.
- **Motion-reactive audio & aftermath:** Suffering audio continuously tracks real physical bone movement energy — degrading screams into whimpers as victims lose strength, cutting breath mid-scream on follow-up torso hits, and reacting to close-range muzzle aim.
- **Staggered crowd fire behavior:** Burning crowds de-synchronize naturally, splitting dynamically between frantic **fire runners** and staggered collapses that fade through a 2-beat slump-to-suffocation arc.
- **Live tuning (subtle to extreme):** All **44 sliders and toggles** update immediately inside PengVIn with no restart or INI edits — keep defaults for grounded realism, dial down for restrained Vanilla+, or push up to `3.0×` for over-the-top cinematic carnage.

> **See [TUNING.md](TUNING.md)** for ready-made tuning recipes (*Subtle*, *Grounded Realism*, *Heavy Cinematic*, *Extreme Carnage*, *Performance*) and exact references for all 44 parameters.

---

## How Dynamic Overkill Compares

| Feature | Vanilla | Stock Overkill | **Dynamic Overkill** |
| :--- | :--- | :--- | :--- |
| **Ballistic dismemberment** | Rare / scripted | Single-hit % threshold | **Caliber round-count engine** with per-ped variance, adjacent-segment spillover, shotgun spread cones, and living + post-mortem parity |
| **Vehicle crashes & crush** | Standard ragdoll | High-speed trauma | **5-tier speed & weight-class engine** + energy-weighted anatomical injury permutations (feet/calves/thighs, arms, head) |
| **Limb & bleed-out aftermath** | Quick death / silent pass-out | Basic writhing | **30 s conscious writhing HP pacing**, walking-wounded leg limping, sprinter trips, and muzzle-awareness terror reactions |
| **Suffering audio & faces** | Stock casual barks mixed in | Vanilla audio | **Motion-energy-matched 4-stage agony audio** (chest/gut/limb-aware), gunshot breath-cutoff, and pain facial moods |
| **Blood & trauma** | Basic decals | Static floor pools | **4-stage growing bleed-out pools**, directional gunshot splatter, crawling arterial drag trails, active stump VFX, and verified trauma packs |
| **Fire & Molotovs** | Drop in place & wiggle | Vanilla fire | **Panic fire runners**, staggered crowd timing, and 2-beat slump-to-suffocation burnout |
| **Fistfights & blunt melee** | Non-lethal KOs | Blunt hits can blow off heads | **No pistol-whip / fist explosions** (optional blunt toggle), progressive facial bruising, impact hit-stop, and **honor-safe non-lethal KOs** |
| **Live customization** | None | INI / basic toggles | **44 live PengVIn sliders & toggles** — scale from subtle realism to extreme brutality (`0–3.0×`) without restarting |
| **Optional safety toggles** | None | Story / companions | Story & companion protection + **optional** toggle to shield peaceful ambient pets and non-hostile owners |

---

## Key Features

### Dynamic Ballistics & Blade Dismemberment
- **Caliber round-count model (living + post-mortem):** Pistols and SMGs chew structural durability across adjacent limb segments over multiple hits (`±25%` organic per-ped variance and `8–12 s` wound decay on living targets), while shotguns, battle rifles, and snipers deliver decisive anatomical trauma.
- **Geometric shotgun spread:** Point-blank buckshot (`<= 4 m`) can carry into adjacent forearm/calf segments, and within `9 m` checks whether a second aligned limb sits inside the physical aim-ray spread cone.
- **Dedicated blade & blunt controls:** Machetes and knives lacerate and sever cleanly with blood soak and wound VFX; pistol-whips and punches won't accidentally explode heads (with an optional blunt-dismemberment toggle if you want heavy bats/hammers to sever).
- **Non-vital extremity balancing:** Standing hand, foot, forearm, and calf shots reduce lethality so 2–4 foot shots drop targets into writhing incapacitation instead of instant death; already-downed hand/foot shots soften cleanly.
- **Scale from realistic to extreme:** Keeping `gun_gore_scale <= 1.25` preserves realistic multi-shot caliber guards; raising it above `1.25` unlocks single-hit arcade/action dismemberment up to `3.0×`.

### Vehicle Trauma & Injury Permutation Engine
- **Weight-class wheel crush (`< 35 mph`):** Low-speed run-overs scale crush force by vehicle mass — motorcycles/bicycles never crush (`0.0×`), sedans/sports cars sit at baseline (`1.0×`), SUVs/vans/pickups crush harder (`1.35×`), and semis/heavy trucks crush decisively (`2.0×`), with separate thresholds for slow rolling crushes (`< 18 mph`) vs. bumper taps (`18–34 mph`).
- **Multi-tier impact physics (`35–65`, `65–110`, `110+ mph`):** Medium impacts produce occasional grounded single-limb trauma; high-speed impacts and extreme highway smashes escalate dynamically into severe multi-limb devastation.
- **Anatomical depth permutations:** Instead of repeating the same limb pop every crash, an energy-weighted depth picker rolls organic combinations across proximal, mid, and distal segments (feet → calves → thighs, hands → forearms → upper arms, plus head trauma at high speed), giving every collision distinct aftermath.

### Motion-Reactive Suffering Audio, Walking Wounded & Muzzle Awareness
- **4-stage anatomical suffering overhaul:** Silences out-of-place casual barks on maimed/bleeding NPCs and drives chest-, gut-, arterial-, and limb-aware agony audio that dynamically tracks physical bone motion energy so cries degrade naturally as strength fades, paired with native pain facial moods.
- **Gunshot breath-cutoff:** Follow-up torso gunshots physically knock the wind out of an active scream into stunned silence.
- **Walking wounded:** Non-lethal calf and thigh gunshots force standing NPCs into an injured limp (and trip sprinting targets cleanly).
- **Muzzle awareness:** Aiming a firearm directly at a conscious downed NPC at close range triggers a terror reaction.

### Multi-Layer Blood Overhaul & Corpse Retention
- **Independent blood sliders (`0.0×–3.0×`):** Tune global blood intensity, directional bullet exit splatter, and crawling bleed trails / active stump VFX independently — from clean stock visuals to heavy drenched firefights.
- **4-stage growing bleed-out pools:** Settled gunshot, blade, and bleed-out victims expand realistic pools beneath the wound over 24 seconds.
- **Verified trauma packs:** Applies authentic road rash, blade lacerations, blast marks, blood soak, and facial bruising.
- **Ambient corpse retention:** Keeps up to `12` nearby street corpses by default (`180 s` / `110 m`), tunable live up to `32` corpses and `900 s`.

### Fire & Molotov Overhaul
- Burning NPCs dynamically roll into frantic **panic fire runners** before collapsing, with staggered crowd timing so ignited crowds don't animate in unison, followed by a **2-beat slump-to-suffocation** burnout arc (`0–13 s` tunable).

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

## Roadmap (Planned / Exploring)

Dynamic Overkill is actively developed — upcoming releases are exploring:

- **One-Click Preset Selector:** Built-in PengVIn profiles (*Subtle*, *Grounded Realism*, *Heavy Cinematic*, *Extreme*) that let you switch styles instantly without losing custom tweaks.
- **Selective Upstream Overkill 2.0 Integration:** Loose gore-piece persistence (up to `600 s`), directional severed-limb impulse & spin, 7-zone anatomical wound packs, engine-level non-vital fatal-hit hooks, and human occupant/world crash trauma.

> **Scope note:** Dynamic Overkill focuses strictly on human combat and trauma systems. Upstream animal dismemberment / animal gore features will not be ported or accepted as feature requests.

---

## Credits & License

**Dynamic Overkill** is licensed under **GPL-3.0-only** — see [LICENSE](LICENSE) and [CREDITS.md](CREDITS.md).

- Based on **[Overkill VI](https://github.com/WinterMeat/OverkillVI)** (v1.3.0, GPL-3.0-only) by **WinterMeat**
- Built on **[Brutal Overkill](https://github.com/gw1337x/pengvin-brutal-overkill)** (v1.1.2, GPL-3.0-only) by **gw1337x**
- See [CREDITS.md](CREDITS.md) for full upstream attribution (VISE, QuicksilverVI, bbc-mods, GoreVI, Kerosene, ViceHook).
