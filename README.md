# Dynamic Overkill

A gore, ballistics, injury, audio, fire, and combat aftermath overhaul for PengVIn where every fight plays out differently — driven by weapon caliber, body armor, blast cover and distance, tire-exact vehicle physics, and where each shot actually lands. Tune all 61 settings live from the in-game mod menu (39 core controls up top, 22 fine-tuning options under `[Advanced]`).

Dynamic Overkill is a standalone fork of Overkill VI and Brutal Overkill built around one principle: no two hits should feel canned. Guns don't all hit the same, armored guards soak pistol fire until their vest shreds, grenades respect solid cover, a 20 mph bumper tap isn't a highway wreck, and wounded people don't just drop silent on the spot.

---

## How It Compares at a Glance

| Area | Vanilla | Stock Overkill | Dynamic Overkill (`v1.3.1`) |
| :--- | :--- | :--- | :--- |
| **Gunfire & armor** | Rare / scripted | Single-hit health % cutoff | Multi-shot caliber wear, stock-coupled vests & helmet saves, compound-fracture mangled limbs, HeadBlast skull bursts, multi-limb shotgun cones, and corpse parity |
| **Combat maiming** | Basic stumble | Limp / knockdown | Forced weapon drops (left or right arm), aim/fire-rate ruin, directional flinches, leg buckles, mangled-leg give-way, and hat/helmet knockoff |
| **Explosions** | Ragdoll / intact | Fixed radius full-body burst | 4 distance zones with line-of-sight cover attenuation, charred/scorched wounds, and instant collapse on hip-thigh or multi-limb blast loss |
| **Vehicles & falls** | Standard ragdoll | High-speed / crash damage | Tire-exact weight-class wheel crushes (player & AI traffic), wall-pinning, ped-to-ped ragdoll bowling, road-scrape, limb-first high falls, and rotor/propeller trauma |
| **Bleed-outs & audio** | Quick death / casual barks | Basic writhing / vanilla audio | Conscious crawling bleed-outs on non-vital kills, 4-stage movement- & wound-reactive agony audio, torso-shot breath-cutoff, and muzzle-aim terror |
| **Blood & aftermath** | Basic decals / brief pieces | Static pools / loose gore | 7-zone wounds, wound-anchored 4-stage growing pools, surf-zone water guard, crawling trails, persistent loose gore (`0–600 s`), and 12 retained bodies |
| **Fire & Molotovs** | Short ~3–5 s burn & drop | Vanilla fire | Extended staggered panic fire runners (`75%`) with wave-shallows extinguish, charred wounds, and 2-beat limp collapse → suffocation |
| **Melee & KOs** | Kicks only on corpses | Blunt hits can pop heads | Downward machete chops (2-hit corpse decap), knife ground-stabs, settled-ragdoll bat head pools, optional blunt fractures, and honor-safe KOs |
| **Customization** | None | INI / basic toggles | One-click presets (Grounded Realism default) + 61 live PengVIn sliders & toggles split into core + `[Advanced]` |
| **Story & pet safety** | None | Story / companions | Partner, group & story protection + optional peaceful-pet shield (`Off` by default) |

---

## What You'll Notice in Play

