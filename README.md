# Dynamic Overkill

**A gore, injury, audio, fire, and combat aftermath overhaul for PengVIn where every fight plays out differently** — driven by weapon caliber, blast distance, vehicle weight and speed, and where each shot actually lands. Tune all 61 settings live from the in-game mod menu.

Dynamic Overkill is a standalone fork of Overkill VI and Brutal Overkill built around one principle: **no two hits should feel canned**. Guns don't all hit the same, grenades don't vaporize everyone inside a magic circle, a 20 mph bumper tap isn't a highway wreck, and wounded people don't just drop silent on the spot.

---

## How It Compares at a Glance

| Area | Vanilla | Stock Overkill | **Dynamic Overkill (`v1.2.0`)** |
| :--- | :--- | :--- | :--- |
| **Gunfire & calibers** | Rare / scripted | Single-hit health % cutoff | **Multi-shot caliber wear**, **staged compound-fracture mangled limbs**, **HeadBlast** skull bursts, realistic center-mass lethality, close-range **multi-limb shotgun blasts**, per-shot surface wounds & individual pellet decals, and living + corpse parity |
| **Combat maiming** | Basic stumble | Limp / knockdown | **Forced weapon drops** on hand/arm hits, **progressive aim & fire-rate ruin**, **leg buckles & persistent limps**, and **hat/glasses knockoff** on head and blast hits |
| **Explosions** | Ragdoll / intact | Fixed radius full-body burst | **4 distance zones** — point-blank burst, inner blast-facing limb loss, mid shrapnel & fractures, and outer knockdown — with **charred/scorched limb effects** and natural instant collapse on hip-thigh or multi-limb blast loss |
| **Vehicles & crashes** | Standard ragdoll | High-speed / crash damage | **5 speed tiers**, **vehicle weight-class wheel crushes** on both living & dead bodies, **flying ragdoll wall/pole slam trauma**, varied crash limb combinations, bailout speed, and cabin/ejection trauma |
| **Wounded bleed-outs** | Quick death / silent pass-out | Basic writhing / short hold | **Conscious crawling bleed-out** on fatal leg/arm/gut shots (crisp instant head/neck/upper-chest kills with full native hitmarkers & honor), **limping & tripped sprinters**, and **muzzle-aim terror** |
| **Agony audio & faces** | Casual street lines mixed in | Vanilla audio | **4-stage suffering audio** matched to movement (loud thrashing → soft gasps) and wound zone (chest choking, gut gasps, quiet limb moans), **torso-shot breath-cutoff**, and pain/terror expressions |
| **Blood, wounds & gore** | Basic decals / brief pieces | Static pools / loose gore | **7-zone body wounds**, surface-offset entry wound VFX, **4-stage expanding bleed-out pools**, directional exit splatter, crawling drag trails, bleeding stumps, and **persistent loose gore (`0–600 s`) + 12 retained bodies** |
| **Fire & Molotovs** | Drop in place & flail | Vanilla fire | **Staggered panic fire runners (`85%`)**, **charred wounds on burning victims**, no Molotov head explosions, and smooth **2-beat limp collapse → suffocation** burnout |
| **Blades, bats & fists** | Kicks only on corpses; non-lethal KOs | Blunt hits & pistol-whips can pop heads | **Real downward machete chops, knife ground-stabs & blunt blows on downed peds and corpses**, clean blade cuts, **lethal bat head pools**, **honor-safe KOs**, progressive facial bruising, and hit-stop |
| **Live customization** | None | INI / basic toggles | **One-click presets** (*Grounded Realism* default) + **61 live PengVIn sliders & toggles** (`0–3×`) with no restart |
| **Story & pet safety** | None | Story / companions | Partner, group & story protection + **optional** peaceful-pet shield (`Off` by default: dogs & cats invincible, car pass-through, blood-free, flee safely if startled) |

---

## What You'll Notice in Play

