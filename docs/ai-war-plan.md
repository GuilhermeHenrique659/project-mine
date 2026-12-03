# Plan: an AI that wages war (4X-style)

Goal: each AI faction plays to win. It grows its economy, expands, raises a large army of soldiers and vehicles, keeps that army supplied at the front, and destroys its enemies. This page is the handoff between steps. Tick a step when it is merged, and delete the page when every step is done (moving what still matters into [world-factions-ai.md](world-factions-ai.md)).

**Acceptance bar**: the e2e suite `build/project-mine-e2e.exe` (`e2e/ai_war_e2e.cpp`, see [testing.md](testing.md)). It plays seeds 1 and 42 for 90 minutes and checks five situations: every AI fields an armed army by minute 45, an army grows past 30 soldiers, the AI attacks with 2+ vehicles at once, at most a quarter of an army is out of ammo, and an AI destroys an enemy headquarters. Run it after each step; it takes about 10 minutes. Use `project-mine-sim --war-every 5` to see why something fails.

Baseline (before step 2): AIs arm late (about 40 min), armies stop at 12, there are no vehicles, dry soldiers walk 100–250 tiles home to restock, 5 of 9 AIs never recruit at all, and no headquarters falls.

## Layer split (before step 2)

The AI is being split into an API layer (`ai/api/`: `AiWorld`, `AiCommand`, `RegistryAiWorld`, the only code touching the world) and a decision layer (`ai/brain/`: `AiBrain` with explore / expand / exploit / exterminate, driven by an `AiPersonality` with `aggressiveness` and `conservativeness` in 0..1). Steps:

- a. [x] API layer, no behaviour change.
- b. [x] Decision layer, no behaviour change: move the logic of `AiSystem` into `AiBrain` + `exploit` / `expand` / `exterminate` (an `explore` stub until fog of war exists), the per-faction maps (`retry_at_`, `cut_off_`, `blocker_`) into an `AiMemory`, and the `Ai*` tuning constants out of `ai_system.hpp` into their own header (`registry_ai_world.cpp` includes `ai_system.hpp` only for them). Brain tests run against a fake `AiWorld`. Check: `project-mine-sim --seeds 1,42,2024 --minutes 10 --war-every 5` gives the same faction lines as before.
- c. [x] Personality: `aggressiveness` / `conservativeness` drawn from the seed per AI in `start_ai_bases`, stored on the commander, saved by a codec, settable from the sim and the dev panel.
- d. [x] 4X priorities from the personality (aggressive: smaller attack army, smaller guard, barracks earlier; conservative: bigger guard and margins, more danger weight; expand further as the economy grows). This covers step 3 below.
- e. [ ] Explore: once fog of war exists, `AiWorld` shows only what the faction has explored, and the AI scouts.

## Steps

1. [x] **War metrics and e2e suite**: `sim::WarTracker`, `--war-every`, the `project-mine-e2e` target.
2. [ ] **Every AI recruits**: find out why some AIs with weapons and ammo in storage never recruit (no barracks built? lost? never stocked?) and fix it.
3. [~] **Army size grows with the economy** (partly done by step d: the cap is `army_per_barracks` per finished barracks and the build order ends with a second barracks; the weapon/ammo-output part and attack waves remain): replace the fixed `AiArmySize` (12) with a cap that grows with the faction's weapon and ammo output and its barracks (several barracks). Attack in waves: the home guard stays, and each ready wave joins the front.
4. [ ] **Frontline supply**: build a Storage Outpost (supply point, `supplies(20)`, stores Fuel) near the front, on the faction's own or captured ground. Keep it stocked with Weapon, Ammo and Fuel by Put haulers, and by Cargo Trucks on a logistic route once trucks exist. Dry soldiers restock at the nearest own supply and then return to their attack order. Vehicles reload ammo and fuel there too.
5. [ ] **Vehicles**: add the Engine Factory and Vehicle Factory to the build order, produce Battle Tanks (and later Mobile Artillery), crew them with soldiers, load their ammo, and send them with the infantry waves.
6. [ ] **Conquest objective**: the AI chooses an enemy faction to eliminate (nearest/weakest), takes its outskirts and then its headquarters, and builds outposts on the captured ground to expand. Once that enemy is gone, it picks the next one.

Each step: settle the design, then hand the test-first implementation to the `implementer` agent, run the full suite and the e2e suite, finish with `finish-feature`, and suggest `/clear`.