### Guns, Tactical Body Armor, Mangled Limbs & Combat Maiming
- **True caliber behavior & crisp lethality:** At Grounded Realism (`1.0×`), 9mm pistols and SMGs wear limbs down over several hits and only take hands or feet (never heads or thighs). Intermediate and battle rifles chew through arms and legs over sustained bursts, shattering limbs into compound-fracture mangled states before severing them. Shotguns, snipers, and `.50 cal` rifles sever decisively — with HeadBlast skull bursts on heavy headshots and individual shotgun pellet decals. Cranking Gunfire sensitivity into Heavy Action (`1.40+`) unlocks 9mm/SMG forearm and calf severs, and Extreme (`2.00+`) unlocks full arcade dismemberment and skull bursts on every caliber.
- **Stock-coupled tactical body armor & helmet saves:** Reads the title's live 6-zone NPC armor pool directly. While a vest holds, pistol, SMG, and buckshot chest hits trigger vest-impact flinches with suppressed chest blood until rifle/sniper rounds punch through or sustained hits shred the vest. Low-caliber headshots on helmeted guards pop helmets flying off (`KNOCK_OFF_PED_PROP`) with a stagger instead of instant skull bursts, while direct face shots and heavy rifles still kill decisively.
- **Functional combat maiming & mangled-leg give-way:** Shooting an armed enemy in the hand or forearm (including left-arm hits on two-handed rifles) knocks their weapon loose and progressively ruins their accuracy and fire rate; leg shots cause directional flinches, persistent limping (`0.65×` move rate), and knee-buckle staggers. If a standing NPC suffers a mangled leg, trying to put weight on it causes the leg to buckle and collapse beneath them.
- **Close-range multi-limb shotgun blasts & zero phantom kills:** A close 12-gauge blast can catch both aligned or crossed legs (or arms) in a single spread cone, or carry damage from a blown-off hand or foot straight up into the forearm or calf. Standing-ped dismemberment defers cleanly across engine ticks so maimed targets reliably enter writhing bleed-out instead of dropping dead with a phantom white hitmarker.
- **Per-person toughness, corpse parity & outfit fallback:** Every NPC has slight natural durability variation (`±25%`), and corpses respond to gunfire under the exact same caliber rules (including full limb-shaft targeting and per-shot blood wounds). If long pants, sleeves, or dresses block a mid-limb split, the mod cleanly tries the upper limb or extremity instead of silently failing.

### 4-Zone Distance-Graded Explosions, Cover LOS & Charred Wounds
- **No binary "bare torso" cutoff:** Every explosion locates the exact 3D blast center, checks line-of-sight cover (solid walls and vehicles attenuate blast gore), ranks each victim's limbs by which side faced the charge, and grades injuries across four distance zones — all styled with scorched/charred dismemberment visuals:
  1. **Point-blank:** Standing right on the charge tears multiple limbs or the whole body apart.
  2. **Inner blast:** Severs 1–3 blast-facing limbs at varying depths (hip-level thigh or multi-limb blast losses collapse immediately as natural ragdolls; single foot/calf/arm losses drop into screaming bleed-out).
  3. **Mid shrapnel:** Compound fractures and occasional lost hands, feet, forearms, or calves facing the blast alongside intact shrapnel-wounded survivors.
  4. **Outer wave:** Knockdown, blast scorches, and body wounds without dismemberment (distant shrapnel severs unlock on Extreme).

### Tire-Exact Vehicle Crushes, Wall-Pinning, Ragdoll Bowling, Falls & Aircraft Blades
- **Tire-exact weight-class wheel crushes (`< 35 mph`, player & AI traffic):** Measures actual tire-to-limb contact across all 6 wheel bones instead of random limb picks — and works under passing AI traffic too. Motorbikes and bicycles never slow-crush limbs, while cars, SUVs, vans, buses, and semis crush progressively harder up to `2×` across both living pinned targets and corpses on the road.
- **Wall-pinning crushes & ped-to-ped ragdoll bowling:** Pinning a ped or corpse between a bumper and a solid wall triggers clean crush trauma even at `9–30 mph`. High-speed launched ragdolls (`>= 7.5 m/s`) physically bowl over standing bystanders with velocity transfer, prop knockoff, and impact damage.
- **Varied high-speed crashes, road-scrape & cabin trauma:** Medium-, high-, and highway-speed impacts (including fast motorcycles) roll speed-weighted combinations of compound fractures and severed limbs. High-speed asphalt slides apply road-rash decals and prop knockoff; hard cabin crashes apply on-ped facial/blood trauma and fatal upper-body arm fractures without floating exterior puddles.
- **Limb-first high-fall ground splats:** High falls (`>= 11 m/s`) favor compound leg fractures and multi-limb leg/arm severs with silent floor pooling, reserving HeadBlast as a rare outcome on extreme (`>= 22 m/s`) drops.
- **Helicopter rotor & plane propeller trauma:** Running aircraft rotors and propellers shred limbs cleanly on contact (parked/off engines stay harmless).