### Guns, Calibers, Mangled Limbs & Combat Maiming
- **True caliber behavior & crisp lethality:** 9mm pistols and SMGs wear limbs down over several hits and only take hands or feet (never heads or thighs). Intermediate and battle rifles chew through arms and legs over sustained bursts, shattering limbs into **compound-fracture mangled states** before severing them. Shotguns, snipers, and `.50 cal` rifles sever decisively — with **HeadBlast** skull bursts on heavy headshots and individual shotgun pellet decals. Center-mass shots drop targets cleanly with native kill hitmarkers and honor, while extremity shots never kill downed enemies via toe/finger grazes.
- **Functional combat maiming:** Shooting an armed enemy in the hand or forearm knocks their weapon loose and progressively ruins their accuracy and fire rate; leg shots cause persistent limping and knee-buckle staggers; head, blast, and vehicle impacts knock off hats, glasses, and helmets.
- **Close-range multi-limb shotgun blasts:** A close 12-gauge blast can catch **both aligned or crossed legs (or arms) in a single spread cone**, or carry damage from a blown-off hand or foot straight up into the forearm or calf.
- **Per-person toughness, corpse parity & outfit fallback:** Every NPC has slight natural durability variation (`±25%`), and corpses respond to gunfire under the exact same caliber rules (including full limb-shaft targeting and per-shot blood wounds). If long pants, sleeves, or dresses block a mid-limb split, the mod cleanly tries the upper limb or extremity instead of silently failing.
- **Directional limb physics:** Severed parts fly and tumble along the shot, blast, or car direction — while blade cuts and slow wheel crushes drop cleanly where cut.

### 4-Zone Distance-Graded Explosions & Charred Wounds
- **No binary "bare torso" cutoff:** Every explosion locates the exact 3D blast center, ranks each victim's limbs by which side faced the charge, and grades injuries across **four distance zones** — all styled with **scorched/charred dismemberment visuals**:
  1. **Point-blank:** Standing right on the charge tears multiple limbs or the whole body apart.
  2. **Inner blast:** Severs 1–3 blast-facing limbs at varying depths (hip-level thigh or multi-limb blast losses collapse immediately as natural ragdolls; single foot/calf/arm losses drop into screaming bleed-out).
  3. **Mid shrapnel:** Compound fractures and occasional lost hands, feet, forearms, or calves facing the blast alongside intact shrapnel-wounded survivors.
  4. **Outer wave:** Knockdown, blast scorches, and body wounds without dismemberment (distant shrapnel severs unlock on Extreme).
- **Separate charge profiles:** Frag grenades and safe-cracking sticky bombs use tighter close-quarters zones than RPGs and exploding cars.

### 5-Tier Vehicle Speed, Weight Classes & Flying Ragdoll Impacts
- **Weight-based slow wheel crushes (`< 35 mph`, living and dead):** Motorbikes and bicycles never slow-crush limbs, while cars, SUVs, vans, buses, and semis crush progressively harder up to `2×` — fracturing limbs first on regular cars and severing on follow-up passes, across both living pinned targets and corpses on the road.
- **Varied high-speed crash permutations (`35–65`, `65–110`, `110+ mph`):** Medium-, high-, and highway-speed impacts (including fast motorcycles) roll speed-weighted combinations of compound fractures and severed limbs across legs, arms, and high-speed head impacts.
- **Flying ragdoll wall/pole slam trauma:** Living or dead bodies launched at speed by a car or blast that slam hard into walls, poles, barriers, or pavement take real impact trauma — road rash, floor blood pools, compound fractures, and high-speed severs (guarded against low-speed ledges and shoves).
- **Bailout momentum, cabin wrecks & ejections:** Bailing out of a moving car preserves your real forward speed instead of stopping on a dime. Hard cabin crashes, windshield ejections, and high-speed falls injure NPCs with road-rash trauma (with an opt-in toggle for the player, kept off by default for mission safety).

### Crawling Bleed-Outs, Anatomical Agony Audio & Muzzle Terror
- **Zero-sponge non-vital bleed-out:** Fatal hits to legs, arms, or the lower gut are caught at the engine level so victims collapse into a **30-second conscious crawling bleed-out** instead of dying instantly — while head, neck, and upper-chest shots still kill crisply on the spot.
- **4-stage anatomical suffering audio:** Dying chatter and out-of-place street barks are muted and replaced with a 4-stage agony progression (initial shock → writhing agony → fading gasps → final death cry that finishes naturally instead of cutting off mid-breath, paired with **pain and terror facial expressions**):
  - **Movement-matched:** Loud screaming while thrashing on the ground automatically softens into weak gasps once their body goes still.
  - **Wound-specific Stage 3:** Chest and neck wounds choke and rasp with fluid in the lungs; gut wounds gasp for air; limb-only wounds fade into quiet moans and whispers.
  - **Gunshot breath-cutoff:** Shooting a screaming downed NPC in the torso knocks the wind right out of their scream into stunned silence or a winded gasp.
