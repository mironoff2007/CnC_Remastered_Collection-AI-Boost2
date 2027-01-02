//
// Copyright 2026 AIBoost Project
//
// LLMStrategist.h -- Asynchronous LLM macro-strategist layer on top of AI Boost 3.2.
//
// The game thread never blocks: every ~200 ticks it hands a composite snapshot
// (512x256 RGB + JSON state) to a background worker thread through a
// thread-safe mailbox. The worker compresses the snapshot to PNG in memory,
// queries LM Studio and publishes a StrategicDirective back into the mailbox.
// The game loop reads directives only when they belong to the current match.
//

#ifndef LLMSTRATEGIST_H
#define LLMSTRATEGIST_H

#include <string>
#include <vector>
#include <stdint.h>

class HouseClass;
class AircraftClass;
class VesselClass;
class UnitClass;
class TechnoClass;

//----------------------------------------------------------------------------
// Composite snapshot handed from the game thread to the worker thread.
//----------------------------------------------------------------------------
struct GameSnapshot {
	uint64_t match_id = 0;
	uint64_t snapshot_id = 0;
	int house_id = -1;
	std::vector<uint8_t> rgb_512x256; // Raw RGB buffer (compressed to PNG in background)
	std::string state_json;
};

//----------------------------------------------------------------------------
// Strategic directive published by the LLM and consumed by AI Boost 3.2.
//----------------------------------------------------------------------------
struct StrategicDirective {
	uint64_t match_id = 0;
	bool valid = false;
	// Variants of strategy:
	// "TANK_RUSH", "TANYA_GROUND", "HUNT_HARVESTERS", "AIR_STRIKE", "TANYA_DROP",
	// "DEFEND", "PHASE_INFILTRATION", "CRUISER_SIEGE", "SPY_SABOTAGE", "CHRONO_FLANK",
	// "CHRONOSPHERE"
	std::string strategy = "TANK_RUSH";
	// Variants of air_target_type: "CONYARD", "SILOS_REF", "POWER", "HARVESTERS"
	std::string air_target_type = "CONYARD";
	// AIBoost 26.12 (user): what the ground wave strikes first under
	// TANK_RUSH / TANYA_GROUND: "HARVESTERS" (starve the economy),
	// "BUILDINGS" (grind production) or "UNITS" (destroy the enemy army).
	// The LLM decides; HARVESTERS keeps the previous default behaviour.
	std::string ground_target = "HARVESTERS";
	// Variants of attack_side: "NORTH", "SOUTH", "EAST", "WEST", "NE", "NW", "SE", "SW"
	std::string attack_side = "SOUTH";
	bool build_chinook_tanya = false;
	bool build_air_combat = false;
};

//----------------------------------------------------------------------------
// Strategy codes used by the hot-path queries (atomics, no allocation).
//----------------------------------------------------------------------------
enum LLMStrategyCode {
	LLM_STRAT_NONE = -1,
	LLM_STRAT_TANK_RUSH = 0,
	LLM_STRAT_HUNT_HARVESTERS = 1,
	LLM_STRAT_AIR_STRIKE = 2,
	LLM_STRAT_TANYA_DROP = 3,
	LLM_STRAT_DEFEND = 4,
	LLM_STRAT_PHASE_INFILTRATION = 5,
	LLM_STRAT_CRUISER_SIEGE = 6,
	LLM_STRAT_SPY_SABOTAGE = 7,
	LLM_STRAT_CHRONO_FLANK = 8,
	LLM_STRAT_TANYA_GROUND = 9,
	LLM_STRAT_CHRONOSPHERE = 10,
};

//----------------------------------------------------------------------------
// Lifecycle / integration entry points.
//----------------------------------------------------------------------------

// Called from HouseClass::Init on every new match start: increments the match
// id and invalidates any directive left over from the previous match.
void LLMStrategist_NewMatch(void);

// Per-tick entry point called from HouseClass::AI for AI houses. Throttled
// internally: dispatches a snapshot when >=200 ticks elapsed and the worker
// is idle, and applies the active directive to army orders periodically.
void LLMStrategist_HouseTick(HouseClass* house);

