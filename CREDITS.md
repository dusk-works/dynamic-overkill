# Credits and Source Provenance

**Dynamic Overkill** is maintained by **dusk-works** and distributed under **GPL-3.0-only** (see [LICENSE](LICENSE)).

## Derivative Work Notice

Dynamic Overkill is a heavily modified derivative of:

1. **[Overkill VI](https://github.com/WinterMeat/OverkillVI)** (v1.3.0 & selective v2.0.0-pengvin.1 modules, GPL-3.0-only) by **WinterMeat**
2. **[Brutal Overkill](https://github.com/gw1337x/pengvin-brutal-overkill)** (v1.1.2, GPL-3.0-only) by **gw1337x**

### Modifications by dusk-works (2026-12-30, v1.1.1)
- Removed human pet-owner invincibility so civilian NPCs are never accidentally made invincible during firefights; refined optional `Protect peaceful pets` (now Off by default) to shield only peaceful ambient dogs/cats and send them fleeing safely if startled, while leaving mission/scripted/K9/guard dogs and wildlife untouched.
- Added 4 live PengVIn controls (`56` total): `Fire runner chance (%)`, `Crash trauma strength`, `Muzzle awareness`, and `Hand/foot loss bleed-out`.

### Modifications by dusk-works (2026-12-30, v1.1.0)
- **Selective Overkill 2.0 integration (human-only, zero animal gore):**
  - `port/gore_life.hpp`: Extended `core_blood` loose gore PTFX persistence (up to `600 s`) with proportional fade-curve key shifting and exclusion of `head_skull` to prevent end-of-life collision float/sink artifacts.
  - `port/cut_push.hpp`: World-space directional limb impulse, lift, and tumble spin from attack vectors, vehicle velocity, and triangulated 3D blast centers.
  - `port/wounds.hpp`: Single-pass integration of the 7 verified human-only anatomical `vfxbloodinfo` wound packs inside `scan()`, strictly guarded against unarmed fists, blunt KOs, `10 HP` unconscious KOs, and protected pets/owners.
  - `port/mortal_hits.hpp` & `mortal_hook`: Engine-level non-vital killing-blow interception (`0x026D3470`) adapted with a tight `120 ms` pellet-spread grace window, expanded vital upper-chest/neck coverage (`SKEL_Head`, `SKEL_Neck_1/2`, `SKEL_Spine2/3`), and guards for fists, blunt weapons, burns, and protected NPCs.
  - `port/impact_rules.hpp` & `port/vehicle_impacts.hpp`: Human-only 20 Hz Delta-V cabin crash and world/fall trauma (NPCs on by default, player opt-in) plus bailout momentum preservation with despawn-safe vehicle existence checks.
- **New Dynamic Overkill systems (`v1.1.0`):**
  - 4-shell radial + blast-facing directional explosion engine (point-blank / inner / mid / outer shells with grenade vs. heavy-blast profiles and 3D limb-distance sorting).
  - One-click PengVIn preset selector (`Custom`, `Subtle`, `Grounded Realism`, `Heavy Action`, `Extreme`) with live slider syncing and async-echo protection.
  - Pet-owner bonding (`2.2 m` bond extending to `25 m` while non-hostile) so panicked owners fleeing gunfire are not accidentally killed, and `85%` fire runner probability with jolt-free follow-up flee retry.
  - Expanded live PengVIn configuration to **52 settings** (`port/overkill_pengvin.cpp`) and Linux ABI v1 helpers (`port/overkill_linux.hpp`).

### Modifications by dusk-works (2026-12-30, v1.0.0)
- `port/overkill_core.hpp`:
  - Unified living + post-mortem caliber round-count ballistic dismemberment model with adjacent-segment spillover, organic per-ped variance, and minimum chain-hit guards.
  - Standing non-vital extremity damage balancing, walking-wounded leg limping & sprinter trips, and muzzle-awareness terror reactions on conscious downed NPCs.
  - Blood & trauma overhaul: directional exit splatter, crawling arterial drag trails, active stump bleeding VFX, verified trauma damage packs, and 4-stage growing bleed-out pools.
  - 4-stage anatomical suffering audio overhaul (chest/gut/limb-aware), motion-energy-matched degradation, downed breath-cutoff on follow-up torso hits, pain facial moods, and 30 s conscious writhing HP pacing.
  - Fire & Molotov overhaul: panic runners, 2-beat slump-to-suffocation progression, jolt-free burnout pacing, and crowd animation de-synchronization.
  - Vehicle weight-class wheel-crush model (under 35 mph) and 5-tier impact injury permutations.
  - Honor-safe non-lethal fistfight & blunt KO protection (prevents unarmed/blunt KOs from triggering arterial bleed-out or murder honor penalties).
  - Optional peaceful ambient pet and non-hostile owner protection (`model_hash64` detection, invincibility, fireproof, no-ragdoll; leaves hostile predators, K9s, and mission animals normal; zero animal gore).
  - Configurable ambient corpse retention (`12` corpses / `180 s` / `110 m` default), Kill Cam while driving toggle, and defensive `dt`/teleport guards.
- `port/overkill_pengvin.cpp`, `src/lib.rs`, `overkill.ini`, `mod.toml`, `Cargo.toml`, `README.md`, `TUNING.md`, and `CREDITS.md`: standalone identity, defaults, and documentation.

Please report issues with Dynamic Overkill to **dusk-works**, not to WinterMeat or gw1337x.

---

## Upstream Sources & Acknowledgments

### Brutal Overkill (gw1337x, 2026-12-21, GPL-3.0-only)
- Pistol-whip and bare-fist detection, blunt and blade dismemberment switches, seamless kill slow-motion, melee hit-stop, progressive melee facial injuries, and PengVIn live host settings integration.

### Overkill VI (WinterMeat, v1.3.0 & v2.0.0-pengvin.1, GPL-3.0-only)

| Resource | Author / project | How it was used | License / notice |
| --- | --- | --- | --- |
| Overkill VI 2.0.0 modules (`gore_life.hpp`, `cut_push.hpp`, `wounds.hpp`, `mortal_hits.hpp`, `impact_rules.hpp`, `vehicle_impacts.hpp`, `overkill_linux.hpp`) | WinterMeat | Selectively ported and adapted for Dynamic Overkill v1.1.0 (human combat/trauma only; animal dismemberment and player dismemberment excluded). | GPL-3.0-only. |
| [BBC chainsaw native dismemberment integration](https://github.com/fxceless/bbc-mods/blob/7bd9aadd38333dccaf5fc6fa9d39ff86602fc47a/mods/chainsaw/src/rva.rs#L1911) | fxceless and bbc-mods contributors | Research reference for CDismembermentMgr, the request layout, the force flag, limb bits and CPed pool handles. The C++ code was written independently, and its signatures and layout were checked against the local executable. | GPL-3.0. This project is GPL-3.0-only and ships its complete source. The reference repository is not bundled. |
| WinterMeat's fork of QuicksilverVI (formerly released as Quicksilver World Controls) | WinterMeat (fork of [QuicksilverVI](https://github.com/ApolloVulpez/QuicksilverVI) by ApolloVulpez) | Source of the verified dismemberment request, ped-pool and entity-handle code (title build 1.0.2.1 offsets and signatures), and of the limp-ragdoll request used for bleeding out. Quicksilver World Controls 0.3.0 to 0.4.1 bundled Overkill's core. | GPL-3.0-only. |
| [VISE](https://github.com/letilav0/VISE) | letilav0 and contributors | Native invoker, plugin lifecycle, logging, and SDK headers in `port/include/`. | MIT. Full notice in `LICENSES/VISE-MIT.txt`. Runtime is installed separately. |
| [Kerosene](https://github.com/ACDevkit/Kerosene) | ACDevkit and the Kerosene contributors | Settings addon ABI reference (`kerosene_abi.h`); nothing of Kerosene is bundled. | MIT. Installed separately. |
| [ViceHook](https://github.com/0x000NULL/vicehook) | 0x000NULL and contributors | Optional Windows runtime compatibility reference; nothing of ViceHook is bundled or linked. | MIT. Installed separately. |

### Native Gore Switches
The three switches in the game's own dismemberment code (gunshot dismemberment chance, full limbs from gunshots, cuts long after death) were originally discovered by **Ridz** in **GoreVI**. Overkill writes them anew against the game's code; no GoreVI code is used.

All title assets and trademarks belong to their respective owners. This repository contains only the mod's source code, MIT SDK headers, build script, and documentation. It does not distribute game executables or any extracted game data.