- **Muzzle-aim terror:** Pointing a firearm closely at a conscious wounded NPC triggers a panicked terror reaction and facial grimace.
- **Walking wounded & tripped sprinters:** Non-lethal leg shots make standing NPCs visibly limp — and shooting a sprinting target in the leg trips them mid-run.
- **Grounded extremity balance:** 2–4 foot or leg shots drop standing targets into conscious writhing (never leaving them standing on a missing leg or climbing onto a vehicle). Losing a hand or foot leaves them alive and writhing by default (optional fatal bleed-out toggle available).

### Panic Fire Runners & 2-Beat Suffocation Burnout
- **Molotovs burn, never detonate heads:** Fire bombs ignite cleanly without triggering explosive dismemberment, and bullets or cars still kill burning NPCs normally.
- **Staggered panic fire runners (`85%` default):** Ignited crowds snap out of frozen ambient poses, break into frantic sprints at staggered timings so crowds never animate or drop in unison, and collapse through a **2-beat burnout** — first slumping limp as full-lung screaming stops, then breathing seared-airway suffocation gasps before death.

### Blades, Downed/Corpse Melee, Bats & Honor-Safe Fistfights
- **Real downward chops, ground-stabs & blunt blows:** Instead of forcing you to kick downed enemies or corpses, machetes and cleavers perform real downward chops (cleanly severing aimed limbs and enabling ground decapitations), knives perform downward ground-stabs, and one-handed hammers, crowbars, and wrenches deliver downward blunt blows that shatter limbs into compound fractures.
- **Clean blade dismemberment:** Machetes, cleavers, and knives sever arms, hands, and legs cleanly (without comical head explosions on standing swings or phantom cuts from melee kicks), leaving slash lacerations, blood soak, and active bleeding wounds.
- **Heavy blunt kills vs. clean fistfight KOs:** Punches, pistol-whips, and bats won't blow heads off unless you opt into blunt dismemberment. **Non-lethal fistfight and blunt knockouts stay clean** — no blood puddle and no psycho/murder honor penalty — while an actual **lethal** baseball bat, hammer, or crowbar blow drops a pool of blood right beneath the victim's head once they hit the ground.
- **Fistfight feel:** Progressive facial bruising as a brawl goes on, plus crisp impact hit-stop on strong blows.

### Expanding Blood Pools, 7-Zone Wounds & Persistent Aftermath
- **4-stage growing bleed-out pools:** Settled gunshot and blade victims slowly expand blood pools beneath the wound over 24 seconds (full arterial pools for neck, chest, and thigh wounds; smaller pools for forearms and calves), alongside **directional bullet exit splatter**, **crawling blood drag trails**, and **active bleeding stumps**.
- **7-zone body wounds & trauma decals:** Wounds appear on the exact body zone hit (head/neck, left/right chest, arms, legs) alongside road rash, blade cuts, blast scorches, and blood soak — strictly skipping punches and non-lethal KOs.
- **Persistent loose gore & smart corpse retention:** Detached gore pieces (fingers, toes, eyes, brain, bones, muscle, chunks) stay on the ground for 3 minutes by default (up to 10 minutes), alongside up to 12 nearby bodies (`180 s`, auto-releasing beyond `110 m` so driving across town never starves street spawns).
- **Seamless slow-mo & driving-safe Kill Cam:** Optional brief kill slow-mo that never steals your camera, plus a cinematic Kill Cam with its own **Kill Cam while driving** switch (off by default so steering is never hijacked).

---

## Make It Yours (Presets & 61 Live Settings)