// DLL shutdown: stops and joins the worker thread. Safe to call repeatedly.
void LLMStrategist_Shutdown(void);

//----------------------------------------------------------------------------
// Hot-path queries for production code (AI_Building / AI_Unit / AI_Infantry /
// AI_Aircraft). All of them are lock-free reads of atomics and return false
// when no directive is active or the directive belongs to an old match.
//----------------------------------------------------------------------------
bool LLMStrategist_DirectiveActive(void);

// Returns the current strategy code (LLMStrategyCode) or LLM_STRAT_NONE.
int LLMStrategist_StrategyCode(void);

// True when the active directive is exactly the given strategy code.
bool LLMStrategist_StrategyIs(int code);

// Production-side flags requested by the LLM.
bool LLMStrategist_WantsAirCombat(void);
bool LLMStrategist_WantsChinookTanya(void);
bool LLMStrategist_WantsTanyaDrop(void);   // TANYA_DROP or PHASE_INFILTRATION
bool LLMStrategist_WantsSpySabotage(void); // SPY_SABOTAGE and no dogs near enemy base

// TANYA_GROUND gate: Tanya fights ON FOOT with the tank wave (no Chinook, no
// helipad, no tech centre). True only while the directive is TANYA_GROUND and
// the economy is reliable (income running) with a real tank force already on
// the field. Used by AI_Infantry production and by the ground-push orders.
bool LLMStrategist_WantsTanyaGround(HouseClass* house);

// CHRONOSPHERE trap gate (Allies only): the Chronosphere is queued only while
// the tank line can hold the enemy (a real tank force, at least on par with
// the enemy's) and the economy is healthy enough not to starve the tank spam.
// Consumed by HouseClass::AI_Building's directive-preferred structure loop.
bool LLMStrategist_WantsChronosphere(HouseClass* house);

// AIBoost 30.12: true when the mod's ChronoTrap script owns this house's
// Chronosphere charge (Allied AI under a chrono directive - CHRONOSPHERE /
// CHRONO_FLANK - or in the late game with a healthy economy, mirroring the
// Chronosphere build tie rule). HOUSE.CPP suppresses the vanilla
// Special_Weapon_AI ("Mini Franki") use for those houses so the charge is
// spent on the enemy MCV / ore truck instead of teleporting the bot's own
// MCV / cruiser to a semi-random spot.
bool LLMStrategist_AIChronoTrapOwns(HouseClass* house);

// True when the active directive is a pure ground strategy (TANK_RUSH,
// TANYA_GROUND, HUNT_HARVESTERS). Production gates use it to skip the
// standing tech-centre / helipad / Chinook chain while the house is rushing:
// that chain starves the tank production that wins ground rushes (AIBoost
// 24.12 user feedback). The chain resumes when the strategist picks an air or
// drop strategy (e.g. TANYA_DROP on a water-separated or large map).
// AIBoost 26.12 (user): island maps override the ground-rush doctrine - when
// the two bases sit on separate land masses the ground wave can never reach
// the enemy, so this returns false and the air / navy chains open even while
// the directive still reads TANK_RUSH (tanks keep being built for defence).
bool LLMStrategist_GroundRushActive(void);

// AIBoost 31.12: small-map classification exported for the production gates
// (HOUSE.CPP AI_ExpansionChainAllowed defers / skips the FIX->MCV chain on
// small maps). Per-match cached; false until the map is loaded.
bool LLMStrategist_IsSmallMap(void);

// Island-map detection ("они по сути разделены на островах"): a land BFS from
// our base to the enemy base. True when NO passable land path exists, i.e. the
// bases are water-separated and the match must be played through the air and
// the sea. Cached per match; false until both bases are placed.
bool LLMStrategist_BasesWaterSeparated(HouseClass* house);

