# SPEC: Base expansion for space-starved bases (silo chain through gaps + MCV fallback) + build-order reserve deadlock fix

- **Status:** COMPLETE
- **Date:** 2027-01-01
- **Repo:** CnC_Remastered_Collection-AI-Boost2 (AIBoost, RedAlert.dll)

---

## 1. Problem (last game 01.01, session 22:02-22:18, map SCM119EA.INI, 96x96)

1. House 13 built 7 buildings (CONST, POWR, TENT, PROC, WEAP, PROC, POWR) and then
   nothing for the rest of the match. The rigid skirmish build order hung at phase 7
   (third refinery). The ground-rush tank reserve (`AI_TankRushReserve` = 800) held the
   ConYard: 106 log lines `AI_Building tank-reserve hold (HIGH): house=13 ... pick=12`
   (REFINERY) with money 173-1109. Phase 8 (repair bay) is skipped on small maps
   (`AI_ExpansionChainAllowed()`), phases 9/10 stay behind phase 7 -> the whole
   construction queue deadlocked, no building DECISION after 22:03:43.
2. The base sits on a small seed island surrounded by ore (now cleared in strips by
   harvesters) and rock with narrow gaps. Even with the deadlock removed the base has
   no room to grow; the user asked (RU):
   "бот не строил здания, ему не хватало места ... надо чтобы он мог и через сужение
   поставить silo и вынести базу из узкого места где была руда и ор траки создали
   землю, аналогично как док ставится".

## 2. Design

Mirror the naval dock expansion (`Find_Naval_Dock_Spot` / `Find_Naval_Chain_Cell` /
`Find_Naval_MCV_Cell` / `AI_Naval_Expansion` / `Find_Build_Location` bias / chain silo
queue + HIGH tie-break / MCV routing hook), but driven by space starvation instead of
`LLMDemandsDock`:

- **Frozen HouseClass layout** (saves / battle-load raw copy): all new state lives in a
  module-static array `g_AIBaseExpansion[HOUSE_COUNT]` in HOUSE.CPP, zeroed in
  `HouseClass::Init()`. Only non-virtual member functions are added to HOUSE.H.
- **Space-starvation probe**: `AI_BaseExpansion_Probe()` picks the structure the current
  build-order phase owes (dock phase 5 skipped - naval's job) or the next wanted
  economy structure after DONE. `Has_Placement_In_Zone(probe)` mirrors
  `Find_Cell_In_Zone`'s predicate (radar + zone + `Legal_Placement` + friendly
  proximity). No legal cell for 2 consecutive 1.5 s scans -> starved. Placement failure
  (`Note_Building_Placement_Failed`) forces a scan for 15 s.
- **Goal**: `Find_Base_Expansion_Coord()` scans radar cells outside the core base radius
  (`dist > Radius`) for the nearest buildable cell with an open neighbourhood (>= 8 of
  25 cells clear to build); falls back to the nearest legal silo cell.
- **Chain mode (`AI_Base_Expansion`)**: throttle 1.5 s; `Active` -> `AI_Building` queues
  an ore silo at HIGH (exempt from `AISiloPauseBuildings` deferral and from the tank
  reserve while the chain runs), `Find_Build_Location` biases its placement through
  `Find_Base_Chain_Cell` (in-zone legal+proximate cell closest to Goal -> silo chain
  walks one footprint per silo through narrow gaps / cleared ore strips, shifting
  Center/Radius via `Recalc_Center`). Chain ends successfully when the probe has a legal
  cell in the extended zones; budget 12 silos / 360 s -> MCV mode.
- **HIGH tie-break**: while the chain is active the chain silo wins the HIGH tie
  (before LLM preference), mirroring the naval chain tie-break.