### Crawling Bleed-Outs, Anatomical Agony Audio & Muzzle Terror
- **Zero-sponge non-vital bleed-out:** Fatal hits to legs, arms, or the lower gut are caught at the engine level so victims collapse into a 30-second conscious crawling bleed-out instead of dying instantly — while head, neck, and upper-chest shots still kill crisply on the spot.
- **4-stage anatomical suffering audio:** Dying chatter and out-of-place street barks are muted and replaced with a 4-stage agony progression (initial shock → writhing agony → fading gasps → final death cry that finishes naturally instead of cutting off mid-breath, paired with pain and terror facial expressions):
  - **Movement-matched:** Loud screaming while thrashing on the ground automatically softens into weak gasps once their body goes still.
  - **Wound-specific Stage 3:** Chest and neck wounds choke and rasp with fluid in the lungs; gut wounds gasp for air; limb-only wounds fade into quiet moans and whispers.
  - **Gunshot breath-cutoff & muzzle-aim terror:** Shooting a screaming downed NPC in the torso knocks the wind right out of their scream; pointing a firearm closely at a conscious wounded NPC triggers a panicked terror reaction.

### Panic Fire Runners & 2-Beat Suffocation Burnout
- **Molotovs burn, never detonate heads:** Fire bombs ignite cleanly without triggering explosive dismemberment, and bullets or cars still kill burning NPCs normally.
- **Extended staggered panic fire runners (`75%` default):** Extends the title's brief stock burn into staggered panic sprints (snapping crowds out of frozen ambient poses so they never drop in unison), extinguishes burning NPCs who reach wave shallows without false rain-puddle triggers, and finishes with a 2-beat burnout — first slumping limp as full-lung screaming stops, then breathing seared-airway suffocation gasps before death.

### Blades, Downed/Corpse Melee, Bats & Honor-Safe Fistfights
- **Real downward chops, ground-stabs & blunt blows:** Instead of forcing you to kick downed enemies or corpses, machetes and cleavers perform real downward chops (1-chop thin limbs, 2-chop thick thighs/upper arms with a mangle on chop 1, and 2-hit corpse head decapitation), knives perform downward ground-stabs (3-hack hands/feet), and heavy blunt tools deliver downward blows with optional compound fractures.
- **Heavy blunt kills vs. clean fistfight & pistol-whip KOs:** Punches, pistol-whips, and bats won't blow heads off unless you opt into blunt dismemberment. Non-lethal fistfight and pistol-whip knockouts stay clean — no big blood puddles and no psycho/murder honor penalty — while a heavy bat, hammer, or crowbar head knockout or lethal blow waits until the ragdoll completely settles on the floor before pooling blood beneath the head.
- **Fistfight feel:** Progressive facial bruising as a brawl goes on, plus crisp impact hit-stop on strong blows.

### Wound-Anchored Blood Pools, Surf Guard & Kill Slow-Mo
- **Wound-anchored 4-stage growing pools & surf-zone water guard:** Settled gunshot and blade victims expand blood pools directly under the actual wounded limb or torso over 24 seconds, while a live water-height check prevents static floor blood decals from sticking underwater or in wave-washed beach surf.
- **7-zone body wounds & persistent aftermath:** Wounds appear on the exact body zone hit alongside road rash, blade cuts, blast scorches, and blood soak — strictly skipping punches and non-lethal KOs. Detached gore pieces stay on the ground for 3 minutes by default (up to 10 minutes), alongside up to 12 nearby bodies (`180 s`, auto-releasing beyond `110 m`).
- **Mod kill slow-mo & optional camera pan:** Runs independently of the title's built-in Cinematic Kill Shot Frequency setting (and yields automatically whenever the title's own slow-mo is active). Kill slow-mo adds brief slow-motion on qualifying kills while keeping full player control, and Kill slow-mo camera pan (off by default) optionally detaches and pans the camera over to the victim (with its own driving-safe toggle).

---

## Make It Yours (Presets & 61 Live Settings)