// SPEC 2027-01-01 (strategy pipeline): the deterministic Tanya-drop delivery
// algorithm - NO LLM (user: "дроп тани по воздуху или по земле по алгоритмам
// расстояния и наличия дотов вышек огненных"). Updated per house every ~5 s
// from HouseClass::AI (outside the Rule.AIUseLLM gate). Values:
//   -1 = no advice (midgame trigger not reached: 2nd war factory + radar)
//    0 = GROUND - Tanya walks with the tank wave (StratOrderTanyaWalk)
//    1 = AIR    - Chinook drop (Chinook/Tanya production unlocked, drop op runs)
// AIR when the bases are water-separated, farther apart than
// Rule.AIDropAirMaxDist cells (Chebyshev), or the enemy holds at least
// Rule.AIDropAirMinDefenses defensive structures (pillbox / gun turret /
// flame tower / tesla coil).
void LLMStrategist_UpdateDropAdvice(HouseClass* house);
int  LLMStrategist_DropAdvice(HouseClass* house);   // -1 / 0 / 1
bool LLMStrategist_DropAdviceAir(HouseClass* house);
bool LLMStrategist_DropAdviceGround(HouseClass* house);

// SPEC 2027-01-02 (fire-rate micro, round 7): shot-driven target rotation for
// bot tanks. When a tank fires (LLMStrategist_OnTankFired, hooked from
// UnitClass::Firing_AI after Fire_At), the next due tick of
// LLMStrategist_UnitMicroTick switches it to a DIFFERENT legal enemy object
// target within its own primary weapon range (round-robin) and resets its
// reload (Arm = 0) - the bot imitates the human "select group - volley -
// click another target" rhythm (user 02.01: "после каждого выстрела клик на
// другую цель или землю"). Tanks whose TarCom died / was cleared / is a
// fire-at-ground CELL re-acquire a live enemy instead of freezing (the
// "shoots one spot without turret rotation" end-game state). Tanks that did
// not shoot keep the round-5 periodic cadence. Movement / mission / NavCom
// are never touched. Called from HouseClass::AI (!IsHuman, outside the
// Rule.AIUseLLM gate); per-tank pacing and a 16-slot table cap internally.
void LLMStrategist_UnitMicroTick(HouseClass* house);

// AIBoost 02.01 round 7: shot-event hook from UnitClass::Firing_AI
// (UNIT.CPP:877, after a successful Fire_At). Stamps the firing tank's micro
// slot with the current frame so the next UnitMicroTick pass performs a
// volley re-target (+ Arm = 0) on the shorter STRAT_VOLLEY_MIN_FRAMES
// cadence. No-op for non-tank types, human houses and tanks without a micro
// slot. Pure bookkeeping: no behaviour happens here.
void LLMStrategist_OnTankFired(UnitClass* u);

// AIBoost 02.01 (user: "добавь логи моих танков, посмотришь как у игрока то
// работает"): diagnostic hook from TechnoClass::Assign_Target - logs EVERY
// TarCom change of a tank (UNIT_HTANK / UNIT_MTANK / UNIT_MTANK2), human and
// bot alike: `TankTarCom: house=%d human=%d %s tank ID=%d TarCom %c%ld ->
// %c%ld`; kind chars: N = TARGET_NONE, C = cell (fire-at-ground), O = object
// (ID resolved even when the object is dead), ? = other (raw value).
// oldTarget / newTarget are TARGET (= long, DEFINES.H:587). Pure diagnostics:
// no behaviour is changed.
void LLMStrategist_TraceTankTarget(TechnoClass* obj, long oldTarget, long newTarget);

// AIBoost 28.12.2026 (user: "ПОСТОЯННО ЗАГРУЖАЮТСЯ И РАЗГРУЖАЮТСЯ"): ownership
// predicates for the amphibious op, consumed by the vanilla house AI
// (HouseClass::AI_Attack). The vanilla naval loop scattered every LST every
// few seconds (Scatter -> Assign_Destination(random cell) -> legal NavCom) and
// re-parked it on GUARD_AREA; a craft with a legal NavCom or under way answers
// RADIO_NEGATIVE to every docking poll (VESSEL.CPP:1535), so boarding tanks
// dropped out of MISSION_ENTER (FOOT.CPP:1827 Enter_Idle_Mode) and the wave
// flapped load / unload forever instead of filling. The AI must leave op-owned
// craft and their boarders alone:
//   - IsAmphibWaveVessel: v is one of the LSTs the amphib op collects (own
//     VESSEL_TRANSPORT of an AI house on a water-separated map).
//   - IsAmphibBoarder: u is a tank walking to board one of those LSTs.
bool LLMStrategist_IsAmphibWaveVessel(VesselClass* v);
bool LLMStrategist_IsAmphibBoarder(UnitClass* u);

