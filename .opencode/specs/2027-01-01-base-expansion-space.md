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
