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
- f. [ ] Dynamic build planner (below).

## Dynamic build planner (step f)

Why: the build order (`brain/build_order.cpp`) is a fixed list that ends with a second barracks. Its only reactions are two guards (a generator when power is short, a house when workers are short and a house is affordable). Sims on 2026-12-03 (seeds 1, 42, 2024, 7, 99, 40 min) showed what follows. AIs that could not pay for a house built factories understaffed. `staff()` (factories first) then left every mine at 0 workers. Without ore there was no steel, without steel no house, and the AI stayed stuck at 300 workers with 0 ammo and dry soldiers. Once the list is done the AI never builds again: no house, no outpost, no vehicle chain. The low-aggressiveness AIs attacking more than the high ones came from this economy, not from the trait (same seed, all AIs at 0.1 or at 0.9: the same factions starve).

Design: the brain picks each next building from what the faction lacks, weighted by its personality.

- **Opening**: a short fixed opening stays (mines, storage, first steelworks), so every AI gets the basics the same way.
- **Needs** (`brain/needs.hpp`, pure functions over `AiWorld`): each building type that the planner may build gets a score from what the faction lacks:
  - housing: jobs exceed workers;
  - power: the margin would be broken;
  - an input running low (a mine for ore, or the factory making an intermediate that is running low);
  - the next link of a production chain not built yet (steel → electronics → tools → weapons/ammo → barracks → engine → vehicle factory; oil pump → refinery for fuel);
  - military: army below its cap with weapons and ammo to equip it → barracks; no supply near the front → outpost;
  - storage: storages close to full → storage.
- **Personality weights**: aggressiveness raises the military and supply needs, conservativeness raises the power, housing and storage needs. This replaces `early_barracks` and `personal_build_order()`.
- **Choice**: build the highest-scoring need the faction can pay for and place. If the top need can't be paid for, save up for it: a lower need never jumps ahead, which ends the "understaffed factory instead of a house" trap. A housing shortage outranks any new workplace.
- **Every building**: the planner can choose every type the catalogue builds for a faction (`is_buildable`), except the HQ, pipes, walls, turrets and Training Target (later steps). It covers Liquid Storage, Oil Pump, Refinery, Engine and Vehicle Factory, Storage Outpost, extra barracks and generators.
- **Staffing fix**: each mine gets a minimum crew before the factories (`AiMineMinimumCrew`), then the factories, then the rest of the mines, so steel always flows.
- **Never ends**: after the opening, the planner runs every think. Nothing is ever "done".

Steps (each through the implementer, sims before/after, `finish-feature` into `epic/ai-refactor`):

- f0. [x] Recruiting gated by ammo: barracks + storages hold a full stack per soldier armed (`feature/ai-ammo-supply`). A "starved factory releases its workers" rule was tried there and dropped: it made the economy oscillate (seed 2024 went from about 60 weapons per AI to 0).
- f1. [x] Mine minimum crew in `staff()`.
- f2. [x] (no per-item throughput query: `stock_of` is enough for now) `AiWorld` queries the planner needs (jobs vs workers, stock and throughput per item, chain links built, storage fill, front position) and `brain/needs.*` scoring with personality weights. Pure, fully tested against the fake world.
- f3. [x] Replace the fixed build order with opening + planner in `expand()`, with no ending, and saving up for the top need. Remove `personal_build_order` and `early_barracks`. An unaffordable need builds the producer of the good it lacks (`lacking_cost`, `ai_producer_of`, up to `AiProducerDepth` levels) instead of waiting forever. Against the power spiral (steelworks for steel, houses drawing power, starved steelworks): `AiWorld::power_deficit` raises the Power need to `AiPowerDeficitWeight` above Housing, and the planner does not build a producer it could not power.
- f4. [x] Frontline outposts (done: `candidate_sites` sites a StorageOutpost nearest the attack target, only if it gains `AiOutpostMinGain` tiles; the Supply need waits for an army and weighs 45, above Input/ChainLink, else it never won the planner; step 4 below): when the attack target is farther than `AiOutpostDistance` from every own supply, build a Storage Outpost on own ground nearest the target. Put-haul routes from the storages carry Weapon/Ammo (and Fuel from a Liquid Storage) to it. Dry attackers already restock at the nearest Supply (the `ResupplySystem` serves any `Supply`, outposts included) and then resume their attack order.
- f5. [x] Ammo to the barracks (done: the sim summary's "1000+ ammo" counted what soldiers and haulers carry, the building stocks were small (barracks 0, 19 dry soldiers) because Put routes feed barracks slowly and recruits kept coming; fixes: the summary splits `ammo (stock .. carried ..)`, `AiSoldierCount.dry` counts armed-but-dry soldiers and the recruit gate wants a full stack for each unarmed, dry soldier and the recruit, with dry soldiers and ammo in stock the Barracks/StorageOutpost routes come right after the generators' and get `AiMaxHaulersPerRoute` in the extra pass, and dry soldiers with `AiLowStock` ammo ask for another Ammo Factory).
- f5b. [x] Goods stuck in producers (done: `ai_gather_cost` moves a cost spread over several inventories into the commander, `AiWorld::gather_cost`, used by `expand()` when it is held in total but by no single payer; and a producer with no site no longer stalls the planner: seed 2024 factions 3 and 4 were stuck on a coal mine with no site for a starving generator, the next need now goes ahead). Was: after f3, 3 of 15 AIs (sims 2026-12-04, seeds 7 and 99 faction 3/4, seed 2024 faction 4) stop before the Electronic or Tool Factory while holding 2000+ steel in total. Likely the steel sits in the steelworks' outputs, no single inventory pays 200, `lacking_cost` sees none lacking and the planner saves up forever. Check the haulers to the storage (or let `payer_for` gather from several inventories) and fix it.
- f6. [ ] Check with sims on 5 seeds and the e2e suite: no AI stuck at a worker cap, no dry army with ammo in stock, and aggressiveness visibly changes army size and attack timing (`--aggressiveness 0.1` vs `0.9` on the same seed).

## Steps

1. [x] **War metrics and e2e suite**: `sim::WarTracker`, `--war-every`, the `project-mine-e2e` target.
2. [ ] **Every AI recruits**: find out why some AIs with weapons and ammo in storage never recruit (no barracks built? lost? never stocked?) and fix it.
3. [~] **Army size grows with the economy** (partly done by step d: the cap is `army_per_barracks` per finished barracks and the build order ends with a second barracks; the weapon/ammo-output part and attack waves remain): replace the fixed `AiArmySize` (12) with a cap that grows with the faction's weapon and ammo output and its barracks (several barracks). Attack in waves: the home guard stays, and each ready wave joins the front.
4. [ ] **Frontline supply**: build a Storage Outpost (supply point, `supplies(20)`, stores Fuel) near the front, on the faction's own or captured ground. Keep it stocked with Weapon, Ammo and Fuel by Put haulers, and by Cargo Trucks on a logistic route once trucks exist. Dry soldiers restock at the nearest own supply and then return to their attack order. Vehicles reload ammo and fuel there too.
5. [ ] **Vehicles**: add the Engine Factory and Vehicle Factory to the build order, produce Battle Tanks (and later Mobile Artillery), crew them with soldiers, load their ammo, and send them with the infantry waves.
6. [ ] **Conquest objective**: the AI chooses an enemy faction to eliminate (nearest/weakest), takes its outskirts and then its headquarters, and builds outposts on the captured ground to expand. Once that enemy is gone, it picks the next one.

Each step: settle the design, then hand the test-first implementation to the `implementer` agent, run the full suite and the e2e suite, finish with `finish-feature`, and suggest `/clear`.