// Water-transport landing gate (island maps, SPEC 2026-12-26-water-transport-
// landing): true when this house should force-build LST transports for the
// amphibious operation - bases water-separated, LLM layer on, a living naval
// dock exists, the LST is buildable and not on the production-failure ban
// list. Consumed by HouseClass::AI_Vessel ahead of the naval-war counters and
// the 90% skip. The live-LST cap (wave size, 27.12.2026: 3 craft loaded and
// unloaded as one wave) is checked by the caller.
bool LLMStrategist_AmphibOpArmed(HouseClass* house);

// Live own-LST count matching the amphib wave enumeration (alive, own house,
// not in limbo) - used by the AI_Vessel force-build gate. 27.12.2026: the old
// Is_Recruitable-based count saw 0 next to living GUARD-mission LSTs and
// over-built transports.
int LLMStrategist_CountLiveTransports(HouseClass* house);

// Fleet target for the forced-LST gate (AIBoost 28.12.2026): ceil(stranded
// home-island tanks / 5), clamped to [3, 8]. One LST carries 5 tanks, so a
// large stranded tank army needs more than the old fixed 3 transports.
int LLMStrategist_DesiredTransports(HouseClass* house);

//----------------------------------------------------------------------------
// Air-wing pad doctrine gates (consumed by HouseClass::AI_Building).
//----------------------------------------------------------------------------

// Economy is healthy: a refinery with at least one living harvester, ore not
// exhausted and the power grid not browned out.
bool LLMStrategist_EconomyHealthy(HouseClass* house);

// Army parity: our combat vehicle count is sufficient - equal to or greater
// than the enemy's ("соразмерна с противником или больше").
bool LLMStrategist_ArmyAtLeastEnemy(HouseClass* house);

// Airstrip / combat air-wing expansion gate. True only when the economy is
// strong (healthy income with at least two refineries), at least two war
// factories exist, at least ten tanks have been built, the base is not under
// attack, our tank/vehicle force is at least on par with the enemy (an enemy
// tank rush is unlikely), and the house is not in a rush/turtle personal mode
// or LLM DEFEND strategy. Explicit AIR_RUSH personal mode (4) is allowed.
bool LLMStrategist_AirWingExpansionAllowed(HouseClass* house);

// Required size of a homogeneous strike wave for this house's air force:
// Rule.AIStrikeWaveMin planes of ONE combat type (MiG / Longbow / Hind), plus
// Rule.AIStrikeSamMarginPerSite extra per enemy SAM/AA site. AI_Aircraft keeps
// each type's pool topped up to this number; StratOrderAirStrike only launches
// a strike when one type has at least this many ready planes.
int LLMStrategist_StrikeWaveSize(HouseClass* house);

// AIBoost 27.12: threat-aware firing-spot picker for AI attack helicopters.
// Same ring geometry as AircraftClass::Good_Fire_Location, but every candidate
// is scored by clearance from enemy AA (SAM sites, AA guns, rocket soldiers) -
// both the firing spot itself and the straight approach corridor - so the
// heli attacks from the least defended side instead of hovering straight over
// the guns. The target is passed and returned as a TARGET value in a long
// (keeps this header free of game headers); returns 0 (TARGET_NONE) when there
// is no enemy AA to avoid - the caller must then fall back to the stock
// AircraftClass::Good_Fire_Location.
long LLMStrategist_GoodFireLocation(AircraftClass* a, long target);

// Full directive copy (thread-safe). Returns false when none is active.
bool LLMStrategist_TryGetDirective(StrategicDirective& out);

