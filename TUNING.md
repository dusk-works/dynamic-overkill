# Tuning Guide

Every setting is in **Pause → Settings → PengVIn → Mods → Dynamic Overkill** and takes effect immediately — no restart, no file editing. Everyday controls sit at the top, and 22 fine-tuning / diagnostic knobs live in one **[Advanced](#advanced)** section at the bottom.

**Jump to:** [Presets](#presets) · [Good to Know](#good-to-know) · [Gore](#gore) · [Blood](#blood) · [Vehicles](#vehicles) · [Aftermath](#aftermath) · [Corpses](#corpses) · [Melee](#melee) · [Slow-Mo](#slow-mo) · [Safety](#safety) · [Advanced](#advanced)

---

## Presets

Choose one from **[Presets] Tuning preset** at the top of the page. It applies straight away; back out and reopen the page to see the controls update. Moving any slider or toggle a preset controls switches the dropdown to **Custom** and keeps your changes.

> **Grounded Realism is the default and the recommended starting point** — it's the Vanilla+ realism balance the mod was built and playtested around. Subtle, Heavy Action, and Extreme are scaled starting points you can tweak to taste.

| Setting | Subtle | **Grounded Realism** | Heavy Action | Extreme |
| :--- | :---: | :---: | :---: | :---: |
| [Gore] Gunfire sensitivity | 0.65 | **1.0** | 1.5 | 2.5 |
| [Gore] Car impact sensitivity | 0.70 | **1.0** | 1.4 | 2.0 |
| [Gore] Car wheel-crush sensitivity | 0.60 | **1.0** | 1.3 | 2.0 |
| [Gore] Explosion sensitivity | 0.80 | **1.0** | 1.5 | 2.2 |
| [Gore] Melee / blade sensitivity | 0.60 | **1.0** | 1.4 | 2.0 |
| [Gore] Blunt compound fractures | Off | **Off** | On | On |
| [Blood] Global intensity | 0.80 | **1.5** | 1.8 | 2.5 |
| [Blood] Gunshot splatter | 0.80 | **1.25** | 1.5 | 2.0 |
| [Blood] Bleed-out trails and stump VFX | 0.80 | **1.25** | 1.5 | 2.0 |
| [Vehicles] Crash trauma strength | 0.65 | **0.85** | 1.15 | 1.50 |
| [Corpses] Max retained corpses | 8 | **12** | 16 | 24 |
| [Corpses] Retention duration (s) | 120 | **180** | 240 | 300 |
| [Advanced] Loose gore duration (s) | 120 | **180** | 240 | 300 |
| [Slow-Mo] Kill slow-mo chance (%) | 20 | **45** | 60 | 75 |
| [Slow-Mo] Kill slow-mo camera pan | Off | **Off** | Off | Off |

Presets never change your safety, player-crash, or logging settings.

---

## Good to Know

- **Gunfire sensitivity scales caliber rules as you raise it:**
  - **Up to `1.25` (*Subtle* & *Grounded Realism*):** Strictly true to caliber — 9mm pistols and SMGs need several hits and only take hands or feet; rifles need sustained bursts; shotguns and snipers sever decisively.
  - **`1.40+` (*Heavy Action*):** Removes multi-hit minimums and unlocks forearm and calf severs for 9mm pistols and SMGs.
  - **`2.00+` (*Extreme*):** Unlocks full limb dismemberment and `HeadBlast` skull bursts on **every** firearm including 9mm pistols and SMGs (~1–2 shots).
- **The two extra blood sliders multiply with Global intensity.** Set Global intensity first, then fine-tune Gunshot splatter and Bleed-out trails.
- **Explosion sensitivity changes injury severity at each distance, not blast radius.** Solid walls and vehicles attenuate blast gore via line-of-sight checks. At `1.8+`, even distant blasts can occasionally take a hand or foot.
- **Slow crushes use exact tire contact and vehicle weight.** Motorbikes and bicycles never slow-crush limbs; SUVs and vans crush harder than cars, and trucks and buses hardest of all (both player cars and AI traffic).
- **Kill slow-mo is independent of the title's built-in slow-mo.** Turning off `[Slow-Mo] Kill slow-mo` only disables this mod's kill slow-motion; the title's own Cinematic Kill Shot Frequency, weapon-wheel, and special-ability slow-mo are unaffected (and the mod yields automatically whenever the title's own slow-mo is active).

---

## Gore

*Sensitivity sliders: 0 turns that category off, 1.0 is the default, lower makes limbs harder to take, higher makes them easier.*

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| Enable Dynamic Overkill | On | On/Off | Turns the whole mod on or off. |
| [Presets] Tuning preset | Grounded Realism | 5 choices | Applies a preset (see table above). |
| [Gore] Gunfire sensitivity | 1.0 | 0–3 | How easily bullets take limbs. Up to 1.25 stays true to caliber; 1.40+ unlocks 9mm forearms/calves; 2.00+ unlocks full arcade gore on every gun. |
| [Gore] Car impact sensitivity | 1.0 | 0–3 | How easily cars, high falls, and aircraft rotors/propellers sever limbs across medium and high-speed impacts. |
| [Gore] Car wheel-crush sensitivity | 1.0 | 0–3 | How easily rolling tires over someone below 35 mph (or pinning them against a wall) crushes limbs, scaled by vehicle weight. |
| [Gore] Explosion sensitivity | 1.0 | 0–3 | Scales dismemberment across the 4 cover-aware blast distance zones. |
| [Gore] Melee / blade sensitivity | 1.0 | 0–3 | How easily knives and machetes sever limbs (at default 1.0, corpse decapitation takes 2 machete chops and thick thighs/upper arms mangle on chop 1 and sever on chop 2). |
| [Gore] Mangled limbs (compound fractures) | On | On/Off | Wheel crushes, medium vehicle impacts, high falls, blasts, and sustained gunfire can shatter and bend limbs before full severing (standing mangled legs buckle when trying to walk). |
| [Gore] Blunt compound fractures | Off | On/Off | Lets heavy blunt weapons (bats, crowbars, hammers — excluding fists and pistol-whips) cause exposed-bone limb fractures after repeated limb hits. Off in Subtle/Grounded Realism; On in Heavy Action/Extreme. |
| [Gore] Head explosion (HeadBlast) | On | On/Off | Uses skull-burst head explosions on shotguns, heavy rifles, snipers, magnums, blasts, and high-speed impacts instead of clean decapitation (blades always stay clean cuts; Extreme unlocks it on all guns). |
| [Gore] Charred blast & fire wounds | On | On/Off | Applies scorched/charred dismemberment visuals on explosions and burning victims. |
| [Gore] Blade dismemberment | On | On/Off | Lets knives and machetes take limbs. |
| [Gore] Blunt / pistol-whip dismemberment | Off | On/Off | Lets fists, bats, and pistol-whips sever limbs and heads. |
| [Gore] Functional combat maiming | On | On/Off | Arm/hand hits (including left-arm hits on two-handed guns) force weapon drops and ruin aim; leg hits cause directional flinches, buckling staggers, and limping; head, blast, and vehicle impacts knock off hats, glasses, and helmets. |
| [Gore] Downed & corpse melee chops | On | On/Off | Replaces forced kicking over downed peds and corpses with real downward machete chops, knife ground-stabs, and blunt blows. |

---

## Blood

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| [Blood] Enable blood overhaul | On | On/Off | Master switch for all extra mod blood: wound-anchored 4-stage growing bleed-out pools (surf-zone protected), directional bullet splatter, crawling drag trails, settled-ragdoll bat head pools, and bleeding stumps. |
| [Blood] Global intensity | 1.5 | 0–3 | Overall amount of extra blood. 0 is stock blood only, 0.8–1.0 light, 1.5 default, 2–3 heavy. |
| [Blood] Gunshot splatter | 1.25 | 0–3 | Extra spray from bullet hits that don't take a limb. |
| [Blood] Bleed-out trails and stump VFX | 1.25 | 0–3 | Trails left by crawling wounded NPCs and active bleeding from severed stumps. |

---

## Vehicles

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| [Vehicles] Crash and fall trauma | On | On/Off | Applies Delta-V trauma and wounds on hard cabin crashes, windshield ejections, high-speed falls, highway road-scrapes, ped-to-ped ragdoll bowling, and fast ragdoll wall/pole slams. |
| [Vehicles] Crash trauma strength | 0.85 | 0.25–2 | Intensity multiplier for crash and fall impact damage. 0.65 mild, 0.85 default, 1.15–1.50 severe. |
| [Vehicles] Crash trauma on player | Off | On/Off | Applies cabin crash and fall trauma to you too. Off by default so missions and stunts stay safe. |

---

## Aftermath

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| [Aftermath] Suffering overhaul | On | On/Off | 4-stage agony audio with pain/terror facial expressions: tracks live movement, adapts to wound zone (chest/neck choking, gut gasps, quiet limb moans), cuts breath mid-scream on torso shots, and mutes casual chatter. |
| [Aftermath] Hand/foot loss bleed-out | Off | On/Off | On: losing a hand or foot is also fatal over the bleed-out time. Off: they survive, writhing. |
| [Aftermath] Bleed-out duration (s) | 30 | 2–120 | How long a fatally wounded person stays conscious and bleeds out. |
| [Aftermath] Burn death duration (s) | 13 | 0–13 | How long burning NPCs last (Molotovs never pop heads). 0 is stock timing; 13 gives the full staggered panic run, limp slump, and seared-airway suffocation arc. |
| [Aftermath] Fire runner chance (%) | 75 | 0–100 | Chance an upright burning NPC sprints in panic rather than collapsing or flailing on the spot. |

---

## Corpses

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| [Corpses] Keep ambient corpses | On | On/Off | Retains nearby street bodies longer before engine cleanup. |
| [Corpses] Max retained corpses | 12 | 1–32 | Maximum bodies kept at once. 12 is safe for busy streets; 16–24 suits big shootouts. |
| [Corpses] Retention duration (s) | 180 | 10–900 | How long each retained body is kept before release. |

---

## Melee

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| [Melee] Progressive facial injuries | On | On/Off | Faces bruise and bleed more as a melee fight goes on. |
| [Melee] Impact hit-stop | On | On/Off | A split-second pause on landed punches and blunt hits for extra weight. |

---

## Slow-Mo

*Controls this mod's kill slow-motion only — runs independently of the title's built-in Cinematic Kill Shot Frequency, weapon-wheel, and special-ability slow-mo (yielding automatically whenever the title's own slow-mo is active).*

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| [Slow-Mo] Kill slow-mo | On | On/Off | Enables brief slow-motion on qualifying kills while keeping full player and camera control. |
| [Slow-Mo] Kill slow-mo chance (%) | 45 | 0–100 | How often qualifying kills trigger kill slow-mo. |
| [Slow-Mo] Kill slow-mo camera pan | Off | On/Off | When On, detaches and pans the camera over to the victim during kill slow-mo. |
| [Slow-Mo] Kill slow-mo camera pan while driving | Off | On/Off | Allows kill slow-mo camera pan while you are inside a vehicle. Best left Off so steering is never interrupted. |

---

## Safety

| Setting | Default | What it does |
| :--- | :---: | :--- |
| [Safety] Spare companions | On | Protects your partner and group members from mod dismemberment and bleed-outs. |
| [Safety] Spare story characters | On | Protects persistent story characters. Keep On for story play. |
| [Safety] Protect peaceful pets | Off | Optional. Makes peaceful ambient dogs and cats invincible, fireproof, blast-ragdoll-proof, blood-free, and pass-through to your car, sending them fleeing safely if startled. Guard dogs, police K9s, wild predators, mission animals, and all humans stay normal. |

---

## Advanced

*Fine-tuning timings, thresholds, and internal toggles — safe to leave at defaults unless customizing specific mechanics.*

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| [Advanced] Anatomical 7-zone wounds | On | On/Off | Per-zone body wounds, outer-surface bleeding entry VFX, and individual shotgun pellet decals on living targets and corpses (skips punches and non-lethal KOs). |
| [Advanced] Non-vital fatal bleed-out hook | On | On/Off | Catches fatal leg, arm, and lower-gut hits at the engine level so victims drop into conscious bleed-out instead of dying instantly. |
| [Advanced] Non-vital limb damage reduction | On | On/Off | Reduces standing extremity damage so 2–4 foot/leg shots drop targets into writhing; softens downed hand/foot grazes to 20%. |
| [Advanced] Fatal cuts | On | On/Off | Losing the head kills instantly; losing a limb collapses the victim into writhing or bleed-out. |
| [Advanced] Injured dying state | On | On/Off | Badly hurt people stay conscious, crawling and writhing, instead of going limp. |
| [Advanced] Walking wounded (leg limp) | On | On/Off | Non-lethal leg shots make standing NPCs limp (`0.65×` speed) and trip sprinting targets. |
| [Advanced] Muzzle awareness | On | On/Off | Aiming a firearm closely at a conscious wounded NPC triggers a terror scream and grimace. |
| [Advanced] Preserve bailout momentum | On | On/Off | Bailing out of a moving car carries its speed with you instead of stopping dead. |
| [Advanced] Impact min speed (m/s) | 12 | 6–25 | Minimum sudden speed loss (12 m/s ≈ 27 mph) before cabin crash or world impact trauma triggers. |
| [Advanced] Corpse retention range (m) | 110 | 40–250 | Retained bodies further away than this release automatically so street spawns stay healthy. |
| [Advanced] Loose gore duration (s) | 180 | 0–600 | How long detached gore pieces remain on the ground (0 = stock timing). |
| [Advanced] Hit-stop strong hits only | On | On/Off | Trigger melee hit-stop only on strong blows, not every jab. |
| [Advanced] Hit-stop strong threshold | 20 | 1–100 | Minimum raw melee damage required for strong hit-stop. |
| [Advanced] Hit-stop duration (ms) | 30 | 10–150 | Hold length of each melee hit-stop pulse. |
| [Advanced] Hit-stop speed (%) | 25 | 5–90 | Game speed during melee hit-stop. |
| [Advanced] Hit-stop cooldown (ms) | 400 | 0–2000 | Minimum gap between melee hit-stop pulses. |
| [Advanced] Slow-mo speed | 0.25 | 0.05–1 | Game speed during kill slow-mo. |
| [Advanced] Slow-mo duration (s) | 0.65 | 0.1–3 | How long kill slow-mo holds before easing back. |
| [Advanced] Slow-mo recovery (s) | 0.25 | 0.05–2 | How smoothly kill slow-mo eases back to normal speed. |
| [Advanced] Slow-mo cooldown (s) | 2 | 0–30 | Minimum time before kill slow-mo can trigger again. |
| [Advanced] Slow-mo range (m) | 60 | 10–200 | Max range for driving, explosion, and bleed-out slow-mo (gunshot kills count at any distance). |
| [Advanced] Verbose logging | Off | On/Off | Writes detailed hit, slow-mo, and bleed-out diagnostics to the mod log. |