- **MCV fallback**: `Find_Base_MCV_Cell()` mirrors `Find_Naval_MCV_Cell` around Goal
  (NW neighbour legal CONST); `AI_Unit` queues an MCV without the 33% coin flip while
  `BuildMCV` is set (mirror of `AINavalBuildMCV`); `UnitClass::Goto_Clear_Spot` routes
  the MCV to `AI_BaseExpansion_MCVTarget` (mirror of `AINavalMCVDeployMode`).
- **Deadlock fix**: `AI_RushCashEligible` becomes a HouseClass member and exempts the
  structure of the current rigid build-order phase (`AI_Is_Ordered_Phase_Structure`):
  the phase gate can never be held by the tank reserve forever. All other structures
  keep the SPEC 2026-12-31 reserve rule.

## 3. Tasks

- [x] SPEC analysis of log + code.
- [x] HOUSE.CPP: module-static base expansion state + reset in HouseClass::Init.
- [x] HOUSE.CPP: probe / Has_Placement_In_Zone / goal / chain-cell / MCV-cell /
      AI_Base_Expansion / Base_Expansion_Reset functions.
- [x] HOUSE.CPP: AI_Building chain-silo queue + HIGH tie-break; Find_Build_Location
      bias; Note_Building_Placement_Failed trigger; AI_Unit BaseMCVRequested.
- [x] HOUSE.H: method declarations (no data members).
- [x] UNIT.CPP: Goto_Clear_Spot base MCV target hook.
- [x] HOUSE.CPP: AI_RushCashEligible member + ordered-phase exemption.
- [x] Build Release|Win32, deploy DLL+PDB, commit.

## 5. Verification

- Build: MSBuild REDALERT\RedAlert.vcxproj /p:Configuration=Release /p:Platform=Win32
  -> 0 errors, WorkshopContent\AIBoost\Data\RedAlert.dll (1,597,440 bytes).