// Resolves the active directive's priority target (air_target_type) to the
// actual enemy object (TARGET value, passed as long to avoid game headers).
// Returns false when there is no active directive or no valid target.
bool LLMStrategist_GetPriorityTargetForHouse(HouseClass* house, long& out);

// True when the active directive wants the given StructType built with
// high priority (takes an int so callers do not need LLMStrategist.h to
// include the game enum headers).
bool LLMStrategist_PrefersStructure(int struct_type);

//----------------------------------------------------------------------------
// One-shot radar tactic plan (Phase 1: USSR only).
//
// The moment a Soviet AI house puts its radar up (BQuantity[STRUCT_RADAR] >= 1,
// queued or built) the game thread hands a composite snapshot (map image +
// state JSON) to a dedicated worker thread which asks the LLM to rank three
// support tactics for the rest of the match:
//   RADAR_TACTIC_TANYA_DROP  - Chinook + Tanya drop (helipad + tech centre)
//   RADAR_TACTIC_MIG_SQUAD   - 6-MiG airstrip wing (no tech centre needed)
//   RADAR_TACTIC_NAVAL_PUSH  - missile-sub naval push (tech centre + sub pen)
// The ranked plan is published ONCE per house per match and never refreshed
// (no flapping). It steers construction/production priorities only; the
// periodic strategist directive keeps steering army orders. On conflict the
// plan wins for build gates.
//----------------------------------------------------------------------------

// enum RadarTacticCode {
	// RADAR_TACTIC_NONE       = 0,
	// RADAR_TACTIC_TANYA_DROP = 1,
	// RADAR_TACTIC_MIG_SQUAD  = 2,
	// RADAR_TACTIC_NAVAL_PUSH = 3,
// };

// Game-thread entry point, called from HouseClass::AI while the radar is up.
// One-shot per house per match (internally masked); Allied houses and rush
// doctrines (personal modes 3/4/5) are skipped and logged. Returns true when
// a request was started by this call. Never blocks.
// bool LLMStrategist_RequestRadarTacticPlan(HouseClass* house);

// True when this house was already evaluated for the radar plan in this match
// (request started or deliberately skipped) - used by the trigger to avoid
// re-entry.
// bool LLMStrategist_RadarPlanRequested(HouseClass* house);

// True when a ranked radar tactic plan is published for the current match.
// bool LLMStrategist_RadarPlanActive(void);

// Rank (1 = execute first .. 3) of the given RadarTacticCode in the active
// plan; 0 when the tactic is not part of the plan or no plan is active.
// int LLMStrategist_RadarPlanRank(int tactic_code);

//----------------------------------------------------------------------------
// SPEC 2026-12-30: shared base/enemy finders, exposed for the start-of-match
// infantry-rush decision in HOUSE.CPP (thin public wrappers over the
// file-local helpers so the base-cell / enemy-pick logic stays in one place).
//----------------------------------------------------------------------------

// Base anchor cell of a house (world coords): its construction yard, else the
// centroid of its living buildings. False when the house has nothing placed.
bool LLMStrategist_FindBaseCell(HouseClass* h, int& wx, int& wy);

// The house's main enemy: the non-ally house with the strongest presence
// (construction yard > any building > ground forces > none); ties broken by
// the game's own Enemy designation. May return a house with no buildings yet
// (early match) - callers must handle that.
HouseClass* LLMStrategist_FindMainEnemy(HouseClass* h);

//----------------------------------------------------------------------------
// AIBoost 01.01 (user test): wall-breach farm routing. StratWallBreach
// (LLMStrategist.cpp) breaches the wall gate sealing a gem vault and
// registers ONE harvester of the house as its farmer. Goto_Tiberium (UNIT.CPP)
// consults this so the HOME/SCOUT harvester split - which on its own keeps
// every track on base ore / gems within AIHarvesterGemNearRadius - does not
// leave the breached vault untouched (user: "пробивает, а трак туда не
// запускает"). Returns the registered gem cell (as long; 0 = none) for the
// given harvester of the given house, else 0. int/long keep this header free
// of game headers.
//----------------------------------------------------------------------------
long LLMStrategist_BreachFarmGem(int houseID, int harvID);

#endif // LLMSTRATEGIST_H