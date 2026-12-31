# Tuning Guide

Every setting is in **Pause → Settings → PengVIn → Mods → Dynamic Overkill** and takes effect immediately — no restart, no file editing.

**Jump to:** [Presets](#presets) · [Good to Know](#good-to-know) · [Gore](#gore) · [Blood](#blood) · [Vehicles](#vehicles) · [Aftermath](#aftermath) · [Corpses](#corpses) · [Melee](#melee) · [Slow-Mo & Kill Cam](#slow-mo--kill-cam) · [Safety](#safety)

---

## Presets

Choose one from **[Presets] Tuning preset** at the top of the page. It applies straight away; back out and reopen the page to see the sliders update. Moving any slider a preset controls switches the dropdown to **Custom** and keeps your changes.

> **Grounded Realism is the default and the recommended starting point** — it's the balance the mod was built and playtested around. Subtle, Heavy Action and Extreme are scaled versions with lighter testing; treat them as starting points and adjust to taste.

| Setting | Subtle | **Grounded Realism** | Heavy Action | Extreme |
| :--- | :---: | :---: | :---: | :---: |
| [Gore] Gunfire sensitivity | 0.65 | **1.0** | 1.5 | 2.5 |
| [Gore] Car impact sensitivity | 0.70 | **1.0** | 1.4 | 2.0 |
| [Gore] Car wheel-crush sensitivity | 0.60 | **1.0** | 1.3 | 2.0 |
| [Gore] Explosion sensitivity | 0.80 | **1.0** | 1.5 | 2.2 |
| [Gore] Melee / blade sensitivity | 0.60 | **1.0** | 1.4 | 2.0 |
| [Blood] Global intensity | 0.80 | **1.5** | 1.8 | 2.5 |
| [Blood] Gunshot splatter | 0.80 | **1.25** | 1.5 | 2.0 |
| [Blood] Bleed-out trails and stump VFX | 0.80 | **1.25** | 1.5 | 2.0 |
| [Corpses] Max retained corpses | 8 | **12** | 16 | 24 |
| [Corpses] Retention duration (s) | 120 | **180** | 240 | 300 |
| [Corpses] Loose gore duration (s) | 120 | **180** | 240 | 300 |
| [Slow-Mo] Seamless slow-mo chance (%) | 20 | **45** | 60 | 75 |
| [Slow-Mo] Kill Cam | Off | **Off** | Off | Off |

Presets never change your safety, vehicle crash or logging settings.

---

## Good to Know

- **Gunfire sensitivity has a turning point at 1.25.** Up to 1.25, guns stay true to their caliber: pistols and SMGs need several hits and only take hands or feet, rifles need a few rounds, and shotguns and snipers can take a limb in one. Above 1.25, guns stop needing multiple hits, so limbs come off much sooner — though pistols and SMGs still never take more than hands and feet.
- **The two extra blood sliders build on Global intensity.** Gunshot splatter and Bleed-out trails multiply with it, so set Global intensity first.
- **Explosion sensitivity changes what happens at each distance, not how far blasts reach.** Higher values mean more limbs lost at the same distance. At 1.8 and above, even distant blasts can occasionally take a hand or foot.
- **Slow crushes depend on the vehicle.** Motorbikes and bicycles never crush limbs. SUVs and vans crush harder than cars, and trucks and buses hardest of all.

---

## Gore

*Sensitivity sliders: 0 turns it off, 1.0 is the default, lower makes limbs harder to take, higher makes them easier.*

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| Enable Dynamic Overkill | On | On/Off | Turns the whole mod on or off. |
| [Presets] Tuning preset | Grounded Realism | 5 choices | Applies a preset (see above). |
| [Gore] Gunfire sensitivity | 1.0 | 0–3 | How easily bullets take limbs. Up to 1.25 stays true to caliber; 1.5 and up is action-movie territory. |
| [Gore] Car impact sensitivity | 1.0 | 0–3 | How easily cars take limbs across the 35–65, 65–110, and 110+ mph speed tiers (with varied limb combinations per hit). |
| [Gore] Car wheel-crush sensitivity | 1.0 | 0–3 | How easily rolling over someone below 35 mph crushes a limb (slow `< 18 mph` pinning crushes easier than `18–34 mph` bumper taps, scaled by vehicle weight). |
| [Gore] Explosion sensitivity | 1.0 | 0–3 | Scales dismemberment across the 4 blast distance zones (point-blank, inner blast-facing limbs, mid shrapnel, and outer wave). |
| [Gore] Melee / blade sensitivity | 1.0 | 0–3 | How easily knives and machetes sever arms and legs (and blunt weapons, if enabled below). |
| [Gore] Blade dismemberment | On | On/Off | Lets knives and machetes take limbs. |
| [Gore] Blunt / pistol-whip dismemberment | Off | On/Off | Lets fists, bats and pistol-whips take limbs and heads. |
| [Gore] Vehicle trauma dismemberment | On | On/Off | Lets vehicles take limbs at any speed (including corpse wheel crushes and high-speed impacts). |
| [Gore] Mangled limbs (compound fractures) | On | On/Off | Wheel crushes, medium vehicle impacts, blasts, sustained gunfire, and repeated corpse blunt strikes can shatter and bend limbs before full severing. |
| [Gore] Head explosion (HeadBlast) | On | On/Off | Uses skull-burst head explosions on shotguns, heavy rifles, snipers, magnums, blasts, and high-speed vehicle impacts instead of clean decapitation (blades always stay clean cuts). |
| [Gore] Charred blast & fire wounds | On | On/Off | Applies scorched/charred dismemberment visuals on explosions and burning victims. |
| [Gore] Functional combat maiming | On | On/Off | Arm/hand hits force weapon drops and degrade aim/fire rate; leg hits cause buckling staggers and limping; head, blast, and vehicle impacts knock off hats, glasses, and helmets. |
| [Gore] Downed & corpse melee chops | On | On/Off | Replaces forced kicking over downed peds and corpses with real downward machete chops, knife ground-stabs, and one-handed blunt blows, allowing limb severing and ground decapitations on bodies. |

---

## Blood

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| [Blood] Enable blood overhaul | On | On/Off | All of the mod's extra blood: 4-stage growing bleed-out pools, directional bullet splatter, crawling drag trails, lethal bat head pools, and bleeding stumps. |
| [Blood] Anatomical 7-zone wounds | On | On/Off | Wounds, blood soak, outer-surface bleeding entry VFX, and individual shotgun pellet decals appear on the exact zone hit (both living targets and corpses) alongside road rash, blade slashes, and blast scorches. Skips punches and non-lethal KOs. |
| [Blood] Global intensity | 1.5 | 0–3 | Overall amount of extra blood. 0 is the game's own blood only, 0.8–1.0 light, 1.5 default, 2–3 heavy. |
| [Blood] Gunshot splatter | 1.25 | 0–3 | Extra spray from bullet hits that don't take a limb. |
| [Blood] Bleed-out trails and stump VFX | 1.25 | 0–3 | Trails left by the crawling wounded, and bleeding from severed limbs. |

---

## Vehicles

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| [Vehicles] Preserve bailout momentum | On | On/Off | Bailing out of a moving car carries its speed with you instead of stopping dead. |
| [Vehicles] Crash and fall trauma | On | On/Off | People in a car that crashes hard, people thrown from one, high-speed falls, and fast-flying ragdolls (living or dead) slamming into walls, poles, or pavement take extra impact trauma and injuries. |
| [Vehicles] Crash trauma on player | Off | On/Off | Applies crash and fall injury to you too. Off by default so missions and stunts stay safe. |
| [Vehicles] Impact min speed (m/s) | 12 | 6–25 | How sudden a stop has to be to count as a crash. 12 m/s is about 27 mph; lower values count smaller bumps. |
| [Vehicles] Crash trauma strength | 0.85 | 0.25–2 | How much those crashes hurt. 0.4–0.6 mild, 0.85 default, 1.4–2 often fatal. |

---

## Aftermath

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| [Aftermath] Suffering overhaul | On | On/Off | 4-stage agony audio with pain/terror facial expressions: tracks live movement (loud while thrashing, gasps when still), adapts to wound zone (chest/neck lung choking, gut gasps, quiet limb moans), cuts breath mid-scream on torso shots, and mutes casual chatter. |
| [Aftermath] Muzzle awareness | On | On/Off | Aiming a firearm closely at a conscious wounded NPC triggers a panicked terror scream and grimace. |
| [Aftermath] Non-vital fatal bleed-out hook | On | On/Off | A killing shot to the leg, arm or lower gut drops them into a 30 s crawling bleed-out instead of instant death. Head, neck and upper-chest shots still kill on the spot. |
| [Aftermath] Non-vital limb damage reduction | On | On/Off | Extremity shots take slightly reduced damage so 2–4 foot or leg hits drop standing targets into conscious writhing rather than instant death. |
| [Aftermath] Fatal cuts | On | On/Off | Losing the head, or being blown apart, kills instantly; losing a limb collapses them immediately into writhing or bleed-out (never standing on a missing leg). |
| [Aftermath] Hand/foot loss bleed-out | Off | On/Off | On: losing a hand or foot is also fatal over the bleed-out time. Off: they survive, writhing. |
| [Aftermath] Injured dying state | On | On/Off | Badly hurt people stay conscious, crawling and writhing, instead of lying limp. |
| [Aftermath] Walking wounded (leg limp) | On | On/Off | Non-lethal leg shots make standing NPCs limp, and trip sprinting targets into a tumble. |
| [Aftermath] Bleed-out duration (s) | 30 | 2–120 | How long a fatally wounded person stays conscious and bleeds out. 15 brisk, 25–35 realistic, 45 and up drawn out. |
| [Aftermath] Burn death duration (s) | 13 | 0–13 | How long burning people last (Molotovs never pop heads). 0 is stock timing; 13 gives the full staggered panic run, limp slump, and seared-airway suffocation arc. |
| [Aftermath] Fire runner chance (%) | 85 | 0–100 | Chance a burning person sprints in panic rather than collapsing or flailing on the spot. |

---

## Corpses

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| [Corpses] Keep ambient corpses | On | On/Off | Keeps nearby bodies around longer before the game cleans them up. |
| [Corpses] Max retained corpses | 12 | 1–32 | How many bodies to keep. 12 is safe for busy streets; 16–24 suits big shootouts. |
| [Corpses] Retention duration (s) | 180 | 10–900 | How long each body is kept. |
| [Corpses] Retention range (m) | 110 | 40–250 | Bodies further away than this are released, so the world keeps populating normally. |
| [Corpses] Loose gore duration (s) | 180 | 0–600 | How long severed pieces (fingers, toes, eyes, brain, bones, muscle, chunks) stay on the ground. 0 is the game's own timing. Works even with Keep ambient corpses off. |

---

## Melee

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| [Melee] Progressive facial injuries | On | On/Off | Faces bruise and bleed more as a fight goes on. |
| [Melee] Impact hit-stop | On | On/Off | A split-second pause on landed punches and blunt hits, for extra weight. |
| [Melee] Hit-stop strong hits only | On | On/Off | Pause only on heavy hits, not every jab. |
| [Melee] Strong hit threshold | 20 | 1–100 | How hard a hit has to be to count as strong. 15–25 works well. |
| [Melee] Hit-stop duration (ms) | 30 | 10–150 | Length of the pause. 20–35 feels snappy; 50–80 heavy and cinematic. |
| [Melee] Hit-stop speed (%) | 25 | 5–90 | Game speed during the pause. Lower is closer to a freeze-frame. |
| [Melee] Hit-stop cooldown (ms) | 400 | 0–2000 | Minimum gap between pauses, so combos stay fluid. |

---

## Slow-Mo & Kill Cam

| Setting | Default | Range | What it does |
| :--- | :---: | :---: | :--- |
| [Slow-Mo] Seamless kill slow-mo | On | On/Off | Kills sometimes slow time briefly, without moving your camera. |
| [Slow-Mo] Seamless slow-mo chance (%) | 45 | 0–100 | How often that happens. 20–30 rare, 45 default, 60–80 frequent. |
| [Slow-Mo] Kill Cam | Off | On/Off | A cinematic camera that shows the victim on qualifying kills, in place of seamless slow-mo. |
| [Slow-Mo] Kill Cam while driving | Off | On/Off | Allows the kill cam while you drive. Best left off so it never takes the camera while you're steering. |
| [Slow-Mo] Speed | 0.25 | 0.05–1 | Game speed during slow-mo. 0.15–0.25 dramatic, 0.35–0.5 subtle. |
| [Slow-Mo] Duration (s) | 0.65 | 0.1–3 | How long slow-mo holds. |
| [Slow-Mo] Recovery (s) | 0.25 | 0.05–2 | How smoothly it eases back to normal speed. |
| [Slow-Mo] Cooldown (s) | 2 | 0–30 | Minimum time before slow-mo can trigger again. |
| [Slow-Mo] Range (m) | 60 | 10–200 | Furthest distance for driving, explosion and bleed-out slow-mo. Gunshot kills count at any distance. |

---

## Safety

| Setting | Default | What it does |
| :--- | :---: | :--- |
| [Safety] Spare companions | On | Your partner (Lucia or Jason) and your group are left out of the mod's dismemberment and bleed-outs. |
| [Safety] Spare story characters | On | Story characters are left out too. Keep this on for story play. |
| [Safety] Protect peaceful pets | Off | Optional. Makes peaceful pet dogs and cats invincible, fireproof, blast-ragdoll-proof, blood-free, and pass-through to your car, and sends them fleeing instead of biting if startled. Guard dogs, police K9s, wild predators, mission animals, and all people are unaffected. |
| [Safety] Verbose logging | Off | Writes a detailed log of every hit, for troubleshooting. Leave off for normal play. |
