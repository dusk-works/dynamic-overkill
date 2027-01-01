# Credits and Source Provenance

**Dynamic Overkill** is maintained by **dusk-works** and distributed under **GPL-3.0-only** (see [LICENSE](LICENSE)).

## Derivative Work Notice

Dynamic Overkill is a heavily modified derivative of:

1. **[Overkill VI](https://github.com/WinterMeat/OverkillVI)** (v1.3.0 & selective v2.0.0-pengvin.1 modules, GPL-3.0-only) by **WinterMeat**
2. **[Brutal Overkill](https://github.com/gw1337x/pengvin-brutal-overkill)** (v1.1.2, GPL-3.0-only) by **gw1337x**

### Modifications by dusk-works (2027-01-01, v1.3.1)
- **Catalog review safety & reliability fixes (`port/overkill_core.hpp`, `port/mortal_hits.hpp`, `port/vehicle_impacts.hpp`, `overkill.ini`):**
  - Replaced off-thread `weapon_type()` calls inside `mortal_hook::on_hit()` / `boost_bullet_damage()` / `vital()` / `is_hand_or_foot_bone()` with a pure read-only `weapon_type_readonly()` lookup over `kWeapons` (zero off-thread map mutation or native calls).
  - Hardened `ground_stab` table swaps to re-resolve without permanent caching, verify both map key and `*(ptr + kNameOff) == hash`, restore before verifying `tkind == kKindStomp` on every target slot, and write via `os::safe_write` with rollback on failure.
  - Restored the 120 ms shotgun pellet grace window in `mortal::weigh()` before applying the downed finishing-shot rule.
  - Coalesced and masked deferred `PendingCut` entries against follow-up hits, reset `limb_dmg`/`chain_hits` on deferred cut success, guarded `pre_cut_hp` restoration against already-bleeding amputees, and cleared `g_pending_cuts` on mod disable.
  - Gated all melee sever and blunt compound-fracture paths on `g_cfg.melee_gore > 0.001f`, gated helmet saves on head-zone armour (`_GET_PED_ARMOUR_ON_BODY_PART(h, 0)`), guarded fire extinguishment `std::clamp` low bounds + mid-burn `burn_seconds = 0` cleanup, gated highway road-scrape on player crash opt-in, fixed `aircraft_blade_hit()` fallback when no rotor bones exist, normalized trailing `GET_ENTITY_VELOCITY` args, and neutralized inherited publisher strings in `overkill.ini` and legacy menu labels.

### Modifications by dusk-works (2027-01-01, v1.3.0)
- **Tactical body armor & helmet ballistics (`port/mortal_hits.hpp`, `port/overkill_core.hpp`):**
  - Coupled damage handling directly to the title's live 6-zone NPC armor system (`PED::_GET_PED_TOTAL_ARMOUR`), suppressing chest blood/splatter and extra chest damage while vests hold (for non-full-power/non-sniper rounds), adding vest-absorption flinches, and popping helmets off (`KNOCK_OFF_PED_PROP`) on low-caliber headshots to block skull bursts while keeping direct face kills lethal.
- **Tire-exact wheel crushes, AI traffic corpse crushes, wall-pinning, ragdoll bowling, high falls & aircraft blades (`port/vehicle_impacts.hpp`, `port/overkill_core.hpp`):**
  - Replaced random wheel-crush limb selection with 6-wheel-bone proximity (`closest_wheel_limb()`), enabled AI traffic corpse crushing (`GET_CLOSEST_VEHICLE`), and added wall-pinning crush detection (`is_wall_pinned()`).
  - Added ped-to-ped ragdoll bowling (`>= 7.5 m/s` flying bodies knocking down bystanders), highway road-scrape trauma, limb-first high-fall ground splats (favoring leg/arm fractures & severs with rare `HeadBlast` on extreme drops), running helicopter rotor / plane propeller trauma (`aircraft_blade_hit()`), and explosion line-of-sight cover attenuation (`HAS_ENTITY_CLEAR_LOS_TO_COORD`).
- **Combat maiming, mangled-leg give-way & zero phantom kills (`port/overkill_core.hpp`):**
  - Added weight-bearing leg give-way (`leg_unstable`) so standing peds with mangled legs buckle and collapse when trying to walk, two-handed left-arm weapon disarms (`WEAPON::_IS_WEAPON_TWO_HANDED`), directional flinches (`PED::_TRIGGER_PED_FLINCH_AT_COORD`), and limp speed override (`0.65×` restored on expiry).
  - Eliminated standing-ped phantom kills by unconditionally deferring `game::submit()` across ticks (`PendingCut`) when transitioning standing peds (`hp > 49`) into dying bleed-out.
- **Blood, fire & melee polish (`port/overkill_core.hpp`, `port/vehicle_impacts.hpp`):**
  - Anchored floor blood pools to the actual wound bone, added a `WATER::GET_WATER_HEIGHT` surf-zone guard so static blood pools never spawn underwater or in beach waves, removed off-center floor pools on seated cabin crashes, and deferred heavy blunt head blood pools until ragdolls fully settle (excluding pistol-whips/rifle-butts).
  - Polished corpse melee with 8 limb-shaft segments, 2-hit machete corpse decapitation, 2-chop thigh/upper-arm mangle → sever progression, optional `[Gore] Blunt compound fractures` toggle (Off in Subtle/Grounded Realism, On in Heavy Action/Extreme), and tightened downward swing reach.
  - Refined fire runners (`75%` default) with water-biased flee anchors, wave-shallows extinguishment (`GET_ENTITY_SUBMERGED_LEVEL`), and `burn_was_running`-gated stuck collapse.
- **Preset scaling & reorganized menu (`port/overkill_pengvin.cpp`, `port/overkill_core.hpp`):**
  - Reorganized the 61 live PengVIn controls into 39 everyday settings + 22 `[Advanced]` fine-tuning options, dropped redundant `vehicle_crush_dismember`, unified `Kill slow-mo` naming, added `crash_impact_strength` and `blunt_mangles` to presets, and scaled firearm caliber tables in *Heavy Action* (`1.40+`) and *Extreme* (`2.00+`) so 9mm/SMGs unlock full arcade dismemberment on *Extreme*.

### Modifications by dusk-works (2026-12-31, v1.2.0)
- **Compound-fracture mangled limbs & outfit fallbacks (`port/overkill_core.hpp`):**
  - Added staged compound-fracture / mangled limb trauma before full severing across sustained gunfire, wheel crushes, medium/high-speed vehicle hits, mid-shell blasts, and repeated corpse blunt strikes, paired with bi-directional outfit fallbacks (mid-limb → upper-limb → extremity) and per-ped blocked-limb tracking.
- **Head explosion (`HeadBlast`) & charred blast/fire wounds (`port/overkill_core.hpp`):**
  - Added native skull-burst `HeadBlast` promotion for shotguns, heavy rifles, snipers, magnums, blasts, and high-speed impacts (with automatic fallback to clean decapitation if an outfit rejects it; blades stay clean cuts).
  - Applied native scorched/charred dismemberment visuals on explosions and burning victims, and made hip-level thigh amputations and multi-limb blast trauma immediately fatal so victims collapse naturally instead of writhing on a missing thigh.
- **Functional combat maiming (`port/overkill_core.hpp`):**
  - Added live tactical maiming on human combat hits: right/dominant hand and forearm hits force weapon drops (`MAKE_PED_DROP_WEAPON`) and progressively degrade accuracy and fire rate; leg hits apply persistent limps and knee-buckle staggers; head/blast/vehicle impacts knock off hats, glasses, and helmets (`KNOCK_OFF_PED_PROP`).
- **Downed & corpse melee chops, ground-stabs & blunt blows (`port/overkill_core.hpp`):**
  - Integrated runtime ground-strike table swapping (adapted from MIT-licensed *Brutal Combat*'s `GroundStabTable` pattern by **gw1337x**, with signature verification, cooperative move-kind checking, and exact byte-ownership restoration) so machetes/cleavers perform real downward chops, knives perform ground-stabs, and one-handed blunt tools perform downward blows instead of kicking.
  - Added continuous downward hand-contact detection for corpse melee chops and ground decapitations (strictly requiring the weapon hand to plunge downward onto the corpse bone so mid-air swings never falsely hit nearby bodies).
- **Unified living + corpse vehicle crush & flying ragdoll wall/pole impacts (`port/vehicle_impacts.hpp`, `port/overkill_core.hpp`):**
  - Extended wheel-crush detection to dead bodies touching the player's vehicle, grounded living slow-crush pinning rules, and fixed flying ragdoll Delta-V tracking for both living and dead car/blast-launched bodies slamming into walls, poles, and pavement.
- **Engine-level center-mass lethality, bullet wounds & quality-of-life fixes (`port/mortal_hits.hpp`, `port/wounds.hpp`, `port/overkill_core.hpp`):**
  - Moved realistic center-mass and upper-arm bullet damage floors directly inside `mortal_hook::on_hit` so lethal shots preserve 100% native kill hitmarkers, honor updates, and audio while keeping hand/foot shots non-lethal on downed victims; tightened rifle gunfight bursts and corpse limb-shaft ray matching.
  - Upgraded per-shot gunshot wounds across living targets and corpses with caliber-scaled intensity, alternating torso zones, individual shotgun pellet decals (`DISABLE_COMPOSITE_SHOTGUN_DECALS`), and outer-surface bleeding entry wound VFX.
  - Captured exact engine weapon hashes inside `mortal_hook::on_hit` so kicks while holding a machete never trigger blade cuts; smoothed fire-runner suffocation transitions so burning screams finish naturally without mid-syllable cutoffs; hardened optional peaceful pet protection for both dogs and cats with full ragdoll/collision locks and blood-decal cleanup.
  - Expanded live PengVIn configuration to **61 settings** (`port/overkill_pengvin.cpp`).

### Modifications by dusk-works (2026-12-31, v1.1.2)
- Added PengVIn catalog compliance updates (`rust-toolchain.toml`, locked release builds, `enabled = false` default, plain-English documentation) and refined `hit_source` guards so unarmed shoves and grapples never inherit a held firearm.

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

### Brutal Overkill & Brutal Combat (gw1337x, GPL-3.0-only & MIT)
- **Brutal Overkill** (GPL-3.0-only): Initial PengVIn port, pistol-whip and bare-fist detection, blunt and blade dismemberment switches, seamless kill slow-motion, melee hit-stop, progressive melee facial injuries, live host settings integration, and design inspiration for staged compound fractures, `HeadBlast`, charred gore, and functional combat maiming.
- **Brutal Combat** (MIT): Runtime `GroundStabTable` swap pattern (`CMeleeAction` stomp-to-strike table mapping and cooperative byte-ownership restore) enabling authentic downward machete chops, knife ground-stabs, and one-handed blunt blows on downed and dead peds.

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