- Deployed to `%USERPROFILE%\Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data\`
  (DLL + PDB, SHA256 hashes match build output; strings `base expansion chain started`
  and `base expansion MCV deploy target` present in the DLL).
- Log tags for the next game: `base expansion goal set`, `base expansion chain started`,
  `base expansion chain progress`, `base expansion chain ... -> MCV fallback`,
  `base expansion MCV deploy target cell=...`, `base expansion reset (...)`.

## 4. Decisions

- Keep HouseClass layout frozen (raw save/battle-load compatibility).
- Do not gate base expansion by small map: the analyzed map is small and needs it.
- MCV fallback needs the repair bay (phase 8); no change to the rush -> FIX deferral
  (small maps still skip it, same as naval MCV pending).

## 6. FIX 2 (user, game 01.01 23:51-23:59, same map): "застроил себе базу silo и застрял"

The first cut worked mechanically (chains ran, MCV fallback routed) but the 23:55 match
showed the failure mode the user reported (RU):

> "бот вместо того чтобы выйти из своей ограниченной зоны дорожкой из silo застроил
> себе им базу и застрял. бот должен траками собрать руду и расчистить себе место, как
> там появится место двигать туда новые постройки, если не встают туда, то двигаться
> через дорожку silo"

Log evidence: house 13 ran 3 chains back-to-back (goal->chain->`reset (room available)`
->goal->chain...), ~23 silos, base reached 37 buildings and was still starved; house 15
placed 12 silos then MCV-redeployed. Root causes:

1. **No outward constraint.** `Find_Base_Chain_Cell` picked the in-zone legal cell closest
   to the goal. On a tiny island the only legal cells were the base's own interior gaps,
   so silos packed the base instead of extending the frontier.
2. **Chain fired immediately** (2 starved scans ~ 3 s), before the harvesters had cleared
   any ore, so there was no cleared land to build on and no outward step to walk.
3. **reset->goal->chain loop**: each "room available" reset re-armed a fresh chain that
   dropped another ~11 silos.

Fix (user priority order: trucks clear -> build on cleared land -> only then silo path):

- **Harvester-clear gate (plateau).** New `Count_Clear_Cells_In_Zone()` counts radar cells
  in the base zones that are `Is_Clear_To_Build`. State tracks `ClearedCells` /
  `ClearedGrowthMs`. While the count GROWS the harvesters are clearing ore, so the chain
  is deferred and the normal build path keeps placing the ordered building on the freshly
  cleared land. The chain may only launch after the count has plateaued for **45 s**
  (trucks did what they can) AND the ordered building still does not fit.
- **Outward chain cells.** `Find_Base_Chain_Cell` now also requires
  `Distance(cell, Center) > Radius`, so every silo step extends the frontier toward the
  goal; interior gaps stay reserved for real buildings. `Recalc_Center` shifts
  Center/Radius as silos land, so the next cell is again the outermost frontier.
- **Queue gate.** `AI_Building` only queues the chain silo while `ChainCellReady` (cached
  from `Find_Base_Chain_Cell`) is true, so a silo is never placed when no outward step
  exists (kills the interior fall-through). The chain simply waits for the harvesters.
- `Find_Base_Chain_Cell` no longer requires `Active` (so the availability cache works
  before the chain starts); its callers guard on `Active` themselves.
- Diagnostic (15 s throttle): `base expansion starved (probe=N) - harvesters still
  clearing land / no outward chain cell yet (cleared=M)`.

Files: HOUSE.CPP (state fields, `Count_Clear_Cells_In_Zone`, `Find_Base_Chain_Cell`
outward + no-Active, scan clear-tracking + ChainCellReady cache, chain-start plateau
gate, AI_Building queue gate), HOUSE.H (declaration). Build Release|Win32 0 errors,
DLL 1,599,488 bytes deployed, hashes match.

## 7. FIX 3 (user, game 02.01 10:43-10:51): "MCV развернулся, проход застроили, silo внутри базы"

User (RU): «развернулся mcv бот зданиями проход застроил, а внутри базы натыкал silo,
в этом нет смысла, их смысл ставить чтобы узкой проход дорожкой пройти». Two rules:
(1) silos exist ONLY as an outward walking path through the narrow pass - never base
interior; (2) neither silos nor ordinary buildings nor the MCV-deployed CONST may seal
the ground route.

Log evidence (02.01): house 13 chain 10:43:30 walked 12 silos outward (dist 914->407),
exhausted -> MCV mode; MCV target oscillated 3297<->0 for 5+ min (`Find_Base_MCV_Cell`
returned 0 whenever the routed MCV itself blocked a CONST anchor, and
`AI_Base_Expansion` re-scanned every 1.5 s -> `Goto_Clear_Spot` shuttle loop). Houses
14/15 sat 7+ min in "harvesters still clearing land" - the cleared count oscillated
42-54 (trucks mine + buildings consume) so the 45 s plateau never fired and the chain
never started. Meanwhile ordinary buildings and the CONST deployment sealed the pass.

Fix:

- **Bounded harvester wait.** New `StarvedSinceMs` (first starved scan of the episode).
  Chain-start gate = 45 s plateau OR 90 s since starvation started - kills the infinite
  "harvesters still clearing land" stall.
- **MCV target hysteresis.** `TargetCell` is computed ONLY while it is 0 (commit to the
  first found deploy cell; never re-oscillate). Removes the 3297<->0 shuttle loop.
- **Route-kept flood fill (`Base_Expansion_Route_Kept`).** New check: flood from the
  goal over ground-passable cells (`Is_Clear_To_Move(SPEED_TRACK, true, false)`) with
  the candidate's 3x3 window blocked; success = the flood still reaches the base
  doorstep (cells adjacent to our buildings). Baseline flood distinguishes "candidate
  seals the pass" (reject) from "goal was already cut off" (vacuous, allow). Static
  scratch arrays, single-threaded game loop, 128x128 map.
- **Chain cells are path steps.** `Find_Base_Chain_Cell` keeps the 5 best outward
  candidates (dist > Radius, legal, proximate) and returns the first that keeps the
  route open; if every outward step would seal the pass it returns 0 - the chain waits
  instead of packing the pass. `Find_Build_Location` NEVER falls through to the generic
  scan with a silo while an episode is live (`!GiveUp && Goal != 0`): a silo is either
  an outward route-kept step or not placed at all (kills "внутри базы натыкал silo",
  including the starved wait phase and the generic storage-demand silo path).
- **Ordinary buildings respect the route during the episode.** Relief-mode check in
  `Find_Build_Location` refuses any zone cell whose placement would cut the goal side
  off from the base; relief is live while `Active || Starved || Failed || MCVDeployMode
  || BuildMCV || MCVPending` (the starved wait phase included) and not `GiveUp`.
- **MCV deploy spot is route-checked too.** `Find_Base_MCV_Cell` keeps the 6 closest
  CONST candidates and prefers the first whose CONST placement keeps the route open;
  falls back to the closest (a deployed base beats a wandering MCV; later buildings are
  still route-checked).
- **Dead-end chain detection.** `ChainStartDist` snapshot; if 6+ silos landed and the
  goal is still >= 90% as far, the chain fails over to the MCV fallback instead of
  spending the whole 12-silo budget on a walk that goes nowhere.

Files: HOUSE.CPP (state fields `StarvedSinceMs`/`ChainStartDist`, flood-fill statics +
`Base_Expansion_Flood_TouchesBase`, `Base_Expansion_Route_Kept`, rewritten
`Find_Base_Chain_Cell`/`Find_Base_MCV_Cell`, `Find_Build_Location` no-fall-through +
relief gate, scan-block StarvedSinceMs + MCV hysteresis, chain-start bounded wait,
stall detection), HOUSE.H (`Base_Expansion_Route_Kept` declaration). HouseClass layout
still frozen (module statics only).

---

## 8. FIX-4 (02.02 13:49-13:53 session): snake chain, debounces, per-house trace, production stall cap

User report (screenshots; no image input available - diagnosis log-based): "застревают
танки и ортраки, база плотно застраивается, лишние silo и в проходе здания".
Fresh session log 13:49-13:53 (live reproduction of the same bug):

- House 17: 8 silos in 17 s (dist 566->252), 9th -> exhausted -> MCV fallback.
- House 15: 9 silos in 17 s, 11 in 37 s (dist 479->186) - a CLUSTER, not a path.
- House 14: 5 silos -> reset with silos_used=8.
- House 16: chain started but silos=0/12 for 66 s (every outward candidate is the last
  connector), then a lucky reset; after that a starved loop to the end of the log
  (cleared oscillates 45-52, no plateau, and the 90 s cap never fired because transient
  non-starved scans kept resetting `StarvedSinceMs`).
- Trace lines only for house 13 (49): the shared function-local static `last_build_trace`
  let one house win the 5 s window; houses 14-17 had zero trace.

Fixes (module statics only, HouseClass layout still frozen):

1. **Snake chain discipline.** `g_BaseExpChainLastPick[HOUSE_COUNT]`: every silo after
   the first must step off the previously picked cell (Chebyshev distance <= 3 - a 2x2
   anchor touches at 2, 3 leaves a walkable step) and get strictly closer to the goal;
   otherwise `Find_Base_Chain_Cell` returns 0. The 9-12-silo clusters that packed the
   pass (tanks/harvesters trapped behind them) become an outward snake - the "дорожка"
   the user asked for. Cleared on reset and at chain start.
2. **Chain no-progress cap.** `g_BaseExpChainLastCount`/`g_BaseExpChainNoProgressMs`:
   45 s after chain start without a single silo landing -> MCV fallback ("no silo placed
   for 45 s") instead of house 16's dead 66 s+ loop.
3. **Starved debounce.** `g_BaseExpNonStarvedStreak[HOUSE_COUNT]`: a single transient
   non-starved scan no longer clears `StarvedScans`/`StarvedSinceMs`; only 3 sustained
   non-starved scans (~4.5 s) do. The 90 s harvester-wait cap and the room-available
   reset now survive the oscillation that kept house 16 idle to the end of the game.
4. **Per-house trace.** `last_build_trace[HOUSE_COUNT]` - every house emits its
   `AI_Building trace` line every 5 s (diagnostics for the next session).
5. **Production stall cap.** `bprod_since[HOUSE_COUNT]`: `BuildingInProduction` is
   force-cleared after 240 s (house 15 02.01 13:05-13:18 sat 13 min with
   building_in_prod=1, barracks + infantry queue dead; the flag watchdog never fired
   because `Has_Active_Factory_Product` still saw a factory product).

Build Release|Win32 0 errors; DLL deployed to the mod folder, SHA256 255A20E1...
verified on both copies.

---

## 9. FIX-5 (02.02 16:22-16:27 session): base exit must stay open - always-on gate

User report (screenshot; no image input available): "опять застроил выход на двух
базах". Session log 16:22-16:27: no chain even started (houses 13/14/15 starved,
"no outward chain cell yet") - so the exits were plugged by ORDINARY buildings.
Root cause: the relief gate in `Find_Build_Location` only guards GOAL connectivity
(`Base_Expansion_Route_Kept`), and buildings placed before any episode are ungated;
once the base's only ground exit is plugged, the goal baseline flood goes vacuous
("goal already cut off") and every later placement is allowed - the base packs its
own doorway and the tanks/harvesters stay trapped.

Fix (one method + module statics, HouseClass layout frozen):

1. **`Base_Exit_Kept(cell)`** - BFS from every doorstep cell of our live buildings
   over ground-passable cells (`Is_Clear_To_Move(SPEED_TRACK, true, false)`) with the
   candidate's 3x3 blocked; success = the flood reaches open land (a passable
   ZONE_NONE cell). Baseline comparison: if the base had no open exit even without
   the candidate (rock-sealed pocket), the check is vacuous (allow). Rejections are
   logged (5 s throttle per house): "refused placement cell %d - would plug the
   base's last ground exit".
2. **Always-on for computer houses** in `Find_Build_Location` (both zone loops), and
   applied to chain cells (`Find_Base_Chain_Cell`, both loops) and MCV deploy spots
   (`Find_Base_MCV_Cell` preference loop).

Build Release|Win32 0 errors; DLL deployed, SHA256 EC4901E8... verified on both
copies.

---

## 10. FIX-6 (02.02): no land -> harvest the ore and build on the cleared cells

User: "если нет земли пусть руду собирает и ставит туда. на этой карте конкретно так
можно". Log 16:22-16:27: houses starved with "harvesters still clearing land" but
zero harvester production all match (only 3TNK in the war factory queue) - the 26.12
"war factory queues tanks only" rule leaves the cramped-base episode with a fixed,
non-replenishing truck force, so land clears too slowly and buildings never land on
it.

Fix (relax the 26.12 rule ONLY for the cramped-base episode, module-state based):

1. **Harvester queue while starved.** In AI_Unit, while the base-expansion episode is
   live (`Active || Starved || Failed || MCVDeployMode || BuildMCV || MCVPending`,
   not GiveUp) and a refinery exists, the war factory may queue UNIT_HARVESTER up to
   `AI_Economy_HarvesterQuota() + 2` (quota = refinery count, min 1). The trucks mine
   the ore overlay under/around the base; depleted cells become buildable and the
   normal build path places the ordered building on them. Once land appears and the
   episode ends, the tank doctrine regains the queue.
2. **Tank-cap exemption.** The `CurUnits > AIMaxTanksNr` freeze in AI_Unit now also
   skips while the episode is cramped, so the harvester queue is not cut off by the
   tank cap.

Build Release|Win32 0 errors; DLL deployed, SHA256 E8ADA9A0... verified on both
copies.

---

## 11. FIX-7 (02.01 17:24-17:33 session): tanks and ore trucks jammed in the base

User: "бот застревает на базе танками и ore track блокируют друг друга". Session
log (map 96x96, 65% tiberium, map SCM119EA.INI): 17:24:47-17:33:45, houses 13/14/15,
9 HARV built (FIX-6 works), `TankRush: holding the wave - 19/4 tanks ready (18
engaged, 1 reserve, reserve held - no lone feeds)`, 3896 `TankTarCom` retargets,
no "refused placement"/"would plug" (FIX-5 gate held - no building plugged the
exit). Root causes found in the order code (LLMStrategist.cpp):

1. **Reserve held on the CONYARD CELL in the middle of the base.**
   `StratOrderTankRush` hold branch set `holdTgt = StratGetHouseBaseCell(house)` =
   conyard centre, and `StratOrderDefend` did the same (`baseTarget`). All reserve
   tanks converged on one cell inside the cramped base (passages + refinery lane),
   blocking each other and the harvesters.
2. **NavCom churn + ArchiveTarget ping-pong.** The hold branch re-issued
   `Assign_Destination(holdTgt)` on every ~3 s directive tick (after arrival the
   engine clears NavCom, so the `NavCom == holdTgt` skip stopped matching), and it
   never pinned `ArchiveTarget`: `Mission_Guard_Area` books the cell the unit stood
   on when the mission first ran (factory apron). Once at the conyard the tank was
   farther from its archive target than `Threat_Range/2` and walked straight back,
   then was ordered to the conyard again - an endless shuttle through the base
   lanes right through the harvesters.
3. **Harvester guards chased the truck.** `StratUpdateHarvesterGuards` sent every
   guard to `firstHarv->Center_Coord()` on `MISSION_MOVE`, re-issued every 90
   frames (the harvester's pixel coordinate changes constantly), so up to 3 tanks
   per house followed the truck into the base lanes, onto the refinery apron and
   into its path.

Fix (all in LLMStrategist.cpp, module statics only, HouseClass layout frozen):

1. **Outside-base assembly plan.** `StratBuildAssemblyPlan`: picks the best open
   ground cell 3..10 cells from the conyard on the enemy-facing side, 5x5 window
   free of buildings, terrain-passable to tracks, connected to the base over land
   (`StratLandPathExists`), preferably off tiberium; builds up to 16 parking slots
   in a 5x5 window around it (3x3 building-free). Deterministic terrain-only
   checks (own tanks do not invalidate it).
2. **`StratOrderHoldAtAssembly(u, plan, slotUsed, baseX, baseY)`**: assigns the
   nearest free slot (or the slot the tank already stands on), pins
   `ArchiveTarget = slot` and `MISSION_GUARD_AREA`; a tank already parked on its
   slot with no NavCom is left alone (no churn). Used by the TankRush hold branch
   and by `StratOrderDefend` (both now spread over slots outside the base).
   Fallback without a plan: old hold cell, ArchiveTarget still pinned.
3. **Harvester guards hold a fixed post, not the truck.** Near the base (harvester
   within 8 cells of the conyard or in a base zone): the guard holds on its
   assembly slot outside the base (never the refinery apron / passages). Out on
   the ore field: a fixed clear cell 2-3 cells off the truck (preferring the one
   nearest the guard), kept while the truck works the same patch
   (`g_HarvGuardPost[HOUSE_COUNT][3]`, hysteresis radius 6). Orders use
   `MISSION_GUARD_AREA` + `ArchiveTarget = post`; the guard still shoots threats
   in weapon range.
4. **Diagnostics**: `TankRush: house=%d reserve assembly outside base at (%d,%d),
   %d parking slots (conyard at (%d,%d))` (30 s per house).

Build Release|Win32 0 errors; DLL deployed, SHA256 8E5CF8F1... (1,607,680 bytes)
verified on both copies (PDB too).