Every setting lives in **Pause → Settings → PengVIn → Mods → Dynamic Overkill** and updates immediately in game — no restart, no INI editing (custom `.ini` overrides are also preserved across updates in PengVIn's mod data folder).

| Preset | What it feels like |
| :--- | :--- |
| **Subtle** | Restrained dismemberment and lighter blood. |
| **Grounded Realism** *(default & recommended)* | The primary balance the mod was built and extensively playtested around. |
| **Heavy Action** | Unlocks faster action-movie dismemberment, heavier blood, and longer aftermath. |
| **Extreme** | Maximum carnage, distant blast shrapnel, and 24-corpse battlefields. |

> **Note:** **Grounded Realism** is the recommended, thoroughly playtested baseline. *Subtle*, *Heavy Action*, and *Extreme* are scaled convenience starting points with lighter playtesting — pick one and tweak any individual slider to taste. See **[TUNING.md](TUNING.md)** for the full plain-English guide to all 61 settings.

### Story & Pet Safety
- **Story-safe by default:** Your partner (Lucia or Jason), group companions, and story characters are automatically protected from mod dismemberment and bleed-outs.
- **Optional peaceful pet protection (`Off` by default):** For players who want it, enabling `[Safety] Protect peaceful pets` makes ambient pet dogs and cats invincible, fireproof, blast-ragdoll-proof, blood-free, and immune to your car's collision (while gently sending startled pets fleeing instead of biting you if their owner goes down nearby). Guard dogs, police K9s, wild predators, mission animals, and all humans stay completely normal.

---

## Choosing Between Gore Mods

Dynamic Overkill, Overkill VI, Brutal Overkill, and Enhanced Gore all handle dismemberment — **enable only one at a time**:

- **Overkill VI (WinterMeat):** The original foundation — classic single-hit weapon thresholds, optional player and animal gore, and fly-in kill cams.
- **Brutal Overkill (gw1337x):** Staged locational trauma with a lighter, focused setting footprint, optional player gore, and rapid upstream iteration.
- **Enhanced Gore:** Custom 3D torso-dent and intestine meshes with its own hotkey menu.
- **Dynamic Overkill (dusk-works):** Built around **systemic variation, realistic TTK/audio/fire aftermath, and deep live tuning** — multi-shot caliber wear & multi-limb shotgun cones, staged compound fractures, 4-zone directional charred blasts, 5-tier speed & weight-class vehicle crushes + flying ragdoll wall/pole slams, functional combat maiming, downed/corpse ground-chops & stabs, 4-stage movement- & wound-reactive agony audio with breath-cutoff and muzzle terror, panic fire runners with 2-beat suffocation burnout, 4-stage growing blood pools, one-click presets + 61 live PengVIn sliders, and strictly human-only combat (no animal gore).

---

## Installation (PengVIn on Linux)

> **Important:** Disable Overkill VI, Brutal Overkill, and Enhanced Gore before enabling Dynamic Overkill.

### Option 1 — Install inside PengVIn (recommended)
1. Open PengVIn → **Mods → Browse** (or add `https://github.com/dusk-works/dynamic-overkill` under **Sources**).
2. Install and enable **Dynamic Overkill** (needs `g++` 12+ to build from source).

### Option 2 — Prebuilt release zip (no compiler needed)
1. Download `dynamic-overkill-v1.2.0-linux-x86_64.zip` from the [Releases](https://github.com/dusk-works/dynamic-overkill/releases) page.
2. Extract the `dynamic-overkill/` folder into your PengVIn mods folder (`~/.local/share/PengVIn/mods/dynamic-overkill/`).
3. Enable **Dynamic Overkill** in PengVIn → **Mods**, launch the game, and open **Pause → Settings → PengVIn → Mods → Dynamic Overkill**.

### Requirements
- Title build **1.0.2.1**
- **PengVIn 0.3.x** (Linux `x86_64`)

---

## Development & Scope

Dynamic Overkill is actively maintained, with every release playtested before shipping.

Scope is strictly human combat and trauma. Animal gore and animal dismemberment features will not be ported or added.

---

## Credits & License

**Dynamic Overkill** is licensed under **GPL-3.0-only** — see [LICENSE](LICENSE) and [CREDITS.md](CREDITS.md).

- Based on **[Overkill VI](https://github.com/WinterMeat/OverkillVI)** (v1.3.0 and selected v2.0.0-pengvin.1 modules, GPL-3.0-only) by **WinterMeat**
- Built on **[Brutal Overkill](https://github.com/gw1337x/pengvin-brutal-overkill)** (v1.1.2, GPL-3.0-only) by **gw1337x**, with ground-strike table swap pattern adapted from **[Brutal Combat](https://github.com/gw1337x/pengvin-brutal-combat)** (MIT) by **gw1337x**
- See [CREDITS.md](CREDITS.md) for full upstream attribution (VISE, QuicksilverVI, bbc-mods, GoreVI, Kerosene, ViceHook).