Every setting lives in `Pause → Settings → PengVIn → Mods → Dynamic Overkill` and updates immediately in game — no restart, no INI editing (custom `.ini` overrides are also preserved across updates in PengVIn's mod data folder). Everyday controls sit at the top, and 22 fine-tuning / diagnostic knobs live in one `[Advanced]` section at the bottom.

| Preset | What it feels like |
| :--- | :--- |
| **Subtle** | Restrained dismemberment, milder crash trauma, and lighter blood. |
| **Grounded Realism** *(default)* | The primary Vanilla+ realism balance the mod was built and extensively playtested around. |
| **Heavy Action** | Action-movie dismemberment (unlocks 9mm/SMG forearm & calf severs, blunt compound fractures, harder crashes), heavier blood, and longer aftermath. |
| **Extreme** | Maximum arcade carnage — unlocks full limb & HeadBlast skull bursts on every caliber including 9mm pistols/SMGs, distant blast shrapnel, and 24-corpse battlefields. |

> Grounded Realism is the recommended, thoroughly playtested baseline. See [TUNING.md](TUNING.md) for the full guide to all 61 settings.

### Story & Pet Safety
- **Story-safe by default:** Your partner, group companions, and story characters are automatically protected from mod dismemberment and bleed-outs.
- **Optional peaceful pet protection (`Off` by default):** Enabling `[Safety] Protect peaceful pets` makes ambient pet dogs and cats invincible, fireproof, blast-ragdoll-proof, blood-free, and immune to your car's collision (while sending startled pets fleeing safely instead of biting). Guard dogs, police K9s, wild predators, mission animals, and all humans stay completely normal.

---

## Choosing Between Gore Mods

Dynamic Overkill, Overkill VI, Brutal Overkill, and Enhanced Gore all handle dismemberment — enable only one at a time:

- **Overkill VI (WinterMeat):** The original foundation — classic single-hit weapon thresholds, optional player and animal gore, and fly-in kill cams.
- **Brutal Overkill (gw1337x):** Staged locational trauma with a lighter, focused setting footprint, optional player gore, and rapid upstream iteration.
- **Enhanced Gore:** Custom 3D torso-dent and intestine meshes with its own hotkey menu.
- **Dynamic Overkill (dusk-works):** Built around systemic variation, stock-coupled armor and ballistics, tire-exact vehicle and fall physics, downed/corpse chops and stabs, 4-stage movement- and wound-reactive agony audio, panic fire runners with 2-beat suffocation burnout, wound-anchored surf-safe blood pools, one-click presets + 61 organized live PengVIn controls, and strictly human-only combat (no animal gore).

---

## Installation (PengVIn on Linux)

> Disable Overkill VI, Brutal Overkill, and Enhanced Gore before enabling Dynamic Overkill.

### Option 1 — Install inside PengVIn (recommended)
1. Open PengVIn → Mods → Browse and search for Dynamic Overkill (or add `https://github.com/dusk-works/dynamic-overkill` under Sources).
2. Install and enable Dynamic Overkill (needs `g++` 12+ to build from source).

### Option 2 — Prebuilt release zip (no compiler needed)
1. Download `dynamic-overkill-v1.3.1-linux-x86_64.zip` from the [Releases](https://github.com/dusk-works/dynamic-overkill/releases) page.
2. Extract the `dynamic-overkill/` folder into your PengVIn mods folder (`~/.local/share/PengVIn/mods/dynamic-overkill/`).
3. Enable Dynamic Overkill in PengVIn → Mods, launch the title, and open `Pause → Settings → PengVIn → Mods → Dynamic Overkill`.

### Requirements
- Title build `1.0.2.1`
- PengVIn `0.3.x` (Linux `x86_64`)

---

## Development & Scope

Dynamic Overkill is actively maintained, with every release playtested before shipping.

Scope is strictly human combat and trauma. Animal gore and animal dismemberment features will not be ported or added.

---

## Credits & License

Dynamic Overkill is licensed under `GPL-3.0-only` — see [LICENSE](LICENSE) and [CREDITS.md](CREDITS.md).

- Based on [Overkill VI](https://github.com/WinterMeat/OverkillVI) (v1.3.0 and selected v2.0.0-pengvin.1 modules, GPL-3.0-only) by WinterMeat
- Built on [Brutal Overkill](https://github.com/gw1337x/pengvin-brutal-overkill) (v1.1.2, GPL-3.0-only) by gw1337x, with ground-strike table swap pattern adapted from [Brutal Combat](https://github.com/gw1337x/pengvin-brutal-combat) (MIT) by gw1337x
- See [CREDITS.md](CREDITS.md) for full upstream attribution (VISE, QuicksilverVI, bbc-mods, GoreVI, Kerosene, ViceHook).
