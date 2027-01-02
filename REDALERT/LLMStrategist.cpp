//
// Copyright 2026 AIBoost Project
//
// LLMStrategist.cpp -- Asynchronous LLM macro-strategist layer on top of AI Boost 3.2.
//
// The game thread never blocks on the network. Every ~200 game ticks it builds a
// composite snapshot (512x256 RGB image + JSON state) and hands it to a
// long-lived background worker thread through a mutex-protected mailbox.
// The worker compresses the RGB buffer to PNG in memory with stb_image_write,
// queries LM Studio (OpenAI compatible /v1/chat/completions), parses the JSON
// directive and publishes it back to the game loop. Directives are tagged with
// the match id and discarded when the scenario changes.
//

#include <string>
#include <vector>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <process.h>
#include <mutex>
#include <condition_variable>

#include "function.h"
#include "externs.h"
#include "LLMStrategy.h"
#include "LLMStrategist.h"
#include "AIBOOST_LOG.H"

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

#pragma warning(push, 0)
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#pragma warning(pop)

//============================================================================
// Shared mailbox state
//============================================================================

static std::mutex					g_MailboxMutex;
static std::condition_variable		g_MailboxCv;

static bool							g_WorkerStop = false;
static bool							g_HasPendingSnapshot = false;
static GameSnapshot					g_PendingSnapshot;
static StrategicDirective			g_ActiveDirective;
static HANDLE						g_WorkerThread = NULL;
static bool							g_WorkerShutdown = false;

// Lock-free values read on the game hot path.
static volatile LONG	g_CurrentMatchId = 0;
static volatile LONG	g_DirectiveMatchId = 0;
static volatile LONG	g_DirectiveValid = 0;
static volatile LONG	g_DirectiveStrategy = LLM_STRAT_NONE;
static volatile LONG	g_DirectiveFlags = 0;
static volatile LONG	g_DogsNearBase = 0;
static volatile LONG	g_WorkerBusy = 0;
static volatile LONG	g_SnapshotCounter = 0;
static volatile LONG	g_RetryNotBeforeTick = 0;
static volatile LONG	g_LastSnapshotFrame = -1000000;
static volatile LONG	g_LastOrderFrame[HOUSE_COUNT];
static volatile LONG	g_ActiveHouseId = -1;
static volatile LONG	g_DirectivePublishedMs = 0;

// SPEC 2027-01-01 (strategy pipeline): the deterministic Tanya-drop delivery
// advice - purely algorithmic, NO LLM. Per house: -1 = no advice (midgame
// trigger not reached), 0 = GROUND (Tanya walks with the wave), 1 = AIR
// (Chinook drop). Recomputed at most every ~5 s by LLMStrategist_UpdateDropAdvice
// (called from HouseClass::AI, outside the Rule.AIUseLLM gate). The match stamp
// invalidates stale values after a new match starts.
static volatile LONG	g_DropAdvice[HOUSE_COUNT];
static volatile LONG	g_DropAdviceMatch[HOUSE_COUNT];
static ULONG			g_DropAdviceTick[HOUSE_COUNT];

// One-shot radar tactic plan (USSR). Asked once per house per match when the
// radar goes up; the worker thread publishes a ranked 3-tactic plan that is
// never refreshed. The plan only steers build/production priorities.
// static volatile LONG	g_RadarPlanAskedMask = 0;            // bit per house: evaluated (started or skipped)
// static volatile LONG	g_RadarPlanBusy = 0;                // a plan worker thread is in flight
// static volatile LONG	g_RadarPlanActive = 0;              // ranked plan published
// static volatile LONG	g_RadarPlanMatchId = 0;             // match id the plan belongs to
// static volatile LONG	g_RadarPlanHouseId = -1;            // house the plan was requested for
// static volatile LONG	g_RadarPlanRanks[4] = {0, 0, 0, 0}; // [1..3] -> RadarTacticCode
// static HANDLE			g_RadarPlanThread = NULL;          // joined at shutdown
// Per-house time (ms) before the next Tanya drop may begin loading again.
static DWORD			g_TanyaDropReadyMs[HOUSE_COUNT] = {0};

// Tanya-drop recall / diagnostics state (per house).
// g_TanyaDropIdleSinceMs: when the house's Chinook first became "idle at base"
// (empty, landed, near the air base). 0 = not idle. Once idle for a long time
// the drop logic may recall even a Tanya who is engaged in combat, so a prepared
// Chinook is never left sitting around while Tanys fight elsewhere.
// g_TanyaDropLoaded: true while any Chinook of this house carries cargo. Used to
// log the drop lifecycle (LOADED -> COMPLETE / LOST) exactly once.
// g_TanyaRecallLogMs / g_TanyaDropIdleLogMs: throttles for the recall and the
// idle/blocked log lines.
static DWORD			g_TanyaDropIdleSinceMs[HOUSE_COUNT] = {0};
static bool				g_TanyaDropLoaded[HOUSE_COUNT] = {0};
static DWORD			g_TanyaRecallLogMs[HOUSE_COUNT] = {0};
static DWORD			g_TanyaDropIdleLogMs[HOUSE_COUNT] = {0};
// g_TanyaDropHeightLogMs: throttle for the "Chinook airborne, routing home" log.
static DWORD			g_TanyaDropHeightLogMs[HOUSE_COUNT] = {0};
// g_TanyaDropParkLogMs: throttle for the "moving Chinook off the helipad" log.
static DWORD			g_TanyaDropParkLogMs[HOUSE_COUNT] = {0};
// g_TanyaDropNoDestLogMs: throttle for the "loaded but no enemy destination" log.
static DWORD			g_TanyaDropNoDestLogMs[HOUSE_COUNT] = {0};
// g_TanyaDropHoldSinceMs: when the loaded Chinook's drop was first held because
// no landing cell clear of enemy AA existed (0 = not holding). After
// TANYA_DROP_HOLD_MS of continuous holding the drop is forced at the
// least-bad cell so the cycle can never stall forever.
// g_TanyaDropHoldLogMs: throttle for the "holding drop - no LZ clear of AA" log.
static DWORD			g_TanyaDropHoldSinceMs[HOUSE_COUNT] = {0};
static DWORD			g_TanyaDropHoldLogMs[HOUSE_COUNT] = {0};
// g_AirStrikeHoldSinceMs / g_AirStrikeHoldLogMs: AA-aware launch gate for
// MIG strike waves (StratStrikeCorridorGate) - while the straight
// airbase->target corridor crosses enemy AA the launch is held (and logged),
// then forced after AIR_STRIKE_AA_HOLD_MS so the air wing never stalls.
static DWORD			g_AirStrikeHoldSinceMs[HOUSE_COUNT] = {0};
static DWORD			g_AirStrikeHoldLogMs[HOUSE_COUNT] = {0};

// Amphibious landing operation (per house; island maps - SPEC
// 2026-12-26-water-transport-landing). When the two bases are water-separated
// the AI force-builds LSTs (HouseClass::AI_Vessel gate below) and ferries combat
// vehicles across the water as ONE WAVE (user 27.12: "загружает только один
// транспорт, надо все пачкой загрузить и все разгрузить"): every live own LST
// boards at the home shore (each gets its own mooring slot from a pool near the
// dock), the wave commits together (all full, or the 25 s freeze window expired
// -> sail partial), sails to ONE shared landing cell and unloads together; when
// every craft is empty the discharged tanks attack and the fleet sails home to
// reload. The op is derived statelessly from the LSTs' condition each order
// tick; the cached cell and timers below only keep the destination stable and
// provide stuck diagnostics.
// landing:       water cell next to the enemy bank the tanks are unloaded onto.
// hadLst:        true once the op ever had a live LST. Distinguishes "game just
//                started, first LST still under construction" (the conditional
//                defer gate must NOT fire - the force-build gate has to run)
//                from "all LSTs lost" (gate consults the need check below).
// LST production after a total LST loss is CONDITIONAL, not a blind timer
// (user 27.12: "три минуты слишком много. Транспорт надо строить, если есть
// танки, которые остались на острове и не могут двигаться, а кораблей
// достаточно, больше чем у противника или они далеко"): the AI_Vessel gate
// keeps forcing LSTs only while StratAmphibNeedsTransports says the stranded
// home-island tanks still need a fleet AND our naval situation is safe
// (more vessels than the enemy, or the enemy fleet is far away). No stranded
// tanks or a dominating nearby enemy fleet -> the dock builds other naval.
// waveCommitted: the wave is in TRANSIT / UNLOAD (false = still gathering at
//                the home shore).
// noProgressMs:  when total wave cargo froze while NO boarder was walking
//                (0 = moving / full): 60 s in that state and the wave commits
//                with what it has - the handshake is dead and the 30 s
//                reposition cycle cannot fix an empty boarding queue.
// gatherSinceMs: when the current GATHER started (0 = none): a hard 240 s cap
//                after which the wave sails even if it never filled.
// gatherOrders:  board orders issued since the current GATHER started
//                (diagnostics - "orders keep flowing but no boarder walks"
//                vs "no orders at all" is the 28.12 PARTIAL-commit mystery).
// stuckTgt / stuckMs: per wave-slot blocked-approach tracker (28.12 rewrite:
//                a craft that is stopped at the shore but CANNOT reach its
//                assigned slot - a sister blocks the last cells - used to
//                hover forever outside the `atHome && atShore` gate, so it
//                never got board orders and the wave stall-committed PARTIAL;
//                after 20 s blocked the craft is pinned where it stands and
//                boards from there).
// stuckSinceMs / repositionMs: boarder-jitter handling (user 27.12: "иногда
//                танки дергаются туда-сюда и не загружаются, тогда надо
//                подвинуть и снова попытаться загрузить"): when no cargo
//                attaches for 30 s while boarders are en route, every boarder
//                is moved to a fresh approach cell next to its LST
//                (repositionMs) and the board orders pause for an 8 s grace so
//                the fresh handshake can run from the new position.
// repositionFails / lastRepositionCargo (28.12.2026, user: "отправил, но
//                долго стояли"): dead-handshake escalation. A reposition that
//                produces NO cargo gain increments the streak; streak 1 ->
//                relocate the dead LSTs to free mooring slots
//                (StratAmphibRelocateStuckLSTs), streak 2 -> commit PARTIAL
//                instead of burning the whole 240 s cap. The 28.12 game lost
//                ~2.5 min this way: LST#2 stacked on its sister's cell, four
//                boarders polled RADIO_DOCKING for two minutes (the LST holds
//                radio contact with ONE tank and answers everyone else
//                "standby" ROGER - VESSEL.CPP:1546-1570) while the stall timer
//                stayed disarmed (boarders > 0) and only the cap saved the wave.
// homeT[w]: sticky per-slot mooring target - a relocated craft keeps its new
//                free slot as home for the wave so the gather gate does not
//                drag it straight back (TARGET_NONE = use the pool assignment).
// sailTgt/sailMs[w]: mooring target of the current sail attempt and when the
//                craft started failing to reach it (28.12.2026, user:
//                "транспорт стоит и не понятно почему"). A craft whose path to
//                the slot fails has its NavCom cleared by the engine
//                (DRIVE.CPP:999) and falls back to MISSION_GUARD
//                (VESSEL.CPP:1426); the gather gate now notices the stall
//                after 8 s and BFS-rescues it to another reachable shore cell
//                (StratFindReachableShoreCell) - the 22:38 game had LST#2 sit
//                at (38,69) homeDist=1 atShore=0 mission=5 navcom=0 for the
//                whole gather phase while 126 clean tanks waited.
// homeWho[w] / landWho[w]: the craft target the sticky home / per-LST landing
//                cell was assigned for; if the wave slot now holds a different
//                craft (a sister died and the sorted slot order shifted) the
//                target is dropped and re-derived. The radio-contact deadlock
//                is handled by StratAmphibBreakStaleContact: the LST only
//                coordinates the ONE tank it holds radio contact with and
//                answers every other poller "standby" ROGER (VESSEL.CPP:1546-
//                1570), so a partner that is no longer a boarding tank of this
//                craft would freeze the handshake forever.
// landT[w]: per-LST landing cell (28.12.2026): the whole fleet used to sail to
//                ONE shared cell and stack on the beach - the stacked craft's
//                UNLOAD kept aborting because every standable adjacent cell was
//                occupied by the sister's disembarking tanks
//                (VesselClass::Desired_Load_Dir, VESSEL.CPP:1721). Each LST now
//                gets a distinct reachable shore cell near the shared landing.
// Waves can grow past the original 3-craft fleet (28.12.2026, user: "танков
// огромное количество ... и его мало так"): the fleet target scales with the
// stranded home-island tank count (LLMStrategist_DesiredTransports), so the
// per-slot trackers are sized for a 12-craft ceiling.
#define STRAT_AMPH_MAX 12
struct StratAmphibOpState {
	TARGET landing;           // shared enemy-bank discharge cell (TARGET_NONE = not picked yet)
	DWORD lastLogMs;          // throttle for the waiting / stuck diagnostic logs
	DWORD loadSinceMs;        // UNLOAD-stuck window start (committed phase, 0 = none)
	DWORD loadAttempts;       // consecutive stuck loading windows (R3.2 diagnostics)
	DWORD transitSinceMs;     // when the wave committed to sailing (diagnostics)
	DWORD noProgressMs;       // when cargo froze with no boarder walking (0 = moving / full)
	DWORD gatherSinceMs;      // when the current GATHER started (0 = none); 240 s cap
	DWORD gatherOrders;       // board orders issued since the current GATHER started
	TARGET stuckTgt[STRAT_AMPH_MAX]; // per wave slot: craft whose approach is blocked (TARGET_NONE = none)
	DWORD stuckMs[STRAT_AMPH_MAX];   // when that craft has been blocked (0 = not blocked)
	DWORD stuckSinceMs;       // when loading progress stalled (0 = not stalled)
	DWORD repositionMs;       // last boarder-reposition event (0 = never; 8 s grace)
	int lastCargo;            // last observed total wave cargo (progress detection)
	int repositionFails;      // consecutive repositions with no cargo gain (dead-handshake escalation)
	int lastRepositionCargo;  // wave cargo baseline for the reposition-gain check
	// AIBoost 29.12.2026 (round 8): committed-wave cargo-stall rescue. The
	// release gate requires EVERY craft empty (allEmpty); one craft stuck on the
	// enemy bank with cargo > 0 (discharge placement blocked by a sister's tanks,
	// or the engine UNLOAD->GUARD flip) blocks the release forever and the NEXT
	// wave never loads (user 21:21 "не загружает следующую волну, танков огромное
	// количество"). rescueCargo / rescueSinceMs track when the committed wave's
	// total cargo last moved; once a craft is already at the landing cell and the
	// cargo has not moved for RESCUE_STALL_MS the wave is force-released anyway.
	int rescueCargo;          // committed-wave total cargo at rescueSinceMs
	DWORD rescueSinceMs;      // when that cargo level was reached (0 = none)
	TARGET homeT[STRAT_AMPH_MAX];    // sticky per-slot mooring target (relocation; TARGET_NONE = pool slot)
	TARGET homeWho[STRAT_AMPH_MAX];  // craft target homeT was assigned for
	TARGET sailTgt[STRAT_AMPH_MAX];  // mooring/landing target of the current sail attempt
	DWORD sailMs[STRAT_AMPH_MAX];    // when the craft started failing to reach sailTgt (0 = none)
	DWORD unloadDiagMs[STRAT_AMPH_MAX]; // last UNLOAD-state engine dump for this slot (0 = none)
	DWORD gatherDiagMs[STRAT_AMPH_MAX]; // last GATHER-phase engine dump for this slot (0 = none)
	TARGET landT[STRAT_AMPH_MAX];    // per-LST landing cell (TARGET_NONE = st.landing)
	TARGET landWho[STRAT_AMPH_MAX];  // craft target landT was assigned for
	// AIBoost 29.12.2026 (round 7): the 19:30 test ordered UNLOAD every 1-2 s
	// yet every dump showed mission=5 queue=-1 cargo=2 door closed freeCell=1 -
	// a state the engine cannot legitimately leave UNLOAD from (both GUARD paths
	// in Mission_Unload require How_Many()==0, VESSEL.CPP:1857 / 1954). The
	// contradiction (fresh cargo=2 vs a GUARD snapshot) can only be resolved with
	// runtime data, so these trackers catch the flip in the act: seenCargo /
	// seenWho log EVERY How_Many() change per craft (catches a transient 2->0->2
	// discharge+re-board the 5 s dump misses), and orderedUnloadMs stamps when
	// UNLOAD was last queued so the next tick's enriched order line is a
	// post-flip snapshot at 1-2 s resolution.
	int    seenCargo[STRAT_AMPH_MAX];     // last observed How_Many per slot (-1 = unknown)
	TARGET seenWho[STRAT_AMPH_MAX];       // craft that seenCargo was read for (identity guard)
	DWORD  orderedUnloadMs[STRAT_AMPH_MAX]; // when UNLOAD was last queued per slot (0 = none)
	// AIBoost 29.12.2026 dead-handshake relocate bounce guard: the 29.12 log
	// shows two stuck LSTs swapping the SAME two adjacent pool cells forever
	// ((41,70)->(42,70) then back, (32,67)<->(32,68), (40,63)<->(41,63)) while
	// cargo stayed frozen - the nearest-free-cell pick walks a craft straight
	// back to the cell it was just pushed out of. relocFromT / relocToT remember
	// the previous origin / destination cell (excluded from the next pick) and
	// relocN caps the relocations per craft per gather.
	TARGET relocFromT[STRAT_AMPH_MAX];
	TARGET relocToT[STRAT_AMPH_MAX];
	int relocN[STRAT_AMPH_MAX];
	// AIBoost 29.12.2026 (round 9): per-slot staged-tank ownership. The engine
	// keeps a MOVE walker's NavCom set while it is blocked, and the serial
	// pipeline slot is held by that walker - but two LSTs moored 2 cells apart
	// SHARE the adjacency ring (cell (83,62) is within 1 of both (82,62) and
	// (84,62)), so the old "any MOVE tank with NavCom within 1" scan let craft
	// B hold ITS slot with craft A's walker: B never designated again (22:45
	// test: id=5 frozen at cargo=1/5 for 2 min with 4 free slots and 46 clean
	// tanks, entering=0). stagedT[w] records the tank THIS craft designated;
	// only that tank holds the slot. stagedMs[w] stamps the designation so a
	// walker blocked > 20 s (the engine never clears NavCom while blocked, and
	// the wave-level 30 s watchdog is masked while ANY sister keeps loading)
	// is released instead of holding the slot forever.
	TARGET stagedT[STRAT_AMPH_MAX];
	DWORD stagedMs[STRAT_AMPH_MAX];
	// AIBoost 30.12.2026 (round 10): reload-freeze escape + designation
	// telemetry. stagedLogMs throttles the per-craft designation read-back
	// log (the 23:38 freeze showed 259 board orders with entering=0 / radio=0
	// and NO per-order trace - the log must say what state the designated
	// tank is in right after the order). emptyStallMs / emptyRelocMs mirror
	// the cargo>0 stall window for the EMPTY case: after discharging, the
	// fleet re-boards at home and the 23:38 test froze there - cargo 0 for
	// 2+ min while board orders flowed - and NO watchdog could fire (the 30 s
	// reposition cycle needs boarders > 0, the stall window needs totalCargo >
	// 0, only the 240 s cap remained). emptyStallMs starts the window once
	// orders flow with zero cargo and zero boarders; at 45 s the craft are
	// force-relocated to fresh mooring slots (geometry reset, one shot per
	// gather); at 120 s the empty wave commits so the fleet cycles instead of
	// freezing the whole op.
	DWORD stagedLogMs[STRAT_AMPH_MAX];
	DWORD emptyStallMs;
	DWORD emptyRelocMs;
	// AIBoost 30.12.2026 (round 12, Fix A): persistent designation ownership.
	// The 11:11 test root-caused the reload stall: clustered LSTs all take
	// cands[0] (nearest tank), so 4 crafts designated the SAME tank every
	// 90-frame tick (71 MOVE designations on id=145 in 3 min) and the
	// conflicting Assign_Destination calls thrashed its NavCom (the engine
	// cleared it on a failed path -> navcomLegal=0 samples) while the sweeps
	// re-parked the tank on GUARD_AREA - MissionClass::Assign_Mission is a
	// single-slot queue (MISSION.CPP:385-387), so the queued MOVE kept getting
	// overwritten and never promoted (mission stuck at 10 for 3 min) and the
	// staged scan (requires Mission==MOVE) could not hold the slot. The
	// round-11 state checks (queue/NavCom/radio) go false exactly in the
	// NavCom-cleared window, which is when the protection is needed most.
	// desTank[w] / desId[w] / desMs[w] / desWho[w] record the tank THIS slot
	// designated: the picker skips tanks a DIFFERENT slot owns (contention),
	// IsAmphibBoarder treats a fresh record as owned regardless of the
	// transient mission / NavCom state, and the sweep drops records on death /
	// recycling / slot loss / TTL. desMs is stamped ONCE per tank (a re-
	// designation of the same tank keeps it) so a tank that never became a
	// walker pins its craft for at most STRAT_AMPH_DES_PIN_MS before the
	// picker moves on to the next candidate.
	UnitClass* desTank[STRAT_AMPH_MAX];
	int desId[STRAT_AMPH_MAX];
	DWORD desMs[STRAT_AMPH_MAX];
	TARGET desWho[STRAT_AMPH_MAX];
	// Round 12, Fix B: per-slot UNLOAD-jam window - a craft sitting at its
	// landing cell with cargo whose Desired_Load_Dir finds no free adjacent
	// cell (freeCell=0; the beachhead clogged with wave-1 landed tanks) is
	// re-destined to a fresh shore cell with a standable AND unoccupied
	// adjacent cell after STRAT_AMPH_UNLOAD_JAM_MS instead of waiting for the
	// 90 s force-rescue.
	DWORD unloadJamMs[STRAT_AMPH_MAX];
	bool hadLst;              // the op ever had a live LST (gate: first-LST vs loss)
	bool waveCommitted;       // the wave is in TRANSIT / UNLOAD (false = gathering)
	StratAmphibOpState() : landing(TARGET_NONE), lastLogMs(0), loadSinceMs(0),
		loadAttempts(0), transitSinceMs(0),
		noProgressMs(0), gatherSinceMs(0), gatherOrders(0), stuckSinceMs(0), repositionMs(0),
		lastCargo(0), repositionFails(0), lastRepositionCargo(0),
		rescueCargo(0), rescueSinceMs(0),
		emptyStallMs(0), emptyRelocMs(0),
		hadLst(false), waveCommitted(false) {
		for (int i = 0; i < STRAT_AMPH_MAX; i++) {
			stuckTgt[i] = TARGET_NONE; stuckMs[i] = 0;
			homeT[i] = TARGET_NONE; homeWho[i] = TARGET_NONE;
			sailTgt[i] = TARGET_NONE; sailMs[i] = 0; unloadDiagMs[i] = 0; gatherDiagMs[i] = 0;
			landT[i] = TARGET_NONE; landWho[i] = TARGET_NONE;
			seenCargo[i] = -1; seenWho[i] = TARGET_NONE; orderedUnloadMs[i] = 0;
			relocFromT[i] = TARGET_NONE; relocToT[i] = TARGET_NONE; relocN[i] = 0;
			stagedT[i] = TARGET_NONE; stagedMs[i] = 0; stagedLogMs[i] = 0;
			desTank[i] = NULL; desId[i] = 0; desMs[i] = 0; desWho[i] = TARGET_NONE;
			unloadJamMs[i] = 0;
		}
	}
};
static StratAmphibOpState g_AmphibOp[HOUSE_COUNT];

//----------------------------------------------------------------------------
// AIBoost 30.12.2026 (round 12, Fix A): designation-table helpers - persistent
// per-slot ownership of a designated boarder (see the StratAmphibOpState
// comment). A record is FRESH while the tank pointer is still the same live
// unit (engine objects are recycled through limbo, so the id guards against
// pointer reuse), the slot still holds the craft it was recorded for, and the
// record has not expired (STRAT_AMPH_DES_TTL_MS). desMs is stamped once per
// tank: re-designating the SAME tank keeps the original stamp so the pin
// timer (STRAT_AMPH_DES_PIN_MS) measures the FIRST failed designation.
//----------------------------------------------------------------------------
#define STRAT_AMPH_DES_TTL_MS 120000
#define STRAT_AMPH_DES_PIN_MS 60000

static void StratAmphibDesRecord(StratAmphibOpState& st, int w, UnitClass* tank,
	TARGET lstTgt, DWORD nowMs)
{
	if (st.desTank[w] == tank && st.desId[w] == (tank != NULL ? tank->ID : 0)) return;
	st.desTank[w] = tank;
	st.desId[w] = tank != NULL ? tank->ID : 0;
	st.desMs[w] = nowMs;
	st.desWho[w] = lstTgt;
}

static bool StratAmphibDesFresh(const StratAmphibOpState& st, int w, UnitClass* tank, DWORD nowMs)
{
	if (st.desTank[w] == NULL || st.desMs[w] == 0 || tank == NULL) return false;
	if ((LONG)(nowMs - st.desMs[w]) >= STRAT_AMPH_DES_TTL_MS) return false;
	return st.desTank[w] == tank && st.desId[w] == tank->ID;
}

// True when a DIFFERENT slot of this wave holds a fresh designation on tank -
// the picker must not fight its sister for the same boarder (11:11 test: 4
// clustered LSTs on one tank).
static bool StratAmphibDesOwnedElsewhere(const StratAmphibOpState& st, int w,
	UnitClass* tank, DWORD nowMs)
{
	for (int s = 0; s < STRAT_AMPH_MAX; s++) {
		if (s == w) continue;
		if (StratAmphibDesFresh(st, s, tank, nowMs)) return true;
	}
	return false;
}

// True when THIS slot's own designation of tank has failed to produce any
// boarding state for STRAT_AMPH_DES_PIN_MS (never became a MOVE walker /
// ENTER poller): the picker stops re-picking it as a FAR candidate so one
// zombie tank cannot pin the craft forever. Arrived walkers (dist <= 2,
// awaiting the ENTER handshake from an idle position) are exempt - the caller
// applies the dist > 2 guard.
static bool StratAmphibDesPinned(const StratAmphibOpState& st, int w,
	UnitClass* tank, DWORD nowMs)
{
	if (!StratAmphibDesFresh(st, w, tank, nowMs)) return false;
	return (LONG)(nowMs - st.desMs[w]) >= STRAT_AMPH_DES_PIN_MS;
}

// CHRONOSPHERE trap script (per house). When the Chronosphere is charged but
// the enemy has no MCV on the field and owns a repair depot, the enemy can
// rebuild an MCV - the trap then waits up to 2x the MCV build time before it
// settles for an ore truck. g_ChronoTrapWaitActive: a wait window is open.
// g_ChronoTrapWaitUntilMs: GetTickCount() deadline of the window (DWORD wrap
// is handled with the (LONG)(now - until) < 0 idiom used elsewhere here).
static bool				g_ChronoTrapWaitActive[HOUSE_COUNT] = {false};
static DWORD			g_ChronoTrapWaitUntilMs[HOUSE_COUNT] = {0};

// AIBoost 27.12: AA detour for MIG strike waves (user: "I place AA below the base
// and wait for a flank or rear approach - the AI instead flies straight in from the south").
// Straight-line flight cannot bend around a SAM belt, so a wave whose direct
// airbase->target corridor is hot flies a two-leg detour instead: base ->
// stageCell (flank of the target, outside every AA reach) -> target. While
// the planes are on leg 1 the wave is phase==STRAT_WAVE_STAGING;
// StratStageSwitchTick flips each plane to MISSION_ATTACK once it is near
// stageCell, so the target is approached from the least defended side.
#define STRAT_WAVE_DIRECT  0
#define STRAT_WAVE_STAGING 1

// Persistent per-house strike wave: once launched, every armed plane of the
// chosen type is re-tasked onto the SAME target every AI order tick until the
// target dies or the pack is out of ammo. Keeping this state avoids the old
// "ready count dropped after the first plane fired -> abandon the rest" bug.
struct StratAirWaveState {
	AircraftType type;
	TARGET target;
	bool active;
	int phase;          // STRAT_WAVE_DIRECT / STRAT_WAVE_STAGING
	CELL stageCell;     // detour cell (valid while phase == STRAT_WAVE_STAGING)
	DWORD launchMs;     // wave order time (staging timeout safety net)
	StratAirWaveState() : type(AIRCRAFT_NONE), target(TARGET_NONE), active(false),
		phase(STRAT_WAVE_DIRECT), stageCell(0), launchMs(0) {}
};
static StratAirWaveState g_AirWave[HOUSE_COUNT];

// Directive flag bits (computed once by the worker when publishing).
#define STRAT_FLAG_AIR_COMBAT		(1L << 0)
#define STRAT_FLAG_CHINOOK_TANYA	(1L << 1)
#define STRAT_FLAG_TANYA_DROP		(1L << 2)

// Minimum time a strategy is kept before the LLM may replace it with a different
// one. Without this the worker (polling every few seconds) flipped TANK_RUSH <->
// DEFEND every turn and no multi-step plan (build helipad -> Chinook -> Tanya ->
// drop) could ever finish.
#define STRAT_MIN_HOLD_MS			90000UL
// How many game frames between LLM strategy snapshots. 200 frames was ~5 s and
// caused strategy flapping; 600 frames gives the macro layer time to act.
#define STRAT_SNAPSHOT_INTERVAL_FRAMES	600

//============================================================================
// Small helpers
//============================================================================

static inline int StratClampInt(int v, int lo, int hi)
{
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

static inline bool StratCellInBounds(int cx, int cy)
{
	if (Map.MapCellWidth <= 0 || Map.MapCellHeight <= 0) return false;
	return (cx >= Map.MapCellX && cy >= Map.MapCellY &&
			cx < Map.MapCellX + Map.MapCellWidth &&
			cy < Map.MapCellY + Map.MapCellHeight);
}

static inline int StratCellGridDist(int x1, int y1, int x2, int y2)
{
	int dx = x1 - x2; if (dx < 0) dx = -dx;
	int dy = y1 - y2; if (dy < 0) dy = -dy;
	return (dx > dy) ? dx : dy;
}

static inline int StratCoordGridDist(COORDINATE a, COORDINATE b)
{
	CELL ca = Coord_Cell(a);
	CELL cb = Coord_Cell(b);
	return StratCellGridDist(Cell_X(ca), Cell_Y(ca), Cell_X(cb), Cell_Y(cb));
}

static inline bool StratObjectAlive(ObjectClass const* obj)
{
	return (obj != NULL && obj->IsActive && !obj->IsInLimbo && obj->Strength > 0);
}

// CCPtr<HouseClass> compared against a raw HouseClass* or NULL is ambiguous for
// MSVC: CCPTR.H only provides free operator== templates (which cannot deduce T
// from an int/NULL argument) and no free operator!= at all, leaving the member
// overload and the built-in pointer comparison equally good. Always compare
// house ownership through this explicit-cast helper instead.
static inline HouseClass* StratHouseOf(TechnoClass const* obj)
{
	return (HouseClass*)obj->House;
}

static void StratLogInfo(const char* fmt, ...)
{
	char buf[512];
	va_list args;
	va_start(args, fmt);
	_vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, args);
	va_end(args);
	if (AILog.IsEnabled()) {
		AILog.Log(AI_LOG_INFO, AI_MOD_LLM, "%s", buf);
	}
	// Mirror into aiboost-llm.log as well: the action log's file sink can die
	// silently (open failure + the old 3-attempts cap killed it for the whole
	// process), and the 24.12 15:55 match lost every TanyaDrop diagnostic while
	// aiboost-llm.log - written by a separate mechanism - kept working.
	LLMStrategy_Log(buf);
}

//----------------------------------------------------------------------------
// AIBoost 02.01 (user: "добавь логи моих танков, посмотришь как у игрока то
// работает"): diagnostic trace of EVERY TarCom change of a tank, hooked from
// TechnoClass::Assign_Target (TECHNO.CPP:3384 - the single choke point:
// UnitClass has no Assign_Target override; infantry / buildings / bullets do
// override and never reach the base). It answers the two open questions of
// the 02.01 match:
//  * how the HUMAN player's tanks re-target (human=1) - the visible baseline
//    the bot rotation (LLMStrategist_UnitMicroTick) has to imitate;
//  * who overwrites the bot tanks' TarCom between our switches (human=0):
//    the UnitMicro log showed old target IDs that do NOT chain - our "new"
//    target is already gone by the next tick - so an external writer
//    re-assigns it; every write now lands here with old -> new + timestamp.
// Only the three round-5 tank types are traced. Round 7 upgrade (02.01): the
// 17:24-17:33 match log showed thousands of ambiguous "ID=0 -> ID=0" lines -
// As_Object resolves TARGET_NONE, cells and dead objects all to NULL. Each
// side is now decoded with its kind: N = TARGET_NONE, C = cell (fire-at-ground),
// O = object (the ID is resolved even when the object is already dead - a
// target can die AFTER it was assigned), ? = anything else (raw value). Pure
// diagnostics - no behaviour is changed.
//----------------------------------------------------------------------------
// Decode one TARGET for the trace log (kind char + number).
static void StratTraceTar(TARGET t, char* kind, long* num)
{
	if (t == TARGET_NONE) { *kind = 'N'; *num = 0; return; }
	if (Is_Target_Cell(t)) { *kind = 'C'; *num = (long)::As_Cell(t); return; }
	ObjectClass* o = ::As_Object(t, false);	// check_active=false: dead objects still resolve
	if (o != NULL) { *kind = 'O'; *num = o->ID; return; }
	*kind = '?'; *num = (long)t;
}

void LLMStrategist_TraceTankTarget(TechnoClass* obj, long oldTarget, long newTarget)
{
	if (obj == NULL) return;
	if (obj->What_Am_I() != RTTI_UNIT) return;
	HouseClass* h = StratHouseOf(obj);
	if (h == NULL) return;
	UnitClass* u = (UnitClass*)obj;
	UnitType t = u->Class->Type;
	if (t != UNIT_HTANK && t != UNIT_MTANK && t != UNIT_MTANK2) return;

	char ok = '?', nk = '?';
	long on = 0, nn = 0;
	StratTraceTar((TARGET)oldTarget, &ok, &on);
	StratTraceTar((TARGET)newTarget, &nk, &nn);
	StratLogInfo("TankTarCom: house=%d human=%d %s tank ID=%d TarCom %c%ld -> %c%ld",
		(int)h->ID,
		h->IsHuman ? 1 : 0,
		(t == UNIT_HTANK) ? "Mammoth" : ((t == UNIT_MTANK) ? "Heavy" : "Medium"),
		(int)u->ID,
		ok, on, nk, nn);
}

// AIBoost 28.12 (user): transport boarding / unloading lifecycle lines go to
// their OWN file (aiboost-transport.log, written by LLMStrategy_LogTransport)
// instead of the interleaved action log / llm log, so the whole load -> fly ->
// drop / discharge sequence of one transport can be followed in a single small
// file. NOT mirrored anywhere else on purpose: that is what makes it separate.
static void StratLogTransport(const char* fmt, ...)
{
	char buf[512];
	va_list args;
	va_start(args, fmt);
	_vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, args);
	va_end(args);
	LLMStrategy_LogTransport(buf);
}

static void StratLogWarn(const char* fmt, ...)
{
	if (!AILog.IsEnabled()) return;
	char buf[512];
	va_list args;
	va_start(args, fmt);
	_vsnprintf_s(buf, sizeof(buf), _TRUNCATE, fmt, args);
	va_end(args);
	AILog.Log(AI_LOG_WARN, AI_MOD_LLM, "%s", buf);
}

// Common header for the tactic-response debug log written to aiboost-llm.log
// (the same file/format the useNavy analysis uses), so every strategy answer
// can be correlated with its request: house / match / snapshot / endpoint.
static std::string StratResponseDebugHeader(const GameSnapshot& snap, const char* endpoint,
	const char* model, bool image_sent, DWORD elapsed_ms, size_t body_bytes)
{
	char buf[512];
	std::string s = "----- LLM strategy response -----\n";
	sprintf_s(buf, sizeof(buf), "house: %d, match: %llu, snapshot: %llu\n",
		snap.house_id, (unsigned long long)(snap.match_id & 0xFFFFFFFFULL),
		(unsigned long long)snap.snapshot_id);
	s += buf;
	s += "endpoint: ";
	s += endpoint;
	s += "\nmodel: ";
	s += model;
	sprintf_s(buf, sizeof(buf), ", image_sent: %s, http_ms: %lu, request_body_bytes: %zu\n",
		image_sent ? "yes" : "no", (unsigned long)elapsed_ms, body_bytes);
	s += buf;
	return s;
}

//============================================================================
// Pixel helpers (512x256 RGB composited image)
//============================================================================

static inline void StratPixel(uint8_t* buf, int w, int h, int x, int y, int r, int g, int b)
{
	if (x < 0 || y < 0 || x >= w || y >= h) return;
	size_t idx = ((size_t)y * (size_t)w + (size_t)x) * 3;
	buf[idx] = (uint8_t)r;
	buf[idx + 1] = (uint8_t)g;
	buf[idx + 2] = (uint8_t)b;
}

static void StratFillRect(uint8_t* buf, int w, int h, int x, int y, int rw, int rh, int r, int g, int b)
{
	for (int iy = 0; iy < rh; iy++) {
		for (int ix = 0; ix < rw; ix++) {
			StratPixel(buf, w, h, x + ix, y + iy, r, g, b);
		}
	}
}

static void StratDrawCircle(uint8_t* buf, int w, int h, int cx, int cy, int radius, int r, int g, int b)
{
	if (radius <= 0) return;
	if (radius > 400) radius = 400;
	int x = radius;
	int y = 0;
	int err = 1 - radius;
	while (x >= y) {
		StratPixel(buf, w, h, cx + x, cy + y, r, g, b);
		StratPixel(buf, w, h, cx + y, cy + x, r, g, b);
		StratPixel(buf, w, h, cx - y, cy + x, r, g, b);
		StratPixel(buf, w, h, cx - x, cy + y, r, g, b);
		StratPixel(buf, w, h, cx - x, cy - y, r, g, b);
		StratPixel(buf, w, h, cx - y, cy - x, r, g, b);
		StratPixel(buf, w, h, cx + y, cy - x, r, g, b);
		StratPixel(buf, w, h, cx + x, cy - y, r, g, b);
		y++;
		if (err < 0) {
			err += 2 * y + 1;
		} else {
			x--;
			err += 2 * (y - x) + 1;
		}
	}
}

//============================================================================
// Snapshot rendering
//============================================================================

static void StratLandColor(LandType land, OverlayType overlay, int& r, int& g, int& b)
{
	// Dark palette keeps unit/building markers readable on the minimap.
	switch (land) {
		case LAND_WATER:
		case LAND_RIVER:
			r = 20; g = 60; b = 140; break;
		case LAND_ROCK:
		case LAND_WALL:
			r = 90; g = 90; b = 90; break;
		case LAND_TIBERIUM:
			// AIBoost 31.12: gems (crystals) are worth ~3x more than gold ore.
			// Draw them icy white-blue so the strategist LLM can tell the
			// valuable fields apart from the cheap ore - LandType lumps both
			// together as LAND_TIBERIUM, only the overlay distinguishes them.
			if (overlay >= OVERLAY_GEMS1 && overlay <= OVERLAY_GEMS4) {
				r = 200; g = 240; b = 255;
			} else {
				r = 140; g = 120; b = 20;
			}
			break;
		default:
			r = 30; g = 30; b = 30; break;
	}
}

static void StratRenderLeftMap(uint8_t* rgb, HouseClass* me, HouseClass* enemy)
{
	const int W = 512;
	const int H = 256;

	// 1. Terrain: 128x128 cells, each cell 2x2 pixels.
	for (int cy = 0; cy < 128; cy++) {
		for (int cx = 0; cx < 128; cx++) {
			int wx = Map.MapCellX + cx;
			int wy = Map.MapCellY + cy;
			int r = 20, g = 20, b = 20;
			if (StratCellInBounds(wx, wy)) {
				CELL c = XY_Cell(wx, wy);
				LandType land = Map[c].Land_Type();
				StratLandColor(land, Map[c].Overlay, r, g, b);
			}
			int px = cx * 2;
			int py = cy * 2;
			StratFillRect(rgb, W, H, px, py, 2, 2, r, g, b);
		}
	}

	// 2. 8x8 sector grid every 32 pixels (one sector = 16 cells).
	for (int gx = 0; gx < 256; gx += 32) {
		for (int y = 0; y < 256; y++) {
			StratPixel(rgb, W, H, gx, y, 60, 60, 60);
		}
	}
	for (int gy = 0; gy < 256; gy += 32) {
		for (int x = 0; x < 256; x++) {
			StratPixel(rgb, W, H, x, gy, 60, 60, 60);
		}
	}

	// 3. Buildings: footprints in cells, scaled 2 px per cell.
	for (int i = 0; i < Buildings.Count(); i++) {
		BuildingClass* b = Buildings.Ptr(i);
		if (!StratObjectAlive(b) || StratHouseOf(b) == NULL) continue;
		bool ours = (StratHouseOf(b) == me);
		if (!ours && StratHouseOf(b) != enemy) continue;

		int r, g, bcol;
		if (ours) {
			r = 0; g = 255; bcol = 255; // cyan = ours
		} else if (b->Class->Type == STRUCT_CONST) {
			r = 255; g = 255; bcol = 255; // white = enemy construction yard
		} else {
			r = 190; g = 190; bcol = 190; // light gray = other enemy structures
		}

		CELL c = Coord_Cell(b->Coord);
		int wx = Cell_X(c);
		int wy = Cell_Y(c);
		int px = (wx - Map.MapCellX) * 2;
		int py = (wy - Map.MapCellY) * 2;
		int pw = b->Class->Width() * 2;
		int ph = b->Class->Height() * 2;
		StratFillRect(rgb, W, H, px, py, pw, ph, r, g, bcol);
	}

	// 4. Units (ground vehicles).
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) == NULL) continue;
		bool ours = (StratHouseOf(u) == me);
		if (!ours && StratHouseOf(u) != enemy) continue;

		CELL c = Coord_Cell(u->Center_Coord());
		int wx = Cell_X(c);
		int wy = Cell_Y(c);
		int px = (wx - Map.MapCellX) * 2;
		int py = (wy - Map.MapCellY) * 2;

		if (!ours && u->Class->Type == UNIT_HARVESTER) {
			StratFillRect(rgb, W, H, px - 1, py - 1, 4, 4, 255, 255, 0); // yellow 4x4
		} else if (ours) {
			StratFillRect(rgb, W, H, px, py, 2, 2, 0, 255, 0);
		} else {
			StratFillRect(rgb, W, H, px, py, 2, 2, 255, 0, 0);
		}
	}

	// 5. Infantry.
	for (int i = 0; i < Infantry.Count(); i++) {
		InfantryClass* inf = Infantry.Ptr(i);
		if (!StratObjectAlive(inf) || StratHouseOf(inf) == NULL) continue;
		bool ours = (StratHouseOf(inf) == me);
		if (!ours && StratHouseOf(inf) != enemy) continue;

		CELL c = Coord_Cell(inf->Center_Coord());
		int px = (Cell_X(c) - Map.MapCellX) * 2;
		int py = (Cell_Y(c) - Map.MapCellY) * 2;
		if (ours) {
			StratFillRect(rgb, W, H, px, py, 2, 2, 0, 255, 0);
		} else {
			StratFillRect(rgb, W, H, px, py, 2, 2, 255, 0, 0);
		}
	}

	// 6. Aircraft.
	for (int i = 0; i < Aircraft.Count(); i++) {
		AircraftClass* a = Aircraft.Ptr(i);
		if (!StratObjectAlive(a) || StratHouseOf(a) == NULL) continue;
		bool ours = (StratHouseOf(a) == me);
		if (!ours && StratHouseOf(a) != enemy) continue;

		CELL c = Coord_Cell(a->Center_Coord());
		int px = (Cell_X(c) - Map.MapCellX) * 2;
		int py = (Cell_Y(c) - Map.MapCellY) * 2;
		if (ours) {
			StratFillRect(rgb, W, H, px, py, 2, 2, 0, 255, 0);
		} else {
			StratFillRect(rgb, W, H, px, py, 2, 2, 255, 0, 0);
		}
	}

	// 7. Vessels.
	for (int i = 0; i < Vessels.Count(); i++) {
		VesselClass* v = Vessels.Ptr(i);
		if (!StratObjectAlive(v) || StratHouseOf(v) == NULL) continue;
		bool ours = (StratHouseOf(v) == me);
		if (!ours && StratHouseOf(v) != enemy) continue;

		CELL c = Coord_Cell(v->Center_Coord());
		int px = (Cell_X(c) - Map.MapCellX) * 2;
		int py = (Cell_Y(c) - Map.MapCellY) * 2;
		if (ours) {
			StratFillRect(rgb, W, H, px, py, 2, 2, 0, 255, 0);
		} else {
			StratFillRect(rgb, W, H, px, py, 2, 2, 255, 0, 0);
		}
	}
}

static double StratWeaponRangeCells(TechnoTypeClass const* tt)
{
	if (tt == NULL) return 0.0;
	int best = 0;
	if (tt->PrimaryWeapon != NULL) {
		int r = (int)tt->PrimaryWeapon->Range;
		if (r > best) best = r;
	}
	if (tt->SecondaryWeapon != NULL) {
		int r = (int)tt->SecondaryWeapon->Range;
		if (r > best) best = r;
	}
	if (best <= 0) return 0.0;
	return (double)best / 256.0;
}

static void StratZoomCoordToPixel(COORDINATE coord, int originX, int originY, int& px, int& py)
{
	double worldX = (double)Coord_X(coord) / 256.0;
	double worldY = (double)Coord_Y(coord) / 256.0;
	px = 256 + (int)((worldX - (double)originX) * 8.0 + 0.5);
	py = (int)((worldY - (double)originY) * 8.0 + 0.5);
}

static bool StratIsPinkDefense(StructType st)
{
	return (st == STRUCT_TESLA || st == STRUCT_TURRET || st == STRUCT_FLAME_TURRET ||
			st == STRUCT_PILLBOX || st == STRUCT_CAMOPILLBOX);
}

static bool StratIsPurpleDefense(StructType st)
{
	return (st == STRUCT_SAM || st == STRUCT_AAGUN);
}

static void StratRenderRightZoom(uint8_t* rgb, HouseClass* me, HouseClass* enemy,
	int centerX, int centerY)
{
	const int W = 512;
	const int H = 256;

	int originX = centerX - 16;
	int originY = centerY - 16;

	int mapX0 = Map.MapCellX;
	int mapY0 = Map.MapCellY;
	int maxOriginX = mapX0 + Map.MapCellWidth - 32;
	int maxOriginY = mapY0 + Map.MapCellHeight - 32;
	if (maxOriginX < mapX0) maxOriginX = mapX0;
	if (maxOriginY < mapY0) maxOriginY = mapY0;

	originX = StratClampInt(originX, mapX0, maxOriginX);
	originY = StratClampInt(originY, mapY0, maxOriginY);
	originX = StratClampInt(originX, 0, MAP_CELL_W - 32);
	originY = StratClampInt(originY, 0, MAP_CELL_H - 32);

	// 1. Terrain at 8x8 px per cell.
	for (int zy = 0; zy < 32; zy++) {
		for (int zx = 0; zx < 32; zx++) {
			int wx = originX + zx;
			int wy = originY + zy;
			int r = 15, g = 15, b = 15;
			if (StratCellInBounds(wx, wy)) {
				CELL c = XY_Cell(wx, wy);
				LandType land = Map[c].Land_Type();
				StratLandColor(land, Map[c].Overlay, r, g, b);
				// Slightly darken the zoom terrain so overlays stand out.
				r = r / 2 + 8; g = g / 2 + 8; b = b / 2 + 8;
			}
			StratFillRect(rgb, W, H, 256 + zx * 8, zy * 8, 8, 8, r, g, b);
		}
	}
	// Cell grid lines.
	for (int zx = 0; zx <= 32; zx++) {
		for (int y = 0; y < 256; y++) {
			StratPixel(rgb, W, H, 256 + zx * 8, y, 35, 35, 35);
		}
	}
	for (int zy = 0; zy <= 32; zy++) {
		for (int x = 0; x < 256; x++) {
			StratPixel(rgb, W, H, 256 + x, zy * 8, 35, 35, 35);
		}
	}

	if (enemy == NULL && me == NULL) return;

	// 2. Defense range circles (drawn before buildings/units).
	for (int i = 0; i < Buildings.Count(); i++) {
		BuildingClass* b = Buildings.Ptr(i);
		if (!StratObjectAlive(b) || StratHouseOf(b) != enemy) continue;
		StructType st = b->Class->Type;
		int r = 0, g = 0, bl = 0;
		if (StratIsPinkDefense(st)) {
			r = 255; g = 50; bl = 150;
		} else if (StratIsPurpleDefense(st)) {
			r = 160; g = 32; bl = 240;
		} else {
			continue;
		}
		double rangeCells = StratWeaponRangeCells(b->Class);
		if (rangeCells <= 0.0) rangeCells = 4.0;
		int cxp = 0, cyp = 0;
		StratZoomCoordToPixel(b->Center_Coord(), originX, originY, cxp, cyp);
		StratDrawCircle(rgb, W, H, cxp, cyp, (int)(rangeCells * 8.0 + 0.5), r, g, bl);
	}
	// Enemy rocket infantry AA range circle.
	if (enemy != NULL) {
		double e3Range = StratWeaponRangeCells(&InfantryTypeClass::As_Reference(INFANTRY_E3));
		if (e3Range <= 0.0) e3Range = 4.0;
		for (int i = 0; i < Infantry.Count(); i++) {
			InfantryClass* inf = Infantry.Ptr(i);
			if (!StratObjectAlive(inf) || StratHouseOf(inf) != enemy) continue;
			if (inf->Class->Type != INFANTRY_E3) continue;
			int cxp = 0, cyp = 0;
			StratZoomCoordToPixel(inf->Center_Coord(), originX, originY, cxp, cyp);
			StratDrawCircle(rgb, W, H, cxp, cyp, (int)(e3Range * 8.0 + 0.5), 160, 32, 240);
		}
	}

	// 3. Buildings in the zoom window.
	for (int i = 0; i < Buildings.Count(); i++) {
		BuildingClass* b = Buildings.Ptr(i);
		if (!StratObjectAlive(b) || StratHouseOf(b) == NULL) continue;
		bool ours = (StratHouseOf(b) == me);
		if (!ours && StratHouseOf(b) != enemy) continue;

		int r, g, bl;
		if (ours) {
			r = 0; g = 255; bl = 255;
		} else {
			switch (b->Class->Type) {
				case STRUCT_CONST:
					r = 255; g = 0; bl = 0; break;
				case STRUCT_REFINERY:
				case STRUCT_STORAGE:
					r = 255; g = 165; bl = 0; break;
				case STRUCT_POWER:
				case STRUCT_ADVANCED_POWER:
					r = 0; g = 200; bl = 255; break;
				case STRUCT_WEAP:
				case STRUCT_BARRACKS:
				case STRUCT_TENT:
				case STRUCT_AIRSTRIP:
				case STRUCT_HELIPAD:
					r = 200; g = 0; bl = 200; break;
				default:
					r = 150; g = 150; bl = 150; break;
			}
		}

		CELL c = Coord_Cell(b->Coord);
		int wx = Cell_X(c);
		int wy = Cell_Y(c);
		int px = 256 + (wx - originX) * 8;
		int py = (wy - originY) * 8;
		int pw = b->Class->Width() * 8;
		int ph = b->Class->Height() * 8;
		StratFillRect(rgb, W, H, px, py, pw, ph, r, g, bl);
	}

	// 4. Units in the zoom window.
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) == NULL) continue;
		bool ours = (StratHouseOf(u) == me);
		if (!ours && StratHouseOf(u) != enemy) continue;
		int cxp = 0, cyp = 0;
		StratZoomCoordToPixel(u->Center_Coord(), originX, originY, cxp, cyp);
		int r, g, bl;
		if (ours) {
			r = 0; g = 255; bl = 0;
		} else if (u->Class->Type == UNIT_HARVESTER) {
			r = 255; g = 255; bl = 0;
		} else {
			r = 255; g = 0; bl = 0;
		}
		StratFillRect(rgb, W, H, cxp - 2, cyp - 2, 4, 4, r, g, bl);
	}

	// 5. Infantry in the zoom window.
	for (int i = 0; i < Infantry.Count(); i++) {
		InfantryClass* inf = Infantry.Ptr(i);
		if (!StratObjectAlive(inf) || StratHouseOf(inf) == NULL) continue;
		bool ours = (StratHouseOf(inf) == me);
		if (!ours && StratHouseOf(inf) != enemy) continue;
		int cxp = 0, cyp = 0;
		StratZoomCoordToPixel(inf->Center_Coord(), originX, originY, cxp, cyp);
		int r, g, bl;
		if (ours) {
			r = 0; g = 255; bl = 0;
		} else if (inf->Class->Type == INFANTRY_DOG) {
			r = 255; g = 100; bl = 0;
		} else {
			r = 255; g = 0; bl = 0;
		}
		StratFillRect(rgb, W, H, cxp - 2, cyp - 2, 4, 4, r, g, bl);
	}

	// 6. Aircraft in the zoom window.
	for (int i = 0; i < Aircraft.Count(); i++) {
		AircraftClass* a = Aircraft.Ptr(i);
		if (!StratObjectAlive(a) || StratHouseOf(a) == NULL) continue;
		bool ours = (StratHouseOf(a) == me);
		if (!ours && StratHouseOf(a) != enemy) continue;
		int cxp = 0, cyp = 0;
		StratZoomCoordToPixel(a->Center_Coord(), originX, originY, cxp, cyp);
		if (ours) {
			StratFillRect(rgb, W, H, cxp - 2, cyp - 2, 4, 4, 0, 255, 0);
		} else {
			StratFillRect(rgb, W, H, cxp - 2, cyp - 2, 4, 4, 255, 0, 0);
		}
	}
}

//============================================================================
// Enemy / base queries
//============================================================================

// AIBoost 24.12 (user): "у меня постройки были" - the human base was alive and
// fully built, yet the strategist's enemy_state read all zeros and the loaded
// Chinook had no landing zone to fly to (24.12 18:56 game). Root cause: the old
// selection trusted house->Enemy (only "the last house to damage one of our
// buildings" - it can keep pointing at a dead/empty house) and otherwise
// returned the FIRST non-ally house by ID order, which can be an empty/defeated
// slot while the real enemy with a living base sits at a higher ID. The whole
// match then ran against a ghost: zeros in the LLM snapshot, no drop target.
// Fix: tally the living objects of every house once and pick the most present
// non-ally house - construction yard > any building > any ground unit. The
// house->Enemy preference is kept, but only while that house still has a base.

// Living-object tally for one house.
struct StratHousePresence
{
	int			buildings;	// alive buildings
	bool		conyard;		// alive construction yard
	int			ground;		// alive vehicles + infantry
};

static void StratTallyHousePresence(StratHousePresence pres[HOUSE_COUNT])
{
	for (int i = 0; i < (int)HOUSE_COUNT; i++) {
		pres[i].buildings = 0;
		pres[i].conyard = false;
		pres[i].ground = 0;
	}
	for (int i = 0; i < Buildings.Count(); i++) {
		BuildingClass* b = Buildings.Ptr(i);
		if (!StratObjectAlive(b)) continue;
		HouseClass* ow = StratHouseOf(b);
		if (ow == NULL) continue;
		int id = ow->ID;
		if (id < 0 || id >= (int)HOUSE_COUNT) continue;
		pres[id].buildings++;
		if (b->Class->Type == STRUCT_CONST) pres[id].conyard = true;
	}
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u)) continue;
		HouseClass* ow = StratHouseOf(u);
		if (ow == NULL) continue;
		int id = ow->ID;
		if (id < 0 || id >= (int)HOUSE_COUNT) continue;
		pres[id].ground++;
	}
	for (int i = 0; i < Infantry.Count(); i++) {
		InfantryClass* inf = Infantry.Ptr(i);
		if (!StratObjectAlive(inf)) continue;
		HouseClass* ow = StratHouseOf(inf);
		if (ow == NULL) continue;
		int id = ow->ID;
		if (id < 0 || id >= (int)HOUSE_COUNT) continue;
		pres[id].ground++;
	}
}

// Presence score: 3 = has a conyard, 2 = has buildings, 1 = has ground forces,
// 0 = nothing alive.
static int StratPresenceScore(const StratHousePresence& p)
{
	if (p.conyard) return 3;
	if (p.buildings > 0) return 2;
	if (p.ground > 0) return 1;
	return 0;
}

// Diagnostic record of which house was picked as the enemy and why.
struct StratEnemyPick
{
	int			source;		// 0 = none, 1 = house->Enemy, 2 = best presence, 3 = first non-ally fallback
	int			enemyId;
	int			score;
	int			buildings;
	bool		conyard;
};

static void StratFillEnemyPick(StratEnemyPick* pick, const StratHousePresence* pres, HouseClass* h, int source)
{
	if (pick == NULL) return;
	pick->source = source;
	pick->enemyId = (h != NULL) ? h->ID : -1;
	pick->score = 0;
	pick->buildings = 0;
	pick->conyard = false;
	if (h == NULL) return;
	int id = h->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return;
	pick->score = StratPresenceScore(pres[id]);
	pick->buildings = pres[id].buildings;
	pick->conyard = pres[id].conyard;
}

static HouseClass* StratFindEnemyHouseDetail(HouseClass* house, StratEnemyPick* pick)
{
	if (pick != NULL) StratFillEnemyPick(pick, NULL, NULL, 0);
	if (house == NULL) return NULL;

	StratHousePresence pres[(int)HOUSE_COUNT];
	StratTallyHousePresence(pres);

	// AIBoost 24.12 (user): the MAIN BUILDING (construction yard) is the primary
	// criterion - pick the non-ally house that has one and attack it first.
	// Presence tiers: conyard (3) > any building (2) > ground forces (1) > none (0).
	// house->Enemy (the game's own "last house to damage us") only BREAKS TIES inside
	// a tier, so a dead/empty house is never chosen while a living enemy with a base
	// exists (24.12 18:56 game: enemy_state read all zeros, Chinook got no LZ).
	HouseClass* best = NULL;
	int bestScore = -1;
	bool bestIsEnemy = false;
	HouseClass* firstNonAlly = NULL;
	for (int i = 0; i < (int)HOUSE_COUNT; i++) {
		HouseClass* h = HouseClass::As_Pointer((HousesType)i);
		if (h == NULL || h == house || house->Is_Ally(h)) continue;
		if (firstNonAlly == NULL) firstNonAlly = h;
		int id = h->ID;
		int score = (id >= 0 && id < (int)HOUSE_COUNT) ? StratPresenceScore(pres[id]) : 0;
		bool isEnemy = (house->Enemy != HOUSE_NONE && h->ID == house->Enemy);
		// Higher tier wins; within the same tier the game's Enemy wins.
		if (score > bestScore || (score == bestScore && isEnemy && !bestIsEnemy)) {
			bestScore = score;
			best = h;
			bestIsEnemy = isEnemy;
		}
	}

	// Nobody has anything alive: keep the old "first non-ally" behaviour so the
	// caller still gets a (possibly empty) house to render / attack.
	if (best == NULL || bestScore <= 0) {
		StratFillEnemyPick(pick, pres, firstNonAlly, 3);
		return firstNonAlly;
	}
	StratFillEnemyPick(pick, pres, best, bestIsEnemy ? 1 : 2);
	return best;
}

static HouseClass* StratFindEnemyHouse(HouseClass* house)
{
	return StratFindEnemyHouseDetail(house, NULL);
}

static BuildingClass* StratFindBuildingOfType(HouseClass* owner, StructType type)
{
	if (owner == NULL) return NULL;
	for (int i = 0; i < Buildings.Count(); i++) {
		BuildingClass* b = Buildings.Ptr(i);
		if (!StratObjectAlive(b) || StratHouseOf(b) != owner) continue;
		if (b->Class->Type == type) return b;
	}
	return NULL;
}

static BuildingClass* StratFindAnyBuilding(HouseClass* owner)
{
	if (owner == NULL) return NULL;
	for (int i = 0; i < Buildings.Count(); i++) {
		BuildingClass* b = Buildings.Ptr(i);
		if (!StratObjectAlive(b) || StratHouseOf(b) != owner) continue;
		return b;
	}
	return NULL;
}

// AIBoost 29.12.2026 (user: the Soviet-side AI built zero LSTs): the naval dock
// anchor for the amphibious op. The Allies build STRUCT_SHIP_YARD, the Soviets
// STRUCT_SUB_PEN - both are RTTI_VESSELTYPE producers (Has_Live_Producer counts
// both, and the generic factory path in BUILDING.CPP builds whatever
// BuildVessel names, no per-structure vessel restriction). The 29.12 USSR test
// left the whole LST pipeline invisible to the house because the force-build
// gate (LLMStrategist_AmphibOpArmed) and StratOrderAmphibOp only looked for
// STRUCT_SHIP_YARD - a sub-pen-only house never armed the op. HOUSE.CPP already
// treats the two docks as equivalents (AI_Vessel BQuantity check, the naval
// chain's naval_dock_type pick); this brings the strategist in line.
static BuildingClass* StratFindNavalDock(HouseClass* owner)
{
	BuildingClass* b = StratFindBuildingOfType(owner, STRUCT_SHIP_YARD);
	if (b == NULL) b = StratFindBuildingOfType(owner, STRUCT_SUB_PEN);
	return b;
}

static BuildingClass* StratFindTargetBuilding(HouseClass* owner, const std::string& airTargetType)
{
	if (airTargetType == "SILOS_REF") {
		BuildingClass* b = StratFindBuildingOfType(owner, STRUCT_REFINERY);
		if (b == NULL) b = StratFindBuildingOfType(owner, STRUCT_STORAGE);
		if (b == NULL) b = StratFindBuildingOfType(owner, STRUCT_MSLO);
		if (b != NULL) return b;
	} else if (airTargetType == "POWER") {
		BuildingClass* b = StratFindBuildingOfType(owner, STRUCT_POWER);
		if (b == NULL) b = StratFindBuildingOfType(owner, STRUCT_ADVANCED_POWER);
		if (b != NULL) return b;
	} else if (airTargetType == "CONYARD") {
		BuildingClass* b = StratFindBuildingOfType(owner, STRUCT_CONST);
		if (b != NULL) return b;
	} else {
		// "HARVESTERS": caller handles unit target, fall back to useful
		// base structures when no exposed harvester exists.
	}
	BuildingClass* b = StratFindBuildingOfType(owner, STRUCT_CONST);
	if (b == NULL) b = StratFindBuildingOfType(owner, STRUCT_WEAP);
	if (b == NULL) b = StratFindAnyBuilding(owner);
	return b;
}

static UnitClass* StratFindAnyHarvester(HouseClass* owner, bool* exposedOnly = NULL,
	int* outTotal = NULL, int* outExposed = NULL)
{
	UnitClass* farthest = NULL;
	int farthestScore = -1;
	int total = 0;
	int exposed = 0;

	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != owner) continue;
		if (u->Class->Type != UNIT_HARVESTER) continue;
		total++;

		// Minimum distance in cells from this harvester to any friendly building.
		int minDist = 9999;
		for (int bi = 0; bi < Buildings.Count(); bi++) {
			BuildingClass* b = Buildings.Ptr(bi);
			if (!StratObjectAlive(b) || StratHouseOf(b) != owner) continue;
			int d = StratCoordGridDist(u->Center_Coord(), b->Center_Coord());
			if (d < minDist) minDist = d;
		}
		bool isExposed = (minDist > 12);
		if (isExposed) exposed++;
		if (exposedOnly != NULL && *exposedOnly && !isExposed) continue;
		int score = minDist;
		if (score > farthestScore) {
			farthestScore = score;
			farthest = u;
		}
	}
	if (outTotal != NULL) *outTotal = total;
	if (outExposed != NULL) *outExposed = exposed;
	return farthest;
}

//----------------------------------------------------------------------------
// AIBoost 31.12 (user): "атака танками ore траков должна быть если траки
// занимают ресурс, добываемый ботом, или близко к его базе". The 31.12 20:04
// match log shows the small-map hunt sending the whole wave after trucks
// parked at the ENEMY base ("они были прям рядом с моей базой") while the
// LLM had asked for BUILDINGS. A ground force may now hunt an enemy harvester
// ONLY when that truck threatens our economy:
//   (a) it works the ore our own harvesters mine - within
//       Rule.AITruckHuntContestRadius cells of one of our trucks, or
//   (b) it sits at our base - within Rule.AITruckHuntBaseRadius cells of any
//       of our buildings.
// Trucks farming far away next to the enemy base are left alone; the wave
// keeps its LLM-chosen target (or cracks the base through the window).
//----------------------------------------------------------------------------
static bool StratHarvesterThreatensEconomy(HouseClass* house, UnitClass* harv)
{
	if (house == NULL || harv == NULL) return false;

	// (a) Contested ore: our harvesters are the ones mining "our" resources -
	// a truck next to one of them sits on the same field.
	int contestR = (Rule.AITruckHuntContestRadius > 0) ? Rule.AITruckHuntContestRadius : 6;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (u->Class->Type != UNIT_HARVESTER) continue;
		if (u == harv) continue;
		if (StratCoordGridDist(harv->Center_Coord(), u->Center_Coord()) <= contestR) return true;
	}

	// (b) At our base: close to any of our buildings.
	int baseR = (Rule.AITruckHuntBaseRadius > 0) ? Rule.AITruckHuntBaseRadius : 10;
	for (int bi = 0; bi < Buildings.Count(); bi++) {
		BuildingClass* b = Buildings.Ptr(bi);
		if (!StratObjectAlive(b) || StratHouseOf(b) != house) continue;
		if (StratCoordGridDist(harv->Center_Coord(), b->Center_Coord()) <= baseR) return true;
	}
	return false;
}

// Throttled diagnostic for the truck-hunt threat gate: enemy trucks alive but
// none qualifies - the wave keeps its non-truck plan. Once per 30 s per house.
static void StratLogTruckHuntSkip(HouseClass* house, int aliveTrucks)
{
	if (house == NULL) return;
	int id = house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return;
	static ULONG lastSkipLogMs[HOUSE_COUNT] = {};
	ULONG nowMs = GetTickCount();
	if ((long)(nowMs - lastSkipLogMs[id]) < 30000L) return;
	lastSkipLogMs[id] = nowMs;
	StratLogInfo("TruckHunt: house=%d %d enemy truck(s) alive, none threatens our economy (contestR=%d baseR=%d) - wave keeps its target",
		id, aliveTrucks,
		(Rule.AITruckHuntContestRadius > 0) ? Rule.AITruckHuntContestRadius : 6,
		(Rule.AITruckHuntBaseRadius > 0) ? Rule.AITruckHuntBaseRadius : 10);
}

// Picks the enemy harvester farthest away from enemy defensive structures
// (Tesla coils, gun turrets, pillboxes, flame turrets).
// AIBoost 31.12 (user): when `threatener` is set, only harvesters that pass
// StratHarvesterThreatensEconomy(threatener, u) qualify - trucks safe at the
// enemy base are never picked, and the skip is logged (throttled).
static UnitClass* StratFindHarvesterFarthestFromTurrets(HouseClass* owner, HouseClass* threatener = NULL)
{
	UnitClass* best = NULL;
	int bestScore = -1;
	int alive = 0;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != owner) continue;
		if (u->Class->Type != UNIT_HARVESTER) continue;
		alive++;
		if (threatener != NULL && !StratHarvesterThreatensEconomy(threatener, u)) continue;

		int minDist = 9999;
		for (int bi = 0; bi < Buildings.Count(); bi++) {
			BuildingClass* b = Buildings.Ptr(bi);
			if (!StratObjectAlive(b) || StratHouseOf(b) != owner) continue;
			StructType st = b->Class->Type;
			bool isDef = (st == STRUCT_TESLA || st == STRUCT_TURRET || st == STRUCT_PILLBOX ||
				st == STRUCT_CAMOPILLBOX || st == STRUCT_FLAME_TURRET);
			if (!isDef) continue;
			int d = StratCoordGridDist(u->Center_Coord(), b->Center_Coord());
			if (d < minDist) minDist = d;
		}
		if (minDist > bestScore) {
			bestScore = minDist;
			best = u;
		}
	}
	if (best == NULL && alive > 0 && threatener != NULL) {
		StratLogTruckHuntSkip(threatener, alive);
	}
	return best;
}

// Returns base center in world cell coordinates.
static bool StratGetHouseBaseCell(HouseClass* h, int& wx, int& wy)
{
	if (h == NULL) return false;
	BuildingClass* conyard = StratFindBuildingOfType(h, STRUCT_CONST);
	if (conyard != NULL) {
		CELL c = Coord_Cell(conyard->Center_Coord());
		wx = Cell_X(c);
		wy = Cell_Y(c);
		return true;
	}
	int sx = 0, sy = 0, count = 0;
	for (int i = 0; i < Buildings.Count(); i++) {
		BuildingClass* b = Buildings.Ptr(i);
		if (!StratObjectAlive(b) || StratHouseOf(b) != h) continue;
		CELL c = Coord_Cell(b->Center_Coord());
		sx += Cell_X(c);
		sy += Cell_Y(c);
		count++;
	}
	if (count > 0) {
		wx = sx / count;
		wy = sy / count;
		return true;
	}
	return false;
}

// SPEC 2026-12-30: public wrappers for the start-of-match infantry-rush
// decision (HOUSE.CPP). Thin - the logic lives in the file-local helpers.
bool LLMStrategist_FindBaseCell(HouseClass* h, int& wx, int& wy)
{
	return StratGetHouseBaseCell(h, wx, wy);
}

HouseClass* LLMStrategist_FindMainEnemy(HouseClass* h)
{
	return StratFindEnemyHouse(h);
}

//----------------------------------------------------------------------------
// AIBoost 26.12 (user): island-map detection ("игрок отделен от бота водой -
// надо играть через флот, воздух; они по сути разделены на островах").
// Breadth-first search over passable land cells from our base to the enemy
// base. When NO land path exists the two bases sit on separate land masses
// and a ground wave can NEVER reach the enemy - tanks alone cannot win such
// a match. Water definition matches the map-stats scan (LAND_WATER +
// LAND_RIVER); rock and walls also block ground movement. BRIDGES count as
// land (AIBoost 30.12.2026, SPEC 2026-12-29-no-recall-commit-push R1): on a
// river map with a bridge the bases are CONNECTED - the 28.12 game scored
// land_path=BLOCKED on such a map, switched the ground doctrine off and
// armed a pointless LST op while the tanks walked over the bridge. The scan
// is O(mapW*mapH) and runs once per match (result cached).
//----------------------------------------------------------------------------
static bool StratLandPathExists(int sx, int sy, int tx, int ty)
{
	long mapW = (Map.MapCellWidth > 0) ? (long)Map.MapCellWidth : 0L;
	long mapH = (Map.MapCellHeight > 0) ? (long)Map.MapCellHeight : 0L;
	if (mapW <= 0 || mapH <= 0) return false;
	int ox = (int)Map.MapCellX;
	int oy = (int)Map.MapCellY;

	auto passable = [&](int x, int y) -> bool {
		if (x < ox || y < oy || x >= ox + (int)mapW || y >= oy + (int)mapH) return false;
		CellClass& cc = Map[XY_Cell(x, y)];
		LandType land = cc.Land_Type();
		bool landOk = land != LAND_WATER && land != LAND_RIVER &&
			land != LAND_ROCK && land != LAND_WALL && land != LAND_NONE;
		return landOk || cc.Is_Bridge_Here();
	};

	int sxr = sx - ox, syr = sy - oy;
	int txr = tx - ox, tyr = ty - oy;
	if (sxr < 0 || syr < 0 || txr < 0 || tyr < 0 ||
		sxr >= (int)mapW || syr >= (int)mapH || txr >= (int)mapW || tyr >= (int)mapH) {
		return false;
	}

	std::vector<char> visited((size_t)mapW * (size_t)mapH, 0);
	std::vector<int> queue;
	queue.reserve((size_t)mapW * (size_t)mapH / 4 + 16);
	int startIdx = syr * (int)mapW + sxr;
	visited[startIdx] = 1;
	queue.push_back(startIdx);
	static const int dx[4] = { 1, -1, 0, 0 };
	static const int dy[4] = { 0, 0, 1, -1 };
	for (size_t head = 0; head < queue.size(); head++) {
		int cur = queue[head];
		int cx = cur % (int)mapW;
		int cy = cur / (int)mapW;
		if (cx == txr && cy == tyr) return true;
		for (int k = 0; k < 4; k++) {
			int nx = cx + dx[k];
			int ny = cy + dy[k];
			if (nx < 0 || ny < 0 || nx >= (int)mapW || ny >= (int)mapH) continue;
			if (!passable(ox + nx, oy + ny)) continue;
			int idx = ny * (int)mapW + nx;
			if (visited[idx]) continue;
			visited[idx] = 1;
			queue.push_back(idx);
		}
	}
	return false;
}

//============================================================================
// AIBoost 30.12.2026 (SPEC 2026-12-29-no-recall-commit-push R1): side map -
// WHICH SHORE IS OURS. Two ground-BFS passes per AI house, built once per
// match (match-id cache, g_SeparatedMatchId pattern): HOME from our own base,
// FAR from the enemy base; HOME WINS - a cell reached by both passes keeps
// HOME, so a land-bridge map leaves everything HOME (the ground doctrine runs,
// no recalls, and BasesWaterSeparated is false there anyway). Passability is
// the SAME bridge-aware rule as StratLandPathExists above (water / river /
// rock / wall / none block; Is_Bridge_Here cells pass). Everything else
// (water pockets, rock, cells neither pass reached) = UNKNOWN.
//
// Consumers: the no-recall gate (R2 - a unit on FAR/UNKNOWN is never pulled
// home) and the landing-cell filter (R4 - a beach serving our own HOME shore
// is rejected). While the map is not built (bases not placed yet) every cell
// reads HOME - the gates stay OFF and the old behaviour is byte-identical.
//============================================================================
enum StratSideLabel {
	SIDE_UNKNOWN = 0,
	SIDE_HOME = 1,
	SIDE_FAR = 2,
};

static unsigned char g_SideMap[HOUSE_COUNT][MAP_CELL_W * MAP_CELL_H];
static long g_SideMapMatchId[HOUSE_COUNT] = {};

static bool StratSideMapReady(HouseClass* house)
{
	if (house == NULL) return false;
	int id = house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return false;
	// Match ids start at 1 (NewMatch increments); 0 would falsely match the
	// zero-initialized cache slots before the first match of the session.
	long cur = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	if (cur <= 0) return false;
	return g_SideMapMatchId[id] == cur;
}

static void StratBuildSides(HouseClass* house)
{
	if (house == NULL) return;
	int id = house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return;
	long cur = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	if (cur <= 0) return;
	if (g_SideMapMatchId[id] == cur) return;

	int mx = 0, my = 0, ex = 0, ey = 0;
	HouseClass* enemy = StratFindEnemyHouse(house);
	// Bases not placed yet - retry on the next call, do NOT mark the map built.
	if (!StratGetHouseBaseCell(house, mx, my) || enemy == NULL ||
		!StratGetHouseBaseCell(enemy, ex, ey)) {
		return;
	}

	long mapW = (Map.MapCellWidth > 0) ? (long)Map.MapCellWidth : 0L;
	long mapH = (Map.MapCellHeight > 0) ? (long)Map.MapCellHeight : 0L;
	if (mapW <= 0 || mapH <= 0) return;
	int ox = (int)Map.MapCellX;
	int oy = (int)Map.MapCellY;

	auto passable = [&](int x, int y) -> bool {
		if (x < ox || y < oy || x >= ox + (int)mapW || y >= oy + (int)mapH) return false;
		CellClass& cc = Map[XY_Cell(x, y)];
		LandType land = cc.Land_Type();
		bool landOk = land != LAND_WATER && land != LAND_RIVER &&
			land != LAND_ROCK && land != LAND_WALL && land != LAND_NONE;
		return landOk || cc.Is_Bridge_Here();
	};

	unsigned char* side = g_SideMap[id];
	for (size_t i = 0; i < sizeof(g_SideMap[id]); i++) side[i] = SIDE_UNKNOWN;

	static const int dx4[4] = { 1, -1, 0, 0 };
	static const int dy4[4] = { 0, 0, 1, -1 };

	// HOME pass first; the FAR pass only labels cells HOME did not reach (the
	// "side[idx] != SIDE_UNKNOWN" guard doubles as visited-set and HOME-wins
	// rule), so a connected map keeps every cell HOME.
	auto bfs = [&](int sx, int sy, unsigned char label) {
		if (!passable(sx, sy)) return;
		std::vector<int> q;
		q.reserve((size_t)mapW * (size_t)mapH);
		int idx0 = (sx - ox) + (sy - oy) * MAP_CELL_W;
		if (label == SIDE_HOME || side[idx0] == SIDE_UNKNOWN) side[idx0] = label;
		q.push_back(sx);
		q.push_back(sy);
		for (size_t h = 0; h < q.size(); h += 2) {
			int cx = q[h];
			int cy = q[h + 1];
			for (int k = 0; k < 4; k++) {
				int nx = cx + dx4[k];
				int ny = cy + dy4[k];
				if (!passable(nx, ny)) continue;
				int idx = (nx - ox) + (ny - oy) * MAP_CELL_W;
				if (side[idx] != SIDE_UNKNOWN) continue;
				side[idx] = label;
				q.push_back(nx);
				q.push_back(ny);
			}
		}
	};

	bfs(mx, my, SIDE_HOME);
	bfs(ex, ey, SIDE_FAR);
	g_SideMapMatchId[id] = cur;
}

// Side label of a map cell. Gate OFF (map not built for this match yet) reads
// HOME everywhere - callers must treat that as "no opinion", never as a fact.
static int StratCellSide(HouseClass* house, int x, int y)
{
	if (!StratSideMapReady(house)) return SIDE_HOME;
	if (!StratCellInBounds(x, y)) return SIDE_UNKNOWN;
	int id = house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return SIDE_UNKNOWN;
	return g_SideMap[id][(x - Map.MapCellX) + (y - Map.MapCellY) * MAP_CELL_W];
}

// Side label of a unit's centre cell (builds the map on first use).
static int StratUnitSide(HouseClass* house, UnitClass* u)
{
	if (u == NULL) return SIDE_UNKNOWN;
	StratBuildSides(house);
	CELL c = Coord_Cell(u->Center_Coord());
	return StratCellSide(house, Cell_X(c), Cell_Y(c));
}

//----------------------------------------------------------------------------
// AIBoost 02.01 (SPEC 2027-01-01 FIX-7, user: "бот застревает на базе танками
// и ore track блокируют друг друга"): the tank-wave reserve used to hold ON
// THE CONYARD CELL in the middle of the base (StratGetHouseBaseCell), and the
// hold branch re-issued Assign_Destination(holdTgt) on every ~3 s directive
// tick (after arrival the engine clears NavCom, so the `NavCom == holdTgt`
// skip stopped matching) WITHOUT pinning ArchiveTarget - Mission_Guard_Area
// books the cell the unit happened to be standing on when the mission first
// ran (the factory apron), so once the tank arrived at the conyard it found
// itself farther from its "home" than Threat_Range/2 and walked straight back,
// then was ordered to the conyard again: an endless shuttle through the base
// lanes. The reserve tanks meanwhile parked on the SAME conyard cell, right in
// the middle of the cramped base, plugging the passages and the refinery lane
// so the harvesters (ore trucks) could not get through - the two jammed each
// other. Fix:
//   1. The reserve masses on OPEN GROUND OUTSIDE the building cluster, on the
//      enemy-facing side of the base, on DISTINCT parking slots spread over a
//      5x5 window around one assembly cell (no pile-up on a single cell).
//   2. ArchiveTarget is pinned to the slot: GUARD_AREA scans and returns to
//      the slot itself, not to wherever the unit was first ordered.
//   3. A tank already parked on its slot is left alone (no NavCom churn).
//----------------------------------------------------------------------------
#define STRAT_ASSEMBLY_SLOTS 16

struct StratAssemblyPlan {
	bool valid;
	int cx, cy;
	CELL slot[STRAT_ASSEMBLY_SLOTS];
	int slotCount;
};

// Clear ground for a parked tank: in bounds, terrain-passable to tracks
// (ignorevehicles=true keeps our own tanks from invalidating the plan - the
// slot assignment owns overlap), at least `clear` cells away from every
// building footprint (clear=2 -> a 5x5 window free of buildings).
static bool StratCellOpenForParking(int x, int y, int clear)
{
	if (!StratCellInBounds(x, y)) return false;
	if (!Map[XY_Cell(x, y)].Is_Clear_To_Move(SPEED_TRACK, true, true)) return false;
	for (int dy = -clear; dy <= clear; dy++) {
		for (int dx = -clear; dx <= clear; dx++) {
			if (!StratCellInBounds(x + dx, y + dy)) return false;
			if (Map[XY_Cell(x + dx, y + dy)].Cell_Building() != NULL) return false;
		}
	}
	return true;
}

// Build the reserve assembly plan: the best open-ground cell outside the base
// buildings (enemy-facing side, 3..10 cells from the conyard, connected to the
// base over land), plus up to 16 clear parking slots in a 5x5 window around it.
static void StratBuildAssemblyPlan(HouseClass* house, HouseClass* enemy, StratAssemblyPlan& plan)
{
	plan.valid = false;
	plan.cx = 0;
	plan.cy = 0;
	plan.slotCount = 0;
	if (house == NULL) return;
	int hx = 0, hy = 0;
	if (!StratGetHouseBaseCell(house, hx, hy)) return;
	int ex = hx, ey = hy;
	if (enemy != NULL) StratGetHouseBaseCell(enemy, ex, ey);
	int dirX = (ex > hx) ? 1 : ((ex < hx) ? -1 : 0);
	int dirY = (ey > hy) ? 1 : ((ey < hy) ? -1 : 0);

	// Keep the 6 best-scoring candidates, then take the first one the land
	// path connects to the base (a cliff pocket must not win).
	enum { SEARCH = 11, CANDIDATES = 6 };
	int topScore[CANDIDATES] = { -1000000, -1000000, -1000000, -1000000, -1000000, -1000000 };
	CELL topCell[CANDIDATES] = { 0, 0, 0, 0, 0, 0 };
	int topN = 0;
	for (int y = hy - SEARCH; y <= hy + SEARCH; y++) {
		for (int x = hx - SEARCH; x <= hx + SEARCH; x++) {
			int dist = StratCellGridDist(x, y, hx, hy);
			if (dist < 3 || dist > SEARCH - 1) continue;
			if (!StratCellOpenForParking(x, y, 2)) continue;
			int align = (x - hx) * dirX + (y - hy) * dirY;
			int score = align * 4 - abs(dist - 6) * 3;
			if (Map[XY_Cell(x, y)].Land_Type() == LAND_TIBERIUM) score -= 12;
			if (topN < CANDIDATES || score > topScore[topN - 1]) {
				int pos = (topN < CANDIDATES) ? topN++ : (CANDIDATES - 1);
				while (pos > 0 && topScore[pos - 1] < score) {
					topScore[pos] = topScore[pos - 1];
					topCell[pos] = topCell[pos - 1];
					pos--;
				}
				topScore[pos] = score;
				topCell[pos] = XY_Cell(x, y);
			}
		}
	}
	int bx = 0, by = 0;
	for (int k = 0; k < topN; k++) {
		if (topCell[k] == 0) continue;
		int cx = Cell_X(topCell[k]);
		int cy = Cell_Y(topCell[k]);
		if (StratLandPathExists(hx, hy, cx, cy)) { bx = cx; by = cy; break; }
	}
	if (bx == 0 && by == 0) return;

	plan.valid = true;
	plan.cx = bx;
	plan.cy = by;
	for (int radius = 0; radius <= 2 && plan.slotCount < STRAT_ASSEMBLY_SLOTS; radius++) {
		for (int oy = -radius; oy <= radius && plan.slotCount < STRAT_ASSEMBLY_SLOTS; oy++) {
			for (int ox = -radius; ox <= radius && plan.slotCount < STRAT_ASSEMBLY_SLOTS; ox++) {
				int ring = abs(ox);
				int oyAbs = abs(oy);
				if (oyAbs > ring) ring = oyAbs;
				if (ring != radius) continue;
				int x = bx + ox;
				int y = by + oy;
				if (!StratCellOpenForParking(x, y, 1)) continue;
				plan.slot[plan.slotCount++] = XY_Cell(x, y);
			}
		}
	}
	if (plan.slotCount == 0) plan.valid = false;
}

// Order one reserve tank to its parking slot in the assembly area: nearest
// free slot (preferring the slot it already stands on), ArchiveTarget pinned
// to the slot, GUARD_AREA. A tank already parked on its slot is left alone so
// the directive tick does not churn it. `slotUsed` is per-call scratch.
static void StratOrderHoldAtAssembly(UnitClass* u, StratAssemblyPlan const& plan,
	bool* slotUsed, int baseX, int baseY)
{
	if (u == NULL) return;
	CELL uc = Coord_Cell(u->Center_Coord());
	int ux = Cell_X(uc), uy = Cell_Y(uc);
	int slotIdx = -1;
	if (plan.valid && plan.slotCount > 0) {
		for (int s = 0; s < plan.slotCount; s++) {
			CELL sc = plan.slot[s];
			if (StratCellGridDist(ux, uy, Cell_X(sc), Cell_Y(sc)) <= 1) { slotIdx = s; break; }
		}
		if (slotIdx < 0) {
			int bestD = 9999;
			for (int s = 0; s < plan.slotCount; s++) {
				if (slotUsed[s]) continue;
				CELL sc = plan.slot[s];
				int d = StratCellGridDist(ux, uy, Cell_X(sc), Cell_Y(sc));
				if (d < bestD) { bestD = d; slotIdx = s; }
			}
		}
		if (slotIdx < 0) {
			int bestD = 9999;
			for (int s = 0; s < plan.slotCount; s++) {
				CELL sc = plan.slot[s];
				int d = StratCellGridDist(ux, uy, Cell_X(sc), Cell_Y(sc));
				if (d < bestD) { bestD = d; slotIdx = s; }
			}
		}
	}
	if (slotIdx >= 0) {
		slotUsed[slotIdx] = true;
		CELL sc = plan.slot[slotIdx];
		TARGET slotTgt = ::As_Target(sc);
		bool atSlot = (StratCellGridDist(ux, uy, Cell_X(sc), Cell_Y(sc)) <= 1);
		if (u->Mission == MISSION_GUARD_AREA && u->NavCom == slotTgt) {
			if (u->ArchiveTarget != slotTgt) u->ArchiveTarget = slotTgt;
			return;
		}
		if (atSlot && u->Mission == MISSION_GUARD_AREA && !Target_Legal(u->NavCom)) {
			if (u->ArchiveTarget != slotTgt) u->ArchiveTarget = slotTgt;
			return;
		}
		u->Assign_Destination(slotTgt);
		u->ArchiveTarget = slotTgt;
		if (u->Mission != MISSION_GUARD_AREA) u->Assign_Mission(MISSION_GUARD_AREA);
		return;
	}
	// No plan (base not placed / no open ground found): old hold cell, but
	// with ArchiveTarget pinned so the guard stops shuttling back.
	TARGET holdTgt = ::As_Target(XY_Cell(baseX, baseY));
	if (u->Mission == MISSION_GUARD_AREA && u->NavCom == holdTgt) {
		if (u->ArchiveTarget != holdTgt) u->ArchiveTarget = holdTgt;
		return;
	}
	u->Assign_Destination(holdTgt);
	u->ArchiveTarget = holdTgt;
	if (u->Mission != MISSION_GUARD_AREA) u->Assign_Mission(MISSION_GUARD_AREA);
}

// Nearest clear ground cell 2..3 cells off the harvester (guard post on the
// ore field); prefers the cell closest to the guard so it never crosses the
// truck. Returns 0 when nothing is clear.
static CELL StratFindGuardPostCell(int hx, int hy, int fromX, int fromY)
{
	for (int radius = 2; radius <= 3; radius++) {
		CELL best = 0;
		int bestD = 9999;
		for (int oy = -radius; oy <= radius; oy++) {
			for (int ox = -radius; ox <= radius; ox++) {
				int ax = abs(ox), ay = abs(oy);
				int r = (ax > ay) ? ax : ay;
				if (r != radius) continue;
				int x = hx + ox, y = hy + oy;
				if (!StratCellInBounds(x, y)) continue;
				CELL c = XY_Cell(x, y);
				if (!Map[c].Is_Clear_To_Move(SPEED_TRACK, true, true)) continue;
				if (Map[c].Cell_Building() != NULL) continue;
				int d = StratCellGridDist(x, y, fromX, fromY);
				if (d < bestD) { bestD = d; best = c; }
			}
		}
		if (best != 0) return best;
	}
	return 0;
}

// AIBoost 30.12 (SPEC 2026-12-29 R3): the sticky attack side, per match -
// latched by StratOrderTankRush on the first rush directive, reset by
// LLMStrategist_NewMatch. Declared up here because NewMatch (above) resets it.
static std::string g_RushSide[HOUSE_COUNT];
static bool g_RushSideFlipLogged[HOUSE_COUNT] = {};


static long g_SeparatedMatchId = -1;
static bool g_SeparatedCached = false;

bool LLMStrategist_BasesWaterSeparated(HouseClass* house)
{
	if (house == NULL || house->IsHuman || !Rule.AIUseLLM) return false;
	long cur = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	if (g_SeparatedMatchId == cur) return g_SeparatedCached;

	int mx = 0, my = 0, ex = 0, ey = 0;
	HouseClass* enemy = StratFindEnemyHouse(house);
	if (!StratGetHouseBaseCell(house, mx, my) || enemy == NULL ||
		!StratGetHouseBaseCell(enemy, ex, ey)) {
		// Bases not placed yet - retry next tick, do NOT cache the guess.
		return false;
	}

	bool separated = !StratLandPathExists(mx, my, ex, ey);
	g_SeparatedCached = separated;
	g_SeparatedMatchId = cur;
	if (AILog.IsEnabled()) {
		AILog.Log(AI_LOG_INFO, AI_MOD_LLM,
			"Island gate: house=%d my_base=(%d,%d) enemy_base=(%d,%d) land_path=%s -> bases_water_separated=%d",
			house->ID, mx, my, ex, ey, separated ? "BLOCKED by water" : "exists",
			separated ? 1 : 0);
	}
	return separated;
}

// Zoom center prefers enemy conyard, then mass center of enemy buildings,
// then any enemy object, then map center.
static bool StratGetEnemyZoomCenter(HouseClass* enemy, int& wx, int& wy)
{
	if (enemy != NULL) {
		BuildingClass* conyard = StratFindBuildingOfType(enemy, STRUCT_CONST);
		if (conyard != NULL) {
			CELL c = Coord_Cell(conyard->Center_Coord());
			wx = Cell_X(c);
			wy = Cell_Y(c);
			return true;
		}
		int sx = 0, sy = 0, count = 0;
		for (int i = 0; i < Buildings.Count(); i++) {
			BuildingClass* b = Buildings.Ptr(i);
			if (!StratObjectAlive(b) || StratHouseOf(b) != enemy) continue;
			CELL c = Coord_Cell(b->Center_Coord());
			sx += Cell_X(c);
			sy += Cell_Y(c);
			count++;
		}
		if (count > 0) {
			wx = sx / count;
			wy = sy / count;
			return true;
		}
		for (int i = 0; i < Units.Count(); i++) {
			UnitClass* u = Units.Ptr(i);
			if (!StratObjectAlive(u) || StratHouseOf(u) != enemy) continue;
			CELL c = Coord_Cell(u->Center_Coord());
			wx = Cell_X(c); wy = Cell_Y(c);
			return true;
		}
	}
	wx = Map.MapCellX + Map.MapCellWidth / 2;
	wy = Map.MapCellY + Map.MapCellHeight / 2;
	return (Map.MapCellWidth > 0 && Map.MapCellHeight > 0);
}

//============================================================================
// Stats / JSON state
//============================================================================

struct StratEnemyStats {
	int tanks;
	int aa;
	// int aa;                  // mobile + static AA aggregate (SAM/AAGUN + rocket soldiers)
	// int aa_sites;            // SAM site + AA gun buildings only
	// int tesla_count;
	// int flame_turret_count;
	// int rocket_infantry_count; // rocket soldiers (mobile AA infantry)
	int ground_turrets;
	int dogs_near_base;
	int harvesters_total;
	int harvesters_exposed;
	bool conyard_alive;
	int conyard_hp_pct;
};

static bool StratIsCombatVehicle(UnitType type)
{
	switch (type) {
		case UNIT_HTANK:
		case UNIT_MTANK:
		case UNIT_MTANK2:
		case UNIT_LTANK:
		case UNIT_APC:
		case UNIT_ARTY:
		case UNIT_V2_LAUNCHER:
		case UNIT_CHRONOTANK:
		case UNIT_TESLATANK:
		case UNIT_MAD:
		case UNIT_DEMOTRUCK:
			return true;
		default:
			return false;
	}
}

static int StratCountHouseCombatVehicles(HouseClass* h)
{
	if (h == NULL) return 0;
	int count = 0;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != h) continue;
		if (StratIsCombatVehicle(u->Class->Type)) count++;
	}
	return count;
}

static int StratCountHouseInfantry(HouseClass* h)
{
	if (h == NULL) return 0;
	int count = 0;
	for (int i = 0; i < Infantry.Count(); i++) {
		InfantryClass* inf = Infantry.Ptr(i);
		if (StratObjectAlive(inf) && StratHouseOf(inf) == h) count++;
	}
	return count;
}

static int StratCountHouseAircraft(HouseClass* h)
{
	if (h == NULL) return 0;
	int count = 0;
	for (int i = 0; i < Aircraft.Count(); i++) {
		AircraftClass* a = Aircraft.Ptr(i);
		if (StratObjectAlive(a) && StratHouseOf(a) == h) count++;
	}
	return count;
}

static int StratCountHouseVessels(HouseClass* h)
{
	if (h == NULL) return 0;
	int count = 0;
	for (int i = 0; i < Vessels.Count(); i++) {
		VesselClass* v = Vessels.Ptr(i);
		if (StratObjectAlive(v) && StratHouseOf(v) == h) count++;
	}
	return count;
}

static bool StratHouseHasBuilding(HouseClass* h, StructType type)
{
	return (StratFindBuildingOfType(h, type) != NULL);
}

static void StratComputeEnemyStats(HouseClass* me, HouseClass* enemy, StratEnemyStats& st)
{
	st.tanks = 0;
	st.aa = 0;
	// st.aa_sites = 0;
	// st.tesla_count = 0;
	// st.flame_turret_count = 0;
	// st.rocket_infantry_count = 0;
	st.ground_turrets = 0;
	st.dogs_near_base = 0;
	st.harvesters_total = 0;
	st.harvesters_exposed = 0;
	st.conyard_alive = false;
	st.conyard_hp_pct = 0;

	if (enemy == NULL) return;

	// Buildings.
	for (int i = 0; i < Buildings.Count(); i++) {
		BuildingClass* b = Buildings.Ptr(i);
		if (!StratObjectAlive(b) || StratHouseOf(b) != enemy) continue;
		StructType type = b->Class->Type;
		if (type == STRUCT_CONST) {
			if (!st.conyard_alive) {
				st.conyard_alive = true;
				int pct = (int)(b->Health_Ratio() * 100);
				st.conyard_hp_pct = StratClampInt(pct, 0, 100);
			}
		} else if (type == STRUCT_SAM || type == STRUCT_AAGUN) {
			st.aa++;
			// st.aa_sites++;
		}
		// if (type == STRUCT_TESLA) st.tesla_count++;
		// if (type == STRUCT_FLAME_TURRET) st.flame_turret_count++;
		if (type == STRUCT_TESLA || type == STRUCT_TURRET || type == STRUCT_FLAME_TURRET ||
			type == STRUCT_PILLBOX || type == STRUCT_CAMOPILLBOX) {
			st.ground_turrets++;
		}
	}

	// Ground vehicles.
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != enemy) continue;
		if (u->Class->Type == UNIT_HARVESTER) {
			st.harvesters_total++;
			int minDist = 9999;
			for (int bi = 0; bi < Buildings.Count(); bi++) {
				BuildingClass* b = Buildings.Ptr(bi);
				if (!StratObjectAlive(b) || StratHouseOf(b) != enemy) continue;
				int d = StratCoordGridDist(u->Center_Coord(), b->Center_Coord());
				if (d < minDist) minDist = d;
			}
			if (minDist > 12) st.harvesters_exposed++;
		} else if (StratIsCombatVehicle(u->Class->Type)) {
			st.tanks++;
		}
	}

	// Enemy rocket infantry counts as mobile AA.
	for (int i = 0; i < Infantry.Count(); i++) {
		InfantryClass* inf = Infantry.Ptr(i);
		if (!StratObjectAlive(inf) || StratHouseOf(inf) != enemy) continue;
		if (inf->Class->Type == INFANTRY_E3) st.aa++;
		// if (inf->Class->Type == INFANTRY_E3) {
			// st.aa++;
			// st.rocket_infantry_count++;
		// }
	}

	// Dogs near our base.
	int myBaseX = 0, myBaseY = 0;
	if (StratGetHouseBaseCell(me, myBaseX, myBaseY)) {
		for (int i = 0; i < Infantry.Count(); i++) {
			InfantryClass* inf = Infantry.Ptr(i);
			if (!StratObjectAlive(inf) || StratHouseOf(inf) != enemy) continue;
			if (inf->Class->Type != INFANTRY_DOG) continue;
			CELL c = Coord_Cell(inf->Center_Coord());
			int d = StratCellGridDist(Cell_X(c), Cell_Y(c), myBaseX, myBaseY);
			if (d <= 14) st.dogs_near_base++;
		}
	}
}

static void StratJsonBool(std::string& s, const char* key, bool value, bool comma)
{
	s += "\"";
	s += key;
	s += "\":";
	s += (value ? "true" : "false");
	if (comma) s += ",";
}

static void StratJsonInt(std::string& s, const char* key, long value, bool comma)
{
	char buf[48];
	sprintf_s(buf, sizeof(buf), "%ld", value);
	s += "\"";
	s += key;
	s += "\":";
	s += buf;
	if (comma) s += ",";
}

static std::string StratBuildStateJson(HouseClass* my, HouseClass* enemy, const StratEnemyStats& st)
{
	bool soviet = (my->ActLike == HOUSE_USSR || my->ActLike == HOUSE_UKRAINE || my->ActLike == HOUSE_BAD);

	bool hasHelipadOrAirstrip = StratHouseHasBuilding(my, STRUCT_HELIPAD) || StratHouseHasBuilding(my, STRUCT_AIRSTRIP);
	bool hasNavalYard = StratHouseHasBuilding(my, STRUCT_SHIP_YARD) || StratHouseHasBuilding(my, STRUCT_SUB_PEN);
	bool hasTechCenter = StratHouseHasBuilding(my, STRUCT_ADVANCED_TECH) || StratHouseHasBuilding(my, STRUCT_SOVIET_TECH);
	bool hasChrono = StratHouseHasBuilding(my, STRUCT_CHRONOSPHERE);
	bool chronoReady = false;
	if (hasChrono && SPC_CHRONOSPHERE >= 0 && SPC_CHRONOSPHERE < SPC_COUNT) {
		chronoReady = (my->SuperWeapon[SPC_CHRONOSPHERE].Is_Present() && my->SuperWeapon[SPC_CHRONOSPHERE].Is_Ready());
	}
	bool tanyaOrEngReady = false;
	{
		int tanyaCount = 0, engCount = 0;
		for (int i = 0; i < Infantry.Count(); i++) {
			InfantryClass* inf = Infantry.Ptr(i);
			if (!StratObjectAlive(inf) || StratHouseOf(inf) != my) continue;
			if (inf->Class->Type == INFANTRY_TANYA) tanyaCount++;
			else if (inf->Class->Type == INFANTRY_RENOVATOR) engCount++;
		}
		tanyaOrEngReady = (tanyaCount > 0 || engCount > 0);
		if (!tanyaOrEngReady) {
			if (my->Can_Build(&InfantryTypeClass::As_Reference(INFANTRY_TANYA), my->ActLike)) tanyaOrEngReady = true;
			if (my->Can_Build(&InfantryTypeClass::As_Reference(INFANTRY_RENOVATOR), my->ActLike)) tanyaOrEngReady = true;
		}
	}

	// Radar-plan availability flags (SPEC 4.3). Computed HERE on the game
	// thread: the radar-plan worker must never touch live game state.
	// bool canBuildTanya = my->Can_Build(&InfantryTypeClass::As_Reference(INFANTRY_TANYA), my->ActLike);
	// bool canBuildMig = my->Can_Build(&AircraftTypeClass::As_Reference(AIRCRAFT_MIG), my->ActLike);
	// bool canBuildMissileSub = my->Can_Build(&VesselTypeClass::As_Reference(VESSEL_MISSILESUB), my->ActLike);
	// bool canBuildCruiser = my->Can_Build(&VesselTypeClass::As_Reference(VESSEL_CA), my->ActLike);
	// const char* navyDecisionName = "unknown";
	// if (my->AILLMNavyDecision == LLM_NAVY_USE) navyDecisionName = "use_navy";
	// else if (my->AILLMNavyDecision == LLM_NAVY_ONLY) navyDecisionName = "only_navy";
	// else if (my->AILLMNavyDecision == LLM_NAVY_GROUND) navyDecisionName = "ground_only";

	// Map scale for the strategist (AIBoost 24.12 user): the LLM must be able
	// to tell a small map from a large one and spot water separation - a
	// TANYA_DROP Chinook op is only worth its tech-centre+helipad cost when the
	// map is large, the bases are water-separated, or the enemy tank force has
	// to be bypassed by air. Scan is cheap (one Land_Type() per cell) and runs
	// on the game thread once per snapshot interval.
	long mapW = (Map.MapCellWidth > 0) ? (long)Map.MapCellWidth : 0L;
	long mapH = (Map.MapCellHeight > 0) ? (long)Map.MapCellHeight : 0L;
	long waterCells = 0;
	long oreCells = 0;
	long gemCells = 0;
	for (long cy = 0; cy < mapH; cy++) {
		for (long cx = 0; cx < mapW; cx++) {
			CELL c = XY_Cell((int)(Map.MapCellX + cx), (int)(Map.MapCellY + cy));
			LandType land = Map[c].Land_Type();
			if (land == LAND_WATER || land == LAND_RIVER) {
				waterCells++;
			} else if (land == LAND_TIBERIUM) {
				// AIBoost 31.12: tell the LLM how much cheap ore vs valuable
				// gems the map holds (gems are worth ~3x more credits per load).
				if (Map[c].Overlay >= OVERLAY_GEMS1 && Map[c].Overlay <= OVERLAY_GEMS4) gemCells++;
				else oreCells++;
			}
		}
	}
	long totalCells = (mapW > 0 && mapH > 0) ? mapW * mapH : 1L;
	int waterPct = (int)((waterCells * 100) / totalCells);

	std::string s;
	s.reserve(1024);
	s += "{";
	s += "\"faction\":";
	s += (soviet ? "\"soviet\"" : "\"allies\"");
	s += ",";
	s += "\"map\":{";
	StratJsonInt(s, "width_cells", mapW, true);
	StratJsonInt(s, "height_cells", mapH, true);
	StratJsonInt(s, "water_pct", (long)waterPct, true);
	StratJsonInt(s, "ore_cells", oreCells, true);
	StratJsonInt(s, "gem_cells", gemCells, true);
	// AIBoost 26.12 (user): hard fact for the strategist - the two bases sit on
	// separate land masses (islands). When true a ground wave can never reach
	// the enemy and the match must be played through the air and the sea.
	StratJsonBool(s, "bases_water_separated", LLMStrategist_BasesWaterSeparated(my), false);
	s += "},";
	s += "\"my_state\":{";
	StratJsonInt(s, "credits", (long)my->Credits, true);
	StratJsonInt(s, "tanks", (long)StratCountHouseCombatVehicles(my), true);
	StratJsonInt(s, "infantry", (long)StratCountHouseInfantry(my), true);
	StratJsonInt(s, "air", (long)StratCountHouseAircraft(my), true);
	StratJsonInt(s, "navy", (long)StratCountHouseVessels(my), true);
	StratJsonBool(s, "has_helipad_or_airfield", hasHelipadOrAirstrip, true);
	StratJsonBool(s, "has_naval_yard", hasNavalYard, true);
	StratJsonBool(s, "has_tech_center", hasTechCenter, true);
	StratJsonBool(s, "has_chronosphere", hasChrono, true);
	StratJsonBool(s, "chronosphere_ready", chronoReady, true);
	StratJsonBool(s, "tanya_or_eng_ready", tanyaOrEngReady, false);
	// StratJsonBool(s, "tanya_or_eng_ready", tanyaOrEngReady, true);
	// StratJsonBool(s, "can_build_tanya", canBuildTanya, true);
	// StratJsonBool(s, "can_build_mig", canBuildMig, true);
	// StratJsonBool(s, "can_build_missile_sub", canBuildMissileSub, true);
	// StratJsonBool(s, "can_build_cruiser", canBuildCruiser, true);
	// s += "\"navy_decision\":\"";
	// s += navyDecisionName;
	// s += "\"";
	s += "},";
	s += "\"enemy_state\":{";
	StratJsonInt(s, "credits_cash", (enemy != NULL) ? (long)enemy->Credits : 0L, true);
	StratJsonInt(s, "silos_ore_stored", (enemy != NULL) ? (long)enemy->Tiberium : 0L, true);
	StratJsonInt(s, "power_generated", (enemy != NULL) ? (long)enemy->Power : 0L, true);
	StratJsonInt(s, "power_consumed", (enemy != NULL) ? (long)enemy->Drain : 0L, true);
	StratJsonBool(s, "conyard_alive", st.conyard_alive, true);
	StratJsonInt(s, "conyard_hp_pct", (long)st.conyard_hp_pct, true);
	StratJsonInt(s, "tanks", (long)st.tanks, true);
	StratJsonInt(s, "aa_units_and_turrets", (long)st.aa, true);
	// StratJsonInt(s, "aa_sites", (long)st.aa_sites, true);
	// StratJsonInt(s, "tesla_count", (long)st.tesla_count, true);
	// StratJsonInt(s, "flame_turret_count", (long)st.flame_turret_count, true);
	// StratJsonInt(s, "rocket_infantry_count", (long)st.rocket_infantry_count, true);
	StratJsonInt(s, "ground_turrets", (long)st.ground_turrets, true);
	StratJsonInt(s, "dogs_near_base", (long)st.dogs_near_base, true);
	StratJsonInt(s, "harvesters_total", (long)st.harvesters_total, true);
	StratJsonInt(s, "harvesters_exposed_outside_base", (long)st.harvesters_exposed, false);
	s += "}";
	s += "}";
	return s;
}

//============================================================================
// Snapshot builder (game thread, must be fast)
//============================================================================

static bool StratBuildSnapshot(HouseClass* house, GameSnapshot& snap)
{
	if (house == NULL) return false;
	if (Map.MapCellWidth <= 0 || Map.MapCellHeight <= 0) return false;

	StratEnemyPick pick;
	HouseClass* enemy = StratFindEnemyHouseDetail(house, &pick);
	// AIBoost 24.12: which house the strategist treats as the enemy, and whether
	// it actually has a base. The 18:56 game showed enemy_state all zeros while
	// the human base was alive (wrong house picked -> Chinook without an LZ), so
	// this line makes the next occurrence immediately visible in aiboost-llm.log.
	StratLogInfo("EnemyPick: house=%d enemy=%d src=%d score=%d buildings=%d conyard=%d enemyField=%d",
		house->ID, pick.enemyId, pick.source, pick.score, pick.buildings, pick.conyard ? 1 : 0,
		(int)house->Enemy);
	int matchId = (int)InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	int snapId = (int)InterlockedIncrement(&g_SnapshotCounter);

	std::vector<uint8_t> rgb((size_t)512 * 256 * 3, 0);

	StratRenderLeftMap(&rgb[0], house, enemy);

	int zoomX = 0, zoomY = 0;
	if (!StratGetEnemyZoomCenter(enemy, zoomX, zoomY)) {
		zoomX = Map.MapCellX + Map.MapCellWidth / 2;
		zoomY = Map.MapCellY + Map.MapCellHeight / 2;
	}
	StratRenderRightZoom(&rgb[0], house, enemy, zoomX, zoomY);

	StratEnemyStats stats;
	StratComputeEnemyStats(house, enemy, stats);
	InterlockedExchange(&g_DogsNearBase, (LONG)stats.dogs_near_base);

	snap.match_id = (uint64_t)(uint32_t)matchId;
	snap.snapshot_id = (uint64_t)(uint32_t)snapId;
	snap.house_id = house->ID;
	snap.rgb_512x256.swap(rgb);
	snap.state_json = StratBuildStateJson(house, enemy, stats);
	return true;
}

//============================================================================
// PNG encoding (worker thread) using stb_image_write
//============================================================================

static void StratStbiWriteCallback(void* context, void* data, int size)
{
	std::vector<unsigned char>* out = (std::vector<unsigned char>*)context;
	if (out == NULL || data == NULL || size <= 0) return;
	const unsigned char* p = (const unsigned char*)data;
	out->insert(out->end(), p, p + size);
}

static bool StratEncodePng(const std::vector<uint8_t>& rgb, int w, int h, std::vector<unsigned char>& png)
{
	png.clear();
	if (w <= 0 || h <= 0) return false;
	if (rgb.size() < (size_t)w * (size_t)h * 3) return false;
	int ok = stbi_write_png_to_func(StratStbiWriteCallback, &png, w, h, 3, &rgb[0], w * 3);
	return (ok != 0 && !png.empty());
}

//============================================================================
// System prompt / JSON reply parser
//============================================================================

static const char* StratSystemPrompt(void)
{
	return
		"You are the supreme macro-strategist AI for Command & Conquer: Red Alert (Remastered).\n"
		"You command a computer-controlled faction while a tactical layer (AI Boost 3.2) handles micro, pathfinding, base economy and unit production.\n"
		"Each turn you receive a JSON state of both sides plus a 512x256 composite image:\n"
		"- LEFT 256x256: full map, 1 cell = 2x2 pixels, dark sector grid every 8x8 sectors (32 px).\n"
		"  Colors: dark gray = land, blue = water, gray = rock, yellow-brown = cheap ore (gold), ice-white = valuable gems (crystals, worth ~3x more credits per load - our harvesters prioritize gem fields over ore), green = our units, red = enemy combat units, bright yellow 4x4 = enemy harvesters, cyan = our buildings, white = enemy construction yard, light gray = other enemy buildings.\n"
		"- RIGHT 256x256: 32x32 cell zoom of the enemy base at 8x8 pixels per cell (centered on the enemy construction yard).\n"
		"  Enemy buildings: red = construction yard, orange = refinery/storage, light blue = power plants, magenta = war factory/barracks/airfield/helipad, gray = other.\n"
		"  Enemy dogs = orange 4x4, enemy rocket infantry = red, enemy vehicles = red, enemy harvesters = yellow, our units = green.\n"
		"  Range circles: pink = enemy ground defenses (Tesla/turret/pillbox/flame turret), purple = enemy anti-air (SAM/AA gun/rocket infantry).\n"
		"The JSON also contains map:{width_cells,height_cells,water_pct,ore_cells,gem_cells,bases_water_separated}. ore_cells/gem_cells count the tiberium cells on the map: gems (ice-white in the image) are worth ~3x more credits per load than ore (yellow-brown), so a map rich in gem_cells means a stronger economy once the harvesters reach those fields. bases_water_separated=true is a HARD FACT: the two bases sit on separate land masses (islands) and NO land path between them exists - ground units (tanks, foot Tanya, harvester hunts) physically cannot reach the enemy. Use water_pct with the image to judge the map: a small map has both bases close and reachable on foot; a large map or water-separated bases cannot be reached by ground alone.\n"
		"You must adapt your macro strategy to this specific game state and map.\n"
		"STRATEGY OPTIONS:\n"
		"- TANK_RUSH: mass tanks and assault the enemy construction yard/war factory. The default strong answer on small maps and whenever the economy is weak or credits are low: put every war factory on tanks the moment a factory exists. No tech centre, no helipad, no Chinook, no aircraft needed. Pure tank rush is a complete strategy by itself - do not stack Tanya or air units on top of it unless the economy is strong. Set ground_target to choose what the wave strikes first: HARVESTERS starves the enemy economy, BUILDINGS grinds production down, UNITS destroys the enemy army first. The tactical layer masses the wave at your base (single tanks never trickle in alone) before it strikes. NEVER choose TANK_RUSH when bases_water_separated=true - the wave would pile up on the water and never fire a shot.\n"
		"- TANYA_GROUND: Tanya fights ON FOOT together with the tank wave (no Chinook, no helipad, no tech centre). Choose ONLY when the economy is reliable (healthy income, credits not starving) and you already have a solid tank force; she leads and finishes the ground push.\n"
		"- HUNT_HARVESTERS: send mobile ground forces to destroy enemy harvesters - but ONLY harvesters that threaten our economy (mining the ore near our base or on the fields our own harvesters work); trucks safe next to the enemy base are never hunted and the force holds instead. Among qualifying trucks the one farthest from enemy turrets is struck first.\n"
		"- AIR_STRIKE: build helipad/airfield and combat aircraft, then strike the chosen air_target_type.\n"
		"- TANYA_DROP: build a Chinook transport and Tanya/engineers, drop them behind enemy lines. EXPENSIVE and SLOW (tech centre + helipad + Chinook + Tanya). Choose ONLY when ground cannot reach or cannot win: (a) bases_water_separated=true - the bases are islands and this is THE map type for this tactic, or the map is large (map.width_cells/height_cells big) or your base is separated from the enemy by water/long distance, or (b) the enemy fields a large tank force (enemy_state.tanks high) that a ground push cannot break - bypass it by air. NEVER on small land-connected maps or against a weak enemy army with a land path: there TANK_RUSH or TANYA_GROUND win instead.\n"
		"- DEFEND: turtle with defenses and keep mobile forces near our base.\n"
		"- PHASE_INFILTRATION: use phase transport/APC to infiltrate Tanya, spies or engineers into the enemy base.\n"
		"- CRUISER_SIEGE: build naval shipyard and siege ships to bombard the enemy base.\n"
		"- SPY_SABOTAGE: infiltrate spies into key enemy buildings (only when enemy dogs are not guarding the base).\n"
		"- CHRONO_FLANK: build Chrono Tanks and Chronosphere to teleport a strike force into the enemy base from a flank.\n"
		"- CHRONOSPHERE: ALLIES ONLY. Build the Chronosphere once your tank force can hold the enemy and the economy is not starving your tank production. When the Chronosphere is charged, a game script removes one key enemy unit from the fight: the enemy MCV (or its ore truck when the MCV is missing) is teleported right under your own tanks and shot down. Choose this only as Allies with a strong tank economy; it does not replace your tank army.\n"
		"ISLAND RULE (bases_water_separated=true): the two bases are on separate islands - a ground assault is impossible. TANK_RUSH / TANYA_GROUND / HUNT_HARVESTERS cannot reach the enemy and must NOT be your winning plan. Play through the sea and the sky: AIR_STRIKE (MiG/Longbow wing) and/or TANYA_DROP (Chinook + Tanya behind enemy lines); Allies may add CRUISER_SIEGE. Tanks keep being built for base defence either way, but the decisive arm is air/navy - set build_air_combat=true and/or build_chinook_tanya=true, and keep the air/drop plan for several turns while the tech centre / helipad / airstrip grow (they need minutes).\n"
		"You MUST reply with ONE valid JSON object and NOTHING ELSE (no markdown, no explanations, no code fences).\n"
		"Exact schema:\n"
		"{\"strategy\":\"TANK_RUSH\",\"air_target_type\":\"CONYARD\",\"ground_target\":\"HARVESTERS\",\"attack_side\":\"SOUTH\",\"build_chinook_tanya\":false,\"build_air_combat\":false}\n"
		"Allowed strategy values: TANK_RUSH, TANYA_GROUND, HUNT_HARVESTERS, AIR_STRIKE, TANYA_DROP, DEFEND, PHASE_INFILTRATION, CRUISER_SIEGE, SPY_SABOTAGE, CHRONO_FLANK, CHRONOSPHERE.\n"
		"Allowed air_target_type values: CONYARD, SILOS_REF, POWER, HARVESTERS.\n"
		"Allowed ground_target values: HARVESTERS, BUILDINGS, UNITS.\n"
		"ground_target (TANK_RUSH / TANYA_GROUND): what the ground wave attacks first. HARVESTERS = starve the enemy economy (best when enemy_state.harvesters_total is high and the enemy keeps trucks in the field). BUILDINGS = grind down enemy production (safe default). UNITS = destroy the enemy army first (best when enemy_state.tanks clearly exceeds yours). You decide this per map - the tactical layer only executes the choice. EXCEPTION: on a SMALL map (map.width_cells/height_cells <= 96) the tactical layer auto-hunts enemy ore trucks during any ground rush no matter which value you pick, but ONLY trucks that threaten our economy (at our base or on the ore our own harvesters mine - trucks safe next to the enemy base are ignored and the wave attacks the base through a gap in the defenses instead); our own trucks are guarded automatically.\n"
		"Allowed attack_side values: NORTH, SOUTH, EAST, WEST, NE, NW, SE, SW.\n"
		"FACTION NOTES: the soviet faction has NO siege cruiser - never choose CRUISER_SIEGE for soviet (prefer AIR_STRIKE, TANK_RUSH, TANYA_GROUND, PHASE_INFILTRATION or CHRONO_FLANK). The CHRONOSPHERE trap is ALLIES ONLY - never choose it for soviet.\n"
		"Both factions can build a radar, then a tech centre, a helipad (Longbow/Hind/Chinook) and an airfield (MiG/Yak); AIR_STRIKE, TANYA_DROP and PHASE_INFILTRATION require those.\n"
		"LATE GAME: once the second war factory and the radar are up, the tactical layer maintains a standing strike wing (6+ MiG for soviet / 6+ Longbow for allies) and superweapons become buildable (soviet: Nuke silo + Iron Curtain; allies: Chronosphere). CHRONOSPHERE, AIR_STRIKE and TANYA_DROP stay strong late-game picks - do not stay on TANK_RUSH forever just because it opened the match.\n"
		"NO WASTE RULE: never build a tech centre, helipad or Chinook unless your chosen strategy (or a build flag below) actually requires it. On small maps with a reachable enemy, the tech-centre+helipad+Chinook chain starves the tank production that wins the game.\n"
		"TARGET PRIORITY: CONYARD (stops enemy production) > SILOS_REF (refinery/silo, cripples economy) > POWER (defenses/radar) > HARVESTERS (economy). If the preferred target is heavily defended (look at pink/purple range circles), choose a softer high-value target instead; the whole army and air force will focus air_target_type.\n"
		"STRATEGY PERSISTENCE: your directive is applied for at least 90 seconds before a different strategy can replace it. Choose ONE plan and keep it; do not flip strategies every turn. AIR_STRIKE and TANYA_DROP need minutes to build the aircraft/helipad, Chinook and Tanya, so keep them for several turns. TANK_RUSH and TANYA_GROUND pay off immediately - prefer them when in doubt.\n"
		"Vary your strategy over time: if my_state already has many tanks/navy/air relative to the enemy, pick a different strategy that exploits the enemy's weakness shown in the state and image.\n"
		"build_chinook_tanya: true ONLY together with TANYA_DROP (Chinook + Tanya/engineer production). Never set it for TANK_RUSH or TANYA_GROUND.\n"
		"build_air_combat: true when combat aircraft (Longbow/Hind/MiG/Yak) should be prioritized (required for AIR_STRIKE, useful alongside ground pushes). On an island map (bases_water_separated=true) set it true together with AIR_STRIKE or TANYA_DROP - the air wing is the winning arm there.\n"
		"Always answer with the JSON object only.";
}

static std::string StratUpper(const std::string& s)
{
	std::string out;
	out.reserve(s.size());
	for (size_t i = 0; i < s.size(); i++) {
		char c = s[i];
		if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
		out += c;
	}
	return out;
}

static std::string StratTrim(const std::string& s)
{
	size_t a = 0;
	size_t b = s.size();
	while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) a++;
	while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) b--;
	return s.substr(a, b - a);
}

static int StratCodeFromName(const std::string& raw)
{
	std::string name = StratUpper(StratTrim(raw));
	if (name == "TANK_RUSH") return LLM_STRAT_TANK_RUSH;
	if (name == "TANYA_GROUND") return LLM_STRAT_TANYA_GROUND;
	if (name == "HUNT_HARVESTERS") return LLM_STRAT_HUNT_HARVESTERS;
	if (name == "AIR_STRIKE") return LLM_STRAT_AIR_STRIKE;
	if (name == "TANYA_DROP") return LLM_STRAT_TANYA_DROP;
	if (name == "DEFEND") return LLM_STRAT_DEFEND;
	if (name == "PHASE_INFILTRATION") return LLM_STRAT_PHASE_INFILTRATION;
	if (name == "CRUISER_SIEGE") return LLM_STRAT_CRUISER_SIEGE;
	if (name == "SPY_SABOTAGE") return LLM_STRAT_SPY_SABOTAGE;
	if (name == "CHRONO_FLANK") return LLM_STRAT_CHRONO_FLANK;
	if (name == "CHRONOSPHERE") return LLM_STRAT_CHRONOSPHERE;
	return LLM_STRAT_NONE;
}

static bool StratJsonExtractString(const std::string& json, const char* key, std::string& out)
{
	std::string pat = "\"";
	pat += key;
	pat += "\"";
	size_t pos = json.find(pat);
	if (pos == std::string::npos) return false;
	pos = json.find(':', pos + pat.size());
	if (pos == std::string::npos) return false;
	pos++;
	while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\r' || json[pos] == '\n')) pos++;
	if (pos >= json.size()) return false;
	if (json[pos] == '"') {
		pos++;
		std::string val;
		while (pos < json.size() && json[pos] != '"') {
			if (json[pos] == '\\' && pos + 1 < json.size()) {
				pos++;
				val += json[pos];
			} else {
				val += json[pos];
			}
			pos++;
		}
		if (pos >= json.size()) return false;
		out = val;
		return true;
	}
	size_t start = pos;
	while (pos < json.size() && json[pos] != ',' && json[pos] != '}' &&
		json[pos] != ' ' && json[pos] != '\t' && json[pos] != '\r' && json[pos] != '\n') {
		pos++;
	}
	if (pos > start) {
		out = json.substr(start, pos - start);
		return true;
	}
	return false;
}

static bool StratJsonExtractBool(const std::string& json, const char* key, bool& out)
{
	std::string pat = "\"";
	pat += key;
	pat += "\"";
	size_t pos = json.find(pat);
	if (pos == std::string::npos) return false;
	pos = json.find(':', pos + pat.size());
	if (pos == std::string::npos) return false;
	pos++;
	while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\r' || json[pos] == '\n')) pos++;
	if (pos >= json.size()) return false;
	if (json.compare(pos, 4, "true") == 0) { out = true; return true; }
	if (json.compare(pos, 5, "false") == 0) { out = false; return true; }
	if (json[pos] == '1') { out = true; return true; }
	if (json[pos] == '0') { out = false; return true; }
	return false;
}

static bool StratParseDirective(const std::string& content, StrategicDirective& d)
{
	size_t l = content.find('{');
	size_t r = content.rfind('}');
	if (l == std::string::npos || r == std::string::npos || r <= l) return false;
	std::string json = content.substr(l, r - l + 1);

	std::string stratName;
	if (!StratJsonExtractString(json, "strategy", stratName)) return false;
	int code = StratCodeFromName(stratName);
	if (code == LLM_STRAT_NONE) {
		StratLogWarn("ParseDirective: unknown strategy '%s', defaulting to TANK_RUSH", stratName.c_str());
		stratName = "TANK_RUSH";
		code = LLM_STRAT_TANK_RUSH;
	}
	(void)code;

	std::string targetType = "CONYARD";
	std::string rawTarget;
	if (StratJsonExtractString(json, "air_target_type", rawTarget)) {
		std::string up = StratUpper(StratTrim(rawTarget));
		if (up == "CONYARD" || up == "SILOS_REF" || up == "POWER" || up == "HARVESTERS") {
			targetType = up;
		}
	}

	std::string side = "SOUTH";
	std::string rawSide;
	// AIBoost 26.12 (user): the LLM chooses the ground-wave target.
	std::string groundTarget = "HARVESTERS";
	std::string rawGround;
	if (StratJsonExtractString(json, "ground_target", rawGround)) {
		std::string up = StratUpper(StratTrim(rawGround));
		if (up == "HARVESTERS" || up == "BUILDINGS" || up == "UNITS") {
			groundTarget = up;
		} else {
			StratLogWarn("ParseDirective: unknown ground_target '%s', defaulting to HARVESTERS", up.c_str());
		}
	}

	if (StratJsonExtractString(json, "attack_side", rawSide)) {
		std::string up = StratUpper(StratTrim(rawSide));
		if (up == "NORTH" || up == "SOUTH" || up == "EAST" || up == "WEST" ||
			up == "NE" || up == "NW" || up == "SE" || up == "SW") {
			side = up;
		}
	}

	bool chinook = false;
	bool airCombat = false;
	StratJsonExtractBool(json, "build_chinook_tanya", chinook);
	StratJsonExtractBool(json, "build_air_combat", airCombat);

	d.strategy = StratUpper(StratTrim(stratName));
	d.air_target_type = targetType;
	d.ground_target = groundTarget;
	d.attack_side = side;
	d.build_chinook_tanya = chinook;
	d.build_air_combat = airCombat;
	return true;
}

static LONG StratComputeFlags(const StrategicDirective& d, int code)
{
	LONG flags = 0;
	if (d.build_air_combat || code == LLM_STRAT_AIR_STRIKE) flags |= STRAT_FLAG_AIR_COMBAT;
	// AIBoost 24.12 (user): TANYA_GROUND is a pure ground tactic - Tanya fights
	// on foot, never via Chinook. Strip any chinook/tanya-drop flags the LLM may
	// have set anyway so the helipad/tech-centre/Chinook chain cannot start
	// under a ground directive (that chain starved the tank rush in the
	// 24.12 21:28 match).
	if (code == LLM_STRAT_TANYA_GROUND) return flags;
	if (d.build_chinook_tanya || code == LLM_STRAT_TANYA_DROP) flags |= STRAT_FLAG_CHINOOK_TANYA;
	if (code == LLM_STRAT_TANYA_DROP || code == LLM_STRAT_PHASE_INFILTRATION || d.build_chinook_tanya) flags |= STRAT_FLAG_TANYA_DROP;
	return flags;
}

static bool StratPublishDirective(const StrategicDirective& d)
{
	LONG curMatch = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	if ((LONG)(uint32_t)(d.match_id & 0xFFFFFFFFULL) != curMatch) {
		return false;
	}

	int code = StratCodeFromName(d.strategy);
	ULONG now = GetTickCount();

	// Strategy stickiness: keep the active plan for at least STRAT_MIN_HOLD_MS.
	// The LLM still gets a fresh snapshot every STRAT_SNAPSHOT_INTERVAL_FRAMES
	// and can update air_target_type / flags when the strategy name is unchanged,
	// but it cannot flip TANK_RUSH -> DEFEND -> TANK_RUSH every turn. That is what
	// previously aborted TANYA_DROP before the Chinook/Tanya could even be built.
	bool active = (InterlockedCompareExchange(&g_DirectiveValid, 0, 0) != 0) &&
		(InterlockedCompareExchange(&g_DirectiveMatchId, 0, 0) == curMatch);
	int curCode = LLM_STRAT_NONE;
	if (active) {
		curCode = (int)InterlockedCompareExchange(&g_DirectiveStrategy, 0, 0);
		ULONG started = (ULONG)InterlockedCompareExchange(&g_DirectivePublishedMs, 0, 0);
		if (code != curCode && started != 0 &&
			(LONG)(now - started) < (LONG)STRAT_MIN_HOLD_MS) {
			StratLogInfo("strategy flip suppressed: code %d -> %d ('%s') after %lu ms (hold %lu ms)",
				curCode, code, d.strategy.c_str(), (unsigned long)(now - started),
				(unsigned long)STRAT_MIN_HOLD_MS);
			return false;
		}
	}

	{
		std::lock_guard<std::mutex> lock(g_MailboxMutex);
		g_ActiveDirective = d;
		g_ActiveDirective.valid = true;
	}
	LONG flags = StratComputeFlags(d, code);
	// Publish fields before flipping valid/match id.
	InterlockedExchange(&g_DirectiveStrategy, (LONG)code);
	InterlockedExchange(&g_DirectiveFlags, flags);
	InterlockedExchange(&g_DirectiveMatchId, curMatch);
	// g_DirectivePublishedMs records when the current strategy started, not the
	// last refresh of the same strategy, so the hold window is a real minimum.
	if (!active || code != curCode) {
		InterlockedExchange(&g_DirectivePublishedMs, (LONG)now);
	}
	InterlockedExchange(&g_DirectiveValid, 1);
	return true;
}

//============================================================================
// Worker thread
//============================================================================

static void StratProcessSnapshot(GameSnapshot& snap)
{
	LONG curMatch = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	if ((LONG)(uint32_t)(snap.match_id & 0xFFFFFFFFULL) != curMatch) {
		StratLogInfo("strategy worker: stale snapshot (match %u vs current %ld) dropped",
			(unsigned)(uint32_t)snap.match_id, (long)curMatch);
		return;
	}

	std::vector<unsigned char> png;
	if (!StratEncodePng(snap.rgb_512x256, 512, 256, png)) {
		StratLogWarn("strategy worker: PNG encode failed");
		InterlockedExchange(&g_RetryNotBeforeTick, (LONG)(GetTickCount() + 500UL));
		return;
	}

	const char* endpoint = (Rule.AILLMEndpoint[0] != 0) ? Rule.AILLMEndpoint : "http://localhost:1234/v1/chat/completions";
	const char* model = (Rule.AILLMModel[0] != 0) ? Rule.AILLMModel : "local-model";
	const char* apiKey = (Rule.AILLMApiKey[0] != 0) ? Rule.AILLMApiKey : "lm-studio";
	int timeoutMs = (Rule.AILLMTimeoutMs > 0) ? Rule.AILLMTimeoutMs : 60000;
	bool sendImage = Rule.AILLMSendMapImage;

	std::string userText;
	userText.reserve(snap.state_json.size() + 128);
	userText += "Current game state JSON:\n";
	userText += snap.state_json;
	userText += "\nRespond with the directive JSON object only.";

	// Debug log: full request details for every tactic snapshot (same file as useNavy).
	if (Rule.AILLMDebug) {
		char buf[512];
		std::string req_log = "=== LLM strategy request ===\n";
		sprintf_s(buf, sizeof(buf), "house: %d, match: %llu, snapshot: %llu\n",
			snap.house_id, (unsigned long long)(snap.match_id & 0xFFFFFFFFULL),
			(unsigned long long)snap.snapshot_id);
		req_log += buf;
		req_log += "endpoint: ";
		req_log += endpoint;
		req_log += "\nmodel: ";
		req_log += model;
		sprintf_s(buf, sizeof(buf), ", image_sent: %s\n", (sendImage && !png.empty()) ? "yes" : "no");
		req_log += buf;
		req_log += "state_json:\n" + snap.state_json;
		req_log += "\nprompt_tail: Respond with the directive JSON object only.\n";
		LLMStrategy_Log(req_log.c_str());
	}

	std::string body = LLMStrategy_BuildChatBody(model, StratSystemPrompt(), userText, png, sendImage);
	std::string response;
	std::string error;
	DWORD started = GetTickCount();
	bool ok = LLMStrategy_HttpPost(endpoint, apiKey, body, timeoutMs, response, error);
	DWORD elapsed = GetTickCount() - started;

	if (!ok) {
		StratLogWarn("strategy worker: HTTP failed after %lu ms: %s", (unsigned long)elapsed, error.c_str());
		if (Rule.AILLMDebug) {
			std::string err_log = StratResponseDebugHeader(snap, endpoint, model, sendImage && !png.empty(), elapsed, body.size());
			err_log += "http_ok: no\nerror: ";
			err_log += error;
			err_log += "\n";
			LLMStrategy_Log(err_log.c_str());
		}
		InterlockedExchange(&g_RetryNotBeforeTick, (LONG)(GetTickCount() + 5000UL));
		return;
	}

	std::string content;
	bool have_content = LLMStrategy_ExtractAssistantContent(response, content);

	// Debug log: EVERY assistant answer of the tactic layer goes to aiboost-llm.log,
	// not only failures - same treatment as the useNavy response block.
	if (Rule.AILLMDebug) {
		std::string resp_log = StratResponseDebugHeader(snap, endpoint, model, sendImage && !png.empty(), elapsed, body.size());
		resp_log += "http_ok: yes\n";
		resp_log += have_content ? "assistant content:\n" : "assistant content extraction FAILED (raw response tail below):\n";
		if (have_content) {
			resp_log += content;
		} else if (!response.empty()) {
			const char* rawTail = (response.size() > 4096) ? response.c_str() + response.size() - 4096 : response.c_str();
			resp_log += rawTail;
		}
		resp_log += "\n";
		LLMStrategy_Log(resp_log.c_str());
	}

	if (!have_content) {
		StratLogWarn("strategy worker: could not extract assistant content from response (%lu bytes)", (unsigned long)response.size());
		InterlockedExchange(&g_RetryNotBeforeTick, (LONG)(GetTickCount() + 2000UL));
		return;
	}

	StrategicDirective d;
	if (!StratParseDirective(content, d)) {
		// Log the raw response tail too: an empty content with finish_reason "length"
		// means max_tokens was exhausted by reasoning_content (see RULES.H AILLMMaxTokens).
		const char* rawTail = (response.size() > 500) ? response.c_str() + response.size() - 500 : response.c_str();
		StratLogWarn("strategy worker: directive JSON parse failed, content: %.200s | raw tail (%lu bytes): %s",
			content.c_str(), (unsigned long)response.size(), rawTail);
		InterlockedExchange(&g_RetryNotBeforeTick, (LONG)(GetTickCount() + 2000UL));
		return;
	}
	d.match_id = snap.match_id;
	d.valid = true;

	// Re-check match id right before publishing so a directive from an old
	// match can never leak into a newly started scenario.
	curMatch = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	if ((LONG)(uint32_t)(d.match_id & 0xFFFFFFFFULL) != curMatch) {
		StratLogInfo("strategy worker: directive discarded, match changed during request");
		return;
	}
	bool published = StratPublishDirective(d);
	InterlockedExchange(&g_RetryNotBeforeTick, 0);

	// AIBoost 26.12: log the REAL outcome. StratPublishDirective may refuse the
	// directive (strategy hold / stale match) - the old unconditional line made
	// a suppressed TANYA_DROP look published in aiboost-action.log.
	if (published) {
		StratLogInfo("strategy worker: directive published match=%u strategy=%s air_target=%s side=%s chinook=%d air_combat=%d (http %lu ms, png %zu bytes)",
			(unsigned)(uint32_t)d.match_id, d.strategy.c_str(), d.air_target_type.c_str(), d.attack_side.c_str(),
			d.build_chinook_tanya ? 1 : 0, d.build_air_combat ? 1 : 0,
			(unsigned long)elapsed, png.size());
	} else {
		StratLogInfo("strategy worker: directive NOT applied (hold/stale) match=%u strategy=%s chinook=%d air_combat=%d (http %lu ms, png %zu bytes)",
			(unsigned)(uint32_t)d.match_id, d.strategy.c_str(),
			d.build_chinook_tanya ? 1 : 0, d.build_air_combat ? 1 : 0,
			(unsigned long)elapsed, png.size());
	}
}

static unsigned __stdcall StratWorkerThreadProc(void* param)
{
	(void)param;
	StratLogInfo("strategy worker thread started");
	for (;;) {
		GameSnapshot snap;
		{
			std::unique_lock<std::mutex> lock(g_MailboxMutex);
			while (!g_WorkerStop && !g_HasPendingSnapshot) {
				g_MailboxCv.wait(lock);
			}
			if (g_WorkerStop) break;
			snap = std::move(g_PendingSnapshot);
			g_PendingSnapshot = GameSnapshot();
			g_HasPendingSnapshot = false;
		}
		StratProcessSnapshot(snap);
		InterlockedExchange(&g_WorkerBusy, 0);
	}
	StratLogInfo("strategy worker thread stopped");
	return 0;
}

static void StratEnsureWorker(void)
{
	if (g_WorkerThread != NULL || g_WorkerShutdown) return;
	unsigned tid = 0;
	uintptr_t h = _beginthreadex(NULL, 0, StratWorkerThreadProc, NULL, 0, &tid);
	if (h == 0) {
		g_WorkerShutdown = true;
		StratLogWarn("strategy worker thread creation FAILED");
		return;
	}
	g_WorkerThread = (HANDLE)h;
	StratLogInfo("strategy worker thread created (id=%u)", tid);
}

//============================================================================
// One-shot radar tactic plan (Phase 1: USSR only)
//
// Trigger: HouseClass::AI calls LLMStrategist_RequestRadarTacticPlan while
// BQuantity[STRUCT_RADAR] >= 1. The game thread snapshots the map + state,
// a dedicated worker thread (NOT the periodic strategist mailbox) asks the
// LLM to rank TANYA_DROP / MIG_SQUAD / NAVAL_PUSH, validates the answer and
// publishes the ranked plan once per house per match. The plan never
// refreshes; it only steers construction/production priorities (build gates),
// while the periodic directive keeps steering army orders.
//============================================================================

// struct StratRadarPlanRequest {
	// uint64_t match_id;
	// int house_id;
	// std::vector<uint8_t> rgb_512x256;
	// std::string state_json;
	// Availability captured on the game thread at request time (inside the
	// state JSON): the worker thread must NEVER touch live game state.
	// bool can_build_tanya;
	// bool can_build_mig;
	// bool can_build_missile_sub;
	// bool can_build_cruiser;
	// int navy_decision; // LLM_NAVY_*
	// bool send_image;
	// std::string endpoint;
	// std::string model;
	// std::string api_key;
	// int timeout_ms;
	// StratRadarPlanRequest()
		// : match_id(0), house_id(-1), can_build_tanya(false), can_build_mig(false),
		  // can_build_missile_sub(false), can_build_cruiser(false), navy_decision(-1),
		  // send_image(false), timeout_ms(60000) {}
// };

// static const char* StratRadarPlanTacticName(int code)
// {
	// if (code == RADAR_TACTIC_TANYA_DROP) return "TANYA_DROP";
	// if (code == RADAR_TACTIC_MIG_SQUAD) return "MIG_SQUAD";
	// if (code == RADAR_TACTIC_NAVAL_PUSH) return "NAVAL_PUSH";
	// return "NONE";
// }

// static int StratRadarPlanTacticCode(const std::string& name)
// {
	// if (name == "TANYA_DROP") return RADAR_TACTIC_TANYA_DROP;
	// if (name == "MIG_SQUAD") return RADAR_TACTIC_MIG_SQUAD;
	// if (name == "NAVAL_PUSH") return RADAR_TACTIC_NAVAL_PUSH;
	// return RADAR_TACTIC_NONE;
// }

// static const char* StratRadarPlanSystemPrompt(void)
// {
	// return "You are the tactical planner of a Soviet Red Alert AI commander. The radar just went up and the late-game support strategy is decided ONCE for the whole match. Rank the three available support tactics for THIS game.\n"
	// "\n"
	// "Respond with ONLY this JSON object, no markdown, no explanations:\n"
	// "{\"plan\":[{\"tactic\":\"TANYA_DROP\",\"priority\":1},{\"tactic\":\"MIG_SQUAD\",\"priority\":2},{\"tactic\":\"NAVAL_PUSH\",\"priority\":3}]}\n"
	// "\n"
	// "Tactics and prerequisites:\n"
	// "1. TANYA_DROP - fast Tanya drop by Chinook. Needs helipad + tech centre + Chinook + Tanya. Judge the enemy anti-air near your base from the right zoom panel and enemy_state: aa_units_and_turrets, aa_sites, rocket_infantry_count, ground_turrets, tesla_count, flame_turret_count, dogs_near_base. Chinooks are fragile: heavy AA, many rocket soldiers or dogs around the base => rank it LAST.\n"
	// "2. MIG_SQUAD - strike wing of at least 6 MiGs from an airstrip, no tech centre needed. Fast and reliable; the safe default for Soviet commanders.\n"
	// "3. NAVAL_PUSH - naval push with missile submarines. Needs tech centre + sub pen + water access. Check can_build_missile_sub and navy_decision in the state JSON: when can_build_missile_sub is false the tactic can never be executed - rank it LAST (the engine removes it automatically); when navy_decision is \"ground_only\" prefer ground tactics first.\n"
	// "\n"
	// "Rules:\n"
	// "- priority 1 = execute first, 3 = execute last. List every tactic exactly once.\n"
	// "- Map image: left panel = whole map (water fraction, ore spread), right panel = zoom on the enemy base.\n"
	// "- Consider enemy_state.tanks and harvesters_total (economic warfare) and the \"faction\" field.\n"
	// "- Never invent tactics outside the three above.";
// }

// Parses + validates the plan JSON (worker thread, string-only). Returns
// false when no usable entry was found. Unavailable tactics (NAVAL_PUSH
// without a buildable missile sub) are rejected with a WARN, duplicates and
// unknown names are dropped, missing tactics are filled with the Soviet
// baseline (MIG_SQUAD first), and the surviving ranks are renumbered 1..N
// without gaps.
// static bool StratParseRadarPlan(const std::string& content, const StratRadarPlanRequest* req, int ranks[4])
// {
	// size_t pos = content.find("\"plan\"");
	// if (pos == std::string::npos) return false;
	// pos = content.find('[', pos);
	// if (pos == std::string::npos) return false;
	// size_t arrEnd = content.find(']', pos);

	// bool picked[4] = {false, false, false, false};
	// int prioOf[4] = {0, 0, 0, 0}; // 99 = present but unranked
	// int foundCount = 0;

	// size_t scan = pos;
	// for (;;) {
		// size_t objStart = content.find('{', scan);
		// if (objStart == std::string::npos) break;
		// if (arrEnd != std::string::npos && objStart > arrEnd) break;
		// size_t objEnd = content.find('}', objStart);
		// if (objEnd == std::string::npos) break;
		// scan = objEnd + 1;

		// std::string entry = content.substr(objStart, objEnd - objStart + 1);

		// size_t tpos = entry.find("\"tactic\"");
		// if (tpos == std::string::npos) continue;
		// tpos = entry.find(':', tpos);
		// if (tpos == std::string::npos) continue;
		// size_t q1 = entry.find('"', tpos);
		// if (q1 == std::string::npos) continue;
		// size_t q2 = entry.find('"', q1 + 1);
		// if (q2 == std::string::npos) continue;
		// int code = StratRadarPlanTacticCode(entry.substr(q1 + 1, q2 - q1 - 1));
		// if (code == RADAR_TACTIC_NONE) {
			// StratLogWarn("radar plan parse: unknown tactic entry dropped: %.40s", entry.c_str());
			// continue;
		// }

		// int prio = 0;
		// size_t ppos = entry.find("\"priority\"");
		// if (ppos != std::string::npos) {
			// ppos = entry.find(':', ppos);
			// if (ppos != std::string::npos) prio = atoi(entry.c_str() + ppos + 1);
		// }

		// Availability demerit: the missile sub needs Aftermath content; without
		// it NAVAL_PUSH can never be executed and is forbidden (SPEC R2/R5).
		// if (code == RADAR_TACTIC_NAVAL_PUSH && !req->can_build_missile_sub) {
			// StratLogWarn("radar plan parse: NAVAL_PUSH rejected - missile submarine NOT buildable (no Aftermath units?)");
			// continue;
		// }
		// if (picked[code]) {
			// StratLogWarn("radar plan parse: duplicate %s entry dropped", StratRadarPlanTacticName(code));
			// continue;
		// }

		// picked[code] = true;
		// prioOf[code] = (prio >= 1 && prio <= 3) ? prio : 99;
		// foundCount++;
	// }

	// if (foundCount == 0) return false;

	// Fill missing tactics with the Soviet baseline order (MIG_SQUAD is the
	// safe default; NAVAL_PUSH only when actually available).
	// static const int baseline[3] = { RADAR_TACTIC_MIG_SQUAD, RADAR_TACTIC_TANYA_DROP, RADAR_TACTIC_NAVAL_PUSH };
	// for (int i = 0; i < 3; i++) {
		// int code = baseline[i];
		// if (code == RADAR_TACTIC_NAVAL_PUSH && !req->can_build_missile_sub) continue;
		// if (!picked[code]) {
			// picked[code] = true;
			// prioOf[code] = 99;
			// foundCount++;
			// StratLogInfo("radar plan parse: %s missing from the answer, filled with the default rank", StratRadarPlanTacticName(code));
		// }
	// }

	// Renumber: explicit priorities 1..3 first (ties keep the enum order),
	// unranked (99) tactics last. Ranks end up as 1..N without gaps.
	// int order[3];
	// int n = 0;
	// for (int slot = 1; slot <= 3 && n < 3; slot++) {
		// for (int code = RADAR_TACTIC_TANYA_DROP; code <= RADAR_TACTIC_NAVAL_PUSH; code++) {
			// if (picked[code] && prioOf[code] == slot && n < 3) order[n++] = code;
		// }
	// }
	// for (int code = RADAR_TACTIC_TANYA_DROP; code <= RADAR_TACTIC_NAVAL_PUSH; code++) {
		// if (picked[code] && prioOf[code] == 99 && n < 3) order[n++] = code;
	// }

	// ranks[1] = (n >= 1) ? order[0] : RADAR_TACTIC_NONE;
	// ranks[2] = (n >= 2) ? order[1] : RADAR_TACTIC_NONE;
	// ranks[3] = (n >= 3) ? order[2] : RADAR_TACTIC_NONE;
	// return true;
// }

// static unsigned __stdcall StratRadarPlanThreadProc(void* param)
// {
	// StratRadarPlanRequest* req = (StratRadarPlanRequest*)param;

	// LONG curMatch = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	// if ((LONG)(uint32_t)(req->match_id & 0xFFFFFFFFULL) != curMatch) {
		// StratLogInfo("radar plan worker: stale request (match %u vs current %ld) dropped",
			// (unsigned)(uint32_t)req->match_id, (long)curMatch);
		// delete req;
		// InterlockedExchange(&g_RadarPlanBusy, 0);
		// return 0;
	// }

	// StratLogInfo("radar plan worker: START house=%d (rgb %zu bytes, state %zu chars)",
		// req->house_id, req->rgb_512x256.size(), req->state_json.size());

	// PNG encode (stb, in-memory).
	// std::vector<unsigned char> png;
	// if (!StratEncodePng(req->rgb_512x256, 512, 256, png)) {
		// StratLogWarn("radar plan worker: PNG encode FAILED, plan abandoned (default build chain stays in effect)");
		// delete req;
		// InterlockedExchange(&g_RadarPlanBusy, 0);
		// return 0;
	// }

	// std::string userText;
	// userText.reserve(req->state_json.size() + 128);
	// userText += "Current game state JSON:\n";
	// userText += req->state_json;
	// userText += "\nRespond with the plan JSON object only.";

	// bool image_sent = (req->send_image && !png.empty());
	// std::string body = LLMStrategy_BuildChatBody(req->model, StratRadarPlanSystemPrompt(), userText, png, image_sent);

	// Up to 3 attempts, 5 s apart. The game thread never waits: this runs on
	// the worker thread, and Sleep() here is fine (g_WorkerShutdown aborts).
	// std::string response;
	// std::string error;
	// std::string content;
	// bool have_content = false;
	// bool http_ok = false;
	// DWORD elapsed = 0;
	// for (int attempt = 1; attempt <= 3; attempt++) {
		// if (g_WorkerShutdown) break;
		// Match may have changed between attempts: never serve an old match.
		// curMatch = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
		// if ((LONG)(uint32_t)(req->match_id & 0xFFFFFFFFULL) != curMatch) {
			// StratLogInfo("radar plan worker: match changed during retry, request dropped");
			// break;
		// }
		// DWORD started = GetTickCount();
		// http_ok = LLMStrategy_HttpPost(req->endpoint, req->api_key, body, req->timeout_ms, response, error);
		// elapsed = GetTickCount() - started;
		// if (http_ok) {
			// have_content = LLMStrategy_ExtractAssistantContent(response, content);
			// if (have_content) break;
			// StratLogWarn("radar plan worker: attempt %d - content extraction failed (%lu bytes response)",
				// attempt, (unsigned long)response.size());
		// } else {
			// StratLogWarn("radar plan worker: attempt %d - HTTP failed after %lu ms: %s",
				// attempt, (unsigned long)elapsed, error.c_str());
		// }
		// if (attempt < 3 && !g_WorkerShutdown) Sleep(5000);
	// }

	// if (!http_ok || !have_content) {
		// StratLogWarn("radar plan worker: house %d plan request GAVE UP (3 attempts) - default build chain stays in effect",
			// req->house_id);
		// if (Rule.AILLMDebug) {
			// char buf[512];
			// std::string log = "=== LLM radar tactic plan request (one-shot) ===\n";
			// sprintf_s(buf, "house: %d, match: %llu\n", req->house_id,
				// (unsigned long long)(req->match_id & 0xFFFFFFFFULL));
			// log += buf;
			// log += "state_json:\n" + req->state_json;
			// log += "\navailability: can_build_tanya=";
			// log += req->can_build_tanya ? "true" : "false";
			// log += ", can_build_mig=";
			// log += req->can_build_mig ? "true" : "false";
			// log += ", can_build_missile_sub=";
			// log += req->can_build_missile_sub ? "true" : "false";
			// log += ", can_build_cruiser=";
			// log += req->can_build_cruiser ? "true" : "false";
			// log += "\nhttp_ok: no\nresult: GAVE UP (default build chain stays in effect)\n";
			// LLMStrategy_Log(log.c_str());
		// }
		// delete req;
		// InterlockedExchange(&g_RadarPlanBusy, 0);
		// return 0;
	// }

	// Debug log: full assistant answer (same file/format as useNavy).
	// if (Rule.AILLMDebug) {
		// char buf[512];
		// std::string log = "=== LLM radar tactic plan response ===\n";
		// sprintf_s(buf, "house: %d, match: %llu, image_sent: %s, http_ms: %lu\n",
			// req->house_id, (unsigned long long)(req->match_id & 0xFFFFFFFFULL),
			// image_sent ? "yes" : "no", (unsigned long)elapsed);
		// log += buf;
		// log += "assistant content:\n" + content + "\n";
		// LLMStrategy_Log(log.c_str());
	// }

	// int ranks[4] = {0, 0, 0, 0};
	// if (!StratParseRadarPlan(content, req, ranks)) {
		// StratLogWarn("radar plan worker: house %d plan JSON parse/validate FAILED - default build chain stays in effect, content: %.200s",
			// req->house_id, content.c_str());
		// delete req;
		// InterlockedExchange(&g_RadarPlanBusy, 0);
		// return 0;
	// }

	// Match may have changed during the last HTTP call: never publish a plan
	// from an old match into a new scenario.
	// curMatch = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	// if ((LONG)(uint32_t)(req->match_id & 0xFFFFFFFFULL) != curMatch) {
		// StratLogInfo("radar plan worker: plan discarded, match changed during request");
		// delete req;
		// InterlockedExchange(&g_RadarPlanBusy, 0);
		// return 0;
	// }

	// Publish: ranks first, match id second, active flag LAST - readers check
	// active first, so they can never observe a half-published plan.
	// InterlockedExchange(&g_RadarPlanRanks[3], ranks[3]);
	// InterlockedExchange(&g_RadarPlanRanks[2], ranks[2]);
	// InterlockedExchange(&g_RadarPlanRanks[1], ranks[1]);
	// InterlockedExchange(&g_RadarPlanHouseId, req->house_id);
	// InterlockedExchange(&g_RadarPlanMatchId, (LONG)(uint32_t)(req->match_id & 0xFFFFFFFFULL));
	// InterlockedExchange(&g_RadarPlanActive, 1);

	// StratLogInfo("radar plan worker: house %d PLAN PUBLISHED match=%u 1st=%s 2nd=%s 3rd=%s",
		// req->house_id, (unsigned)(uint32_t)req->match_id,
		// StratRadarPlanTacticName(ranks[1]), StratRadarPlanTacticName(ranks[2]),
		// StratRadarPlanTacticName(ranks[3]));
	// if (Rule.AILLMDebug) {
		// std::string log = "radar tactic plan published: 1st=";
		// log += StratRadarPlanTacticName(ranks[1]);
		// log += " 2nd=";
		// log += StratRadarPlanTacticName(ranks[2]);
		// log += " 3rd=";
		// log += StratRadarPlanTacticName(ranks[3]);
		// log += "\n";
		// LLMStrategy_Log(log.c_str());
	// }

	// delete req;
	// InterlockedExchange(&g_RadarPlanBusy, 0);
	// return 0;
// }

// bool LLMStrategist_RequestRadarTacticPlan(HouseClass* house)
// {
	// if (house == NULL || house->IsHuman) return false;
	// if (!Rule.AIUseLLM) return false;

	// int hid = (int)house->ID;
	// if (hid < 0 || hid >= 31) return false; // mask bit space

	// One-shot per house per match: already evaluated (started or skipped).
	// LONG mask = InterlockedCompareExchange(&g_RadarPlanAskedMask, 0, 0);
	// if (mask & (1L << hid)) return false;
	// Mark as evaluated immediately so concurrent ticks cannot double-spawn.
	// InterlockedOr(&g_RadarPlanAskedMask, 1L << hid);

	// Soviet factions only (phase 1). Allies: skip, documented phase 2.
	// bool soviet = (house->ActLike == HOUSE_USSR || house->ActLike == HOUSE_UKRAINE || house->ActLike == HOUSE_BAD);
	// if (!soviet) {
		// StratLogInfo("radar tactic plan: house %d skipped: allies, phase 2 (not implemented)", hid);
		// return false;
	// }

	// Rush doctrines (3 = naval, 4 = air, 5 = infantry) own their build order:
	// the plan must not interfere with them (SPEC R0.4 regression guard).
	// if (house->AIPersonalStrategyMode == 3 || house->AIPersonalStrategyMode == 4 ||
		// house->AIPersonalStrategyMode == 5) {
		// StratLogInfo("radar tactic plan: house %d skipped: rush doctrine (AIPersonalStrategyMode=%d) owns its order",
			// hid, house->AIPersonalStrategyMode);
		// return false;
	// }

	// Only one plan in flight / published per match.
	// if (InterlockedCompareExchange(&g_RadarPlanBusy, 1, 0) != 0) {
		// Another house's plan is still in flight: un-mark so this house can
		// retry on a later tick.
		// InterlockedAnd(&g_RadarPlanAskedMask, ~(1L << hid));
		// return false;
	// }

	// StratRadarPlanRequest* req = new StratRadarPlanRequest();

	// Snapshot on the game thread (reads live game state; the worker must not).
	// GameSnapshot snap;
	// if (!StratBuildSnapshot(house, snap)) {
		// delete req;
		// InterlockedExchange(&g_RadarPlanBusy, 0);
		// InterlockedAnd(&g_RadarPlanAskedMask, ~(1L << hid));
		// return false;
	// }

	// req->match_id = snap.match_id;
	// req->house_id = hid;
	// req->rgb_512x256.swap(snap.rgb_512x256);
	// req->state_json.swap(snap.state_json);

	// Availability captured NOW (same values the state JSON reports).
	// req->can_build_tanya = house->Can_Build(&InfantryTypeClass::As_Reference(INFANTRY_TANYA), house->ActLike);
	// req->can_build_mig = house->Can_Build(&AircraftTypeClass::As_Reference(AIRCRAFT_MIG), house->ActLike);
	// req->can_build_missile_sub = house->Can_Build(&VesselTypeClass::As_Reference(VESSEL_MISSILESUB), house->ActLike);
	// req->can_build_cruiser = house->Can_Build(&VesselTypeClass::As_Reference(VESSEL_CA), house->ActLike);
	// req->navy_decision = (int)house->AILLMNavyDecision;
	// req->send_image = Rule.AILLMSendMapImage;
	// req->endpoint = (Rule.AILLMEndpoint[0] != 0) ? Rule.AILLMEndpoint : "http://localhost:1234/v1/chat/completions";
	// req->model = (Rule.AILLMModel[0] != 0) ? Rule.AILLMModel : "local-model";
	// req->api_key = (Rule.AILLMApiKey[0] != 0) ? Rule.AILLMApiKey : "lm-studio";
	// req->timeout_ms = (Rule.AILLMTimeoutMs > 0) ? Rule.AILLMTimeoutMs : 60000;

	// StratLogInfo("radar tactic plan: house %d REQUESTING one-shot plan (radar up; navy_decision=%d tanya=%d mig=%d missile_sub=%d cruiser=%d)",
		// hid, req->navy_decision, req->can_build_tanya ? 1 : 0, req->can_build_mig ? 1 : 0,
		// req->can_build_missile_sub ? 1 : 0, req->can_build_cruiser ? 1 : 0);
	// if (Rule.AILLMDebug) {
		// char buf[512];
		// std::string log = "=== LLM radar tactic plan request (one-shot) ===\n";
		// sprintf_s(buf, "house: %d, match: %llu\n", hid,
			// (unsigned long long)(req->match_id & 0xFFFFFFFFULL));
		// log += buf;
		// log += "state_json:\n" + req->state_json;
		// log += "\n";
		// LLMStrategy_Log(log.c_str());
	// }

	// unsigned thread_id = 0;
	// uintptr_t h = _beginthreadex(NULL, 0, StratRadarPlanThreadProc, req, 0, &thread_id);
	// if (h == 0) {
		// delete req;
		// InterlockedExchange(&g_RadarPlanBusy, 0);
		// InterlockedAnd(&g_RadarPlanAskedMask, ~(1L << hid)); // allow a retry
		// StratLogWarn("radar tactic plan: house %d worker thread creation FAILED (will retry)", hid);
		// return false;
	// }
	// g_RadarPlanThread = (HANDLE)h;
	// StratLogInfo("radar tactic plan: house %d worker thread created (id=%u)", hid, thread_id);
	// return true;
// }

// bool LLMStrategist_RadarPlanRequested(HouseClass* house)
// {
	// if (house == NULL) return false;
	// int hid = (int)house->ID;
	// if (hid < 0 || hid >= 31) return false;
	// LONG mask = InterlockedCompareExchange(&g_RadarPlanAskedMask, 0, 0);
	// return ((mask & (1L << hid)) != 0);
// }

// bool LLMStrategist_RadarPlanActive(void)
// {
	// if (InterlockedCompareExchange(&g_RadarPlanActive, 0, 0) == 0) return false;
	// LONG cur = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	// LONG plan = InterlockedCompareExchange(&g_RadarPlanMatchId, 0, 0);
	// return (plan == cur);
// }

// int LLMStrategist_RadarPlanRank(int tactic_code)
// {
	// if (!LLMStrategist_RadarPlanActive()) return 0;
	// if (tactic_code < RADAR_TACTIC_TANYA_DROP || tactic_code > RADAR_TACTIC_NAVAL_PUSH) return 0;
	// return (int)InterlockedCompareExchange(&g_RadarPlanRanks[tactic_code], 0, 0);
// }

//============================================================================
// Lifecycle / hot-path queries
//============================================================================

// AIBoost 01.01 (user test): wall-breach state, per house, per match.
//   s_BreachGem: gem vault currently being breached open (walls standing on
//     the planned gate); cleared the moment the gem becomes reachable.
//   s_FarmGem / s_FarmHarv: the OPENED vault and the harvester registered to
//     farm it - consumed by Goto_Tiberium via LLMStrategist_BreachFarmGem so
//     the HOME/SCOUT split cannot strand the breached pocket ("пробивает, а
//     трак туда не запускает"). Reset on every new match.
static CELL s_BreachGem[HOUSE_COUNT] = {};
static CELL s_FarmGem[HOUSE_COUNT] = {};
static int  s_FarmHarv[HOUSE_COUNT] = {};

// AIBoost 01.01 (user): tank fire-rate micro state, per house, per match.
// Round 5 (02.01, user: "просто меняй танку цель с периодичностью" and then
// "переключение цели должно ускорить стрельбу за счет сброса перезарядки"):
// the old move-stop / group-volley jitter (rounds 1-4) was invisible in play
// and is REMOVED. Instead every eligible bot tank periodically RETARGETS:
// every STRAT_RETARGET_FRAMES ticks it is given a DIFFERENT legal enemy object
// target within its own primary weapon range (round-robin over the nearby
// enemies), and its reload countdown (Arm) is reset (Arm = 0 - the engine's
// own idiom, BUILDING.CPP:6918) so the tank fires at the new target sooner.
// Movement / mission / NavCom are never touched: only the targeting computer
// rotates. Slots hold per-unit bookkeeping only; validation follows the
// g_HarvGuard pattern (alive + ID + house). Reset on every new match.
//
// Round 7 (02.01, user: "я до смерти еще кликаю с одной цели на другую ...
// после каждого выстрела клик на другую цель или землю"): the 17:24-17:33
// match log gave the human baseline (house 12: group clicks - all ~11 tanks
// acquire the SAME enemy within ms, volley, target dies, next click; ~1.5-3 s
// cycles, 402 acquires paired with 402 clears) and the two bot failure modes:
// (a) our 30-tick rotation is diluted by ~2500 external TarCom writes per
// match, (b) tanks whose TarCom died / was cleared / is a fire-at-ground CELL
// were skipped entirely by the round-5 legality check - the "shoots one spot
// without turret rotation" end-game state. Now the switch is SHOT-DRIVEN:
// LLMStrategist_OnTankFired (hooked from UnitClass::Firing_AI after Fire_At)
// stamps the shot frame and the next due tick re-targets after only
// STRAT_VOLLEY_MIN_FRAMES; tanks that did not shoot keep the round-5 periodic
// cadence; tanks with a dead/cell TarCom RE-ACQUIRE a live enemy (paced by
// STRAT_REACQ_FRAMES) instead of freezing.
static const int  STRAT_MICRO_SLOTS          = 16;	// per-house tank cap (a wave can exceed 8)
static const long STRAT_RETARGET_FRAMES      = 30;	// periodic retarget cadence (~0.5 s @ 60 fps)
static const long STRAT_VOLLEY_MIN_FRAMES    = 20;	// min gap after a shot -> volley switch (~0.33 s)
static const long STRAT_REACQ_FRAMES         = 10;	// dead/cell-target re-acquire scan pacing (~0.17 s)
static const int  STRAT_RETARGET_MAX_CANDS   = 8;	// enemy candidates kept per scan

struct StratUnitMicro {
	UnitClass* unit;			// live pointer; validated via StratObjectAlive + ID + house
	int         unitId;			// owner unit ID (pointer-reuse guard)
	long        nextFrame;		// frame the next retarget is due (0 = due now)
	int         rot;			// round-robin cursor over the enemy candidates
	long        firedFrame;		// round 7: frame of the last shot (-1 = none pending);
								// stamped by LLMStrategist_OnTankFired, consumed by the
								// tick's successful switch
	StratUnitMicro() : unit(NULL), unitId(0), nextFrame(0), rot(0), firedFrame(-1) {}
};
static StratUnitMicro g_UnitMicro[HOUSE_COUNT][STRAT_MICRO_SLOTS];

void LLMStrategist_NewMatch(void)
{
	InterlockedIncrement(&g_CurrentMatchId);
	InterlockedExchange(&g_DirectiveValid, 0);
	InterlockedExchange(&g_DirectiveMatchId, 0);
	InterlockedExchange(&g_DirectiveStrategy, LLM_STRAT_NONE);
	InterlockedExchange(&g_DirectiveFlags, 0);
	InterlockedExchange(&g_DogsNearBase, 0);
	InterlockedExchange(&g_SnapshotCounter, 0);
	InterlockedExchange(&g_RetryNotBeforeTick, 0);
	InterlockedExchange(&g_LastSnapshotFrame, -1000000);
	InterlockedExchange(&g_ActiveHouseId, -1);
	InterlockedExchange(&g_DirectivePublishedMs, 0);
	// Radar tactic plan: full reset (asked mask, published plan). g_RadarPlanBusy
	// is NOT touched: an in-flight worker from the previous match clears itself
	// (its match-id guard drops the stale result).
	// InterlockedExchange(&g_RadarPlanAskedMask, 0);
	// InterlockedExchange(&g_RadarPlanActive, 0);
	// InterlockedExchange(&g_RadarPlanMatchId, 0);
	// InterlockedExchange(&g_RadarPlanHouseId, -1);
	// for (int i = 0; i < 4; i++) {
		// InterlockedExchange(&g_RadarPlanRanks[i], 0);
	// }
	for (int i = 0; i < (int)HOUSE_COUNT; i++) {
		InterlockedExchange(&g_LastOrderFrame[i], -1000000);
		g_TanyaDropReadyMs[i] = 0;
		g_TanyaDropIdleSinceMs[i] = 0;
		g_TanyaDropLoaded[i] = false;
		g_TanyaRecallLogMs[i] = 0;
		g_TanyaDropIdleLogMs[i] = 0;
		g_TanyaDropHeightLogMs[i] = 0;
		g_TanyaDropParkLogMs[i] = 0;
		g_TanyaDropNoDestLogMs[i] = 0;
		g_TanyaDropHoldSinceMs[i] = 0;
		g_TanyaDropHoldLogMs[i] = 0;
		g_AirStrikeHoldSinceMs[i] = 0;
		g_AirStrikeHoldLogMs[i] = 0;
		g_ChronoTrapWaitActive[i] = false;
		g_ChronoTrapWaitUntilMs[i] = 0;
		g_AirWave[i].active = false;
		g_AirWave[i].type = AIRCRAFT_NONE;
		g_AirWave[i].target = TARGET_NONE;
		g_AirWave[i].phase = STRAT_WAVE_DIRECT;
		g_AirWave[i].stageCell = 0;
		g_AmphibOp[i] = StratAmphibOpState();
		// AIBoost 30.12 (SPEC 2026-12-29 R3): the sticky attack side is per match.
		g_RushSide[i].clear();
		g_RushSideFlipLogged[i] = false;
		// SPEC 2027-01-01: the drop advice is per match (the match stamp makes
		// stale values unreadable even before the next UpdateDropAdvice runs).
		InterlockedExchange(&g_DropAdvice[i], -1);
		InterlockedExchange(&g_DropAdviceMatch[i], 0);
		g_DropAdviceTick[i] = 0;
		// AIBoost 01.01 (user test): wall-breach / farm routing is per match.
		s_BreachGem[i] = 0;
		s_FarmGem[i] = 0;
		s_FarmHarv[i] = 0;
		// AIBoost 01.01: tank fire-rate micro state is per match.
		for (int k = 0; k < STRAT_MICRO_SLOTS; k++) {
			g_UnitMicro[i][k] = StratUnitMicro();
		}
	}
	{
		std::lock_guard<std::mutex> lock(g_MailboxMutex);
		g_ActiveDirective = StrategicDirective();
		g_PendingSnapshot = GameSnapshot();
		g_HasPendingSnapshot = false;
	}
	StratLogInfo("LLMStrategist_NewMatch: match_id=%ld", (long)InterlockedCompareExchange(&g_CurrentMatchId, 0, 0));
}

void LLMStrategist_Shutdown(void)
{
	if (g_WorkerShutdown && g_WorkerThread == NULL) return;
	g_WorkerShutdown = true;
	{
		std::lock_guard<std::mutex> lock(g_MailboxMutex);
		g_WorkerStop = true;
		g_HasPendingSnapshot = false;
	}
	g_MailboxCv.notify_all();
	if (g_WorkerThread != NULL) {
		WaitForSingleObject(g_WorkerThread, 5000);
		CloseHandle(g_WorkerThread);
		g_WorkerThread = NULL;
	}
	// Join the one-shot radar-plan worker (if any) so the DLL is not unloaded
	// while its thread is still inside our code. The worker checks
	// g_WorkerShutdown between attempts and aborts quickly.
	// if (g_RadarPlanThread != NULL) {
		// WaitForSingleObject(g_RadarPlanThread, 15000);
		// CloseHandle(g_RadarPlanThread);
		// g_RadarPlanThread = NULL;
	// }
	{
		std::lock_guard<std::mutex> lock(g_MailboxMutex);
		g_WorkerStop = false;
	}
	StratLogInfo("LLMStrategist_Shutdown: worker stopped");
}

bool LLMStrategist_DirectiveActive(void)
{
	if (InterlockedCompareExchange(&g_DirectiveValid, 0, 0) == 0) return false;
	LONG cur = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	LONG dir = InterlockedCompareExchange(&g_DirectiveMatchId, 0, 0);
	return (dir == cur);
}

int LLMStrategist_StrategyCode(void)
{
	if (!LLMStrategist_DirectiveActive()) return LLM_STRAT_NONE;
	return (int)InterlockedCompareExchange(&g_DirectiveStrategy, 0, 0);
}

bool LLMStrategist_StrategyIs(int code)
{
	if (!LLMStrategist_DirectiveActive()) return false;
	return ((int)InterlockedCompareExchange(&g_DirectiveStrategy, 0, 0) == code);
}

bool LLMStrategist_WantsAirCombat(void)
{
	if (!LLMStrategist_DirectiveActive()) return false;
	LONG flags = InterlockedCompareExchange(&g_DirectiveFlags, 0, 0);
	if (flags & STRAT_FLAG_AIR_COMBAT) return true;
	return ((int)InterlockedCompareExchange(&g_DirectiveStrategy, 0, 0) == LLM_STRAT_AIR_STRIKE);
}

bool LLMStrategist_WantsChinookTanya(void)
{
	if (!LLMStrategist_DirectiveActive()) return false;
	LONG flags = InterlockedCompareExchange(&g_DirectiveFlags, 0, 0);
	if (flags & STRAT_FLAG_CHINOOK_TANYA) return true;
	return ((int)InterlockedCompareExchange(&g_DirectiveStrategy, 0, 0) == LLM_STRAT_TANYA_DROP);
}

bool LLMStrategist_WantsTanyaDrop(void)
{
	// Radar tactic plan (one-shot, USSR): rank-1 TANYA_DROP keeps the
	// Chinook/Tanya production wanted for the rest of the match.
	// if (LLMStrategist_RadarPlanActive() && LLMStrategist_RadarPlanRank(RADAR_TACTIC_TANYA_DROP) == 1) {
		// return true;
	// }
	if (!LLMStrategist_DirectiveActive()) return false;
	LONG flags = InterlockedCompareExchange(&g_DirectiveFlags, 0, 0);
	if (flags & STRAT_FLAG_TANYA_DROP) return true;
	int code = (int)InterlockedCompareExchange(&g_DirectiveStrategy, 0, 0);
	return (code == LLM_STRAT_TANYA_DROP || code == LLM_STRAT_PHASE_INFILTRATION);
}

bool LLMStrategist_WantsSpySabotage(void)
{
	if (!LLMStrategist_DirectiveActive()) return false;
	int code = (int)InterlockedCompareExchange(&g_DirectiveStrategy, 0, 0);
	if (code != LLM_STRAT_SPY_SABOTAGE) return false;
	return (InterlockedCompareExchange(&g_DogsNearBase, 0, 0) == 0);
}

//----------------------------------------------------------------------------
// Air-wing pad doctrine gates. The production layer only expands the strike
// wing's landing infrastructure while BOTH hold: a healthy economy and an army
// that is at least on par with the enemy's ("экономика хорошо + армия
// соразмерна или больше").
//----------------------------------------------------------------------------

static int StratCountHouseHarvesters(HouseClass* h)
{
	if (h == NULL) return 0;
	int count = 0;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != h) continue;
		if (u->Class->Type == UNIT_HARVESTER) count++;
	}
	return count;
}

bool LLMStrategist_EconomyHealthy(HouseClass* house)
{
	if (house == NULL || house->IsHuman) return false;
	// Income running: refinery present, at least one harvester alive...
	if ((int)house->Get_Quantity(STRUCT_REFINERY) <= 0) return false;
	if (StratCountHouseHarvesters(house) <= 0) return false;
	// ...ore not exhausted and the power grid stable (no brownout).
	if (house->IsTiberiumShort) return false;
	return (house->Power >= house->Drain);
}

bool LLMStrategist_ArmyAtLeastEnemy(HouseClass* house)
{
	if (house == NULL || house->IsHuman) return false;
	HouseClass* enemy = StratFindEnemyHouse(house);
	int mine = StratCountHouseCombatVehicles(house);
	int theirs = (enemy != NULL) ? StratCountHouseCombatVehicles(enemy) : 0;
	return (mine >= theirs);
}

static int StratCountHouseTanks(HouseClass* h)
{
	if (h == NULL) return 0;
	return (int)h->QuantityU(UNIT_HTANK)
		+ (int)h->QuantityU(UNIT_MTANK)
		+ (int)h->QuantityU(UNIT_MTANK2)
		+ (int)h->QuantityU(UNIT_LTANK);
}

//----------------------------------------------------------------------------
// Ground-Tanya tactic gate (AIBoost 24.12 user): "Tanya on foot when the
// economy is reliable and there are enough tanks". Tanya joins an established
// push - she never starts one, and never via Chinook (that is TANYA_DROP,
// reserved for large / water-separated maps or bypassing a tank wall).
//----------------------------------------------------------------------------
bool LLMStrategist_WantsTanyaGround(HouseClass* house)
{
	if (!LLMStrategist_DirectiveActive()) return false;
	if (!LLMStrategist_StrategyIs(LLM_STRAT_TANYA_GROUND)) return false;
	if (!LLMStrategist_EconomyHealthy(house)) return false;
	// A real tank force must already exist: Tanya escorts/completes the wave.
	if (StratCountHouseTanks(house) < 4) return false;
	return true;
}

//----------------------------------------------------------------------------
// CHRONOSPHERE trap gate (AIBoost 25.12, user): "build the Chronosphere when
// there are enough tanks to hold the enemy and the economy does not interfere
// with the tank spam". Allies only - the Chronosphere is an Allied
// superweapon. Consumed by the directive-preferred structure loop in
// HouseClass::AI_Building.
//----------------------------------------------------------------------------
bool LLMStrategist_WantsChronosphere(HouseClass* house)
{
	if (house == NULL || house->IsHuman) return false;
	if (!LLMStrategist_DirectiveActive()) return false;
	if (!LLMStrategist_StrategyIs(LLM_STRAT_CHRONOSPHERE)) return false;
	// Allies only.
	if (house->ActLike == HOUSE_USSR || house->ActLike == HOUSE_UKRAINE || house->ActLike == HOUSE_BAD) {
		return false;
	}
	// The economy must not interfere with the tank spam: income running,
	// harvesters alive, ore not exhausted, no brownout.
	if (!LLMStrategist_EconomyHealthy(house)) return false;
	// Enough tanks to hold the enemy: a real tank force, at least on par with
	// the enemy's combat vehicles ("танков достаточно, чтобы сдержать врага").
	int myTanks = StratCountHouseTanks(house);
	if (myTanks < 5) return false;
	if (!LLMStrategist_ArmyAtLeastEnemy(house)) return false;
	return true;
}

//----------------------------------------------------------------------------
// Pure ground strategies: while one is active the standing tech-centre /
// helipad / Chinook chain must not queue (it starves the tank rush). The
// chain resumes when the strategist picks an air or drop strategy.
//----------------------------------------------------------------------------
bool LLMStrategist_GroundRushActive(void)
{
	// AIBoost 25.12 (user): the first LLM directive can take minutes to arrive
	// (217 s in the 25.12 22:33 match). Until then the bot must default to the
	// ground-rush doctrine - tanks first - instead of building the standing
	// Chinook/STEK/helipad capability that produced the pointless 25.12 Chinook
	// Tanya drop on a small land map.
	if (!Rule.AIUseLLM) return false;
	if (!LLMStrategist_DirectiveActive()) return true;
	// AIBoost 26.12 (user): island maps override the ground-rush doctrine. When
	// the bases sit on separate land masses the ground wave can never reach the
	// enemy, so the "don't invest in air while rushing" rule must NOT block the
	// radar / helipad / airstrip / Chinook / MiG chains - the match is played
	// through the air and the sea. Tanks keep being built for defence; only the
	// air-navy infrastructure gates open. Resolve the active AI house for the
	// island scan.
	HouseClass* actHouse = NULL;
	LONG aid = InterlockedCompareExchange(&g_ActiveHouseId, 0, 0);
	if (aid >= 0 && aid < (int)HOUSE_COUNT) actHouse = Houses.Ptr(aid);
	if (actHouse != NULL && LLMStrategist_BasesWaterSeparated(actHouse)) return false;
	int code = (int)InterlockedCompareExchange(&g_DirectiveStrategy, 0, 0);
	return (code == LLM_STRAT_TANK_RUSH || code == LLM_STRAT_TANYA_GROUND || code == LLM_STRAT_HUNT_HARVESTERS);
}

bool LLMStrategist_AirWingExpansionAllowed(HouseClass* house)
{
	if (house == NULL || house->IsHuman) return false;

	// Personal modes: explicit AIR_RUSH (4) always wants air infrastructure.
	// Naval/infantry/tank rush and Defender (3/5/6/7) do not build airstrips.
	if (house->AIPersonalStrategyMode == 4) return true;
	if (house->AIPersonalStrategyMode == 3 || house->AIPersonalStrategyMode == 5 ||
		house->AIPersonalStrategyMode == 6 || house->AIPersonalStrategyMode == 7) {
		return false;
	}

	// AIBoost 25.12 (user): the default doctrine before the first LLM directive is
	// the tank rush (LLMStrategist_GroundRushActive), and pure ground strategies
	// never invest in an air wing. Only an explicit air/drop directive (which makes
	// GroundRushActive false) re-opens the air-wing infrastructure.
	// SPEC 2027-01-01 (strategy pipeline): the mid/late-game trigger - 2nd war
	// factory + radar - opens the strike-wing infrastructure EVEN under the
	// ground-rush doctrine ("лейтгейм 6++ мигов и 6+ логбоу"). The economy /
	// army gates below still apply (the 26.12 bankruptcy protection stays).
	bool lateGameTrigger = ((int)house->QuantityB(STRUCT_WEAP) >= 2 &&
	                        (int)house->QuantityB(STRUCT_RADAR) >= 1);
	if (!lateGameTrigger && LLMStrategist_GroundRushActive()) return false;

	// AIBoost 26.12 (user): island maps and explicit air directives open the
	// airstrip WITHOUT the economy gates below - on an island the air wing is the
	// winning arm (tanks cannot reach the enemy), so holding the strip behind the
	// "2 refineries / 2 factories / 10 tanks" tank-rush protection would starve
	// the only viable strategy. The gates below stay for land-connected maps.
	if (LLMStrategist_BasesWaterSeparated(house) ||
		LLMStrategist_StrategyIs(LLM_STRAT_AIR_STRIKE)) return true;

	// Radar tactic plan (one-shot, USSR): a rank-1 MIG_SQUAD wants the airstrip
	// and the 6-MiG wing even before the full economy gate opens ("быстро 6
	// мигов" - fast air without the tech centre). Soviet houses only: the plan
	// is a Soviet tactic and must not open Allied wing expansion.
	// if (LLMStrategist_RadarPlanActive() && LLMStrategist_RadarPlanRank(RADAR_TACTIC_MIG_SQUAD) == 1) {
		// bool plan_soviet = (house->ActLike == HOUSE_USSR || house->ActLike == HOUSE_UKRAINE || house->ActLike == HOUSE_BAD);
		// if (plan_soviet) return true;
	// }

	// Strong economy: income running, stable power, and more than one refinery.
	if (!LLMStrategist_EconomyHealthy(house)) return false;
	if ((int)house->Get_Quantity(STRUCT_REFINERY) < 2) return false;

	// Several war factories must already exist before spending on an air wing.
	if ((int)house->QuantityB(STRUCT_WEAP) < 2) return false;

	// Many tanks built: the army is already a real tank force.
	int myTanks = StratCountHouseTanks(house);
	if (myTanks < 10) return false;

	// Tank rush against this house is unlikely: base not under direct attack,
	// not told to turtle, enemy has no more tanks than we do, and our overall
	// combat vehicle count is at least on par with the enemy.
	if (house->State == STATE_ATTACKED) return false;
	if (LLMStrategist_StrategyIs(LLM_STRAT_DEFEND)) return false;
	HouseClass* enemy = StratFindEnemyHouse(house);
	int enemyTanks = (enemy != NULL) ? StratCountHouseTanks(enemy) : 0;
	if (myTanks < enemyTanks) return false;
	if (!LLMStrategist_ArmyAtLeastEnemy(house)) return false;

	return true;
}

bool LLMStrategist_TryGetDirective(StrategicDirective& out)
{
	LONG cur = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	std::lock_guard<std::mutex> lock(g_MailboxMutex);
	if (!g_ActiveDirective.valid) return false;
	if ((LONG)(uint32_t)(g_ActiveDirective.match_id & 0xFFFFFFFFULL) != cur) return false;
	out = g_ActiveDirective;
	return true;
}

// Resolves the directive's priority target (air_target_type) to an actual
// enemy object for the given AI house. Used by AI_Attack so the army attacks
// the strategic priority instead of the vanilla "closest object" hunt target.
bool LLMStrategist_GetPriorityTargetForHouse(HouseClass* house, long& out)
{
	out = TARGET_NONE;
	if (house == NULL || house->IsHuman) return false;
	if (!LLMStrategist_DirectiveActive()) return false;

	StrategicDirective d;
	if (!LLMStrategist_TryGetDirective(d)) return false;

	HouseClass* enemy = StratFindEnemyHouse(house);
	if (enemy == NULL) return false;

	if (d.air_target_type == "HARVESTERS") {
		UnitClass* u = StratFindAnyHarvester(enemy, NULL, NULL, NULL);
		if (u != NULL) {
			out = u->As_Target();
			return true;
		}
	}
	BuildingClass* b = StratFindTargetBuilding(enemy, d.air_target_type);
	if (b != NULL) {
		out = b->As_Target();
		return true;
	}
	return false;
}

bool LLMStrategist_PrefersStructure(int struct_type)
{
	if (!LLMStrategist_DirectiveActive()) return false;
	int code = (int)InterlockedCompareExchange(&g_DirectiveStrategy, 0, 0);
	LONG flags = InterlockedCompareExchange(&g_DirectiveFlags, 0, 0);
	bool air = (flags & STRAT_FLAG_AIR_COMBAT) != 0;
	bool chinook = (flags & STRAT_FLAG_CHINOOK_TANYA) != 0;
	bool tanyaDrop = (flags & STRAT_FLAG_TANYA_DROP) != 0;

	switch ((StructType)struct_type) {
		case STRUCT_HELIPAD:
		case STRUCT_AIRSTRIP:
			return (air || chinook || tanyaDrop ||
				code == LLM_STRAT_AIR_STRIKE || code == LLM_STRAT_TANYA_DROP ||
				code == LLM_STRAT_PHASE_INFILTRATION);
		case STRUCT_CHRONOSPHERE:
			return (code == LLM_STRAT_CHRONO_FLANK || code == LLM_STRAT_CHRONOSPHERE);
		case STRUCT_SHIP_YARD:
		case STRUCT_SUB_PEN:
			return (code == LLM_STRAT_CRUISER_SIEGE);
		case STRUCT_TESLA:
		case STRUCT_TURRET:
		case STRUCT_FLAME_TURRET:
		case STRUCT_PILLBOX:
		case STRUCT_CAMOPILLBOX:
		case STRUCT_SAM:
		case STRUCT_AAGUN:
			return (code == LLM_STRAT_DEFEND);
		case STRUCT_WEAP:
			return (code == LLM_STRAT_TANK_RUSH || code == LLM_STRAT_HUNT_HARVESTERS ||
				code == LLM_STRAT_TANYA_GROUND ||
				code == LLM_STRAT_CHRONO_FLANK || code == LLM_STRAT_CRUISER_SIEGE ||
				code == LLM_STRAT_PHASE_INFILTRATION);
		case STRUCT_BARRACKS:
		case STRUCT_TENT:
			// TANYA_GROUND needs the barracks (Tanya) but never the tech centre
			// or a helipad - she walks to the fight.
			return (code == LLM_STRAT_TANYA_DROP || code == LLM_STRAT_SPY_SABOTAGE ||
				code == LLM_STRAT_PHASE_INFILTRATION || code == LLM_STRAT_HUNT_HARVESTERS ||
				code == LLM_STRAT_TANYA_GROUND);
		case STRUCT_ADVANCED_TECH:
		case STRUCT_SOVIET_TECH:
			// AIBoost 24.12 (user): under TANYA_DROP the tech centre joins the
			// post-radar chain (radar -> tech centre -> helipad) ahead of the
			// service depot / second MCV.
			return (code == LLM_STRAT_CHRONO_FLANK || code == LLM_STRAT_CRUISER_SIEGE ||
				code == LLM_STRAT_PHASE_INFILTRATION || code == LLM_STRAT_TANYA_DROP ||
				code == LLM_STRAT_CHRONOSPHERE);
		default:
			return false;
	}
}

//============================================================================
// Directive execution (army / special orders)
//============================================================================

static void StratComputeFlankWaypoint(const std::string& side, int targetX, int targetY, int& wx, int& wy)
{
	int dx = 0, dy = 0;
	if (side == "NORTH") { dx = 0; dy = -12; }
	else if (side == "SOUTH") { dx = 0; dy = 12; }
	else if (side == "EAST") { dx = 12; dy = 0; }
	else if (side == "WEST") { dx = -12; dy = 0; }
	else if (side == "NE") { dx = 9; dy = -9; }
	else if (side == "NW") { dx = -9; dy = -9; }
	else if (side == "SE") { dx = 9; dy = 9; }
	else if (side == "SW") { dx = -9; dy = 9; }
	else { dx = 0; dy = 12; } // SOUTH default

	wx = targetX + dx;
	wy = targetY + dy;
	int minX = Map.MapCellX;
	int maxX = Map.MapCellX + Map.MapCellWidth - 1;
	int minY = Map.MapCellY;
	int maxY = Map.MapCellY + Map.MapCellHeight - 1;
	wx = StratClampInt(wx, minX, maxX);
	wy = StratClampInt(wy, minY, maxY);
}

static void StratComputeEdgeWaypoint(const std::string& side, int targetX, int targetY, int& wx, int& wy)
{
	int minX = Map.MapCellX;
	int maxX = Map.MapCellX + Map.MapCellWidth - 1;
	int minY = Map.MapCellY;
	int maxY = Map.MapCellY + Map.MapCellHeight - 1;
	wx = targetX;
	wy = targetY;
	if (side == "NORTH") { wy = minY; }
	else if (side == "SOUTH") { wy = maxY; }
	else if (side == "EAST") { wx = maxX; }
	else if (side == "WEST") { wx = minX; }
	else if (side == "NE") { wx = maxX; wy = minY; }
	else if (side == "NW") { wx = minX; wy = minY; }
	else if (side == "SE") { wx = maxX; wy = maxY; }
	else if (side == "SW") { wx = minX; wy = maxY; }
	else { wy = maxY; }
	wx = StratClampInt(wx, minX, maxX);
	wy = StratClampInt(wy, minY, maxY);
}

//----------------------------------------------------------------------------
// AIBoost 31.12 (user): "на такой мелкой карте при танковом раше бот должен
// атаковать ore track и защищать свои и искать окно для атаки на базу".
// Small-map detection for the tank-rush harassment doctrine: a match whose
// playable area is at most Rule.AISmallMapMaxCells (default 96*96 - the same
// boundary the Chinook gate uses for "bigMap") is a close-quarters fight:
// bases, ore fields and harvesters all sit within a short march. Scanned once
// per match with a stride-2 pass.
// AIBoost 31.12 fix: the scan MUST stay inside the actual map rectangle
// (Map.MapCellX/Y/Width/Height) - the 128x128 engine grid around it holds
// padding cells that are NOT LAND_NONE, so the old full-grid scan counted
// 4096 "playable" cells on a 48x48 map and classified it small=no (log
// 18:05). While the map is not loaded yet the result is NOT cached and false
// is returned - the next directive tick retries.
//----------------------------------------------------------------------------
static bool StratIsSmallMap(void)
{
	static long cachedMatchId = -1;
	static bool cached = false;
	long cur = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	if (cur > 0 && cachedMatchId == cur) return cached;

	int ox = (int)Map.MapCellX;
	int oy = (int)Map.MapCellY;
	int mapW = (int)Map.MapCellWidth;
	int mapH = (int)Map.MapCellHeight;
	if (mapW <= 0 || mapH <= 0) return false;	// map not ready - do not cache

	int step = 2;
	int inMap = 0;
	for (int y = 0; y < mapH; y += step) {
		for (int x = 0; x < mapW; x += step) {
			if (Map[XY_Cell(ox + x, oy + y)].Land_Type() != LAND_NONE) inMap++;
		}
	}
	if (inMap <= 0) return false;	// map not ready - do not cache, retry next tick

	long area = (long)inMap * step * step;
	bool isSmall = (area <= (long)Rule.AISmallMapMaxCells);
	StratLogInfo("SmallMap gate: match=%ld playable_cells=%d small=%s (max=%d)",
		(long)cur, inMap, isSmall ? "yes - rush harasses threatened ore trucks" : "no",
		Rule.AISmallMapMaxCells);
	cached = isSmall;
	cachedMatchId = cur;
	return cached;
}

//----------------------------------------------------------------------------
// AIBoost 31.12 (user follow-up): the FIX->MCV deferral (HOUSE.CPP
// AI_ExpansionChainAllowed) needs the small-map classification outside the
// strategist module - "на слишком маленьких картах можно и не делать". Thin
// exported wrapper over the per-match cached StratIsSmallMap.
//----------------------------------------------------------------------------
bool LLMStrategist_IsSmallMap(void)
{
	return(StratIsSmallMap());
}

//----------------------------------------------------------------------------
// AIBoost 31.12 (user): "искать окно для атаки на базу" - the wave must not
// slam into the strongest wall / turret line. Scan a Chebyshev ring (radius
// 4..16 cells) around the enemy base for a ground-passable cell that is NOT
// covered by a building and sits away from every enemy defensive structure -
// a "window" in the defense - preferring the side the directive attacks from.
// The blind flank waypoint (a fixed 12-cell offset) could land behind walls
// or inside the gun line; the window gives the wave a real entry point.
// Passability is the SAME bridge-aware rule as the water-separation BFS
// (water / river / rock / wall / none block; Is_Bridge_Here cells pass).
// Returns false when no weak window exists - the caller keeps the flank
// waypoint. Cost: ~6.5k ring iterations per directive tick, negligible.
//----------------------------------------------------------------------------
static bool StratFindWeakWindow(HouseClass* enemy, int baseX, int baseY,
	const std::string& preferSide, int& wx, int& wy)
{
	// Preferred approach point - the same side offset table the flank uses.
	int px = 0, py = 0;
	StratComputeFlankWaypoint(preferSide, baseX, baseY, px, py);

	// Enemy guns: the defensive structures the window must stay clear of.
	static CELL defCells[96];
	int defN = 0;
	for (int bi = 0; bi < Buildings.Count() && defN < 96; bi++) {
		BuildingClass* b = Buildings.Ptr(bi);
		if (!StratObjectAlive(b) || StratHouseOf(b) != enemy) continue;
		StructType st = b->Class->Type;
		bool isDef = (st == STRUCT_TESLA || st == STRUCT_TURRET || st == STRUCT_PILLBOX ||
			st == STRUCT_CAMOPILLBOX || st == STRUCT_FLAME_TURRET);
		if (!isDef) continue;
		defCells[defN++] = Coord_Cell(b->Center_Coord());
	}

	int ox = (int)Map.MapCellX;
	int oy = (int)Map.MapCellY;
	int mapW = (int)Map.MapCellWidth;
	int mapH = (int)Map.MapCellHeight;

	int bestScore = 0x7FFFFFFF;
	int bestX = 0, bestY = 0;
	bool found = false;

	for (int r = 4; r <= 16; r++) {
		for (int dy = -r; dy <= r; dy++) {
			for (int dx = -r; dx <= r; dx++) {
				int adx = (dx < 0) ? -dx : dx;
				int ady = (dy < 0) ? -dy : dy;
				if ((adx > ady ? adx : ady) != r) continue;	// ring perimeter only
				int x = baseX + dx;
				int y = baseY + dy;
				if (x < ox || y < oy || x >= ox + mapW || y >= oy + mapH) continue;
				CELL c = XY_Cell(x, y);
				CellClass& cc = Map[c];
				LandType land = cc.Land_Type();
				bool landOk = land != LAND_WATER && land != LAND_RIVER &&
					land != LAND_ROCK && land != LAND_WALL && land != LAND_NONE;
				if (!landOk && !cc.Is_Bridge_Here()) continue;
				// Reject cells a building covers - the wave cannot stand there.
				bool buildingHere = false;
				for (ObjectClass* obj = cc.Cell_Occupier(); obj != NULL; obj = obj->Next) {
					if (obj->What_Am_I() == RTTI_BUILDING) { buildingHere = true; break; }
				}
				if (buildingHere) continue;
				// Keep away from every enemy gun.
				int minDef = 9999;
				for (int k = 0; k < defN; k++) {
					int ddx = Cell_X(defCells[k]) - x; if (ddx < 0) ddx = -ddx;
					int ddy = Cell_Y(defCells[k]) - y; if (ddy < 0) ddy = -ddy;
					int dd = (ddx > ddy) ? ddx : ddy;
					if (dd < minDef) minDef = dd;
				}
				if (defN > 0 && minDef < 4) continue;
				// Score: close to the preferred approach side, close to the base,
				// far from the guns (capped - past 12 cells extra distance adds
				// nothing).
				int pdx = x - px; if (pdx < 0) pdx = -pdx;
				int pdy = y - py; if (pdy < 0) pdy = -pdy;
				int dPref = (pdx > pdy) ? pdx : pdy;
				int ringPenalty = (r > 8) ? (r - 8) * 2 : 0;
				int defBonus = (minDef < 12) ? minDef : 12;
				int score = dPref * 3 + ringPenalty - defBonus;
				if (score < bestScore) {
					bestScore = score;
					bestX = x;
					bestY = y;
					found = true;
				}
			}
		}
	}
	if (!found) return false;
	wx = bestX;
	wy = bestY;
	return true;
}

static void StratOrderUnitAttackTarget(UnitClass* u, TARGET target, bool allowTakeFromTeam)
{
	if (u == NULL || target == TARGET_NONE) return;
	if (allowTakeFromTeam && u->Team) {
		u->Team->Remove(u);
	}
	if (u->Mission == MISSION_ATTACK && u->TarCom == target) return;
	u->Assign_Target(target);
	u->Assign_Mission(MISSION_ATTACK);
}

// True while this infantry is walking to / boarding one of OUR transport
// aircraft (Chinook recall). Combat-assignment paths must never steal her:
// overwriting MISSION_ENTER silently kills the drop - the passenger either
// stands next to the Chinook forever or wanders off mid-handshake.
static bool StratInfantryBoardingTransport(InfantryClass* inf)
{
	if (inf == NULL || inf->Mission != MISSION_ENTER) return false;
	if (inf->ArchiveTarget == TARGET_NONE) return false;
	TechnoClass* t = As_Techno(inf->ArchiveTarget);
	if (t == NULL) return false;
	if (t->What_Am_I() != RTTI_AIRCRAFT) return false;
	return (StratHouseOf(t) == inf->House);
}

static void StratOrderInfantryAttackTarget(InfantryClass* inf, TARGET target, bool allowTakeFromTeam)
{
	if (inf == NULL || target == TARGET_NONE) return;
	if (inf->Class->IsDog || inf->Class->Type == INFANTRY_MEDIC || inf->Class->Type == INFANTRY_MECHANIC) return;
	if (StratInfantryBoardingTransport(inf)) return;	// recalled by a Chinook - leave the ENTER mission alone
	if (allowTakeFromTeam && inf->Team) {
		inf->Team->Remove(inf);
	}
	if (inf->Mission == MISSION_ATTACK && inf->TarCom == target) return;
	inf->Assign_Target(target);
	inf->Assign_Mission(MISSION_ATTACK);
}

//----------------------------------------------------------------------------
// AIBoost 25.12 (user): harvester protection - "часть танков остаётся рядом
// с НПЗ". A small guard detachment (1 tank per harvester, max 3) stays near
// our harvesters and shoots any enemy vehicle that comes close. Guard tanks
// are EXCLUDED from the tank-rush / harvester-hunt waves, so the rush is only
// weakened while our harvesters live; when the last harvester dies the guards
// are released and rejoin the wave.
//----------------------------------------------------------------------------
static UnitClass* g_HarvGuard[HOUSE_COUNT][3];
// AIBoost 02.01 (SPEC 2027-01-01 FIX-7): last guard post cell per guard slot
// (hysteresis for the ore-field post - the guard holds a fired spot while
// the truck works the same patch instead of re-chasing its moving coordinate).
static CELL g_HarvGuardPost[HOUSE_COUNT][3];

static bool StratIsHarvGuard(HouseClass* house, UnitClass* u)
{
	if (house == NULL || u == NULL) return false;
	int id = house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return false;
	for (int k = 0; k < 3; k++) {
		if (g_HarvGuard[id][k] == u) return true;
	}
	return false;
}

static void StratUpdateHarvesterGuards(HouseClass* house)
{
	if (house == NULL) return;
	int id = house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return;

	// Throttle: once per 90 frames (~1.5 s), same cadence as the directive orders.
	static long s_LastGuardFrame[HOUSE_COUNT] = {};
	long frame = Frame;
	if (s_LastGuardFrame[id] > 0 && (frame - s_LastGuardFrame[id]) < 90) return;
	s_LastGuardFrame[id] = frame;

	// Our living harvesters.
	int harvCount = 0;
	UnitClass* firstHarv = NULL;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (u->Class->Type != UNIT_HARVESTER) continue;
		harvCount++;
		if (firstHarv == NULL) firstHarv = u;
	}

	// No harvesters left: release the guards (they rejoin the rush).
	if (harvCount == 0) {
		for (int k = 0; k < 3; k++) g_HarvGuard[id][k] = NULL;
		return;
	}

	// Clear dead slots first, then pick guards: free combat vehicles (same
	// filter as the rush), 1 per harvester, max 3.
	for (int k = 0; k < 3; k++) {
		if (g_HarvGuard[id][k] != NULL && !StratObjectAlive(g_HarvGuard[id][k])) {
			g_HarvGuard[id][k] = NULL;
		}
	}
	int slots = (harvCount < 3) ? harvCount : 3;
	int picked = 0;
	// AIBoost 30.12 (SPEC 2026-12-29 R2): a tank that already crossed the water
	// barrier is NEVER pulled back to guard harvesters - it keeps pushing (the
	// 28.12 log: the picker grabbed bridgehead marchers under every non-rush
	// directive and walked them home while the wave starved).
	int acrossSkips = 0;
	for (int i = 0; i < Units.Count() && picked < slots; i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (u->Team) continue;
		if (LLMStrategist_IsAmphibBoarder(u)) continue;	// amphib op pipeline: leave for boarding
		UnitType type = u->Class->Type;
		if (!StratIsCombatVehicle(type) && type != UNIT_JEEP) continue;
		if (StratIsHarvGuard(house, u)) continue;
		// Never pull a tank that is already attacking something.
		if (u->Mission == MISSION_ATTACK) continue;
		if (StratUnitSide(house, u) != SIDE_HOME) {
			acrossSkips++;
			continue;
		}
		g_HarvGuard[id][picked] = u;
		picked++;
	}
	for (int k = picked; k < 3; k++) g_HarvGuard[id][k] = NULL;
	if (acrossSkips > 0) {
		static ULONG lastAcrossSkipLogMs[HOUSE_COUNT] = {};
		ULONG nowSkipMs = GetTickCount();
		if ((long)(nowSkipMs - lastAcrossSkipLogMs[id]) >= 30000L) {
			lastAcrossSkipLogMs[id] = nowSkipMs;
			StratLogInfo("HarvGuards: house=%d skipped %d across-the-barrier candidate(s) - bridgehead not recalled",
				(int)id, acrossSkips);
		}
	}

	// Threat: nearest enemy combat vehicle close to any of our harvesters.
	UnitClass* threat = NULL;
	int bestDist = 9999;
	COORDINATE hc = firstHarv->Center_Coord();
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) == house) continue;
		HouseClass* uh = StratHouseOf(u);
		if (uh != NULL && house->Is_Ally(uh)) continue;
		UnitType type = u->Class->Type;
		if (!StratIsCombatVehicle(type) && type != UNIT_JEEP) continue;
		int d = StratCoordGridDist(u->Center_Coord(), hc);
		if (d < bestDist) {
			bestDist = d;
			threat = u;
		}
	}
	bool underThreat = (threat != NULL && bestDist <= 15);

	// Order the guards: shoot the threat, otherwise post up NEAR the harvester
	// - never ON it. AIBoost 02.01 (SPEC 2027-01-01 FIX-7, user: "танки и ore
	// track блокируют друг друга"): the old branch sent every guard to
	// firstHarv->Center_Coord() on MISSION_MOVE, re-issued every 1.5 s (the
	// harvester's pixel coordinate changes constantly), so up to 3 tanks per
	// house chased the truck into the base lanes, onto the refinery apron and
	// into its path. Now the guard holds a FIXED clear post (GUARD_AREA +
	// ArchiveTarget pinned at the post - it still shoots any threat in weapon
	// range): outside the base in the assembly area while the truck is docked /
	// inside the base, or 2-3 cells off the truck out on the ore field.
	StratAssemblyPlan guardPlan;
	StratBuildAssemblyPlan(house, StratFindEnemyHouse(house), guardPlan);
	int baseX = 0, baseY = 0;
	bool haveBase = StratGetHouseBaseCell(house, baseX, baseY);
	CELL harvCell = Coord_Cell(firstHarv->Center_Coord());
	int hcx = Cell_X(harvCell), hcy = Cell_Y(harvCell);
	bool harvNearBase = haveBase &&
		(StratCellGridDist(hcx, hcy, baseX, baseY) <= 8 ||
		 house->Which_Zone(harvCell) != ZONE_NONE);
	for (int k = 0; k < slots; k++) {
		UnitClass* g = g_HarvGuard[id][k];
		if (g == NULL) continue;
		if (LLMStrategist_IsAmphibBoarder(g)) { g_HarvGuard[id][k] = NULL; continue; }	// amphib op owns it now: release to boarding
		// AIBoost 30.12 (SPEC 2026-12-29 R2): the side map may have been built
		// AFTER this guard was picked - release any guard that now sits across
		// the barrier instead of marching it home (it rejoins the push).
		if (StratUnitSide(house, g) != SIDE_HOME) {
			g_HarvGuard[id][k] = NULL;
			continue;
		}
		if (underThreat) {
			TARGET tt = threat->As_Target();
			if (g->Mission != MISSION_ATTACK || g->TarCom != tt) {
				g->Assign_Target(tt);
				g->Assign_Mission(MISSION_ATTACK);
			}
			continue;
		}
		CELL post = 0;
		if (harvNearBase) {
			// Truck docked / inside the base: the guard must NOT follow it onto
			// the refinery apron or into the passages - it holds in the outside
			// assembly area (or on its current cell if no plan exists).
			if (guardPlan.valid) post = guardPlan.slot[k % guardPlan.slotCount];
			else post = Coord_Cell(g->Center_Coord());
		} else {
			// Out on the ore field: keep the previous post while the truck works
			// the same patch (hysteresis), otherwise pick a fresh one.
			CELL prev = g_HarvGuardPost[id][k];
			if (prev != 0 &&
				StratCellGridDist(hcx, hcy, Cell_X(prev), Cell_Y(prev)) <= 6 &&
				StratCellOpenForParking(Cell_X(prev), Cell_Y(prev), 0)) {
				post = prev;
			} else {
				CELL gc = Coord_Cell(g->Center_Coord());
				post = StratFindGuardPostCell(hcx, hcy, Cell_X(gc), Cell_Y(gc));
			}
			if (post == 0) post = Coord_Cell(g->Center_Coord());
		}
		g_HarvGuardPost[id][k] = post;
		TARGET postTgt = ::As_Target(post);
		CELL gc2 = Coord_Cell(g->Center_Coord());
		int gx = Cell_X(gc2), gy = Cell_Y(gc2);
		bool atPost = (StratCellGridDist(gx, gy, Cell_X(post), Cell_Y(post)) <= 1);
		if (g->Mission == MISSION_GUARD_AREA && g->NavCom == postTgt) {
			if (g->ArchiveTarget != postTgt) g->ArchiveTarget = postTgt;
			continue;
		}
		if (atPost && g->Mission == MISSION_GUARD_AREA && !Target_Legal(g->NavCom)) {
			if (g->ArchiveTarget != postTgt) g->ArchiveTarget = postTgt;
			continue;
		}
		g->Assign_Destination(postTgt);
		g->ArchiveTarget = postTgt;
		if (g->Mission != MISSION_GUARD_AREA) g->Assign_Mission(MISSION_GUARD_AREA);
	}
}

//----------------------------------------------------------------------------
// AIBoost 02.01 round 5 (user: "просто меняй танку цель с периодичностью,
// скорость стрельбы не меняется" -> then: "переключение цели должно ускорить
// стрельбу за счет сброса перезарядки"): PERIODIC TARGET ROTATION. The old
// move-stop / group-volley jitter (rounds 1-4) was invisible in play, so it
// is removed. Now every eligible bot tank, every STRAT_RETARGET_FRAMES ticks,
// gets a DIFFERENT legal enemy object target within its own primary weapon
// range (round-robin over the nearby enemies), and its reload countdown is
// reset (Arm = 0) so it fires at the new target sooner - the turret visibly
// re-aims and the tank shoots faster.
//
// Engine facts (all verified in code):
//  * TechnoClass::Assign_Target (TECHNO.CPP:3384-3415): no-op when the target
//    is unchanged; dead object -> TARGET_NONE. It does NOT check hostility -
//    the candidate filter must (owner house != own house && !Is_Ally, the same
//    idiom as StratFindEnemyHouseDetail :1126).
//  * Reload = the Arm countdown: set after every shot (Arm =
//    Rearm_Delay(IsSecondShot, which), TECHNO.CPP:3760) and it blocks firing
//    while != 0 (FIRE_REARM, TECHNO.CPP:3293). The engine's own reset idiom
//    is a plain assignment Arm = 0 (BUILDING.CPP:6918) - that is the
//    "сброс перезарядки" the user asked for: the tank may fire again at once
//    (turret rotation still applies).
//  * Weapon_Range(0) (TECHNO.CPP:4409) and ::Distance are both in leptons
//    (256 leptons = 1 cell) - the same units In_Range compares (TECHNO.CPP:1477).
//  * The neutral (civilian) house is excluded from candidates - the bot must
//    not rotate onto cows.
//  * Nothing else is touched: no movement, no mission change, no NavCom
//    change; MISSION_ATTACK / Approach_Target keep working as usual.
// Safety: candidates are alive + hostile + in range; the unit is revalidated
// (alive + ID + house) before the order; Team / amphib-boarding / harv-guard
// units are skipped. Runs WITHOUT the LLM (HouseClass::AI !IsHuman block,
// outside the Rule.AIUseLLM gate).
//----------------------------------------------------------------------------

// Collect up to STRAT_RETARGET_MAX_CANDS live enemy objects (units + buildings)
// within the tank's primary weapon range. Returns the count; cand[] receives
// their TARGETs. Hostility: owner house != own house, not an ally, not the
// neutral (civilian) house - the same idiom as StratFindEnemyHouseDetail
// (:1126). Aircraft live in their own array and are not scanned: the tanks
// this micro serves cannot shoot them anyway.
static int StratMicroCollectEnemies(UnitClass* u, HouseClass* house, TARGET* cand)
{
	int range = u->Weapon_Range(0);
	if (range <= 0) range = 6 * 256;	// defensive: no primary weapon -> 6 cells
	COORDINATE own = u->Center_Coord();
	int n = 0;

	for (int i = 0; i < Units.Count() && n < STRAT_RETARGET_MAX_CANDS; i++) {
		UnitClass* e = Units.Ptr(i);
		if (!StratObjectAlive(e) || e == u) continue;
		HouseClass* oh = StratHouseOf(e);
		if (oh == NULL || oh == house || house->Is_Ally(oh)) continue;
		if (oh->Class->House == HOUSE_NEUTRAL) continue;	// civilians: never target
		TARGET t = e->As_Target();
		if (!Target_Legal(t)) continue;
		if (::Distance(own, ::As_Coord(t)) > range) continue;
		cand[n++] = t;
	}
	for (int i = 0; i < Buildings.Count() && n < STRAT_RETARGET_MAX_CANDS; i++) {
		BuildingClass* b = Buildings.Ptr(i);
		if (!StratObjectAlive(b)) continue;
		HouseClass* oh = StratHouseOf(b);
		if (oh == NULL || oh == house || house->Is_Ally(oh)) continue;
		if (oh->Class->House == HOUSE_NEUTRAL) continue;	// civilians: never target
		TARGET t = b->As_Target();
		if (!Target_Legal(t)) continue;
		if (::Distance(own, ::As_Coord(t)) > range) continue;
		cand[n++] = t;
	}
	return n;
}

//----------------------------------------------------------------------------
// AIBoost 02.01 round 7 (user: "после каждого выстрела клик на другую цель или
// землю"): SHOT EVENT HOOK. Called from UnitClass::Firing_AI right after a
// successful Fire_At (UNIT.CPP:877 - the single auto-fire path of a unit).
// Stamps the firing tank's micro slot with the current frame so the next
// LLMStrategist_UnitMicroTick pass performs a volley switch (re-target +
// Arm = 0 on the shorter STRAT_VOLLEY_MIN_FRAMES cadence) - the bot imitates
// the human "click after every shot" rhythm measured in the 17:24-17:33 match
// (house 12: group clicks every ~1.5-3 s, turrets swinging between enemies).
// Pure bookkeeping: no behaviour happens here. Non-tank types, human houses
// and units without a slot are ignored (the tick claims slots lazily; a
// missed stamp only loses one volley trigger, the periodic cadence covers it).
//----------------------------------------------------------------------------
void LLMStrategist_OnTankFired(UnitClass* u)
{
	if (u == NULL) return;
	UnitType t = u->Class->Type;
	if (t != UNIT_HTANK && t != UNIT_MTANK && t != UNIT_MTANK2) return;
	HouseClass* h = StratHouseOf(u);
	if (h == NULL || h->IsHuman) return;
	int id = h->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return;
	StratUnitMicro* slots = g_UnitMicro[id];
	for (int k = 0; k < STRAT_MICRO_SLOTS; k++) {
		if (slots[k].unit == u && StratObjectAlive(slots[k].unit)) {
			slots[k].firedFrame = Frame;
			return;
		}
	}
}

void LLMStrategist_UnitMicroTick(HouseClass* house)
{
	if (house == NULL || house->IsHuman) return;
	int id = house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return;

	long frame = Frame;
	StratUnitMicro* slots = g_UnitMicro[id];

	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		UnitType type = u->Class->Type;
		if (type != UNIT_HTANK && type != UNIT_MTANK && type != UNIT_MTANK2) continue;
		if (u->Team) continue;							// keep AI Boost teams intact
		if (LLMStrategist_IsAmphibBoarder(u)) continue;	// amphib op pipeline: leave for boarding
		if (StratIsHarvGuard(house, u)) continue;		// harvester guards stay near the harvesters
		if (u->Mission != MISSION_ATTACK) continue;

		// Per-unit slot (g_HarvGuard pattern): find the tank's slot or claim a
		// free one; stale slots (died / pointer reused) are freed on sight.
		StratUnitMicro* m = NULL;
		for (int k = 0; k < STRAT_MICRO_SLOTS; k++) {
			StratUnitMicro& s = slots[k];
			if (s.unit == NULL) {
				if (m == NULL) m = &s;	// first free slot, claimed below if needed
				continue;
			}
			if (!StratObjectAlive(s.unit) || s.unit->ID != s.unitId || StratHouseOf(s.unit) != house) {
				s = StratUnitMicro();
				continue;
			}
			if (s.unit == u) { m = &s; break; }
		}
		if (m == NULL) continue;	// slot table full: leave this tank alone
		if (m->unit == NULL) {		// claim the free slot for this tank
			m->unit = u;
			m->unitId = u->ID;
		}

		// AIBoost 02.01 round 7 (stickiness + visibility): round 5 SKIPPED
		// every tank whose TarCom was illegal (target died / cleared) or a
		// fire-at-ground CELL - exactly the "shoots one spot without turret
		// rotation" end-game state the user saw on 02.01 (17:31 match: the
		// log showed per-frame NONE<->cell churn on house 13/14 tanks while
		// they pounded the base). Instead of skipping, such a tank now
		// RE-ACQUIRES a live enemy object (round-robin over the candidates,
		// same hostility filter), so it keeps visibly fighting. Paced by
		// STRAT_REACQ_FRAMES: the churn cannot turn this into a per-frame
		// scan. Nothing in range -> stay as is (the engine keeps its own
		// attack-move behaviour).
		if (!Target_Legal(u->TarCom) || Is_Target_Cell(u->TarCom)) {
			if (frame < m->nextFrame) continue;
			m->nextFrame = frame + STRAT_REACQ_FRAMES;
			m->firedFrame = -1;
			TARGET cand[STRAT_RETARGET_MAX_CANDS];
			int n = StratMicroCollectEnemies(u, house, cand);
			TARGET chosen = TARGET_NONE;
			for (int t = 0; t < n; t++) {
				int idx = (m->rot + t) % n;
				if (Target_Legal(cand[idx]) && !Is_Target_Cell(cand[idx])) {
					chosen = cand[idx];
					m->rot = (idx + 1) % n;
					break;
				}
			}
			if (chosen == TARGET_NONE) continue;
			u->Assign_Target(chosen);
			if (u->TarCom != chosen) continue;	// Assign_Target refused it: safety net
			ObjectClass* newObj = ::As_Object(chosen);
			bool rearmReset = (u->Arm != 0);
			if (rearmReset) u->Arm = 0;
			StratLogInfo("UnitMicro: house=%d %s tank ID=%d reacquire -> ID=%d%s",
				(int)id,
				(type == UNIT_HTANK) ? "Mammoth" : ((type == UNIT_MTANK) ? "Heavy" : "Medium"),
				(int)u->ID,
				(newObj != NULL) ? newObj->ID : 0,
				rearmReset ? " (rearm reset)" : "");
			continue;
		}

		// Retarget only when due (per-tank cadence). Round 7: a shot since
		// the last due tick (LLMStrategist_OnTankFired) makes this a VOLLEY
		// switch - the gap shrinks to STRAT_VOLLEY_MIN_FRAMES so the bot
		// re-aims right after shooting, like the human player does ("после
		// каждого выстрела клик на другую цель или землю"). Tanks that did
		// not shoot keep the round-5 periodic cadence.
		if (frame < m->nextFrame) continue;
		bool volley = (m->firedFrame >= 0);
		m->firedFrame = -1;	// consume: this due tick handles the shot
		m->nextFrame = frame + (volley ? STRAT_VOLLEY_MIN_FRAMES : STRAT_RETARGET_FRAMES);

		// Round-robin: the next candidate that is NOT the current target. When
		// only the current enemy is in range there is nothing to rotate onto -
		// keep shooting it (the cadence above already moved on).
		TARGET cand[STRAT_RETARGET_MAX_CANDS];
		int n = StratMicroCollectEnemies(u, house, cand);
		TARGET chosen = TARGET_NONE;
		for (int t = 0; t < n; t++) {
			int idx = (m->rot + t) % n;
			if (cand[idx] != u->TarCom && Target_Legal(cand[idx])) {
				chosen = cand[idx];
				m->rot = (idx + 1) % n;
				break;
			}
		}
		if (chosen == TARGET_NONE) continue;

		TARGET old = u->TarCom;
		ObjectClass* oldObj = ::As_Object(old);		// log-only: old target ID
		ObjectClass* newObj = ::As_Object(chosen);	// log-only: new target ID
		u->Assign_Target(chosen);
		if (u->TarCom != chosen) continue;			// Assign_Target refused it: safety net

		// The user's ask (02.01): "переключение цели должно ускорить стрельбу
		// за счет сброса перезарядки" - cut the reload short so the tank fires
		// at the new target sooner (Arm = 0 is the engine's own reset idiom,
		// BUILDING.CPP:6918).
		bool rearmReset = (u->Arm != 0);
		if (rearmReset) u->Arm = 0;

		StratLogInfo("UnitMicro: house=%d %s tank ID=%d retarget ID=%d -> ID=%d%s%s",
			(int)id,
			(type == UNIT_HTANK) ? "Mammoth" : ((type == UNIT_MTANK) ? "Heavy" : "Medium"),
			(int)u->ID,
			(oldObj != NULL) ? oldObj->ID : 0,
			(newObj != NULL) ? newObj->ID : 0,
			rearmReset ? " (rearm reset)" : "",
			volley ? " (volley)" : "");
	}
}

//----------------------------------------------------------------------------
// AIBoost 31.12 (3) - WALL BREACH for gem harvest. User (31.12): "просто
// посылай юнит который может стены ломать в ту зону, он сам прострелит... но
// если этот солдат, он разобьет одну секцию и не пройдет харвейстер, а надо
// тогда еще одну разбить".
//
// Engine mechanics (all verified in code):
//  * Wall overlays (ODATA IsWall) block pathing but are NOT terrain: a unit
//    whose primary warhead has Wall=yes ([HE]/[AP] in rules.ini) gets
//    MOVE_DESTROYABLE on wall cells (UNIT.CPP Can_Enter) and the drive code
//    auto-fires at them (DRIVE.CPP: Override_Mission(MISSION_ATTACK,
//    ::As_Target(cell))). We issue the same order explicitly: the breacher
//    walks up and shoots the wall section down (Reduce_Wall, COMBAT.CPP).
//  * A harvester is 2x2 - one breached cell is not a doorway. The gate is
//    therefore expanded with wall neighbours and up to two breachers are
//    assigned, one per wall cell, so a 2-wide opening forms. When a breacher
//    finishes (wall gone) it is free again and the next tick sends it at the
//    remaining section - the "break one more" loop the user asked for.
//  * With the wall cells gone the land underneath is open and Goto_Tiberium's
//    reachability BFS (now wall-overlay aware, UNIT.CPP) lets the harvester
//    drive in on its own. No order needed from us after that.
//
// Trigger is narrow: a gem exists, is UNreachable through real terrain, but
// reachable once walls come down. Rock/water sealed pockets are left alone
// (logged once per minute) - nothing can open those.
//----------------------------------------------------------------------------
// AIBoost 01.01 (user test): Recalc_Attributes (CELL.CPP:559-561) overwrites a
// cell's Land with the wall OVERLAY's own LAND_WALL, so Land_Type() returns
// LAND_WALL for destructible walls (fence/brick/sandbag...) exactly like for
// wall TERRAIN. The old StratBreachPassable checked Land_Type first and so
// blocked every wall-overlay cell even with wallsPass=true - the breach BFS
// could never see a path through a destructible wall ring and logged
// "sealed by indestructible terrain" on maps the user knows have breakable
// walls. Judge a wall-overlay cell by the ground UNDER the wall (template
// land, clear when none - the same fallback Recalc_Attributes uses after the
// wall comes down), and only Land_Type() for everything else.
static LandType StratCellGroundUnder(CELL c)
{
	if (Map[c].TType != TEMPLATE_NONE && Map[c].TType != 255)
		return TemplateTypeClass::As_Reference(Map[c].TType).Land_Type(Map[c].TIcon);
	return LAND_CLEAR;
}

static bool StratBreachPassable(CELL c, bool wallsPass, bool harvIsCrusher, HouseClass* harvHouse)
{
	OverlayType ov = Map[c].Overlay;
	bool wallOv = (ov != OVERLAY_NONE) && OverlayTypeClass::As_Reference(ov).IsWall;

	LandType land;
	if (wallOv) {
		if (!wallsPass) {
			// Wall stands until shot down; a crusher rolls over crushable ones.
			if (!(harvIsCrusher && OverlayTypeClass::As_Reference(ov).IsCrushable &&
			      (harvHouse == NULL || !harvHouse->Is_Ally(Map[c].Owner)))) {
				return false;
			}
		}
		land = StratCellGroundUnder(c);	// what the cell becomes once the wall is gone
	} else {
		land = Map[c].Land_Type();
	}

	if (land == LAND_ROCK || land == LAND_WALL || land == LAND_NONE) return false;
	if ((land == LAND_WATER || land == LAND_RIVER) && !Map[c].Is_Bridge_Here()) return false;
	return true;
}

// BFS over passable cells; parent[] records the previous cell on the path so
// the caller can trace the wall gate. Returns true when the gem was reached.
static bool StratBreachBFS(CELL start, CELL gem, bool wallsPass, bool harvIsCrusher,
	HouseClass* harvHouse, CELL* parent)
{
	int ox = (int)Map.MapCellX;
	int oy = (int)Map.MapCellY;
	int mapW = (int)Map.MapCellWidth;
	int mapH = (int)Map.MapCellHeight;
	if (mapW <= 0 || mapH <= 0) return false;
	int sx = Cell_X(start), sy = Cell_Y(start);
	int gx = Cell_X(gem),   gy = Cell_Y(gem);
	if (sx < ox || sy < oy || sx >= ox + mapW || sy >= oy + mapH) return false;
	if (gx < ox || gy < oy || gx >= ox + mapW || gy >= oy + mapH) return false;

	static CELL queue[MAP_CELL_W * MAP_CELL_H];
	static bool vis[MAP_CELL_W * MAP_CELL_H];
	memset(vis, 0, sizeof(bool) * MAP_CELL_W * MAP_CELL_H);
	if (parent != NULL) {
		for (int i = 0; i < MAP_CELL_W * MAP_CELL_H; i++) parent[i] = start;
	}

	int head = 0, tail = 0;
	queue[tail++] = start;
	vis[sy * MAP_CELL_W + sx] = true;
	static const int dx[4] = { 1, -1, 0, 0 };
	static const int dy[4] = { 0, 0, 1, -1 };
	while (head < tail) {
		CELL c = queue[head++];
		int cx = Cell_X(c), cy = Cell_Y(c);
		if (cx == gx && cy == gy) return true;
		for (int k = 0; k < 4; k++) {
			int nx = cx + dx[k], ny = cy + dy[k];
			if (nx < ox || ny < oy || nx >= ox + mapW || ny >= oy + mapH) continue;
			int idx = ny * MAP_CELL_W + nx;
			if (vis[idx]) continue;
			CELL nc = XY_Cell(nx, ny);
			if (!StratBreachPassable(nc, wallsPass, harvIsCrusher, harvHouse)) continue;
			vis[idx] = true;
			if (parent != NULL) parent[idx] = c;
			queue[tail++] = nc;
		}
	}
	return false;
}

//----------------------------------------------------------------------------
// AIBoost 01.01 (user test): register the harvester that farms a gem vault
// StratWallBreach breached open. Goto_Tiberium splits the house's harvesters
// HOME (even ID index: base ore) / SCOUT (odd: gems within a near radius), so
// on its own NO harvester ever enters a FAR breached pocket - user 01.01:
// "пробивает, а трак туда не запускает". The registered farmer outranks the
// split (see LLMStrategist_BreachFarmGem, consumed in UNIT.CPP Goto_Tiberium).
// The SCOUT is preferred ("один прямо рядом с базой, второй чуть дальше"); a
// solo house sends its only track instead of leaving the vault unused.
//----------------------------------------------------------------------------
static void StratRegisterBreachFarm(HouseClass* house, CELL gem)
{
	int id = house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return;

	UnitClass* farmer = NULL;
	UnitClass* fallback = NULL;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (!u->Class->IsToHarvest) continue;
		if (fallback == NULL) fallback = u;
		// Same ID-ordered index as StratHarvHouseIndex (UNIT.CPP): odd = SCOUT.
		int idx = 0;
		for (int j = 0; j < Units.Count(); j++) {
			UnitClass* x = Units.Ptr(j);
			if (x != NULL && x->IsActive && x->Class->IsToHarvest &&
				x->House == u->House && x->ID < u->ID) {
				idx++;
			}
		}
		if ((idx & 1) == 1) { farmer = u; break; }
	}
	if (farmer == NULL) farmer = fallback;
	if (farmer == NULL) return;

	if (s_FarmGem[id] != gem || s_FarmHarv[id] != farmer->ID) {
		s_FarmGem[id] = gem;
		s_FarmHarv[id] = farmer->ID;
		StratLogInfo("WallBreach: house=%d gem vault at (%d,%d) OPEN - harvester ID%d routed in",
			(int)id, Cell_X(gem), Cell_Y(gem), (int)farmer->ID);
	}
}

long LLMStrategist_BreachFarmGem(int houseID, int harvID)
{
	if (houseID < 0 || houseID >= (int)HOUSE_COUNT) return 0;
	if (s_FarmGem[houseID] == 0 || s_FarmHarv[houseID] != harvID) return 0;
	return (long)s_FarmGem[houseID];
}

static void StratWallBreach(HouseClass* house)
{
	if (house == NULL) return;
	int id = house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return;

	// Throttle: once per ~2 s (120 frames), same cadence family as the guards.
	static long s_LastBreachFrame[HOUSE_COUNT] = {};
	long frame = Frame;
	if (s_LastBreachFrame[id] > 0 && (frame - s_LastBreachFrame[id]) < 120) return;
	s_LastBreachFrame[id] = frame;

	// One harvester is enough to decide the breach.
	UnitClass* harv = NULL;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (u->Class->Type != UNIT_HARVESTER) continue;
		harv = u;
		break;
	}
	if (harv == NULL) return;

	CELL start = Coord_Cell(harv->Center_Coord());
	int ox = (int)Map.MapCellX;
	int oy = (int)Map.MapCellY;
	int mapW = (int)Map.MapCellWidth;
	int mapH = (int)Map.MapCellHeight;
	if (mapW <= 0 || mapH <= 0) return;

	// Nearest gem cell (Manhattan scan; cheap at this cadence on <=96x96).
	CELL gem = 0;
	int bestDist = 0x7FFFFFFF;
	for (int y = oy; y < oy + mapH; y++) {
		for (int x = ox; x < ox + mapW; x++) {
			CELL c = XY_Cell(x, y);
			OverlayType ov = Map[c].Overlay;
			if (ov < OVERLAY_GEMS1 || ov > OVERLAY_GEMS4) continue;
			int ddx = x - Cell_X(start); if (ddx < 0) ddx = -ddx;
			int ddy = y - Cell_Y(start); if (ddy < 0) ddy = -ddy;
			int d = ddx + ddy;
			if (d < bestDist) { bestDist = d; gem = c; }
		}
	}
	if (gem == 0) return;

	bool harvIsCrusher = harv->Class->IsCrusher;

	static CELL parent[MAP_CELL_W * MAP_CELL_H];
	// Already reachable for the harvester? Then no breach is needed.
	if (StratBreachBFS(start, gem, false, harvIsCrusher, house, NULL)) {
		// AIBoost 01.01 (user test): if this is the vault we breached open,
		// register the farm route so Goto_Tiberium actually sends the track in
		// (user: "пробивает, а трак туда не запускает" - the HOME/SCOUT split
		// alone keeps every harvester on base ore / near gems only, so the
		// breached pocket would sit untouched). Also keep an existing route
		// fresh: if the registered farmer died, StratRegisterBreachFarm picks
		// a new one. A normally reachable gem (never breached) is left alone -
		// the 12-cell scout radius stands.
		if (s_BreachGem[id] == gem) {
			s_BreachGem[id] = 0;
			StratRegisterBreachFarm(house, gem);
		} else if (s_FarmGem[id] == gem) {
			StratRegisterBreachFarm(house, gem);
		}
		return;
	}
	// Reachable once the walls come down? Then there is a gate to breach.
	if (!StratBreachBFS(start, gem, true, harvIsCrusher, house, parent)) {
		// Sealed by rock / water terrain - indestructible, log once per minute.
		static ULONG s_LastSealLog[HOUSE_COUNT] = {};
		ULONG nowSeal = GetTickCount();
		if ((long)(nowSeal - s_LastSealLog[id]) >= 60000L) {
			s_LastSealLog[id] = nowSeal;
			StratLogInfo("WallBreach: house=%d gem field at (%d,%d) sealed by indestructible terrain (rock/water) - no wall to breach",
				(int)id, Cell_X(gem), Cell_Y(gem));
		}
		return;
	}

	// Trace the path back and collect the wall cells on it.
	CELL gate[6];
	int gateN = 0;
	CELL cur = gem;
	int guard = 0;
	while (cur != start && guard++ < MAP_CELL_W * MAP_CELL_H) {
		OverlayType ov = Map[cur].Overlay;
		if (ov != OVERLAY_NONE && gateN < 6 &&
			OverlayTypeClass::As_Reference(ov).IsWall &&
			!house->Is_Ally(Map[cur].Owner)) {
			gate[gateN++] = cur;
		}
		cur = parent[Cell_Y(cur) * MAP_CELL_W + Cell_X(cur)];
	}
	if (gateN == 0) return;  // path avoided walls entirely - should not happen

	// AIBoost 01.01 (user test): remember the vault being breached - the farm
	// route registers the moment the last wall section falls (reachable branch
	// above), even though per-cell reachability already opens through a 1-cell
	// gap mid-breach (a 2x2 harvester needs the full 2-wide doorway).
	s_BreachGem[id] = gem;

	// Expand to a 2-wide doorway for the 2x2 harvester: add wall neighbours.
	CELL gate2[12];
	int gate2N = 0;
	static const int ndx[4] = { 1, -1, 0, 0 };
	static const int ndy[4] = { 0, 0, 1, -1 };
	for (int i = 0; i < gateN && gate2N < 12; i++) {
		bool dup = false;
		for (int j = 0; j < gate2N; j++) if (gate2[j] == gate[i]) { dup = true; break; }
		if (!dup) gate2[gate2N++] = gate[i];
		for (int k = 0; k < 4 && gate2N < 12; k++) {
			int nx = Cell_X(gate[i]) + ndx[k];
			int ny = Cell_Y(gate[i]) + ndy[k];
			if (nx < ox || ny < oy || nx >= ox + mapW || ny >= oy + mapH) continue;
			CELL nc = XY_Cell(nx, ny);
			OverlayType nov = Map[nc].Overlay;
			if (nov == OVERLAY_NONE || !OverlayTypeClass::As_Reference(nov).IsWall) continue;
			if (house->Is_Ally(Map[nc].Owner)) continue;
			bool dup2 = false;
			for (int j = 0; j < gate2N; j++) if (gate2[j] == nc) { dup2 = true; break; }
			if (!dup2) gate2[gate2N++] = nc;
		}
	}

	// Do any gate walls need a wood specialist (flamer vs wooden walls)?
	bool anyWood = false;
	for (int i = 0; i < gate2N; i++) {
		OverlayType ov = Map[gate2[i]].Overlay;
		if (OverlayTypeClass::As_Reference(ov).IsWooden) { anyWood = true; break; }
	}

	// Pick breachers: ground units / infantry whose primary warhead destroys
	// walls (HE/AP; flamers for wooden walls). Skip busy units (already on a
	// mission attack) - a breacher that finished its wall is free again and
	// gets re-sent at the next section on a later tick.
	TechnoClass* assigned[2] = { NULL, NULL };
	int assignedN = 0;
	for (int pass = 0; pass < 2 && assignedN < 2; pass++) {
		// pass 0: free vehicles only; pass 1: harvester guards may help too.
		for (int i = 0; i < Units.Count() && assignedN < 2; i++) {
			UnitClass* u = Units.Ptr(i);
			if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
			if (u->Team) continue;
			if (u->Class->Type == UNIT_HARVESTER) continue;
			if (u->Mission == MISSION_ATTACK) continue;
			if (pass == 0 && StratIsHarvGuard(house, u)) continue;
			if (u->Class->PrimaryWeapon == NULL || u->Class->PrimaryWeapon->WarheadPtr == NULL) continue;
			WarheadTypeClass const* wh = u->Class->PrimaryWeapon->WarheadPtr;
			if (!wh->IsWallDestroyer && !(anyWood && wh->IsWoodDestroyer)) continue;
			// AIBoost 01.01: dedupe - the second pass over the same list used
			// to pick the SAME unit again when the house had only one
			// wall-destroyer (the mission is assigned after the scan), so both
			// "sections" went to one rocketeer and the neighbour stayed up.
			bool dup = false;
			for (int j = 0; j < assignedN; j++) if (assigned[j] == u) { dup = true; break; }
			if (dup) continue;
			assigned[assignedN++] = u;
		}
		for (int i = 0; i < Infantry.Count() && assignedN < 2; i++) {
			InfantryClass* inf = Infantry.Ptr(i);
			if (!StratObjectAlive(inf) || StratHouseOf(inf) != house) continue;
			if (inf->Team) continue;
			if (inf->Mission == MISSION_ATTACK) continue;
			if (inf->Class->PrimaryWeapon == NULL || inf->Class->PrimaryWeapon->WarheadPtr == NULL) continue;
			WarheadTypeClass const* wh = inf->Class->PrimaryWeapon->WarheadPtr;
			if (!wh->IsWallDestroyer && !(anyWood && wh->IsWoodDestroyer)) continue;
			bool dup2 = false;
			for (int j = 0; j < assignedN; j++) if ((TechnoClass*)assigned[j] == (TechnoClass*)inf) { dup2 = true; break; }
			if (dup2) continue;
			assigned[assignedN++] = inf;
		}
	}

	// Order the breachers at the wall sections (same order the drive code
	// issues itself when blocked by a wall: MISSION_ATTACK on the cell).
	for (int i = 0; i < assignedN && i < 2 && i < gate2N; i++) {
		TARGET tt = ::As_Target(gate2[i]);
		if (assigned[i]->Mission != MISSION_ATTACK || assigned[i]->TarCom != tt) {
			assigned[i]->Assign_Target(tt);
			assigned[i]->Assign_Mission(MISSION_ATTACK);
		}
	}

	// Diagnostics: do wall-destroyers exist at all? The old "NO wall-destroyer
	// unit available!" log also fired when the rocket soldiers were merely busy
	// on another MISSION_ATTACK (they get skipped by the picker).
	int whTotal = 0;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (u->Class->Type == UNIT_HARVESTER) continue;
		if (u->Class->PrimaryWeapon == NULL || u->Class->PrimaryWeapon->WarheadPtr == NULL) continue;
		WarheadTypeClass const* wh = u->Class->PrimaryWeapon->WarheadPtr;
		if (!wh->IsWallDestroyer && !(anyWood && wh->IsWoodDestroyer)) continue;
		whTotal++;
	}
	for (int i = 0; i < Infantry.Count(); i++) {
		InfantryClass* inf = Infantry.Ptr(i);
		if (!StratObjectAlive(inf) || StratHouseOf(inf) != house) continue;
		if (inf->Class->PrimaryWeapon == NULL || inf->Class->PrimaryWeapon->WarheadPtr == NULL) continue;
		WarheadTypeClass const* wh = inf->Class->PrimaryWeapon->WarheadPtr;
		if (!wh->IsWallDestroyer && !(anyWood && wh->IsWoodDestroyer)) continue;
		whTotal++;
	}

	static ULONG s_LastBreachLog[HOUSE_COUNT] = {};
	ULONG nowLog = GetTickCount();
	if ((long)(nowLog - s_LastBreachLog[id]) >= 10000L) {
		s_LastBreachLog[id] = nowLog;
		StratLogInfo("WallBreach: house=%d harvester gem at (%d,%d) walled off - %d breacher(s) attacking wall section(s) at (%d,%d)%s",
			(int)id, Cell_X(gem), Cell_Y(gem), assignedN,
			Cell_X(gate2[0]), Cell_Y(gate2[0]),
			assignedN < 2 ? (whTotal > 0 ?
				" (wall-destroyers exist but busy or dead)" :
				" (NO wall-destroyer unit available!)") : "");
	}
}

//----------------------------------------------------------------------------
// AIBoost 02.01 (SPEC 2027-01-01 tank-wave group attack, round 4): issue the
// engine's REAL attack-move order to one unit - the group order the tank wave
// needs. MISSION_ATTACK is NOT attack-move: it means "attack the nearest
// enemy" and every unit then picks its OWN firing cell via Approach_Target
// (UnitClass::Approach_Target -> DriveClass::Approach_Target), fanning the
// wave out into a stretched chain that arrives and fights one tank at a time.
// Attack-move instead = MISSION_MOVE toward a COMMON destination + the
// AttackMove flag + RememberedNavCom - exactly what the MEGAMISSION
// player-input handler builds (EVENT.CPP:753-793). A direct
// Assign_Mission(MISSION_ATTACKMOVE) is never converted (the conversion lives
// in the event path only), so the flag has to be set by hand. While the flag
// is up the unit advances on the shared destination, stops to shoot whatever
// comes within THREAT_RANGE (TechnoClass::AI, TECHNO.CPP:2642-2758) and snaps
// back to the destination when its target dies (FootClass::Mission_Attack ->
// AttackMoveEnterMoveMode, FOOT.CPP:606-610). Only ResetAttackMove clears the
// flag, so it is ALWAYS called first here: a stale RememberedNavCom would
// drag the unit back to an old destination after any later reassignment (the
// round-2 shuttle mechanism).
//----------------------------------------------------------------------------
static void StratAttackMove(UnitClass* u, TARGET dest)
{
	u->ResetAttackMove(0);			// clear any stale attack-move state
	u->Assign_Target(TARGET_NONE);	// fresh start: no fixed target
	u->Assign_Destination(dest);	// NavCom = the common destination
	u->Assign_Mission(MISSION_MOVE);
	u->AttackMove = 1;
	u->RememberedNavCom = dest;
}

//----------------------------------------------------------------------------
// Tank-rush orders. Guard tanks (g_HarvGuard) stay behind to protect our
// harvesters; the rest of the wave strikes the LLM-chosen ground_target once
// enough tanks are ready.
// AIBoost 26.12 (user): wave massing + LLM target choice. The wave used to
// trickle in - each tank attacked the moment it rolled out of the factory and
// died in detail. Now the free vehicles mass at our base until
// Rule.AITankWaveMin are ready, then the whole wave leaves for the waypoint.
// The strike target comes from the directive's ground_target (HARVESTERS /
// BUILDINGS / UNITS); HARVESTERS keeps the previous exposed-harvester-first
// behaviour as the default.
// AIBoost 30.12 (SPEC 2026-12-29 R3): the attack SIDE is sticky per match -
// g_RushSide latches the first side the house applies and g_RushSideFlipLogged
// marks the one-per-match "directive flipped the side" log. Both reset in
// LLMStrategist_NewMatch. The 28.12 log shows attack_side flipping
// NORTH->WEST->EAST->WEST every ~13 s: every flip moved the waypoint and the
// dispatch MOVE dragged the whole front rank away from the fight. The
// g_RushSide / g_RushSideFlipLogged declarations live next to the side map
// (NewMatch resets them and sits above this function).
//----------------------------------------------------------------------------
static void StratOrderTankRush(HouseClass* house, HouseClass* enemy, const StrategicDirective& d)
{
	int ex = 0, ey = 0;
	if (!StratGetHouseBaseCell(enemy, ex, ey)) return;

	// Count the free wave-eligible vehicles (same filter as the dispatch loop).
	// AIBoost 01.01 (user: "доходят по одному и их легко по одному расстреливать,
	// надо держать их группой"): engagedCount tracks the vehicles ALREADY
	// committed to the fight - that is the main wave. The rest is the reserve,
	// which must not be fed into the battle one tank at a time (see the reserve
	// hold below). AIBoost 02.01 (round 4): committed = dueling (MISSION_ATTACK
	// with a legal target) OR under the group attack-move order (AttackMove flag
	// + a legal RememberedNavCom) - the wave marches with Mission == MISSION_MOVE
	// now, so the old MISSION_ATTACK test alone undercounts it and the reserve
	// hold would fire while the whole wave is already away.
	int readyCount = 0;
	int engagedCount = 0;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (u->Team) continue;
		if (StratIsHarvGuard(house, u)) continue;
		UnitType type = u->Class->Type;
		if (type == UNIT_HARVESTER || type == UNIT_MCV || type == UNIT_MINELAYER ||
			type == UNIT_MRJ || type == UNIT_MGG || type == UNIT_TRUCK) continue;
		if (!StratIsCombatVehicle(type) && type != UNIT_JEEP) continue;
		if (LLMStrategist_IsAmphibBoarder(u)) continue;	// boarding / staged for an LST (amphib op)
		if ((u->Mission == MISSION_ATTACK && Target_Legal(u->TarCom)) ||
			(u->AttackMove && Target_Legal(u->RememberedNavCom))) {
			engagedCount++;
		}
		readyCount++;
	}
	int reserveCount = readyCount - engagedCount;

	// AIBoost 30.12 (SPEC 2026-12-29 R3): the attack side is sticky per match -
	// latch the first side this house applied; a later directive flip is ignored
	// and logged once (g_RushSide). The 28.12 log shows attack_side flipping
	// NORTH->WEST->EAST->WEST every ~13 s: every flip moved the waypoint and
	// the dispatch MOVE dragged the whole front rank away from the fight.
	int hid = house->ID;
	std::string rushSide = d.attack_side;
	if (hid >= 0 && hid < (int)HOUSE_COUNT) {
		if (g_RushSide[hid].empty()) {
			g_RushSide[hid] = d.attack_side;
		} else if (g_RushSide[hid] != d.attack_side) {
			if (!g_RushSideFlipLogged[hid]) {
				g_RushSideFlipLogged[hid] = true;
				StratLogInfo("TankRush: house=%d attack side sticky - keeping %s (directive now says %s)",
					hid, g_RushSide[hid].c_str(), d.attack_side.c_str());
			}
		}
		rushSide = g_RushSide[hid];
	}

	// The rush target / waypoint are computed BEFORE the hold branch too: units
	// already across the water barrier need the target to push through while
	// the wave masses at home (SPEC 2026-12-29 R2).
	BuildingClass* target = StratFindTargetBuilding(enemy, d.air_target_type);
	TARGET tgt = (target != NULL) ? target->As_Target() : TARGET_NONE;

	// AIBoost 31.12 (user): "на такой мелкой карте при танковом раше бот должен
	// атаковать ore track и защищать свои и искать окно для атаки на базу".
	// Small-map doctrine: the wave hunts enemy ore trucks THAT THREATEN OUR
	// ECONOMY (AIBoost 31.12 fix, user: "атака танками ore траков должна быть
	// если траки занимают ресурс, добываемый ботом, или близко к его базе" -
	// the 20:04 match chased trucks parked at the player's own base), our own
	// trucks stay behind the HarvGuards (StratUpdateHarvesterGuards runs under
	// every directive), and when no qualifying enemy truck is left the base is
	// cracked through a "window" - a ground-passable gap away from the enemy
	// guns - instead of the blind flank waypoint. Big maps keep the LLM-chosen
	// ground_target and the flank waypoint unchanged.
	bool smallMap = StratIsSmallMap();
	TARGET truckTgt = TARGET_NONE;
	if (smallMap) {
		UnitClass* enemyHarv = StratFindHarvesterFarthestFromTurrets(enemy, house);
		if (enemyHarv != NULL) truckTgt = enemyHarv->As_Target();
	}

	int wx = 0, wy = 0;
	StratComputeFlankWaypoint(rushSide, ex, ey, wx, wy);
	if (smallMap && truckTgt == TARGET_NONE && tgt != TARGET_NONE) {
		// No enemy trucks left: base attack - enter through a weak window.
		int gwx = 0, gwy = 0;
		if (StratFindWeakWindow(enemy, ex, ey, rushSide, gwx, gwy)) {
			wx = gwx;
			wy = gwy;
			static ULONG lastWinLogMs = 0;
			ULONG nowWinMs = GetTickCount();
			if ((long)(nowWinMs - lastWinLogMs) >= 30000L) {
				lastWinLogMs = nowWinMs;
				StratLogInfo("TankRush: house=%d small-map base attack - window at (%d,%d)",
					(int)house->ID, wx, wy);
			}
		}
	}
	CELL waypointCell = XY_Cell(wx, wy);
	TARGET waypointTgt = ::As_Target(waypointCell);

	// AIBoost 26.12 (user): the LLM's ground_target chooses what the wave
	// strikes first; BUILDINGS (and every fallback) uses the building target.
	// AIBoost 31.12: on a small map the ore-truck hunt outranks the choice.
	TARGET rushTgt = tgt;
	if (smallMap && truckTgt != TARGET_NONE) {
		rushTgt = truckTgt;
	} else if (d.ground_target == "UNITS") {
		UnitClass* best = NULL;
		int bestDist = 9999;
		for (int i = 0; i < Units.Count(); i++) {
			UnitClass* u = Units.Ptr(i);
			if (!StratObjectAlive(u) || StratHouseOf(u) != enemy) continue;
			if (!StratIsCombatVehicle(u->Class->Type)) continue;
			CELL uc = Coord_Cell(u->Center_Coord());
			int dd = StratCellGridDist(Cell_X(uc), Cell_Y(uc), wx, wy);
			if (dd < bestDist) {
				bestDist = dd;
				best = u;
			}
		}
		if (best != NULL) rushTgt = best->As_Target();
	} else if (d.ground_target == "HARVESTERS") {
		// AIBoost 31.12 (user): the economy-starvation choice hunts only the
		// trucks that threaten OUR economy (contested ore / at our base);
		// trucks safe at the enemy base are left alone and the wave keeps the
		// building target.
		UnitClass* enemyHarv = StratFindHarvesterFarthestFromTurrets(enemy, house);
		if (enemyHarv != NULL) rushTgt = enemyHarv->As_Target();
	}

	// AIBoost 02.01 (SPEC 2027-01-01 R4): the COMMON attack-move destination
	// for the whole wave - the rush target's cell, fallback the flank waypoint.
	// A CELL target (not the object target) is used on purpose: it stays valid
	// even if the object dies, so the wave never dissolves mid-march when its
	// designated target drops - it keeps converging on the shared cell and the
	// threat scan re-acquires whatever is there. Every tank attack-moves to
	// THIS cell: they advance together, stop to shoot whatever comes within
	// THREAT_RANGE and fight as a group instead of fanning out into the
	// one-by-one chain the MISSION_ATTACK order produced.
	TARGET rushDest = (rushTgt != TARGET_NONE) ? ::As_Target(As_Cell(rushTgt)) : waypointTgt;

	// Wave not ready yet: hold the FREE home-side vehicles at our base so they
	// mass instead of feeding into the enemy one by one. Units already committed
	// to an attack keep fighting - no pointless recall mid-duel.
	// AIBoost 30.12 (SPEC 2026-12-29 R2): units ACROSS the water barrier are
	// never recalled - they push through on the rush target while the wave
	// masses (the 28.12 log: the hold branch walked bridgehead marchers back
	// home on every directive tick).
	int waveMin = (Rule.AITankWaveMin > 1) ? Rule.AITankWaveMin : 1;
	// AIBoost 01.01 (user): the RESERVE HOLD. While the main wave is still
	// engaged and the reserve is below the wave size, the reserve stays at
	// the base: a lone replacement tank marching across the map dies in
	// detail (01.01 log: "wave away 4/4 -> holding 3/4 -> fresh tank ->
	// wave away 4/4" repeating every ~30 s - the defender shot the trickle
	// one tank at a time). The reserve leaves ONLY as a batch: once the
	// engaged wave is gone (engagedCount == 0) or the reserve itself has
	// grown to a full wave (AITankWaveMin).
	bool reserveHold = (engagedCount > 0 && reserveCount < waveMin);
	if (readyCount < waveMin || reserveHold) {
		int hx = 0, hy = 0;
		TARGET holdTgt = TARGET_NONE;
		if (StratGetHouseBaseCell(house, hx, hy)) {
			holdTgt = ::As_Target(XY_Cell(hx, hy));
		}
		// AIBoost 02.01 (SPEC 2027-01-01 FIX-7): mass the reserve OUTSIDE the
		// base on spread parking slots - never on the conyard cell in the middle
		// of the base (see the helper block above).
		StratAssemblyPlan plan;
		StratBuildAssemblyPlan(house, enemy, plan);
		bool slotUsed[STRAT_ASSEMBLY_SLOTS] = {};
		int across = 0;
		for (int i = 0; i < Units.Count(); i++) {
			UnitClass* u = Units.Ptr(i);
			if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
			if (u->Team) continue;
			if (StratIsHarvGuard(house, u)) continue;
			UnitType type = u->Class->Type;
			if (type == UNIT_HARVESTER || type == UNIT_MCV || type == UNIT_MINELAYER ||
				type == UNIT_MRJ || type == UNIT_MGG || type == UNIT_TRUCK) continue;
			if (!StratIsCombatVehicle(type) && type != UNIT_JEEP) continue;
			if (LLMStrategist_IsAmphibBoarder(u)) continue;	// boarding / staged for an LST (amphib op)
			if (u->Mission == MISSION_ATTACK) continue;
			// AIBoost 02.01 (SPEC 2027-01-01 R4): a unit under the group
			// attack-move order IS the committed wave - the hold branch must
			// NEVER touch it (round 2 shuttle bug: recalling marchers home).
			// It keeps advancing on the common destination while the reserve
			// holds at base; the engine clears the flag on arrival / when the
			// path is gone, and only then can this branch re-order the unit.
			if (u->AttackMove) continue;
			if (StratUnitSide(house, u) != SIDE_HOME) {
				// Across the barrier: keep pushing, never walk back home.
				across++;
				if (rushTgt != TARGET_NONE) {
					// AIBoost 02.01 R4: group attack-move to the common
					// destination instead of a per-tank MISSION_ATTACK (the
					// fan-out chain the 02.01 log shows).
					StratAttackMove(u, rushDest);
				}
				continue;
			}
			// AIBoost 01.01 (user: "все равно до моей базы доезжали по одному",
			// round 2): a free tank away from our base is part of the marching
			// wave - NEVER recall it home. The 15:35 match log: every death /
			// temporary engage (the engine Override_Mission(MISSION_ATTACK)
			// when a marcher is blocked by a wall, DRIVE.CPP:1129) fired the
			// reserve hold, and this branch walked ALL the marchers back to
			// base on GUARD_AREA - the assembly ring emptied, the wave
			// shuttled back and forth and the defender shot it one tank at a
			// time. Only the home-side reserve (near our base) holds here.
			CELL hc2 = Coord_Cell(u->Center_Coord());
			if (StratCellGridDist(Cell_X(hc2), Cell_Y(hc2), hx, hy) > 10) {
				// AIBoost 02.01 R4: a marcher away from base advances WITH
				// fire on the move (attack-move to the waypoint) instead of a
				// dumb MOVE. Units already under an attack-move order were
				// skipped above, so this only fires once per flag-clear cycle.
				if (Rule.AttackMoveCommandAllowed) {
					StratAttackMove(u, waypointTgt);
				} else if (u->Mission != MISSION_MOVE || u->NavCom != waypointTgt) {
					u->Assign_Destination(waypointTgt);
					u->Assign_Mission(MISSION_MOVE);
				}
				continue;
			}
			if (holdTgt != TARGET_NONE) {
				StratOrderHoldAtAssembly(u, plan, slotUsed, hx, hy);
			} else if (u->Mission != MISSION_GUARD_AREA) {
				u->Assign_Mission(MISSION_GUARD_AREA);
			}
		}
		static ULONG lastHoldLogMs = 0;
		ULONG nowMs = GetTickCount();
		if ((long)(nowMs - lastHoldLogMs) >= 30000L) {
			lastHoldLogMs = nowMs;
			StratLogInfo("TankRush: house=%d holding the wave - %d/%d tanks ready (%d engaged, %d reserve%s)",
				(int)house->ID, readyCount, waveMin, engagedCount, reserveCount,
				reserveHold ? ", reserve held - no lone feeds" : "");
		}
		if (plan.valid) {
			static ULONG lastPlanLogMs[HOUSE_COUNT] = {};
			int hid = house->ID;
			if (hid >= 0 && hid < (int)HOUSE_COUNT && (long)(nowMs - lastPlanLogMs[hid]) >= 30000L) {
				lastPlanLogMs[hid] = nowMs;
				StratLogInfo("TankRush: house=%d reserve assembly outside base at (%d,%d), %d parking slots (conyard at (%d,%d))",
					hid, plan.cx, plan.cy, plan.slotCount, hx, hy);
			}
		}
		if (across > 0) {
			static ULONG lastAcrossLogMs = 0;
			if ((long)(nowMs - lastAcrossLogMs) >= 30000L) {
				lastAcrossLogMs = nowMs;
				StratLogInfo("TankRush: bridgehead commit - %d across, pushing (wave %d/%d)",
					across, readyCount, waveMin);
			}
		}
		return;
	}

	static ULONG lastTgtLogMs = 0;
	ULONG nowMs = GetTickCount();
	if ((long)(nowMs - lastTgtLogMs) >= 30000L) {
		lastTgtLogMs = nowMs;
		StratLogInfo("TankRush: house=%d wave away - %d tanks ready, ground_target=%s%s%s",
			(int)house->ID, readyCount, d.ground_target.c_str(),
			(smallMap && truckTgt != TARGET_NONE) ? " [small-map: hunting ore trucks]" :
			(smallMap ? " [small-map: base attack via window]" : ""),
			Rule.AttackMoveCommandAllowed ? " [group attack-move]" : " [shared-destination move]");
	}

	// AIBoost 01.01 (user: "бот отправляет танки и они растягиваются сильно,
	// доходят по одному и их легко по одному расстреливать, надо держать их
	// группой"; round 2: "все равно до моей базы доезжали по одному"; round 4
	// 02.01: "надо их держать группой" - the wave STILL stretched out).
	//
	// ROOT CAUSE (found 02.01): MISSION_ATTACK is NOT attack-move in this
	// engine - it is "attack the NEAREST enemy", and every tank then picks its
	// OWN firing cell via Approach_Target (UnitClass::Approach_Target ->
	// DriveClass::Approach_Target), so the wave fans out into a stretched
	// chain and arrives / fights one tank at a time. Rounds 2-3 fixed the
	// shuttle and the reserve hold, but kept the fan-out order.
	//
	// SYNCHRONIZED GROUP CHARGE, round 4: the engine's REAL attack-move -
	// MISSION_MOVE to a COMMON destination cell + AttackMove=1 +
	// RememberedNavCom=dest, exactly what the MEGAMISSION player-input handler
	// builds (EVENT.CPP:753-793). The whole wave gets the SAME order toward the
	// SAME cell in the SAME tick: the tanks advance together, stop to shoot
	// whatever comes within THREAT_RANGE (TechnoClass::AI, TECHNO.CPP:2642-
	// 2758) and snap back to the shared destination when a target dies
	// (FootClass::Mission_Attack -> AttackMoveEnterMoveMode). No waiting under
	// the guns, no lone peels, no shuttle, no firing-cell fan-out. Tanks whose
	// target died fall through the engaged-skip and rejoin the group on the
	// fresh rushDest.
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (u->Team) continue; // only free tanks, keep AI Boost teams intact
		if (LLMStrategist_IsAmphibBoarder(u)) continue; // boarding / staged for an LST (amphib op) - leave it alone
		if (StratIsHarvGuard(house, u)) continue; // AIBoost 25.12: guards stay near our harvesters
		UnitType type = u->Class->Type;
		if (type == UNIT_HARVESTER || type == UNIT_MCV || type == UNIT_MINELAYER ||
			type == UNIT_MRJ || type == UNIT_MGG || type == UNIT_TRUCK) continue;
		if (!StratIsCombatVehicle(type) && type != UNIT_JEEP) continue;
		// AIBoost 01.01: an engaged tank keeps fighting - it is never dragged
		// off mid-duel (SPEC 2026-12-29 R3). A tank whose target died has an
		// illegal TarCom: it falls through and rejoins the group on rushDest.
		if (u->Mission == MISSION_ATTACK && Target_Legal(u->TarCom)) continue;
		// AIBoost 02.01 R4: already attack-moving to the common destination -
		// leave it alone (no per-tick churn; the targets it acquired en route
		// stay). A changed rushTgt means a changed rushDest and the order is
		// re-issued below.
		if (u->AttackMove && u->RememberedNavCom == rushDest) continue;

		if (Rule.AttackMoveCommandAllowed) {
			// One common destination for the whole wave: rush target's cell,
			// or the waypoint when there is no target yet (mass on the move).
			StratAttackMove(u, rushDest);
		} else {
			// Rule off: fall back to a plain shared-destination MOVE - still
			// no per-tank firing-cell fan-out.
			if (u->Mission != MISSION_MOVE || u->NavCom != rushDest) {
				u->ResetAttackMove(0);
				u->Assign_Destination(rushDest);
				u->Assign_Mission(MISSION_MOVE);
			}
		}
	}
}

//----------------------------------------------------------------------------
// AIBoost 25.12 (user): "он почему-то дропнул таню, хотя можно было по земле"
// - walk Tanya to the fight ON FOOT with the tank wave. Same orders as
// TANYA_GROUND but WITHOUT the directive/economy gate: used as the fallback
// whenever the Chinook drop is not justified (small land map - see
// StratTanyaDropJustified), so the existing Tanyas still join the push.
//----------------------------------------------------------------------------
static void StratOrderTanyaWalk(HouseClass* house, HouseClass* enemy, const StrategicDirective& d)
{
	BuildingClass* target = StratFindTargetBuilding(enemy, d.air_target_type);
	TARGET tgt = (target != NULL) ? target->As_Target() : TARGET_NONE;
	if (tgt == TARGET_NONE) return;

	for (int i = 0; i < Infantry.Count(); i++) {
		InfantryClass* inf = Infantry.Ptr(i);
		if (!StratObjectAlive(inf) || StratHouseOf(inf) != house) continue;
		if (inf->Class->Type != INFANTRY_TANYA) continue;
		StratOrderInfantryAttackTarget(inf, tgt, true);
	}
}

//----------------------------------------------------------------------------
// TANYA_GROUND orders (AIBoost 24.12 user): Tanya walks to the fight ON FOOT
// with the tank wave - no Chinook, no helipad, no tech centre. Gated by
// LLMStrategist_WantsTanyaGround (reliable economy + an existing tank force);
// until the gate opens the directive degrades gracefully to a plain tank rush
// (StratOrderTankRush runs for this code as well). Infantry already boarding
// a transport is left alone by StratOrderInfantryAttackTarget.
//----------------------------------------------------------------------------
static void StratOrderTanyaGround(HouseClass* house, HouseClass* enemy, const StrategicDirective& d)
{
	if (!LLMStrategist_WantsTanyaGround(house)) return;
	StratOrderTanyaWalk(house, enemy, d);
}

static void StratOrderHuntHarvesters(HouseClass* house, HouseClass* enemy)
{
	// AIBoost 31.12 (user): HUNT_HARVESTERS hunts only the trucks that
	// threaten our economy (contested ore / at our base); with none
	// qualifying the ground force holds instead of feeding itself into the
	// enemy base after safe trucks.
	UnitClass* harvester = StratFindHarvesterFarthestFromTurrets(enemy, house);
	if (harvester == NULL) return;
	TARGET ht = harvester->As_Target();

	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (StratIsHarvGuard(house, u)) continue; // AIBoost 25.12: guards stay near our harvesters
		UnitType type = u->Class->Type;
		if (!StratIsCombatVehicle(type) && type != UNIT_JEEP) continue;
		StratOrderUnitAttackTarget(u, ht, true);
	}
	for (int i = 0; i < Infantry.Count(); i++) {
		InfantryClass* inf = Infantry.Ptr(i);
		if (!StratObjectAlive(inf) || StratHouseOf(inf) != house) continue;
		if (!inf->Is_Weapon_Equipped()) continue;
		StratOrderInfantryAttackTarget(inf, ht, true);
	}
}

int LLMStrategist_StrikeWaveSize(HouseClass* house)
{
	(void)house;
	int base = Rule.AIStrikeWaveMin > 0 ? Rule.AIStrikeWaveMin : 6;
	// The old SAM/AA margin (+2 planes per enemy SAM site) pushed the required
	// wave to 10-12 planes. That stalled MiG production and airstrip expansion
	// for minutes and the AI never got a strike off. The wing is a fixed pack
	// (default 6) and pads are built to match that exact number.
	if (base > 18) base = 18;
	return base;
}

static inline bool StratPlaneCanJoinWave(AircraftClass* a)
{
	if (a == NULL || a->Ammo <= 0) return false;
	// Never interrupt landing/rearming: MISSION_ENTER is descent to a strip/pad
	// and MISSION_SLEEP is parked. Grounded planes with no ammo fail the Ammo check.
	if (a->Mission == MISSION_ENTER || a->Mission == MISSION_SLEEP) return false;
	return true;
}

//----------------------------------------------------------------------------
// AA-threat awareness for helicopter operations (AIBoost 27.12, user request:
// "I place AA below the base and wait for a left/right or rear approach -
// instead the AI flies straight in from the south edge of the map").
//
// The engine only lets bullets flagged IsAntiAircraft (BulletTypeClass,
// TYPE.H) hit an aircraft with Height > 0 (TechnoClass::Can_fire, TECHNO.CPP),
// so the threat set is exactly "every enemy object whose primary or secondary
// weapon fires an AA bullet": SAM sites, AA guns, rocket soldiers (RedEye +
// Dragon), Stingers, ... Vessel-class hulls carry no AA weapons in RA and are
// not scanned.
//----------------------------------------------------------------------------

// One enemy anti-air source: its cell plus its reach, squared in cell units
// (1 cell = 256 leptons, CELL_LEPTON_W). rangeCells is the same reach in
// whole cells (rounded up) - used to size the detour ring around a target.
struct StratAAThreat {
	int x, y;
	long rangeSq;
	int rangeCells;
};

#define STRAT_AA_THREAT_MAX 64

static int StratWeaponAARangeLeptons(WeaponTypeClass const* w)
{
	if (w == NULL || w->Bullet == NULL) return 0;
	return (w->Bullet->IsAntiAircraft) ? (int)w->Range : 0;
}

// Longest AA reach of a techno object across both weapon slots (leptons;
// 0 = it cannot shoot aircraft at all).
static int StratObjectAARangeLeptons(TechnoClass* t)
{
	if (t == NULL) return 0;
	TechnoTypeClass* tt = t->Techno_Type_Class();
	if (tt == NULL) return 0;
	int r = StratWeaponAARangeLeptons(tt->PrimaryWeapon);
	int s = StratWeaponAARangeLeptons(tt->SecondaryWeapon);
	return (s > r) ? s : r;
}

// Collect every anti-air source hostile to `self` (any house that is neither
// self nor an ally), map-wide, capped at maxOut. Weapon reach is rounded UP
// to whole cells so the scored danger zone is slightly generous - better a
// heli standing off one cell too far than one clipping a SAM's max range.
static int StratGatherAAThreats(HouseClass* self, StratAAThreat* out, int maxOut)
{
	int n = 0;

	for (int i = 0; i < Buildings.Count(); i++) {
		BuildingClass* b = Buildings.Ptr(i);
		if (!StratObjectAlive(b)) continue;
		HouseClass* bh = StratHouseOf(b);
		if (bh == NULL || bh == self || self->Is_Ally(bh)) continue;
		int rng = StratObjectAARangeLeptons(b);
		if (rng <= 0 || n >= maxOut) continue;
		CELL bc = Coord_Cell(b->Center_Coord());
		int rc = (rng + 255) >> 8;
		out[n].x = Cell_X(bc);
		out[n].y = Cell_Y(bc);
		out[n].rangeSq = (long)rc * rc;
		out[n].rangeCells = rc;
		n++;
	}
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u)) continue;
		HouseClass* uh = StratHouseOf(u);
		if (uh == NULL || uh == self || self->Is_Ally(uh)) continue;
		int rng = StratObjectAARangeLeptons(u);
		if (rng <= 0 || n >= maxOut) continue;
		CELL uc = Coord_Cell(u->Center_Coord());
		int rc = (rng + 255) >> 8;
		out[n].x = Cell_X(uc);
		out[n].y = Cell_Y(uc);
		out[n].rangeSq = (long)rc * rc;
		out[n].rangeCells = rc;
		n++;
	}
	for (int i = 0; i < Infantry.Count(); i++) {
		InfantryClass* inf = Infantry.Ptr(i);
		if (!StratObjectAlive(inf)) continue;
		HouseClass* ih = StratHouseOf(inf);
		if (ih == NULL || ih == self || self->Is_Ally(ih)) continue;
		int rng = StratObjectAARangeLeptons(inf);
		if (rng <= 0 || n >= maxOut) continue;
		CELL ic = Coord_Cell(inf->Center_Coord());
		int rc = (rng + 255) >> 8;
		out[n].x = Cell_X(ic);
		out[n].y = Cell_Y(ic);
		out[n].rangeSq = (long)rc * rc;
		out[n].rangeCells = rc;
		n++;
	}
	return n;
}

// Squared clearance (cell units) of a cell from the worst AA circle:
// min over threats of (distance^2 - rangeSq). >= 0 means the cell sits
// outside every enemy AA reach.
static long StratCellClearanceSq(int cx, int cy, StratAAThreat const* threats, int nThreats)
{
	long worst = 0x7fffffffL;
	for (int t = 0; t < nThreats; t++) {
		int dx = cx - threats[t].x;
		int dy = cy - threats[t].y;
		long dSq = (long)dx * dx + (long)dy * dy - threats[t].rangeSq;
		if (dSq < worst) worst = dSq;
	}
	return worst;
}

// Same clearance for the straight corridor from (ax,ay) to (bx,by). Aircraft
// flight is a straight line (Process_Fly_To has no waypoint routing), so the
// corridor a helicopter flies is as much a threat exposure as the spot it
// parks at. Sampled once per cell along the segment - coarse but integer-only
// and stable across order cycles.
static long StratCorridorClearanceSq(int ax, int ay, int bx, int by,
                                     StratAAThreat const* threats, int nThreats)
{
	int dx = bx - ax; if (dx < 0) dx = -dx;
	int dy = by - ay; if (dy < 0) dy = -dy;
	int steps = (dx > dy) ? dx : dy;
	if (steps < 1) steps = 1;
	long worst = 0x7fffffffL;
	for (int i = 0; i <= steps; i++) {
		int px = ax + ((bx - ax) * i) / steps;
		int py = ay + ((by - ay) * i) / steps;
		long c = StratCellClearanceSq(px, py, threats, nThreats);
		if (c < worst) worst = c;
	}
	return worst;
}

//----------------------------------------------------------------------------
// AA-aware strike routing for fixed-wing waves (AIBoost 27.12, user:
// "Для мигов тоже надо обход пво"). Fixed-wing flight has no waypoint
// routing - Mission_Hunt flies the straight airbase->target line - so the
// detour is made at ORDER time instead:
//   1. StratFindSafestTargetBuilding picks, among enemy structures of the
//      same doctrine priority, the one whose straight corridor from the
//      house airbase stays clear of every enemy AA circle (the "other
//      side" of the base).
//   2. StratStrikeCorridorGate holds a MIG wave launch while that corridor
//      crosses an AA circle, forcing it after AIR_STRIKE_AA_HOLD_MS so the
//      air wing can never stall. Helicopter waves (Longbow/Hind) are NOT
//      gated: they already route around AA via LLMStrategist_GoodFireLocation.
//----------------------------------------------------------------------------
#define AIR_STRIKE_AA_HOLD_MS 90000   // force a held MIG launch after 90 s

// Cell of the house's airbase (MiG/Yak strip or heli pad - AIRCRAFT.CPP:4160
// docks fixed-wing on STRUCT_AIRSTRIP, helis on STRUCT_HELIPAD). Returns 0
// when the house has none; callers then fail open to stock behaviour.
static CELL StratFindAirbaseCell(HouseClass* house)
{
	if (house == NULL) return 0;
	for (int i = 0; i < Buildings.Count(); i++) {
		BuildingClass* b = Buildings.Ptr(i);
		if (!StratObjectAlive(b) || StratHouseOf(b) != house) continue;
		StructType t = b->Class->Type;
		if (t == STRUCT_AIRSTRIP || t == STRUCT_HELIPAD) {
			return Coord_Cell(b->Center_Coord());
		}
	}
	return 0;
}

// Doctrine priority of an enemy structure for an air_target_type, mirroring
// StratFindTargetBuilding's fall-through chain (lower = preferred). Within
// one priority the safest-corridor instance wins; across priorities the
// chain order is kept exactly as the stock pick would order it.
static int StratAirTargetRank(StructType t, const std::string& airTargetType)
{
	if (airTargetType == "SILOS_REF") {
		if (t == STRUCT_REFINERY) return 0;
		if (t == STRUCT_STORAGE)  return 1;
		if (t == STRUCT_MSLO)     return 2;
	} else if (airTargetType == "POWER") {
		if (t == STRUCT_POWER)          return 0;
		if (t == STRUCT_ADVANCED_POWER) return 1;
	} else if (airTargetType == "CONYARD") {
		if (t == STRUCT_CONST) return 0;
	}
	// StratFindTargetBuilding's trailing fallback chain (any air_target_type).
	if (t == STRUCT_CONST) return 50;
	if (t == STRUCT_WEAP)  return 51;
	return 52;   // any building (StratFindAnyBuilding)
}

// Among all enemy structures matching the doctrine chain, the one whose
// straight corridor from (sx,sy) stays farthest clear of enemy AA. Returns
// NULL when the house owns no structure of that chain (caller falls back).
static BuildingClass* StratFindSafestTargetBuilding(HouseClass* owner,
	const std::string& airTargetType, int sx, int sy,
	StratAAThreat const* threats, int nThreats)
{
	BuildingClass* best = NULL;
	int bestRank = 99;
	long bestClear = -0x7fffffffL;
	for (int i = 0; i < Buildings.Count(); i++) {
		BuildingClass* b = Buildings.Ptr(i);
		if (!StratObjectAlive(b) || StratHouseOf(b) != owner) continue;
		int rank = StratAirTargetRank(b->Class->Type, airTargetType);
		if (rank > bestRank) continue;              // worse doctrine group
		CELL bc = Coord_Cell(b->Center_Coord());
		long clear = StratCorridorClearanceSq(sx, sy, Cell_X(bc), Cell_Y(bc), threats, nThreats);
		if (rank < bestRank || clear > bestClear) {
			bestRank = rank;
			bestClear = clear;
			best = b;
		}
	}
	return best;
}

// AA-aware launch gate (see banner above). Returns true when the wave may
// be ordered now; false means HOLD (self-logging, 10 s throttle). Only MIG
// waves are gated - heli waves already dodge AA at the firing-spot level.
static bool StratStrikeCorridorGate(AircraftType waveType, int hid, CELL baseCell,
	StratAAThreat const* threats, int nThreats, TARGET tgt, DWORD nowMs)
{
	if (waveType != AIRCRAFT_MIG) return true;        // helis: fire-spot hook handles it
	if (baseCell == 0 || nThreats == 0) return true;  // nothing to avoid -> stock
	CELL tcell = Coord_Cell(::As_Coord(tgt));
	long corridor = StratCorridorClearanceSq(Cell_X(baseCell), Cell_Y(baseCell),
		Cell_X(tcell), Cell_Y(tcell), threats, nThreats);
	if (corridor >= 0) {
		g_AirStrikeHoldSinceMs[hid] = 0;
		return true;
	}
	if (g_AirStrikeHoldSinceMs[hid] == 0) g_AirStrikeHoldSinceMs[hid] = nowMs;
	DWORD heldMs = (DWORD)(nowMs - g_AirStrikeHoldSinceMs[hid]);
	bool force = (heldMs >= AIR_STRIKE_AA_HOLD_MS);
	if ((DWORD)(nowMs - g_AirStrikeHoldLogMs[hid]) >= 10000u) {
		g_AirStrikeHoldLogMs[hid] = nowMs;
		if (force) {
			StratLogInfo("AirStrike house=%d: FORCING MIG wave through hot corridor (clearance=%ld, threats=%d, held=%lds)",
				hid, corridor, nThreats, (long)(heldMs / 1000));
		} else {
			StratLogInfo("AirStrike house=%d: HOLDING MIG wave - corridor base->target=%d crosses enemy AA (clearance=%ld, threats=%d, held=%lds)",
				hid, (int)tgt, corridor, nThreats, (long)(heldMs / 1000));
		}
	}
	if (force) g_AirStrikeHoldSinceMs[hid] = 0;   // forced through; timer restarts if hot again
	return force;
}

//----------------------------------------------------------------------------
// MIG detour execution (AIBoost 27.12). The helpers below turn the "hot
// corridor" hold into an actual bypass flight: pick a staging cell on a flank
// of the target, fly the wave there on MISSION_MOVE, and flip each plane to
// MISSION_ATTACK near the cell so the target is hit from the least defended
// side. See StratLaunchWave for the decision logic.
//----------------------------------------------------------------------------
static void StratOrderWavePlanes(HouseClass* house, AircraftType waveType, TARGET tgt);

#define STRAT_STAGE_SWITCH_LEPTONS 0x0A00   // 10 cells: flip to the attack run here
#define STRAT_STAGE_TIMEOUT_MS     120000   // safety net: force the run after 2 min

// Pick the best detour cell around the target: 16 evenly spaced headings at
// radius D = (worst enemy AA reach + 3 cells, min 6), scored by the worst
// corridor clearance of the two legs (base->S and S->target). *outScore may
// be negative (best available detour still hot) - the caller decides.
// Returns false when no candidate fits on the map at all.
static bool StratFindStageCell(CELL base, CELL target,
	StratAAThreat const* threats, int nThreats, CELL* out, long* outScore)
{
	int maxR = 0;
	for (int t = 0; t < nThreats; t++) {
		if (threats[t].rangeCells > maxR) maxR = threats[t].rangeCells;
	}
	int D = maxR + 3;
	if (D < 6) D = 6;                 // never hug the target itself

	// cos/sin of 16 evenly spaced headings, scaled by 1000 (integer only).
	static const int kCos[16] = { 1000,  924,  707,  383,     0, -383, -707, -924,
	                             -1000, -924, -707, -383,     0,  383,  707,  924 };
	static const int kSin[16] = {    0,  383,  707,  924,  1000,  924,  707,  383,
	                                 0, -383, -707, -924, -1000, -924, -707, -383 };

	int bx = Cell_X(base);   int by = Cell_Y(base);
	int tx = Cell_X(target); int ty = Cell_Y(target);
	bool found = false;
	long best = -0x7fffffffL;
	CELL bestCell = 0;
	for (int k = 0; k < 16; k++) {
		int sx = tx + (D * kCos[k]) / 1000;
		int sy = ty + (D * kSin[k]) / 1000;
		if (!StratCellInBounds(sx, sy)) continue;
		CELL s = XY_Cell(sx, sy);
		long c1 = StratCorridorClearanceSq(bx, by, sx, sy, threats, nThreats);
		long c2 = StratCorridorClearanceSq(sx, sy, tx, ty, threats, nThreats);
		long score = (c1 < c2) ? c1 : c2;
		if (!found || score > best) {
			found = true;
			best = score;
			bestCell = s;
		}
	}
	*out = bestCell;
	*outScore = best;
	return found;
}

// Order the wave's planes onto detour leg 1: fly to the staging cell.
// MISSION_MOVE means "take off, fly, and land on arrival" - but the planes
// are flipped to MISSION_ATTACK near the cell by StratStageSwitchTick, so
// they never sit down in enemy airspace. Planes already on leg 1 or already
// flipped onto the attack run are left alone; freshly-ready ones join the
// formation.
static void StratOrderStagePlanes(HouseClass* house, AircraftType waveType,
	CELL stageCell, TARGET waveTarget)
{
	TARGET st = ::As_Target(stageCell);
	for (int i = 0; i < Aircraft.Count(); i++) {
		AircraftClass* a = Aircraft.Ptr(i);
		if (!StratObjectAlive(a) || StratHouseOf(a) != house) continue;
		if (a->Class->Type != waveType) continue;
		if (!StratPlaneCanJoinWave(a)) continue;
		if (a->Mission == MISSION_MOVE && a->NavCom == st) continue;
		if (a->Mission == MISSION_ATTACK && a->TarCom == waveTarget) continue;
		if (a->Team) a->Team->Remove(a);
		a->Assign_Target(TARGET_NONE);
		a->Assign_Destination(st);
		a->Assign_Mission(MISSION_MOVE);
	}
}

// Send staged planes home: their detour target died or changed while they
// were on leg 1. Without this they would sit down next to the old target in
// enemy airspace.
static void StratRecallStagedPlanes(HouseClass* house, StratAirWaveState const& wave)
{
	if (wave.phase != STRAT_WAVE_STAGING || wave.type == AIRCRAFT_NONE) return;
	CELL base = StratFindAirbaseCell(house);
	if (base == 0) return;
	TARGET st = ::As_Target(wave.stageCell);
	TARGET bt = ::As_Target(base);
	for (int i = 0; i < Aircraft.Count(); i++) {
		AircraftClass* a = Aircraft.Ptr(i);
		if (!StratObjectAlive(a) || StratHouseOf(a) != house) continue;
		if (a->Class->Type != wave.type) continue;
		if (a->Mission != MISSION_MOVE || a->NavCom != st) continue;
		if (a->Team) a->Team->Remove(a);
		a->Assign_Target(TARGET_NONE);
		a->Assign_Destination(bt);
		a->Assign_Mission(MISSION_MOVE);
	}
}

// Per-frame hook (LLMStrategist_HouseTick): flip staged planes to the attack
// run once they are close to the staging cell - the bend is complete and the
// straight run from here approaches the target from the least defended side.
// The 10-cell radius is well above the ~7 cells a plane covers per 90-frame
// order cycle, so a plane can never sneak past the staging cell and sit down
// in enemy airspace between two order passes. STRAT_STAGE_TIMEOUT_MS is the
// safety net for a plane that somehow never gets close.
static void StratStageSwitchTick(HouseClass* house)
{
	if (house == NULL || house->IsHuman) return;
	int id = house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return;
	StratAirWaveState& wave = g_AirWave[id];
	if (!wave.active || wave.phase != STRAT_WAVE_STAGING) return;
	if (wave.type == AIRCRAFT_NONE || wave.target == TARGET_NONE) return;

	DWORD now = GetTickCount();
	bool timeout = ((DWORD)(now - wave.launchMs) >= STRAT_STAGE_TIMEOUT_MS);
	TARGET st = ::As_Target(wave.stageCell);
	int remaining = 0;
	for (int i = 0; i < Aircraft.Count(); i++) {
		AircraftClass* a = Aircraft.Ptr(i);
		if (!StratObjectAlive(a) || StratHouseOf(a) != house) continue;
		if (a->Class->Type != wave.type) continue;
		if (a->Mission != MISSION_MOVE || a->NavCom != st) continue;
		remaining++;
		if (!timeout && a->Distance(st) > STRAT_STAGE_SWITCH_LEPTONS) continue;
		if (a->Team) a->Team->Remove(a);
		a->Assign_Target(wave.target);
		a->Assign_Mission(MISSION_ATTACK);
		remaining--;
	}
	if (remaining == 0) {
		// Every plane is on the attack run (or gone) - the detour leg is over.
		wave.phase = STRAT_WAVE_DIRECT;
		wave.stageCell = 0;
	}
}

// Fresh-wave launch decision for MIG strikes (see STRAT_WAVE_STAGING comment
// at the struct). Direct corridor clear -> straight attack run (stock);
// corridor hot but a clean detour exists -> two-leg bypass; nothing clean ->
// hold, and after AIR_STRIKE_AA_HOLD_MS force the least-bad route so the air
// wing never stalls. Non-MIG waves (Longbow/Hind helis) always launch
// straight: LLMStrategist_GoodFireLocation already routes them around AA.
// Returns true when the wave was ordered; false means HELD (planes parked).
static bool StratLaunchWave(HouseClass* house, int hid, AircraftType waveType, TARGET tgt,
	CELL baseCell, StratAAThreat const* threats, int nThreats, DWORD nowMs)
{
	if (waveType != AIRCRAFT_MIG || baseCell == 0 || nThreats == 0) {
		StratOrderWavePlanes(house, waveType, tgt);
		return true;
	}

	CELL tcell = Coord_Cell(::As_Coord(tgt));
	long direct = StratCorridorClearanceSq(Cell_X(baseCell), Cell_Y(baseCell),
		Cell_X(tcell), Cell_Y(tcell), threats, nThreats);
	if (direct >= 0) {
		g_AirStrikeHoldSinceMs[hid] = 0;
		StratOrderWavePlanes(house, waveType, tgt);
		return true;
	}

	// Corridor is hot: look for a clean detour cell around the target.
	CELL stage = 0;
	long stageScore = -0x7fffffffL;
	StratFindStageCell(baseCell, tcell, threats, nThreats, &stage, &stageScore);

	bool force = false;
	if (stage == 0 || stageScore < 0) {
		if (g_AirStrikeHoldSinceMs[hid] == 0) g_AirStrikeHoldSinceMs[hid] = nowMs;
		DWORD heldMs = (DWORD)(nowMs - g_AirStrikeHoldSinceMs[hid]);
		if (heldMs < AIR_STRIKE_AA_HOLD_MS) {
			if ((DWORD)(nowMs - g_AirStrikeHoldLogMs[hid]) >= 10000u) {
				g_AirStrikeHoldLogMs[hid] = nowMs;
				StratLogInfo("AirStrike house=%d: HOLDING MIG wave - corridor base->target=%d crosses enemy AA and no clean detour (clearance=%ld, threats=%d, held=%lds)",
					hid, (int)tgt, direct, nThreats, (long)(heldMs / 1000));
			}
			return false;
		}
		force = true;   // held long enough - take the least-bad route
	}

	StratAirWaveState& wave = g_AirWave[hid];
	if (stage != 0) {
		StratOrderStagePlanes(house, waveType, stage, tgt);
		wave.phase = STRAT_WAVE_STAGING;
		wave.stageCell = stage;
		wave.launchMs = nowMs;
		StratLogInfo("AirStrike house=%d: %sMIG wave detour via cell (%d,%d) -> target=%d (direct clearance=%ld, detour clearance=%ld%s)",
			hid, force ? "FORCING " : "", Cell_X(stage), Cell_Y(stage), (int)tgt,
			direct, stageScore, force ? ", forced after hold" : "");
	} else {
		StratOrderWavePlanes(house, waveType, tgt);
		StratLogInfo("AirStrike house=%d: FORCING MIG wave direct through hot corridor -> target=%d (clearance=%ld, threats=%d)",
			hid, (int)tgt, direct, nThreats);
	}
	g_AirStrikeHoldSinceMs[hid] = 0;
	return true;
}

static void StratOrderWavePlanes(HouseClass* house, AircraftType waveType, TARGET tgt)
{
	for (int i = 0; i < Aircraft.Count(); i++) {
		AircraftClass* a = Aircraft.Ptr(i);
		if (!StratObjectAlive(a) || StratHouseOf(a) != house) continue;
		if (a->Class->Type != waveType) continue; // only the chosen type flies the sortie
		if (!StratPlaneCanJoinWave(a)) continue;
		if (a->Team) a->Team->Remove(a);
		if (a->Mission == MISSION_ATTACK && a->TarCom == tgt) continue;
		a->Assign_Target(tgt);
		a->Assign_Mission(MISSION_ATTACK);
	}
}

static void StratOrderAirStrike(HouseClass* house, HouseClass* enemy, const StrategicDirective& d)
{
	if (house == NULL || enemy == NULL) return;
	int hid = house->ID;
	if (hid < 0 || hid >= (int)HOUSE_COUNT) return;

	// AIBoost 27.12: AA-threat census for this sortie, shared by the
	// safest-target pick below and the MIG launch/detour decision
	// (StratLaunchWave / StratStrikeCorridorGate).
	CELL baseCell = StratFindAirbaseCell(house);
	StratAAThreat threats[STRAT_AA_THREAT_MAX];
	int nThreats = StratGatherAAThreats(house, threats, STRAT_AA_THREAT_MAX);

	// Resolve ONE live target for the whole sortie. Without a live target no
	// orders are issued (never send planes at TARGET_NONE).
	BuildingClass* tb = NULL;
	UnitClass* tu = NULL;
	if (d.air_target_type == "HARVESTERS") {
		tu = StratFindAnyHarvester(enemy, NULL, NULL, NULL);
		if (tu == NULL) tb = StratFindTargetBuilding(enemy, "CONYARD");
	} else {
		tb = StratFindTargetBuilding(enemy, d.air_target_type);
	}
	// AIBoost 27.12: among enemy structures of the same doctrine priority,
	// strike the one whose straight airbase->target corridor stays clear of
	// every AA circle - fixed-wing flight cannot detour mid-air, so the
	// "other side" of the base is chosen at target-pick time.
	if (tb != NULL && nThreats > 0 && baseCell != 0) {
		BuildingClass* sb = StratFindSafestTargetBuilding(enemy, d.air_target_type,
			Cell_X(baseCell), Cell_Y(baseCell), threats, nThreats);
		if (sb != NULL) tb = sb;
	}
	TARGET tgt = (tb != NULL) ? tb->As_Target() : ((tu != NULL) ? tu->As_Target() : TARGET_NONE);
	if (tgt == TARGET_NONE || !Target_Legal(tgt)) {
		StratRecallStagedPlanes(house, g_AirWave[hid]);   // leg-1 planes fly home
		g_AirWave[hid].active = false;
		g_AirWave[hid].type = AIRCRAFT_NONE;
		g_AirWave[hid].target = TARGET_NONE;
		g_AirWave[hid].phase = STRAT_WAVE_DIRECT;
		g_AirWave[hid].stageCell = 0;
		return;
	}

	static DWORD last_wave_log = 0;
	DWORD nowMs = GetTickCount();
	bool logWave = ((DWORD)(nowMs - last_wave_log) >= 15000u);
	StratAirWaveState& wave = g_AirWave[hid];

	// Stale detour: the wave's target died (or a different one was resolved)
	// while planes were on leg 1 - fly them home instead of letting them sit
	// down in enemy airspace, then fall through to the fresh-wave decision.
	if (wave.active && wave.phase == STRAT_WAVE_STAGING && wave.target != tgt) {
		StratRecallStagedPlanes(house, wave);
		wave.active = false;
		wave.type = AIRCRAFT_NONE;
		wave.target = TARGET_NONE;
		wave.phase = STRAT_WAVE_DIRECT;
		wave.stageCell = 0;
	}

	// Active wave on this same target: keep ordering ALL armed planes of the wave
	// type onto it together. Do NOT re-gate on a ready count - a plane that just
	// fired (Ammo 0) must not cause the rest of the pack to be abandoned.
	if (wave.active && wave.type != AIRCRAFT_NONE && wave.target == tgt) {
		int aliveCount = 0;
		int readyCount = 0;
		for (int i = 0; i < Aircraft.Count(); i++) {
			AircraftClass* a = Aircraft.Ptr(i);
			if (!StratObjectAlive(a) || StratHouseOf(a) != house) continue;
			if (a->Class->Type != wave.type) continue;
			aliveCount++;
			if (StratPlaneCanJoinWave(a)) readyCount++;
		}
		if (aliveCount == 0 || readyCount == 0) {
			// Target still alive but the pack is dead or completely out of ammo.
			StratRecallStagedPlanes(house, wave);   // ammo-less planes: don't loiter
			wave.active = false;
			wave.type = AIRCRAFT_NONE;
			wave.target = TARGET_NONE;
		} else if (wave.phase == STRAT_WAVE_STAGING) {
			// Mid-detour: planes are flying leg 1 (MISSION_MOVE to stageCell).
			// Re-issuing plain attack orders here would pull them off the
			// bypass, so instead re-pull any freshly-ready joiners onto leg 1
			// (idempotent: planes already staging or already on the attack run
			// are skipped) and let StratStageSwitchTick fly the bend.
			StratOrderStagePlanes(house, wave.type, wave.stageCell, tgt);
			return;
		} else {
			// Hot corridor: in-flight planes keep flying (no recall), but
			// freshly-ready ones are NOT ordered onto a sortie over enemy AA.
			if (!StratStrikeCorridorGate(wave.type, hid, baseCell, threats, nThreats, tgt, nowMs)) {
				return;
			}
			StratOrderWavePlanes(house, wave.type, tgt);
			if (logWave) {
				last_wave_log = nowMs;
				StratLogInfo("AirStrike wave house=%d: %s %d/%d armed -> target=%d",
					(int)house->ID,
					wave.type == AIRCRAFT_MIG ? "MIG" : (wave.type == AIRCRAFT_LONGBOW ? "LONGBOW" : "HIND"),
					readyCount, aliveCount, (int)tgt);
			}
			return;
		}
	}

	// Homogeneous-wave doctrine: human players don't send mixed air wings
	// (3 MiG + 3 Longbow), so neither does this AI. A fresh strike launches when
	// ONE combat type has at least StrikeWaveSize() armed planes (default 6).
	int required = LLMStrategist_StrikeWaveSize(house);
	int migReady = 0, lbReady = 0, hindReady = 0;
	for (int i = 0; i < Aircraft.Count(); i++) {
		AircraftClass* a = Aircraft.Ptr(i);
		if (!StratObjectAlive(a) || StratHouseOf(a) != house) continue;
		if (!StratPlaneCanJoinWave(a)) continue;
		switch (a->Class->Type) {
			case AIRCRAFT_MIG: migReady++; break;
			case AIRCRAFT_LONGBOW: lbReady++; break;
			case AIRCRAFT_HIND: hindReady++; break;
			default: break; // transports, Yak and other types never join a wave
		}
	}
	AircraftType waveType = AIRCRAFT_NONE;
	int bestCount = 0;
	if (migReady >= required) { waveType = AIRCRAFT_MIG; bestCount = migReady; }
	if (lbReady > bestCount && lbReady >= required) { waveType = AIRCRAFT_LONGBOW; bestCount = lbReady; }
	if (hindReady > bestCount && hindReady >= required) { waveType = AIRCRAFT_HIND; bestCount = hindReady; }

	if (waveType == AIRCRAFT_NONE) {
		if (logWave) {
			last_wave_log = nowMs;
			StratLogInfo("AirStrike hold house=%d: no homogeneous wave ready (mig=%d longbow=%d hind=%d, need %d)",
				(int)house->ID, migReady, lbReady, hindReady, required);
		}
		return;
	}

	// AIBoost 27.12: launch decision with AA detour (StratLaunchWave):
	// direct corridor clear -> straight attack run; hot corridor with a
	// clean detour cell -> two-leg bypass (base -> flank stage cell ->
	// target); nothing clean -> hold (self-logging), forced through after
	// AIR_STRIKE_AA_HOLD_MS so the air wing never stalls.
	if (!StratLaunchWave(house, hid, waveType, tgt, baseCell, threats, nThreats, nowMs)) {
		return;   // HELD: the wave stays parked on the airbase
	}

	wave.active = true;
	wave.type = waveType;
	wave.target = tgt;
	if (logWave) {
		last_wave_log = nowMs;
		StratLogInfo("AirStrike launch house=%d: %s wave of %d -> target=%d",
			(int)house->ID,
			waveType == AIRCRAFT_MIG ? "MIG" : (waveType == AIRCRAFT_LONGBOW ? "LONGBOW" : "HIND"),
			bestCount, (int)tgt);
	}
}

static bool StratIsPassengerInfantry(InfantryClass* inf)
{
	if (inf == NULL) return false;
	InfantryType t = inf->Class->Type;
	return (t == INFANTRY_TANYA || t == INFANTRY_RENOVATOR || t == INFANTRY_SPY || t == INFANTRY_THIEF);
}

// True while the infantry is actively fighting a target (attack / sabotage).
// Such a Tanya is left on the ground by the Chinook recall unless the transport
// has been idle for a long time (Tanya is dual-role: ground fighter AND drop
// payload). MISSION_ATTACK keeps its target in TarCom, MISSION_SABOTAGE in
// NavCom - the same fields the dropped-Tanya handling in StratOrderTanyaDrop
// reads.
static bool StratInfantryEngaged(InfantryClass* inf)
{
	if (inf == NULL) return false;
	if (inf->Mission == MISSION_ATTACK && inf->TarCom != TARGET_NONE) return true;
	if (inf->Mission == MISSION_SABOTAGE && inf->NavCom != TARGET_NONE) return true;
	return false;
}

// AIBoost 26.12 (SPEC 2026-12-26-water-transport-landing): generalized from
// InfantryClass* to FootClass* so the SAME order sequence boards infantry (Tanya
// -> Chinook) AND combat vehicles (tank -> LST). InfantryClass and UnitClass both
// derive from FootClass, so the existing Chinook callers keep compiling unchanged
// and the infantry path stays byte-for-byte 1:1.
static void StratOrderLoadPassenger(FootClass* pax, TechnoClass* transport)
{
	if (pax == NULL || transport == NULL) return;
	TARGET tt = transport->As_Target();
	if (pax->Team) pax->Team->Remove(pax);
	if (pax->Mission == MISSION_ENTER && pax->ArchiveTarget == tt) return;

	// Exact replica of the human "enter transport" order: EVENT.CPP's MegaMission
	// handler does Assign_Mission(MISSION_ENTER) FIRST, then Assign_Target, then
	// Assign_Destination(transport). With the mission already ENTER, the passenger's
	// Assign_Destination (InfantryClass for Tanya, UnitClass for a tank - UNIT.CPP:
	// 5358-5417) runs the RADIO_HELLO / RADIO_DOCKING handshake and deliberately
	// returns WITHOUT setting NavCom ("keep retransmitted navcom from radio-move-
	// here"), so the transport's RADIO_NEED_TO_MOVE poll gets RADIO_ROGER and the
	// staging-cell -> tether -> board sequence can run from any distance.
	//
	// The previous version set NavCom = transport directly (Assign_Destination
	// before Assign_Mission): the passenger then answers RADIO_NEGATIVE to every
	// RADIO_NEED_TO_MOVE ("already moving"), the transport never issues a staging
	// cell, and Tanya just stood next to the Chinook on the helipad forever
	// (24.12 game: "Chinook sits on the helipad, Tanya won't board").
	// AIBoost 30.12.2026 (round 10): a candidate that is WALKING under
	// another order (legal NavCom from a ground-directive MOVE / a repair
	// trip) would only QUEUE the ENTER - Commence promotes the queue once the
	// unit STOPS (UNIT.CPP:441 / 583), so a tank that never stops never boards
	// (23:38 reload-freeze candidate: orders flowed, entering stayed 0). Clear
	// the foreign NavCom so the unit halts and the queued ENTER promotes on the
	// next tick. This cannot disrupt THIS op's own pipeline: staged walkers
	// (MOVE with NavCom within 1 of a wave craft) are excluded from the
	// candidate filter (StratAmphibIsBoardCandidate), and a passenger already
	// in contact with its transport is skipped by the guard below.
	if (Target_Legal(pax->NavCom) && !pax->In_Radio_Contact()) {
		pax->Assign_Destination(TARGET_NONE);
	}
	pax->Assign_Mission(MISSION_ENTER);
	pax->Assign_Target(TARGET_NONE);
	pax->ArchiveTarget = tt;		// Mission_Enter fallback if radio contact drops
	pax->Assign_Destination(tt);
	// If the handshake could not establish contact (transport airborne / busy /
	// not yet at shore), Assign_Destination fell through to FootClass::Assign_
	// Destination and set NavCom = transport - the same RADIO_NEGATIVE dead end.
	// Force NavCom back to "no instructions": Mission_Enter keeps polling
	// RADIO_DOCKING through ArchiveTarget and the sequence starts the moment the
	// transport is ready.
	if (!pax->In_Radio_Contact() && pax->NavCom == tt) {
		pax->Assign_Destination(TARGET_NONE);
	}
}

//----------------------------------------------------------------------------
// AIBoost 26.12 - amphibious landing op helpers (island maps, SPEC
// 2026-12-26-water-transport-landing). The LST boards / unloads across the
// cells ADJACENT to it, so every mooring and discharge spot must be a water
// cell touching land a tank can stand on. The tests below approximate the
// engine's own checks (VesselClass::Desired_Load_Dir -> passenger
// Can_Enter_Cell, VESSEL.CPP:1718) without needing a passenger object.
//----------------------------------------------------------------------------

// True when a combat vehicle could stand on cell (x,y): passable land (not
// water / river / rock / wall) and no building footprint on it.
static bool StratAmphibCellTankStandable(int x, int y)
{
	if (!StratCellInBounds(x, y)) return false;
	CellClass& c = Map[XY_Cell(x, y)];
	LandType land = c.Land_Type();
	if (land == LAND_WATER || land == LAND_RIVER || land == LAND_ROCK ||
		land == LAND_WALL || land == LAND_NONE) return false;
	if (c.Flag.Occupy.Building) return false;
	return true;
}

// True when cell c is occupied by something that is NOT one of the wave's own
// LSTs (28.12.2026, user: "еще корабли иногда мешают"): a friendly or enemy
// vessel parked on a mooring cell makes the slot unreachable (the engine's
// path fails when the destination cell is occupied -> NavCom cleared ->
// GUARD), so pool / landing cell picks skip such cells. A wave LST standing
// on a pool cell is fine - the spread rule handles sister spacing.
static bool StratAmphibCellBlockedByOther(CELL c, VesselClass* const* wave, int waveN)
{
	if (!StratCellInBounds(Cell_X(c), Cell_Y(c))) return true;
	TechnoClass* t = Map[c].Cell_Techno();
	if (t == NULL) return false;
	for (int w = 0; w < waveN; w++) {
		if (wave[w] != NULL && (TechnoClass*)wave[w] == t) return false;
	}
	return true;
}

// Nearest water cell within maxRadius of (cx,cy) that touches at least one
// tank-standable land cell. The LST parks ON the water cell and boards /
// discharges across the adjacent land. Ring-iterates outward so the closest
// shore wins. Returns 0 when nothing suitable is in range.
// AIBoost 30.12 (SPEC 2026-12-29 R4): a landing water cell is only valid when
// the land it serves is NOT our own shore. The 28.12 river game flood-filled
// the water network, found nothing across the LAND_RIVER strip and "landed"
// the whole wave on the south bank - our own doorstep (every landing cell of
// that log sat on the HOME side). Rule (side map R1): reject the cell when any
// tank-standable neighbour is HOME-side; accept when at least one standable
// neighbour is FAR/UNKNOWN. Gate OFF (side map not built yet) -> accept, the
// old behaviour stays byte-identical.
static bool StratAmphibLandingCellOnFarSide(HouseClass* house, int x, int y)
{
	if (!StratSideMapReady(house)) return true;
	static const int dx8[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int dy8[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	bool anyStand = false;
	for (int k = 0; k < 8; k++) {
		int nx = x + dx8[k];
		int ny = y + dy8[k];
		if (!StratAmphibCellTankStandable(nx, ny)) continue;
		anyStand = true;
		if (StratCellSide(house, nx, ny) == SIDE_HOME) return false;
	}
	return anyStand;
}

static CELL StratFindAmphibShoreCell(int cx, int cy, int maxRadius, HouseClass* house)
{
	if (!StratCellInBounds(cx, cy)) return 0;
	static const int dx[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int dy[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	for (int radius = 1; radius <= maxRadius; radius++) {
		for (int oy = -radius; oy <= radius; oy++) {
			for (int ox = -radius; ox <= radius; ox++) {
				if (ox != -radius && ox != radius && oy != -radius && oy != radius) continue;
				int x = cx + ox;
				int y = cy + oy;
				if (!StratCellInBounds(x, y)) continue;
				if (Map[XY_Cell(x, y)].Land_Type() != LAND_WATER) continue;
				bool hasStand = false;
				for (int k = 0; k < 8; k++) {
					if (StratAmphibCellTankStandable(x + dx[k], y + dy[k])) { hasStand = true; break; }
				}
				// R4: the cell must serve the FAR shore, not our own doorstep.
				if (hasStand && StratAmphibLandingCellOnFarSide(house, x, y)) return XY_Cell(x, y);
			}
		}
	}
	return 0;
}

//----------------------------------------------------------------------------
// AIBoost 27.12.2026 - collect up to maxOut DISTINCT water cells within
// maxRadius of (cx,cy) that each touch at least one tank-standable land cell,
// sorted nearest-first. The wave mooring pool: every LST of the fleet gets its
// own slot so the craft never has to stack / block on a single cell while the
// wave boards (user 27.12: load the whole fleet at once). Ring-iterates
// outward like StratFindAmphibShoreCell but keeps ALL suitable cells.
//----------------------------------------------------------------------------
static int StratCollectAmphibShoreCells(int cx, int cy, int maxRadius, CELL* out, int maxOut,
	VesselClass* const* wave, int waveN)
{
	if (!StratCellInBounds(cx, cy) || out == NULL || maxOut <= 0) return 0;
	static const int dx[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int dy[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	int n = 0;
	for (int radius = 1; radius <= maxRadius && n < maxOut; radius++) {
		for (int oy = -radius; oy <= radius && n < maxOut; oy++) {
			for (int ox = -radius; ox <= radius && n < maxOut; ox++) {
				if (ox != -radius && ox != radius && oy != -radius && oy != radius) continue;
				int x = cx + ox;
				int y = cy + oy;
				if (!StratCellInBounds(x, y)) continue;
				if (Map[XY_Cell(x, y)].Land_Type() != LAND_WATER) continue;
				if (StratAmphibCellBlockedByOther(XY_Cell(x, y), wave, waveN)) continue;
				bool dup = false;
				for (int k = 0; k < n; k++) {
					if (Cell_X(out[k]) == x && Cell_Y(out[k]) == y) { dup = true; break; }
				}
				if (dup) continue;
				bool hasStand = false;
				for (int k = 0; k < 8; k++) {
					if (StratAmphibCellTankStandable(x + dx[k], y + dy[k])) { hasStand = true; break; }
				}
				if (!hasStand) continue;
				out[n++] = XY_Cell(x, y);
			}
		}
	}
	// Insertion sort by distance to (cx,cy) - nearest mooring first. (std::sort's
	// internal swap() is an ambiguous overload in this TU, see StratAmphibLoadLST.)
	for (int a = 1; a < n; a++) {
		CELL key = out[a];
		int kd = StratCellGridDist(Cell_X(key), Cell_Y(key), cx, cy);
		int b = a;
		while (b > 0 && StratCellGridDist(Cell_X(out[b - 1]), Cell_Y(out[b - 1]), cx, cy) > kd) {
			out[b] = out[b - 1];
			b--;
		}
		out[b] = key;
	}
	return n;
}

//----------------------------------------------------------------------------
// AIBoost 27.12.2026 - fallback landing-cell search. StratFindAmphibShoreCell
// centers on the enemy base with a small radius; when the enemy base sits deep
// inland on a large landmass (27.12 game: enemy base (27,36), nearest water
// ~25 cells away) that search fails forever, the LST rots in MISSION_GUARD and
// the tanks never disembark. This fallback flood-fills the water network the
// LST can actually sail (4-way, seeded at its own cell) and returns the
// reachable water cell touching tank-standable land that is CLOSEST to the
// enemy base - a reachable beachhead even when the water is far from the base.
// Cells as close to the enemy base as our own home shore are rejected:
// unloading there would just re-board next cycle (useless loop). 4-way
// expansion approximates sea movement; the engine still owns the real path.
//----------------------------------------------------------------------------
static CELL StratFindReachableLandingCell(VesselClass* lst, int ex, int ey, TARGET homeMoore)
{
	if (lst == NULL) return 0;
	if (!StratCellInBounds(ex, ey)) return 0;
	// AIBoost 30.12 (SPEC 2026-12-29 R4): only FAR-shore beaches count - the
	// water flood below cannot cross a LAND_RIVER strip, so without the side
	// filter every "reachable" cell it finds is on OUR bank (28.12 log).
	HouseClass* ownHouse = StratHouseOf(lst);

	// The fallback beachhead must strictly beat the home shore's distance to
	// the enemy base, otherwise the "landing" is our own doorstep.
	int homeDist = 0x7FFFFFFF;
	if (Target_Legal(homeMoore)) {
		CELL hc = As_Cell(homeMoore);
		homeDist = StratCellGridDist(Cell_X(hc), Cell_Y(hc), ex, ey);
	}

	static const int dx8[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int dy8[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	static const int dx4[4] = { 1, -1, 0, 0 };
	static const int dy4[4] = { 0, 0, 1, -1 };
	static unsigned char seen[MAP_CELL_W * MAP_CELL_H];
	for (size_t i = 0; i < sizeof(seen); i++) seen[i] = 0;

	std::vector<int> q;
	q.reserve(8192);
	auto seed = [&](int x, int y) {
		if (!StratCellInBounds(x, y)) return;
		if (Map[XY_Cell(x, y)].Land_Type() != LAND_WATER) return;
		int idx = (x - Map.MapCellX) + (y - Map.MapCellY) * MAP_CELL_W;
		if (seen[idx]) return;
		seen[idx] = 1;
		q.push_back(x);
		q.push_back(y);
	};

	// Seed with the LST's own cell (a vessel sits on water) plus its orthogonal
	// neighbours, so a stray center-coord cell cannot strand the search.
	CELL lc = Coord_Cell(lst->Center_Coord());
	int sx = Cell_X(lc);
	int sy = Cell_Y(lc);
	seed(sx, sy);
	seed(sx + 1, sy);
	seed(sx - 1, sy);
	seed(sx, sy + 1);
	seed(sx, sy - 1);

	CELL best = 0;
	int bestDist = 0x7FFFFFFF;
	for (size_t h = 0; h < q.size(); h += 2) {
		int x = q[h];
		int y = q[h + 1];
		bool hasStand = false;
		for (int k = 0; k < 8; k++) {
			if (StratAmphibCellTankStandable(x + dx8[k], y + dy8[k])) { hasStand = true; break; }
		}
		if (hasStand && StratAmphibLandingCellOnFarSide(ownHouse, x, y)) {
			int d = StratCellGridDist(x, y, ex, ey);
			if (d < bestDist && d < homeDist) {
				bestDist = d;
				best = XY_Cell(x, y);
			}
		}
		for (int k = 0; k < 4; k++) {
			int nx = x + dx4[k];
			int ny = y + dy4[k];
			if (!StratCellInBounds(nx, ny)) continue;
			if (Map[XY_Cell(nx, ny)].Land_Type() != LAND_WATER) continue;
			int idx = (nx - Map.MapCellX) + (ny - Map.MapCellY) * MAP_CELL_W;
			if (seen[idx]) continue;
			seen[idx] = 1;
			q.push_back(nx);
			q.push_back(ny);
		}
	}
	return best;
}

//----------------------------------------------------------------------------
// AIBoost 30.12 (SPEC 2026-12-29 R4): can the fleet ACTUALLY reach the enemy
// shore by water? Water BFS from our dock's shore cells (LAND_WATER only -
// the same network StratFindReachableLandingCell floods above); a reachable
// water cell touching FAR/UNKNOWN-side standable land = yes. On a river map
// with no water crossing the flood never leaves our bank and the answer is
// NO - the LST op would only beach the wave on our own doorstep (28.12 log:
// every landing cell on the south bank, enemy base on the north), so the
// AmphibOpArmed gate disarms it instead of force-building LSTs. Cached once
// per match (the water network is static); NOT cached while the bases / side
// map are not placed yet - that is a retry, not an answer.
//----------------------------------------------------------------------------
static long g_FarShoreMatchId = -1;
static bool g_FarShoreCached = false;

static bool StratFarShoreWaterReachable(HouseClass* house)
{
	if (house == NULL) return false;
	long cur = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	if (g_FarShoreMatchId == cur) return g_FarShoreCached;

	HouseClass* enemy = StratFindEnemyHouse(house);
	BuildingClass* dock = StratFindNavalDock(house);
	int ex = 0, ey = 0;
	// Bases / dock / side map not ready - retry next tick, do NOT cache.
	if (enemy == NULL || dock == NULL || !StratGetHouseBaseCell(enemy, ex, ey)) return false;
	StratBuildSides(house);
	if (!StratSideMapReady(house)) return false;

	long mapW = (Map.MapCellWidth > 0) ? (long)Map.MapCellWidth : 0L;
	long mapH = (Map.MapCellHeight > 0) ? (long)Map.MapCellHeight : 0L;
	if (mapW <= 0 || mapH <= 0) return false;
	int ox = (int)Map.MapCellX;
	int oy = (int)Map.MapCellY;

	auto water = [&](int x, int y) -> bool {
		if (x < ox || y < oy || x >= ox + (int)mapW || y >= oy + (int)mapH) return false;
		return Map[XY_Cell(x, y)].Land_Type() == LAND_WATER;
	};

	static unsigned char seen[MAP_CELL_W * MAP_CELL_H];
	for (size_t i = 0; i < sizeof(seen); i++) seen[i] = 0;
	static const int dx4[4] = { 1, -1, 0, 0 };
	static const int dy4[4] = { 0, 0, 1, -1 };
	static const int dx8[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int dy8[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };

	std::vector<int> q;
	q.reserve(8192);
	auto seed = [&](int x, int y) {
		if (!water(x, y)) return;
		int idx = (x - ox) + (y - oy) * MAP_CELL_W;
		if (seen[idx]) return;
		seen[idx] = 1;
		q.push_back(x);
		q.push_back(y);
	};
	CELL dc = Coord_Cell(dock->Center_Coord());
	int sx = Cell_X(dc);
	int sy = Cell_Y(dc);
	seed(sx, sy);
	for (int k = 0; k < 8; k++) seed(sx + dx8[k], sy + dy8[k]);

	bool reachable = false;
	for (size_t h = 0; h < q.size(); h += 2) {
		int x = q[h];
		int y = q[h + 1];
		for (int k = 0; k < 8; k++) {
			int nx = x + dx8[k];
			int ny = y + dy8[k];
			if (!StratAmphibCellTankStandable(nx, ny)) continue;
			if (StratCellSide(house, nx, ny) != SIDE_HOME) { reachable = true; break; }
		}
		if (reachable) break;
		for (int k = 0; k < 4; k++) {
			int nx = x + dx4[k];
			int ny = y + dy4[k];
			if (!water(nx, ny)) continue;
			int idx = (nx - ox) + (ny - oy) * MAP_CELL_W;
			if (seen[idx]) continue;
			seen[idx] = 1;
			q.push_back(nx);
			q.push_back(ny);
		}
	}
	g_FarShoreCached = reachable;
	g_FarShoreMatchId = cur;
	return reachable;
}

// True when the LST's cell touches at least one tank-standable land cell - i.e.
// tanks can actually walk aboard. Without this VesselClass::Desired_Load_Dir
// finds no staging cell (cell == 0) and every boarding passenger is told to bug
// off (VESSEL.CPP:1595-1596), so the LST must be moored against the shore first.
static bool StratAmphibLstAtShore(VesselClass* lst)
{
	if (lst == NULL) return false;
	CELL c0 = Coord_Cell(lst->Center_Coord());
	int cx = Cell_X(c0);
	int cy = Cell_Y(c0);
	static const int dx[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int dy[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	for (int k = 0; k < 8; k++) {
		if (StratAmphibCellTankStandable(cx + dx[k], cy + dy[k])) return true;
	}
	return false;
}

// Collect shore cells (water touching tank-standable land) that are REACHABLE
// from the seed cell through water, in BFS order (nearest first by water
// steps), staying within maxRadius grid cells of the seed, skipping cells
// occupied by a foreign vessel. Used to spread the fleet's discharge cells
// around the shared landing cell (28.12.2026).
static int StratCollectReachableShoreCells(CELL seed, int maxRadius, CELL* out, int maxOut,
	VesselClass* const* wave, int waveN)
{
	if (!StratCellInBounds(Cell_X(seed), Cell_Y(seed)) || out == NULL || maxOut <= 0) return 0;
	static unsigned char seen[MAP_CELL_W * MAP_CELL_H];
	for (size_t i = 0; i < sizeof(seen); i++) seen[i] = 0;
	static const int dx8[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int dy8[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	static const int dx4[4] = { 1, -1, 0, 0 };
	static const int dy4[4] = { 0, 0, 1, -1 };

	int sx = Cell_X(seed);
	int sy = Cell_Y(seed);
	std::vector<int> q;
	q.reserve(4096);
	auto push = [&](int x, int y) {
		if (!StratCellInBounds(x, y)) return;
		if (Map[XY_Cell(x, y)].Land_Type() != LAND_WATER) return;
		if (StratCellGridDist(x, y, sx, sy) > maxRadius) return;
		int idx = (x - Map.MapCellX) + (y - Map.MapCellY) * MAP_CELL_W;
		if (seen[idx]) return;
		seen[idx] = 1;
		q.push_back(x);
		q.push_back(y);
	};
	push(sx, sy);

	int n = 0;
	for (size_t h = 0; h < q.size() && n < maxOut; h += 2) {
		int x = q[h];
		int y = q[h + 1];
		bool isSeed = (x == sx && y == sy);
		if (!isSeed) {
			CELL c = XY_Cell(x, y);
			if (!StratAmphibCellBlockedByOther(c, wave, waveN)) {
				bool hasStand = false;
				for (int k = 0; k < 8; k++) {
					if (StratAmphibCellTankStandable(x + dx8[k], y + dy8[k])) { hasStand = true; break; }
				}
				if (hasStand) out[n++] = c;
			}
		}
		for (int k = 0; k < 4; k++) push(x + dx4[k], y + dy4[k]);
	}
	return n;
}

//----------------------------------------------------------------------------
// AIBoost 28.12.2026 (user: "транспорт стоит и не понятно почему", "корабли
// иногда мешают") - reachable mooring-cell rescue. A craft that cannot path to
// its assigned mooring slot (the slot cell is occupied by another ship, or the
// slot is cut off from the craft's water) has its NavCom cleared by the engine
// on the failed path (DriveClass::Start_Of_Move -> Assign_Destination(NONE),
// DRIVE.CPP:999) and falls back to MISSION_GUARD (VesselClass::
// Enter_Idle_Mode, VESSEL.CPP:1426) - the craft then sits one cell off the
// shore forever while the wave waits: the 28.12 22:38 game had LST#2 at
// (38,69) homeDist=1 atShore=0 mission=5 navcom=0 for the whole gather phase
// with 126 clean tanks waiting and only 10/15 loaded.
// This BFS flood-fills the water the craft can actually sail (4-way from its
// own cell, same approximation as StratFindReachableLandingCell) and returns
// the NEAREST shore cell that is not occupied by a foreign vessel, is not the
// failed target and - preferred - stays >= 2 cells away from the sisters. The
// caller makes it the craft's sticky home (st.homeT[w]) and orders the sail.
// Returns 0 when no alternative exists (retry later).
//----------------------------------------------------------------------------
static CELL StratFindReachableShoreCell(VesselClass* lst, VesselClass* const* wave, int waveN,
	TARGET avoid)
{
	if (lst == NULL) return 0;
	static unsigned char seen[MAP_CELL_W * MAP_CELL_H];
	for (size_t i = 0; i < sizeof(seen); i++) seen[i] = 0;
	static const int dx8[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int dy8[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	static const int dx4[4] = { 1, -1, 0, 0 };
	static const int dy4[4] = { 0, 0, 1, -1 };

	CELL start = Coord_Cell(lst->Center_Coord());
	int sx = Cell_X(start);
	int sy = Cell_Y(start);
	bool hasAvoid = Target_Legal(avoid);
	CELL avoidCell = hasAvoid ? As_Cell(avoid) : 0;

	std::vector<int> q;
	q.reserve(8192);
	auto push = [&](int x, int y) {
		if (!StratCellInBounds(x, y)) return;
		if (Map[XY_Cell(x, y)].Land_Type() != LAND_WATER) return;
		int idx = (x - Map.MapCellX) + (y - Map.MapCellY) * MAP_CELL_W;
		if (seen[idx]) return;
		seen[idx] = 1;
		q.push_back(x);
		q.push_back(y);
	};
	// Seed with the craft's own cell plus its orthogonal neighbours so a stray
	// center-coord cell cannot strand the search.
	push(sx, sy);
	push(sx + 1, sy);
	push(sx - 1, sy);
	push(sx, sy + 1);
	push(sx, sy - 1);

	CELL bestStrict = 0;
	CELL bestAny = 0;
	for (size_t h = 0; h < q.size() && bestStrict == 0; h += 2) {
		int x = q[h];
		int y = q[h + 1];
		bool isOrigin = (x >= sx - 1 && x <= sx + 1 && y >= sy - 1 && y <= sy + 1);
		bool isAvoid = (hasAvoid && Cell_X(avoidCell) == x && Cell_Y(avoidCell) == y);
		if (!isOrigin && !isAvoid) {
			CELL c = XY_Cell(x, y);
			if (!StratAmphibCellBlockedByOther(c, wave, waveN)) {
				bool hasStand = false;
				for (int k = 0; k < 8; k++) {
					if (StratAmphibCellTankStandable(x + dx8[k], y + dy8[k])) { hasStand = true; break; }
				}
				if (hasStand) {
					if (bestAny == 0) bestAny = c;
					bool spread = true;
					for (int w = 0; w < waveN; w++) {
						if (wave[w] == NULL || wave[w] == lst) continue;
						CELL wc = Coord_Cell(wave[w]->Center_Coord());
						if (StratCellGridDist(x, y, Cell_X(wc), Cell_Y(wc)) < 2) { spread = false; break; }
					}
					if (spread) bestStrict = c;
				}
			}
		}
		for (int k = 0; k < 4; k++) push(x + dx4[k], y + dy4[k]);
	}
	return (bestStrict != 0) ? bestStrict : bestAny;
}

// Single source of truth for "is this unit eligible to board the wave": the
// filter StratAmphibLoadLST uses to pick boarders AND the wave-commit decision
// uses to answer "is there anybody left to load?" (28.12.2026). Skips: dead /
// enemy units, non-combat vehicles (infantry is NEVER ordered aboard - user
// decision 26.12), harvester guards, units attached as a passenger elsewhere,
// units already boarding ANY craft of the wave (sister LSTs must not
// double-order the same tank - that flapping is the boarder-jitter the user
// reported on 27.12), and units actively fighting a target.
static bool StratAmphibIsBoardCandidate(HouseClass* house, UnitClass* u,
	VesselClass* const* wave, int waveN)
{
	if (u == NULL) return false;
	if (!StratObjectAlive(u) || StratHouseOf(u) != house) return false;
	if (!StratIsCombatVehicle(u->Class->Type)) return false;
	if (StratIsHarvGuard(house, u)) return false;
	if (u->Is_Something_Attached()) return false;                  // passenger elsewhere
	if (u->Mission == MISSION_ENTER) {
		for (int w = 0; w < waveN; w++) {
			if (u->ArchiveTarget == wave[w]->As_Target()) return false;
		}
	}
	if (u->Mission == MISSION_ATTACK && Target_Legal(u->TarCom)) return false;
	// AIBoost 29.12.2026 (round 9): a STAGED walker - MISSION_MOVE with a legal
	// NavCom within 1 of ANY wave craft - is mid-handshake for that craft's
	// serial pipeline (its own craft holds it via stagedT). Re-designating it
	// yanked the walker out of the docking sequence (cross-craft churn when two
	// LSTs moor near each other); a walker that gets blocked is freed by the
	// 20 s staged-tank timeout in StratAmphibLoadLST, not by re-designation.
	if (u->Mission == MISSION_MOVE && Target_Legal(u->NavCom)) {
		CELL nc = As_Cell(u->NavCom);
		int nx = Cell_X(nc);
		int ny = Cell_Y(nc);
		for (int w = 0; w < waveN; w++) {
			if (wave[w] == NULL) continue;
			CELL wc = Coord_Cell(wave[w]->Center_Coord());
			if (StratCellGridDist(nx, ny, Cell_X(wc), Cell_Y(wc)) <= 1) return false;
		}
	}
	return true;
}

// Candidate funnel (28.12.2026 diagnostics, user: "отправил 5 танков на 2
// транспортах, а должен 10"): counts every own living combat vehicle by the
// reason StratAmphibIsBoardCandidate rejects it, so the log says WHICH filter
// keeps the wave from filling - "candidates exist but orders never reach
// them" (engine / mooring problem) vs "no candidates at all" (every tank is
// busy elsewhere). The partition mirrors the filter's skip order exactly, so
// clean == the candidate count the commit decision uses.
struct StratBoardFunnel {
	int combat;     // own living combat vehicles
	int harv;       // harvester guards (skipped)
	int attached;   // passenger somewhere else (skipped)
	int entering;   // already boarding a craft of this wave (skipped)
	int attacking;  // MISSION_ATTACK with a legal target (skipped)
	int clean;      // eligible to board right now
};
static StratBoardFunnel StratCountBoardFunnel(HouseClass* house, VesselClass* const* wave, int waveN)
{
	StratBoardFunnel f;
	f.combat = f.harv = f.attached = f.entering = f.attacking = f.clean = 0;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (!StratIsCombatVehicle(u->Class->Type)) continue;
		f.combat++;
		if (StratIsHarvGuard(house, u)) {
			f.harv++;
		} else if (u->Is_Something_Attached()) {
			f.attached++;
		} else {
			// Mirrors the filter exactly: only ENTER toward a craft of THIS
			// wave is skipped; ENTER toward anything else stays a candidate.
			bool entering = false;
			if (u->Mission == MISSION_ENTER) {
				for (int w = 0; w < waveN; w++) {
					if (u->ArchiveTarget == wave[w]->As_Target()) { entering = true; break; }
				}
			}
			if (entering) {
				f.entering++;
			} else if (u->Mission == MISSION_ATTACK && Target_Legal(u->TarCom)) {
				f.attacking++;
			} else {
				f.clean++;
			}
		}
	}
	return f;
}

//----------------------------------------------------------------------------
// AIBoost 29.12.2026 (round 6): a free approach cell adjacent to the LST that
// a tank can stand on - the staging spot the engine's docking handshake needs
// before it will tether a passenger aboard. Returns the side with the fewest
// units already standing on it ONLY while that side is truly free; returns 0
// when every side is contested or unstandable.
// AIBoost 29.12.2026 (round 8): the old version returned the least-contested
// side even when EVERY side had a unit standing on it - a tank sent to an
// occupied cell can never arrive (the engine leaves NavCom set while the tank
// is blocked), so it held its craft's serial-pipeline slot forever with zero
// orders flowing (21:21 test: entering=0 / radio=0 / no board orders for 60 s
// with candDist=1). Refusing an occupied cell hands the case to the 30 s stall
// watchdog (reposition / relocate), which is the only thing that can actually
// unblock a fully contested beach.
//----------------------------------------------------------------------------
static CELL StratAmphibApproachCell(VesselClass* lst, UnitClass* exclude)
{
	static const int dx8[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int dy8[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	CELL lc = Coord_Cell(lst->Center_Coord());
	int cx = Cell_X(lc);
	int cy = Cell_Y(lc);
	CELL uc = exclude != NULL ? Coord_Cell(exclude->Center_Coord()) : 0;
	int ux = Cell_X(uc);
	int uy = Cell_Y(uc);
	int bestK = -1;
	int bestCount = 0x7FFFFFFF;
	for (int k = 0; k < 8; k++) {
		int nx = cx + dx8[k];
		int ny = cy + dy8[k];
		if (nx == ux && ny == uy) continue;
		if (!StratAmphibCellTankStandable(nx, ny)) continue;
		int cnt = 0;
		for (int i = 0; i < Units.Count(); i++) {
			UnitClass* v = Units.Ptr(i);
			if (v == exclude || !StratObjectAlive(v)) continue;
			CELL vc = Coord_Cell(v->Center_Coord());
			if (Cell_X(vc) == nx && Cell_Y(vc) == ny) cnt++;
		}
		if (cnt < bestCount) { bestCount = cnt; bestK = k; }
	}
	if (bestK < 0 || bestCount > 0) return 0;	// every side occupied: watchdog's job
	return XY_Cell(cx + dx8[bestK], cy + dy8[bestK]);
}

// Designates boarders for the LST, ONE tank at a time (round 6, 29.12.2026:
// the engine only ever coordinates the single tank it holds radio contact
// with - VESSEL.CPP:1546-1570 - so ordering ENTER to every free slot just
// created contact races and reposition churn). Infantry is NEVER ordered
// aboard (user decision 26.12: "Пехоту не надо сажать в этом смысла нет") -
// only StratIsCombatVehicle units. Harvesters guards, units already attached
// as a passenger elsewhere, units already boarding ANY LST of the wave and
// units actively fighting a target are skipped (StratAmphibIsBoardCandidate).
// Nearest-first keeps the short walks first so the craft fills quickly.
// Returns the number of board orders issued (caller accumulates the
// GATHER-phase counter for the diagnostics).
// AIBoost 29.12.2026 (round 9): st + w added for the per-slot staged-tank
// ownership (stagedT/stagedMs) - see the staged-slot scan below.
static int StratAmphibLoadLST(HouseClass* house, StratAmphibOpState& st, int w,
	VesselClass* lst, int freeSlots, VesselClass* const* wave, int waveN)
{
	if (lst == NULL || freeSlots <= 0) return 0;
	// The engine only accepts docking passengers while the transport is stationary
	// AND carries no legal NavCom: VesselClass::Receive_Message(RADIO_DOCKING)
	// returns RADIO_NEGATIVE when IsDriving || Target_Legal(NavCom) (VESSEL.CPP:
	// 1535), and a tank answered NEGATIVE gives up (FootClass::Mission_Enter ->
	// Enter_Idle_Mode, FOOT.CPP:1827). A moored LST that stalled one cell short
	// of its slot (a sister craft blocking the last-cell approach) still holds
	// the mooring NavCom the op assigned it - the engine only clears NavCom when
	// the vessel's centre cell EXACTLY equals the NavCom cell (DRIVE.CPP:862-
	// 864) - so every boarding tank is rejected and flaps without ever attaching
	// (27.12 game: "loading stuck (cargo 0/15, 4 boarders)", two LSTs never
	// filled). Callers only reach this with the LST at home + at shore, so
	// dropping the stale NavCom keeps it stationary against the bank and lets
	// the docking handshake succeed. Assign_Destination(TARGET_NONE) is the
	// engine's own clear-the-navcom idiom (VESSEL.CPP:1428) and a no-op when
	// NavCom is already empty (UNIT.CPP:5343 early-out). Placed BEFORE the
	// toOrder early-out below so a wave whose boarders are all being rejected
	// still gets its crafts unblocked.
	if (Target_Legal(lst->NavCom)) lst->Assign_Destination(TARGET_NONE);
	TARGET lstTgt = lst->As_Target();
	CELL lc = Coord_Cell(lst->Center_Coord());
	// AIBoost 29.12.2026 (round 9): tick stamp for the staged-tank ownership
	// record / blocked-walker timeout used by both the committed-boarder
	// staging order and the staged-slot scan below.
	DWORD nowLoad = GetTickCount();

	// AIBoost 29.12.2026 (round 6, user: "все равно не очень высаживаются
	// танки, не до конца грузятся"): the engine coordinates ONE docking tank
	// at a time - its radio-contact partner - and answers every other polling
	// tank with a "standby" ROGER (VESSEL.CPP:1546-1570). The old scheme
	// ordered ENTER to EVERY candidate up to freeSlots, so GATHER turned into
	// a race: several tanks chased the same craft, fought over the single radio
	// contact, the stale-contact breaker kept releasing "ENTER toward a
	// sister" partners and the 30 s reposition cycle kept yanking walkers out
	// of ENTER - 613 board orders in 3.5 min, cargo frozen at 4/15 (29.12
	// 14:00). Round 6 runs GATHER serially per craft:
	//   1. A boarder already committed to this craft (its radio partner, or
	//      the nearest ENTER tank targeting it) gets to finish the handshake;
	//      while it is still far the tank is walked to a free approach cell
	//      adjacent to the craft FIRST - an ENTER order issued from 10+ cells
	//      keeps the tank driving while the staging cell arrives and the craft
	//      aborts the contact (VESSEL.CPP:1614-1619 answers anything but
	//      RADIO_YEA_NOW_WHAT with RADIO_OVER_OUT).
	//   2. Only when NO boarder is committed does it designate the single
	//      nearest eligible tank: stage it (MOVE) when far, ENTER handshake
	//      directly when it already stands next to the craft.
	// Every craft still fills in parallel with its sisters, but each craft
	// carries exactly ONE tank in the docking pipeline - no contact races, no
	// reposition churn. Returns the number of board orders issued (the caller
	// accumulates the GATHER-phase counter for the diagnostics).

	// The tank currently coordinating with this craft: its radio partner when
	// that is an own unit, else the nearest ENTER tank targeting it.
	UnitClass* pax = NULL;
	if (lst->In_Radio_Contact()) {
		TechnoClass* rp = lst->Contact_With_Whom();
		if (rp != NULL && rp->What_Am_I() == RTTI_UNIT && !rp->IsInLimbo &&
			StratHouseOf((UnitClass*)rp) == house) {
			pax = (UnitClass*)rp;
		}
	}
	if (pax == NULL) {
		int bestD = 0x7FFFFFFF;
		for (int i = 0; i < Units.Count(); i++) {
			UnitClass* u = Units.Ptr(i);
			if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
			if (u->Mission != MISSION_ENTER || u->ArchiveTarget != lstTgt) continue;
			CELL uc = Coord_Cell(u->Center_Coord());
			int d = StratCellGridDist(Cell_X(uc), Cell_Y(uc), Cell_X(lc), Cell_Y(lc));
			if (d < bestD) { bestD = d; pax = u; }
		}
	}
	if (pax != NULL) {
		// Boarder committed: stage it next to the craft when still far; when
		// it is already adjacent (or mid-docking) leave the handshake alone.
		CELL pc = Coord_Cell(pax->Center_Coord());
		int pd = StratCellGridDist(Cell_X(pc), Cell_Y(pc), Cell_X(lc), Cell_Y(lc));
		if (pd <= 2) return 0;
		if (pax->Mission == MISSION_MOVE && Target_Legal(pax->NavCom)) {
			CELL nc = As_Cell(pax->NavCom);
			if (StratCellGridDist(Cell_X(nc), Cell_Y(nc), Cell_X(lc), Cell_Y(lc)) <= 1) {
				// AIBoost 29.12.2026 (round 8): staging walk under way - but
				// only while its approach cell is still FREE. A cell taken by
				// another unit can never be reached (the engine keeps NavCom
				// set while the tank is blocked), so clear the stale NavCom
				// and fall through to the fresh-approach re-stage below.
				bool ncFree = true;
				for (int j = 0; j < Units.Count(); j++) {
					UnitClass* v = Units.Ptr(j);
					if (v == pax || !StratObjectAlive(v)) continue;
					CELL vc = Coord_Cell(v->Center_Coord());
					if (Cell_X(vc) == Cell_X(nc) && Cell_Y(vc) == Cell_Y(nc)) { ncFree = false; break; }
				}
				if (ncFree) return 0;		// staging walk under way
				pax->Assign_Destination(TARGET_NONE);	// blocked: re-stage below
			}
		}
		CELL ap = StratAmphibApproachCell(lst, pax);
		if (ap == 0) return 0;		// every side contested: stall watchdog's job
		if (pax->Team) pax->Team->Remove(pax);
		pax->Assign_Destination(::As_Target(ap));
		pax->Assign_Mission(MISSION_MOVE);
		// AIBoost 29.12.2026 (round 9): record the ownership - if the radio
		// contact drops while this walker is en route, the staged-slot scan
		// (below) still recognises it as THIS craft's pipeline tank.
		st.stagedT[w] = pax->As_Target();
		st.stagedMs[w] = nowLoad;
		StratAmphibDesRecord(st, w, pax, lstTgt, nowLoad);	// round 12: persistent ownership
		return 1;
	}

	// A tank already staged next to this craft (walking to its approach cell)
	// holds the slot: do not designate another one - keep the pipeline serial.
	// (An ARRIVED staged tank has its NavCom cleared by the engine on arrival,
	// so it falls through to the designation below and gets the ENTER handshake
	// from an idle position.)
	// AIBoost 29.12.2026 (round 8): a staged tank whose approach cell is
	// OCCUPIED by another unit can never arrive and would hold this craft's
	// slot forever (21:21 test: 60 s with entering=0 / radio=0 / candDist=1
	// and zero board orders). Clear the stale NavCom so the tank goes idle and
	// is re-designated on the next tick.
	// AIBoost 29.12.2026 (round 9) - OWNERSHIP + BLOCKED-WALKER TIMEOUT:
	// only the tank THIS craft designated (stagedT[w]) holds the slot. The old
	// "any MOVE walker with NavCom within 1" scan let a sister craft's walker
	// hold this slot when two LSTs moor 2 cells apart and share the adjacency
	// ring ((83,62) is within 1 of both (82,62) and (84,62)): the sister's
	// craft never designated again (22:45 test: id=5 frozen at cargo=1/5, 4
	// free slots, 46 clean tanks, entering=0 for 2 min while a sister filled).
	// And because the engine keeps a blocked walker's NavCom set forever, a
	// walker that cannot reach its approach cell is released after 20 s here -
	// the wave-level 30 s stall watchdog is masked while ANY sister keeps
	// loading, so nothing else could free the slot (22:45 test: id=4/id=5
	// frozen at cargo=4/1 with candDist constant at 3/5 for 2 min).
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (u->Mission != MISSION_MOVE || !Target_Legal(u->NavCom)) continue;
		if (st.stagedT[w] != u->As_Target()) continue;	// not this craft's pipeline tank
		CELL nc = As_Cell(u->NavCom);
		if (StratCellGridDist(Cell_X(nc), Cell_Y(nc), Cell_X(lc), Cell_Y(lc)) > 1) {
			st.stagedT[w] = TARGET_NONE; st.stagedMs[w] = 0;	// walker left the ring: stale
			continue;
		}
		if ((LONG)(nowLoad - st.stagedMs[w]) >= 20000) {
			// Blocked > 20 s (approach cell unreachable / path jammed): free the
			// tank and the slot; it is re-designated from its current cell.
			u->Assign_Destination(TARGET_NONE);
			st.stagedT[w] = TARGET_NONE; st.stagedMs[w] = 0;
			CELL uc = Coord_Cell(u->Center_Coord());
			StratLogTransport("AmphibOp: house=%d LST(%d,%d) id=%d staged tank blocked 20 s at (%d,%d) - NavCom cleared, slot freed",
				house->ID, Cell_X(lc), Cell_Y(lc), lst->ID, Cell_X(uc), Cell_Y(uc));
			continue;
		}
		bool ncFree = true;
		UnitClass* occupant = NULL;
		for (int j = 0; j < Units.Count(); j++) {
			UnitClass* v = Units.Ptr(j);
			if (v == u || !StratObjectAlive(v)) continue;
			CELL vc = Coord_Cell(v->Center_Coord());
			if (Cell_X(vc) == Cell_X(nc) && Cell_Y(vc) == Cell_Y(nc)) { ncFree = false; occupant = v; break; }
		}
		if (!ncFree) {
			// AIBoost 30.12.2026 (round 10): this release was SILENT during
			// the 23:38 freeze (the staged scan re-issued orders every tick
			// with no trace while candDist stayed frozen) - log it (10 s per
			// craft) with the occupant so a chronically occupied approach
			// cell is visible in the log instead of a mystery flap.
			if (st.stagedLogMs[w] == 0 || (LONG)(nowLoad - st.stagedLogMs[w]) >= 10000) {
				st.stagedLogMs[w] = nowLoad;
				StratLogTransport("AmphibOp: house=%d LST id=%d approach cell (%d,%d) occupied by id=%d rtti=%d - NavCom cleared, slot freed",
					house->ID, lst->ID, Cell_X(nc), Cell_Y(nc),
					occupant != NULL ? occupant->ID : -1,
					occupant != NULL ? (int)occupant->What_Am_I() : -1);
			}
			u->Assign_Destination(TARGET_NONE);
			st.stagedT[w] = TARGET_NONE; st.stagedMs[w] = 0;
			continue;	// approach cell taken: free the slot (round 8 escape)
		}
		return 0;	// my walker is still walking: slot held
	}
	// No pipeline walker holds the slot: drop any stale record (arrived /
	// boarded / dead tank) so the designation below starts from a clean state.
	if (st.stagedT[w] != TARGET_NONE) {
		st.stagedT[w] = TARGET_NONE; st.stagedMs[w] = 0;
	}

	// Designate the single nearest eligible tank (same candidate filter as
	// before: combat vehicles only, no harv guards / attached / active
	// boarders of any wave craft / committed attackers).
	struct Cand { int dist; UnitClass* u; };
	std::vector<Cand> cands;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratAmphibIsBoardCandidate(house, u, wave, waveN)) continue;
		CELL uc = Coord_Cell(u->Center_Coord());
		int dist = StratCellGridDist(Cell_X(uc), Cell_Y(uc), Cell_X(lc), Cell_Y(lc));
		// AIBoost 30.12.2026 (round 12, Fix A): ownership filters. A tank a
		// DIFFERENT slot of this wave already designated is off the table -
		// clustered LSTs all take cands[0] and the 11:11 test froze 4 crafts
		// on one tank (71 designations / 3 min, NavCom thrashed, queue never
		// promoted). A tank THIS slot designated but that never became a
		// walker within STRAT_AMPH_DES_PIN_MS is skipped as a FAR candidate
		// (dist > 2) so one zombie cannot pin the craft forever; arrived
		// walkers (dist <= 2, awaiting ENTER from an idle position) stay
		// pickable - the ENTER handshake below is exactly their next step.
		if (StratAmphibDesOwnedElsewhere(st, w, u, nowLoad)) continue;
		if (dist > 2 && StratAmphibDesPinned(st, w, u, nowLoad)) continue;
		Cand c;
		c.dist = dist;
		c.u = u;
		cands.push_back(c);
	}
	if (cands.empty()) return 0;
	// Manual insertion sort by distance. std::sort's internal swap() call is an
	// ambiguous overload in this translation unit (ADL picks up a game-wide
	// swap), so we sort by hand; Cand is a POD, copy assignment is trivial.
	for (size_t a = 1; a < cands.size(); a++) {
		Cand key = cands[a];
		size_t b = a;
		while (b > 0 && cands[b - 1].dist > key.dist) {
			cands[b] = cands[b - 1];
			b--;
		}
		cands[b] = key;
	}
	UnitClass* u = cands[0].u;
	if (cands[0].dist > 2) {
		CELL ap = StratAmphibApproachCell(lst, u);
		if (ap == 0) return 0;		// every side contested: leave the order alone
		if (u->Team) u->Team->Remove(u);
		u->Assign_Destination(::As_Target(ap));
		u->Assign_Mission(MISSION_MOVE);
		// AIBoost 29.12.2026 (round 9): record the ownership - this walker is
		// THIS craft's pipeline tank; only it holds the slot (staged scan).
		st.stagedT[w] = u->As_Target();
		st.stagedMs[w] = nowLoad;
		StratAmphibDesRecord(st, w, u, lstTgt, nowLoad);	// round 12: persistent ownership
		// AIBoost 30.12.2026 (round 10): designation read-back (10 s per
		// craft). The 23:38 freeze counted 259 board orders with zero
		// per-order traces - this line says what state the designated tank is
		// in RIGHT AFTER the order (mission / queue / NavCom legal / radio),
		// separating "the order never took" from "the order took but the
		// engine or a sibling AI ate it".
		if (st.stagedLogMs[w] == 0 || (LONG)(nowLoad - st.stagedLogMs[w]) >= 10000) {
			st.stagedLogMs[w] = nowLoad;
			CELL uc2 = Coord_Cell(u->Center_Coord());
			StratLogTransport("AmphibOp: house=%d LST(%d,%d) id=%d designate tank id=%d at(%d,%d) dist=%d MOVE ap(%d,%d) -> tank mission=%d queue=%d navcomLegal=%d radio=%d lstRadio=%d drv=%d tet=%d ht=%d arch=%d",
				house->ID, Cell_X(lc), Cell_Y(lc), lst->ID, u->ID,
				Cell_X(uc2), Cell_Y(uc2), cands[0].dist, Cell_X(ap), Cell_Y(ap),
				(int)u->Mission, (int)u->MissionQueue,
				Target_Legal(u->NavCom) ? 1 : 0,
				u->In_Radio_Contact() ? 1 : 0, lst->In_Radio_Contact() ? 1 : 0,
				u->IsDriving ? 1 : 0, u->IsTethered ? 1 : 0, (int)u->Height, (u->ArchiveTarget == lstTgt) ? 1 : 0);
		}
		return 1;
	}
	StratAmphibDesRecord(st, w, u, lstTgt, nowLoad);	// round 12: persistent ownership
	StratOrderLoadPassenger(u, lst);
	// AIBoost 30.12.2026 (round 10): ENTER read-back (same 10 s throttle).
	// radio=1 here proves the order-time handshake (UNIT.CPP:5358-5416)
	// established contact; radio=0 means the LST rejected/never answered the
	// HELLO/DOCKING poll.
	if (st.stagedLogMs[w] == 0 || (LONG)(nowLoad - st.stagedLogMs[w]) >= 10000) {
		st.stagedLogMs[w] = nowLoad;
		CELL uc2 = Coord_Cell(u->Center_Coord());
		StratLogTransport("AmphibOp: house=%d LST(%d,%d) id=%d designate tank id=%d at(%d,%d) dist=%d ENTER -> tank mission=%d queue=%d navcomLegal=%d radio=%d lstRadio=%d drv=%d tet=%d ht=%d arch=%d",
			house->ID, Cell_X(lc), Cell_Y(lc), lst->ID, u->ID,
			Cell_X(uc2), Cell_Y(uc2), cands[0].dist,
			(int)u->Mission, (int)u->MissionQueue,
			Target_Legal(u->NavCom) ? 1 : 0,
			u->In_Radio_Contact() ? 1 : 0, lst->In_Radio_Contact() ? 1 : 0,
			u->IsDriving ? 1 : 0, u->IsTethered ? 1 : 0, (int)u->Height, (u->ArchiveTarget == lstTgt) ? 1 : 0);
	}
	return 1;
}

// After the LST has emptied onto the enemy bank, point the discharged tanks at
// the player base (SPEC R4.2): every own combat vehicle near the discharge point
// that is not already attacking gets an attack order on the enemy conyard (or the
// enemy base cell as fallback). Idempotent - committed tanks are skipped, so the
// repeated order ticks do not churn them.
static void StratAmphibOrderDischargedToAttack(HouseClass* house, HouseClass* enemy, CELL lstCell)
{
	// AIBoost 29.12.2026: the committed per-LST loop calls this EVERY tick for
	// every LST near the enemy bank - cache the attack target per enemy house
	// for 5 s instead of re-scanning the enemy building list on every call.
	// A dead cached target falls through to a recompute (Target_Legal gate).
	static TARGET cachedTgt[HOUSE_COUNT];
	static DWORD cachedMs[HOUSE_COUNT];
	DWORD now = GetTickCount();
	TARGET atkTgt = TARGET_NONE;
	if (cachedTgt[enemy->ID] != TARGET_NONE && Target_Legal(cachedTgt[enemy->ID]) &&
		(LONG)(now - cachedMs[enemy->ID]) < 5000) {
		atkTgt = cachedTgt[enemy->ID];
	} else {
		BuildingClass* tb = StratFindTargetBuilding(enemy, "CONYARD");
		if (tb != NULL) {
			atkTgt = tb->As_Target();
		} else {
			int ex = 0, ey = 0;
			if (StratGetHouseBaseCell(enemy, ex, ey)) atkTgt = ::As_Target(XY_Cell(ex, ey));
		}
		cachedTgt[enemy->ID] = atkTgt;
		cachedMs[enemy->ID] = now;
	}
	if (atkTgt == TARGET_NONE) return;

	int cx = Cell_X(lstCell);
	int cy = Cell_Y(lstCell);
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (!StratIsCombatVehicle(u->Class->Type)) continue;
		if (u->Is_Something_Attached()) continue;
		CELL uc = Coord_Cell(u->Center_Coord());
		if (StratCellGridDist(Cell_X(uc), Cell_Y(uc), cx, cy) > 8) continue;  // only nearby tanks
		if (u->Mission == MISSION_ATTACK && Target_Legal(u->TarCom)) continue; // already committed
		u->Assign_Target(atkTgt);
		u->Assign_Mission(MISSION_ATTACK);
	}
}

//----------------------------------------------------------------------------
// AIBoost 27.12.2026 - boarder jitter fix (user: "иногда танки дергаются
// туда-сюда и не загружаются, тогда надо подвинуть и снова попытаться
// загрузить"). A tank in MISSION_ENTER whose approach cell is occupied /
// unreachable flaps: the engine gives up (Enter_Idle_Mode - FOOT.CPP:1827-
// 1830), the next order tick re-issues ENTER, the tank starts walking again -
// forever, without ever attaching. When no cargo has attached for 30 s while
// boarders are en route, EVERY boarder of the wave is MOVED to a fresh
// tank-standable cell ADJACENT to its LST (preferring a side no other boarder
// currently stands on); after an 8 s grace (repositionMs) the normal board
// orders resume and the fresh RADIO handshake retries from the new position.
// Returns the number of units repositioned.
//----------------------------------------------------------------------------
static int StratAmphibRepositionBoarders(HouseClass* house, VesselClass* const* wave, int waveN)
{
	static const int dx8[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int dy8[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	int moved = 0;
	for (int w = 0; w < waveN; w++) {
		VesselClass* lst = wave[w];
		TARGET lstTgt = lst->As_Target();
		CELL lc = Coord_Cell(lst->Center_Coord());
		int cx = Cell_X(lc);
		int cy = Cell_Y(lc);
		// AIBoost 29.12.2026: never move the craft's current radio partner - it
		// is mid-docking (the LST just issued it a staging cell). Yanking it out
		// of ENTER aborts the docking and restarts the whole handshake; that
		// churn is what froze the 29.12 gather (22 boarders repositioned every
		// ~35 s with zero cargo gain, attempts 8-10).
		TARGET dockTgt = TARGET_NONE;
		if (lst->In_Radio_Contact() && lst->Contact_With_Whom() != NULL) {
			dockTgt = lst->Contact_With_Whom()->As_Target();
		}
		for (int i = 0; i < Units.Count(); i++) {
			UnitClass* u = Units.Ptr(i);
			if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
			if (u->Mission != MISSION_ENTER || u->ArchiveTarget != lstTgt) continue;
			if (u->As_Target() == dockTgt) continue;	// mid-docking partner: leave it be
			CELL uc = Coord_Cell(u->Center_Coord());
			int ux = Cell_X(uc);
			int uy = Cell_Y(uc);
			// Fresh approach cell: standable, adjacent to the LST, not where the
			// tank already stands; prefer the side with the fewest other boarders.
			int bestK = -1;
			int bestCount = 0x7FFFFFFF;
			for (int k = 0; k < 8; k++) {
				int nx = cx + dx8[k];
				int ny = cy + dy8[k];
				if (nx == ux && ny == uy) continue;
				if (!StratAmphibCellTankStandable(nx, ny)) continue;
				int cnt = 0;
				for (int j = 0; j < Units.Count(); j++) {
					UnitClass* v = Units.Ptr(j);
					if (v == u || !StratObjectAlive(v) || StratHouseOf(v) != house) continue;
					// 29.12.2026: count EVERY unit on the candidate cell, not just
					// same-LST boarders - repositioned tanks are no longer in ENTER,
					// so the old count saw every side as empty and sent all boarders
					// to the same adjacent cell: they piled up, paths failed and the
					// mission was given up (the 29.12 "entering 0" flap).
					CELL vc = Coord_Cell(v->Center_Coord());
					if (Cell_X(vc) == nx && Cell_Y(vc) == ny) cnt++;
				}
				if (cnt < bestCount) { bestCount = cnt; bestK = k; }
			}
			if (bestK < 0 || bestCount > 0) continue;	// no FREE approach side - leave the order alone
			// AIBoost 29.12.2026 (round 8): bestCount > 0 means every standable
			// side has a unit standing on it - a tank sent there can never
			// arrive (NavCom stays set while it is blocked) and would hold its
			// craft's serial-pipeline slot forever. Leave the order alone; the
			// craft-relocation / commit watchdogs unblock a contested beach.
			if (u->Team) u->Team->Remove(u);	// same detach the board order does
			u->Assign_Destination(::As_Target(XY_Cell(cx + dx8[bestK], cy + dy8[bestK])));
			u->Assign_Mission(MISSION_MOVE);
			moved++;
		}
	}
	return moved;
}

//----------------------------------------------------------------------------
// AIBoost 28.12.2026 (user: "отправил, но долго стояли") - dead-handshake LST
// relocation. Moving the boarders around does NOT reset the LST side of the
// docking handshake: the transport only ever coordinates the ONE tank it holds
// radio contact with and answers every other polling tank "standby" ROGER
// (VESSEL.CPP:1546-1570), so when two wave LSTs end up stacked (28.12 game:
// LST#2 sat ON its sister's cell, two cells off its own slot) their shared
// staging cells stay contested and the handshake can die for minutes while
// boarders keep polling - the wave then waited for the whole 240 s cap.
// Moving the CRAFT resets everything: IsDriving makes every boarder drop out
// cleanly (RADIO_NEGATIVE - VESSEL.CPP:1535), and a fresh mooring cell means
// fresh adjacent staging cells and a fresh RADIO_DOCKING handshake.
//
// For every stuck LST (free slots AND boarders en route) pick the nearest
// mooring-pool cell that is not the craft's current cell and stays >= 2 cells
// from every other wave LST (the same spread rule the slot assignment uses);
// make it the craft's sticky home (st.homeT[w]) so the gather gate does not
// drag it straight back to the blocked slot. Returns the number relocated.
//----------------------------------------------------------------------------
static int StratAmphibRelocateStuckLSTs(HouseClass* house, VesselClass* const* wave, int waveN,
	const CELL* pool, int poolN, StratAmphibOpState& st, bool force = false)
{
	int relocated = 0;
	for (int w = 0; w < waveN; w++) {
		VesselClass* lst = wave[w];
		if (lst == NULL || lst->IsInLimbo) continue;
		if (lst->How_Many() >= lst->Class->Max_Passengers()) continue;	// full - nothing to fix

		int enRoute = 0;
		for (int i = 0; i < Units.Count(); i++) {
			UnitClass* u = Units.Ptr(i);
			if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
			if (u->Mission == MISSION_ENTER && u->ArchiveTarget == lst->As_Target()) enRoute++;
		}
		// AIBoost 30.12.2026 (round 10): force = the reload-freeze escape.
		// During a reload freeze NO tank is ever in ENTER (enRoute stays 0),
		// so the old guard below skipped every craft and the escape could not
		// reset the mooring geometry. With force the craft still relocates to
		// a fresh spread slot (bounce guard + relocN cap unchanged).
		if (enRoute == 0 && !force) continue;	// nobody trying to board - not a dead handshake

		// AIBoost 29.12.2026 bounce guard (29.12 log: two stuck LSTs swapping
		// the SAME two adjacent pool cells forever - (41,70)->(42,70) then
		// back, (32,67)<->(32,68), (40,63)<->(41,63) - while cargo stayed
		// frozen): the spread rule only checks the distance to the OTHER craft,
		// so the cell a craft was just pushed out of stays "free" and the
		// nearest-cell pick walks it straight back. Exclude the previous origin
		// and destination cells and cap the relocations per craft per gather -
		// a craft still stuck after 3 moves is not fixed by moving; the commit
		// watchdog (repositionFails >= 2) sails the wave instead.
		if (st.relocN[w] >= 3) continue;
		CELL lc = Coord_Cell(lst->Center_Coord());
		CELL best = 0;
		bool found = false;
		int bestDist = 0x7FFFFFFF;
		for (int p = 0; p < poolN; p++) {
			CELL c = pool[p];
			if (Cell_X(c) == Cell_X(lc) && Cell_Y(c) == Cell_Y(lc)) continue;
			if (Target_Legal(st.relocFromT[w]) && Cell_X(c) == Cell_X(As_Cell(st.relocFromT[w]))
				&& Cell_Y(c) == Cell_Y(As_Cell(st.relocFromT[w]))) continue;
			if (Target_Legal(st.relocToT[w]) && Cell_X(c) == Cell_X(As_Cell(st.relocToT[w]))
				&& Cell_Y(c) == Cell_Y(As_Cell(st.relocToT[w]))) continue;
			bool ok = true;
			for (int v = 0; v < waveN; v++) {
				if (v == w) continue;
				CELL vc = Coord_Cell(wave[v]->Center_Coord());
				if (StratCellGridDist(Cell_X(c), Cell_Y(c), Cell_X(vc), Cell_Y(vc)) < 2) { ok = false; break; }
			}
			if (!ok) continue;
			int d = StratCellGridDist(Cell_X(c), Cell_Y(c), Cell_X(lc), Cell_Y(lc));
			if (d < bestDist) { bestDist = d; best = c; found = true; }
		}
		if (!found) continue;	// no free spread slot - leave the craft alone

		st.homeT[w] = ::As_Target(best);
		st.homeWho[w] = lst->As_Target();
		st.stuckTgt[w] = TARGET_NONE;	// fresh 20 s pin window at the new slot
		st.stuckMs[w] = 0;
		st.relocFromT[w] = ::As_Target(lc);
		st.relocToT[w] = ::As_Target(best);
		st.relocN[w]++;
		lst->Assign_Destination(st.homeT[w]);
		lst->Assign_Mission(MISSION_MOVE);
		StratLogTransport("AmphibOp: house=%d LST(%d,%d) dead handshake (%d boarders en route) - relocating to free slot (%d,%d)",
			house->ID, Cell_X(lc), Cell_Y(lc), enRoute, Cell_X(best), Cell_Y(best));
		relocated++;
	}
	return relocated;
}

// AIBoost 28.12.2026 - release a stale RADIO_DOCKING contact on a wave LST.
// The LST answers every boarding poll while its Radio is held (VESSEL.CPP:
// 1546-1570): if the partner is no longer an own tank in MISSION_ENTER toward
// THIS craft (re-tasked, gave up, another target), the radio is held forever
// and every other boarder only gets "standby" ROGER. Sending RADIO_OVER_OUT
// through the radio itself (to == NULL -> Contact_With_Whom, RADIO.CPP:206-
// 221) clears both sides (RADIO.CPP:159-162, TECHNO.CPP:993-996); the tank
// re-polls on its own next Mission_Enter tick, the others stop being blocked.
// Even during UNLOAD a held contact stalls the door (VESSEL.CPP:1890), so the
// check runs for every phase. The OVER_OUT goes out EVERY tick (29.12.2026:
// it is what actually clears the contact and unblocks the next discharge);
// only the log is deduped per LST to 5 s so a held contact does not storm
// aiboost-transport.log.
static void StratAmphibBreakStaleContact(HouseClass* house, VesselClass* lst, bool beach)
{
	if (house == NULL || lst == NULL) return;
	if (!lst->In_Radio_Contact()) return;
	TechnoClass* p = lst->Contact_With_Whom();
	bool valid = false;
	// AIBoost 29.12.2026: partner diagnostics for the release log - what is
	// holding the contact (RTTI / mission / tethered / limbo / position).
	int pRtti = -1, pMission = -1, pTether = -1, pLimbo = -1, pX = -1, pY = -1;
	if (p != NULL) {
		pRtti = (int)p->What_Am_I();
		pMission = (int)p->Mission;
		pTether = p->IsTethered ? 1 : 0;
		pLimbo = p->IsInLimbo ? 1 : 0;
		CELL pc = Coord_Cell(p->Center_Coord());
		pX = Cell_X(pc);
		pY = Cell_Y(pc);
		if (p->What_Am_I() == RTTI_UNIT && !p->IsInLimbo) {
			UnitClass* pu = (UnitClass*)p;
			if (StratHouseOf(pu) == house && pu->ArchiveTarget == lst->As_Target()) {
				// AIBoost 30.12.2026 (round 10): accept a QUEUED ENTER partner
				// too. StratOrderLoadPassenger establishes the radio contact at
				// ORDER time (Assign_Destination runs the docking handshake
				// while MissionQueue == ENTER but Mission is still GUARD -
				// Commence promotes the queue a tick or two later, UNIT.CPP:
				// 441 / 583). The old Mission == MISSION_ENTER-only check
				// classified exactly those mid-promotion tanks as stale and
				// fired RADIO_OVER_OUT at them, tearing the fresh contact down
				// before Mission_Enter could run the docking sequence - a
				// latent order-churn hole. (NOT the confirmed 23:38 reload-
				// freeze cause: zero stale-contact lines were logged during
				// that window - this closes the hole preventively.) A partner
				// that is neither ENTER nor queued ENTER (discharged tethered
				// tank, re-tasked walker) is still stale and still released.
				if (pu->Mission == MISSION_ENTER || pu->MissionQueue == MISSION_ENTER) {
					valid = true;
				}
			}
		}
	}
	// AIBoost 29.12.2026 (round 6, user: "не очень высаживаются"): on the
	// ENEMY bank no contact may ever survive an unload - a discharged tank
	// still tethered to the craft (RADIO_TETHER from the placement,
	// VESSEL.CPP:1909-1910) or a straggler boarder that wandered over parks
	// Mission_Unload in UNLOADING forever (VESSEL.CPP:1890 returns
	// TICKS_PER_SECOND while In_Radio_Contact) and the wave trickles one tank
	// per radio cycle. Near home the legit ENTER partner stays valid (an empty
	// craft re-boards stragglers there), so the break is beach-only.
	if (beach) valid = false;
	if (!valid) {
		// Per-LST 5 s log dedupe (the OVER_OUT itself stays per-tick).
		TARGET lstTgt = lst->As_Target();
		DWORD now = GetTickCount();
		static TARGET logT[HOUSE_COUNT][STRAT_AMPH_MAX];
		static DWORD logMs[HOUSE_COUNT][STRAT_AMPH_MAX];
		bool fresh = false;
		int slot = -1;
		for (int k = 0; k < STRAT_AMPH_MAX; k++) {
			if (logT[house->ID][k] == lstTgt && (LONG)(now - logMs[house->ID][k]) < 5000) {
				fresh = true;
				break;
			}
			if (slot < 0 && (logT[house->ID][k] == TARGET_NONE ||
				(LONG)(now - logMs[house->ID][k]) >= 5000)) {
				slot = k;
			}
		}
		if (!fresh) {
			if (slot < 0) slot = 0;
			logT[house->ID][slot] = lstTgt;
			logMs[house->ID][slot] = now;
			CELL lc = Coord_Cell(lst->Center_Coord());
			StratLogTransport("AmphibOp: house=%d LST(%d,%d) id=%d stale radio contact released (partner: rtti=%d mission=%d tethered=%d limbo=%d at(%d,%d))",
				house->ID, Cell_X(lc), Cell_Y(lc), lst->ID, pRtti, pMission, pTether, pLimbo, pX, pY);
		}
		lst->Transmit_Message(RADIO_OVER_OUT);
	}
}

// Main amphib-op state machine, run as a parallel operation from
// StratApplyDirective on water-separated (island) maps. 27.12.2026 rewrite:
// the op runs the WHOLE fleet as one wave (user: "загружает только один
// транспорт, надо все пачкой загрузить и все разгрузить") - every live own
// LST boards at the home shore (each gets its own mooring slot from a pool
// near the dock, so the fleet never has to stack on one cell), the wave
// commits together ONLY when every craft is full (or nobody is left to
// board, or the handshake stalled 60 s, or the 240 s gathering cap hit -
// 28.12.2026), sails to ONE shared landing cell and unloads together.
// When every craft is empty again the discharged tanks get attack orders and
// the fleet sails home to reload - the next wave starts immediately.
// GATHER / straggler-reboarding gate (28.12.2026). Returns STRAT_AMPH_BOARD
// when the craft may take board orders right now, STRAT_AMPH_SAIL when it must
// first sail to its mooring slot (and keeps the slot order alive). What tanks
// physically need is a craft MOORED AGAINST STANDABLE LAND on OUR side of the
// water and STATIONARY - being exactly on the assigned slot (atHome) is only a
// tidiness rule:
//   - !atShore, or farther than 3 cells from the slot (a discharged craft
//     still sitting on the ENEMY bank is atShore too!): sail home.
//   - on the slot, or stopped within 3 cells of it with no legal NavCom: board.
//   - under way to the slot: let it finish - a moving craft answers
//     RADIO_NEGATIVE to every docking poll (VESSEL.CPP:1535) and its boarders
//     would just flap.
//   - stopped 1-3 cells off the slot holding a legal mooring NavCom: the
//     last-cell approach is blocked (a sister craft). Track it per wave slot;
//     after 20 s pin the craft where it stands (NavCom = NONE) so it joins the
//     wave instead of hovering forever - the 28.12 stall that committed
//     PARTIAL with tanks still standing at the factory.
#define STRAT_AMPH_SAIL  0
#define STRAT_AMPH_BOARD 1
static int StratAmphibGatherGate(HouseClass* house, StratAmphibOpState& st, int w,
	VesselClass* const* wave, int waveN, VesselClass* lst, TARGET homeTgt,
	int homeDist, bool atHome, bool atShore, DWORD now, int dockX, int dockY)
{
	if (!atShore || homeDist > 3) {
		if (st.sailTgt[w] != homeTgt) {		// new target: start the stall window
			st.sailTgt[w] = homeTgt;
			st.sailMs[w] = now;
		}
		if (lst->NavCom != homeTgt) {
			lst->Assign_Destination(homeTgt);
			lst->Assign_Mission(MISSION_MOVE);
		}
		if (lst->IsDriving) {
			st.sailMs[w] = now;				// under way = progress
		} else if ((LONG)(now - st.sailMs[w]) >= 8000) {
			// Stopped without arriving: the engine refused the slot (path
			// failed -> NavCom cleared -> GUARD, DRIVE.CPP:999 /
			// VESSEL.CPP:1426) or the cell is blocked by another ship
			// (28.12.2026: LST#2 sat at (38,69) homeDist=1 atShore=0 mission=5
			// navcom=0 for the whole gather phase). Away from home it is just
			// still on the way back from the landing - give it time; near the
			// dock BFS a reachable free shore cell and make it the craft's
			// sticky home (st.homeT[w]).
			CELL lc0 = Coord_Cell(lst->Center_Coord());
			int dockDist = StratCellGridDist(Cell_X(lc0), Cell_Y(lc0), dockX, dockY);
			if (dockDist <= 20) {
				CELL nc = StratFindReachableShoreCell(lst, wave, waveN, homeTgt);
				if (nc != 0) {
					TARGET nt = ::As_Target(nc);
					st.homeT[w] = nt;
					st.homeWho[w] = lst->As_Target();
					st.sailTgt[w] = nt;
					st.sailMs[w] = now;
					st.stuckTgt[w] = TARGET_NONE;
					st.stuckMs[w] = 0;
					lst->Assign_Destination(nt);
					lst->Assign_Mission(MISSION_MOVE);
					StratLogTransport("AmphibOp: house=%d LST(%d,%d) cannot reach mooring slot (%d,%d) - new mooring cell (%d,%d)",
						house->ID, Cell_X(lc0), Cell_Y(lc0),
						Cell_X(As_Cell(homeTgt)), Cell_Y(As_Cell(homeTgt)),
						Cell_X(nc), Cell_Y(nc));
					return STRAT_AMPH_SAIL;
				}
			}
			st.sailMs[w] = now;				// retry later
		}
		st.stuckTgt[w] = TARGET_NONE;
		st.stuckMs[w] = 0;
		return STRAT_AMPH_SAIL;
	}
	st.sailMs[w] = 0;
	st.sailTgt[w] = TARGET_NONE;
	if (atHome || (!Target_Legal(lst->NavCom) && !lst->IsDriving)) {
		// AIBoost 29.12.2026 (user: "высаживаются, но тупят" - discharge is
		// fast now, the GATHER stalls): a craft on / next to its mooring slot
		// can still hold a legal NavCom - the engine only clears NavCom on an
		// exact cell pass (DRIVE.CPP:862-864) and VesselClass::Enter_Idle_Mode
		// keeps a MOVE order alive while the NavCom is legal (VESSEL.CPP:1418-
		// 1419). Such a craft answers RADIO_NEGATIVE to EVERY boarding poll
		// (VESSEL.CPP:1535) and the tank gives up (FOOT.CPP:1827-1829) - the
		// dead handshake seen on 29.12: home crafts with navcomLegal=1 while
		// zero boarders attach for minutes. Pin the craft here so docking polls
		// get ROGER. Runs even during the 8 s reposition grace (the clear in
		// StratAmphibLoadLST is gated by graceActive and freeSlots).
		if (Target_Legal(lst->NavCom)) lst->Assign_Destination(TARGET_NONE);
		return STRAT_AMPH_BOARD;			// moored, on the slot or one cell off it
	}
	if (lst->IsDriving) {
		if (lst->NavCom != homeTgt) {
			lst->Assign_Destination(homeTgt);
			lst->Assign_Mission(MISSION_MOVE);
		}
		return STRAT_AMPH_SAIL;
	}
	// Stopped, off-slot, at our shore, mooring NavCom still held: blocked.
	bool same = (st.stuckTgt[w] == lst->As_Target());
	if (!same || st.stuckMs[w] == 0) {
		st.stuckTgt[w] = lst->As_Target();
		st.stuckMs[w] = now;
	} else if ((LONG)(now - st.stuckMs[w]) >= 20000) {
		lst->Assign_Destination(TARGET_NONE);
		st.stuckTgt[w] = TARGET_NONE;
		st.stuckMs[w] = 0;
		CELL lc = Coord_Cell(lst->Center_Coord());
		StratLogTransport("AmphibOp: house=%d LST(%d,%d) blocked off-slot 20 s - pinned at current cell, boarding from there",
			house->ID, Cell_X(lc), Cell_Y(lc));
		return STRAT_AMPH_BOARD;
	}
	return STRAT_AMPH_SAIL;
}

// The op derives its phase from the LSTs' condition every order tick, so a
// destroyed or stolen LST simply drops out of the wave:
//   GATHER   - !waveCommitted: empty LSTs moor + board, loaded LSTs hold at
//              the home shore until the wave commits. Board orders stop the
//              moment a craft carries cargo (VESSEL.CPP:2001-2008 sends
//              RADIO_OVER_OUT and closes the door on re-destining).
//   TRANSIT  - waveCommitted: loaded LSTs sail to the landing cell.
//   UNLOAD   - at the landing cell: MISSION_UNLOAD. The vanilla engine owns
//              the door / staging / re-attach state machine (VesselClass::
//              Mission_Unload, VESSEL.CPP:1832). An LST blocked one cell out
//              by a sister craft can still unload there as long as it
//              touches tank-standable land.
// Boarder jitter (user: "иногда танки дергаются туда-сюда и не загружаются,
// тогда надо подвинуть и снова попытаться загрузить"): when no cargo attaches
// for 30 s while boarders are en route, every boarder is moved to a fresh
// approach cell adjacent to its LST and the board orders pause for an 8 s
// grace (StratAmphibRepositionBoarders), then the fresh handshake retries.
//----------------------------------------------------------------------------
// AIBoost 28.12.2026 (user: "ПОСТОЯННО ЗАГРУЖАЮТСЯ И РАЗГРУЖАЮТСЯ") - exported
// ownership predicates for HouseClass::AI_Attack (see LLMStrategist.h). The
// vanilla naval loop runs every AI_Attack cycle (~5 s) with NO LLM gate: every
// own vessel got Scatter(false,true,true) - which ends in
// Assign_Destination(random adjacent cell), DRIVE.CPP:222 - plus a fresh
// MISSION_GUARD_AREA. A craft holding a legal NavCom (or under way to the
// scatter cell) answers RADIO_NEGATIVE to every RADIO_DOCKING poll
// (VESSEL.CPP:1535), and a tank in MISSION_ENTER that gets anything but
// RADIO_ROGER drops itself into Enter_Idle_Mode (FOOT.CPP:1827-1829). The op
// re-issued the ENTER order, the tank walked back, the next scatter yanked it
// out again: 584 board orders in 3.5 min moved cargo 4 -> 8 while the funnel
// sampled entering == 0 - the wave flapped instead of loading. These
// predicates let the vanilla loop skip exactly the craft the op owns and the
// tanks walking to board them; everything else keeps vanilla behaviour.
//----------------------------------------------------------------------------

// True when v is one of the LSTs the amphib op collects: own (AI) house,
// water-separated map, live VESSEL_TRANSPORT. Mirrors the wave-collection
// filter in StratOrderAmphibOp, so "wave vessel" and "op-owned vessel" are the
// same set by construction.
bool LLMStrategist_IsAmphibWaveVessel(VesselClass* v)
{
	if (v == NULL || v->IsInLimbo) return false;
	if (!Rule.AIUseLLM) return false;
	if (*v != VESSEL_TRANSPORT) return false;
	HouseClass* h = StratHouseOf(v);
	if (h == NULL || h->IsHuman) return false;
	return LLMStrategist_BasesWaterSeparated(h);
}

// AIBoost 30.12.2026 (round 11): true when u is a tank the amphib landing op
// owns (or is about to own) - the predicate used by HouseClass::AI_Attack's
// vanilla tank loop and by the strategist's ground sweeps to leave the op's
// pipeline alone. The 09:20 island test (TANYA_DROP/AIR_STRIKE directive): 6
// LSTs froze at 0-2/5 cargo while the designation telemetry repeated the SAME
// tank ids every 10 s with "tank mission=10 queue=7 radio=1". The vanilla loop
// only skipped MISSION_ENTER, so a staged walker (MOVE to an approach cell
// next to an LST) and a tank with ENTER still QUEUED (mission GUARD_AREA,
// MissionQueue=ENTER) were Scatter()ed and re-parked on GUARD_AREA every
// AI_Attack cycle - which killed the RADIO_HELLO/DOCKING handshake before the
// tank could tether. Owned states:
//   * MISSION_ENTER or queued MISSION_ENTER (board order issued/promoting);
//   * radio contact with one of our LSTs (handshake running);
//   * MOVE / queued MOVE to a cell within 1 of one of our LSTs (staged walker);
//   * MISSION_MOVE with no NavCom on a water-separated map (arrived walker:
//     the engine clears NavCom on arrival and the op's next tick gives ENTER,
//     keep vanilla from scattering it in between).
bool LLMStrategist_IsAmphibBoarder(UnitClass* u)
{
	if (u == NULL || u->IsInLimbo) return false;
	if (!Rule.AIUseLLM) return false;
	HouseClass* h = StratHouseOf(u);
	if (h == NULL || h->IsHuman) return false;
	if (!LLMStrategist_BasesWaterSeparated(h)) return false;
	if (u->Mission == MISSION_ENTER || u->MissionQueue == MISSION_ENTER) return true;
	if (u->In_Radio_Contact() && u->Contact_With_Whom() != NULL &&
		u->Contact_With_Whom()->What_Am_I() == RTTI_VESSEL &&
		LLMStrategist_IsAmphibWaveVessel((VesselClass*)u->Contact_With_Whom())) return true;
	if ((u->Mission == MISSION_MOVE || u->MissionQueue == MISSION_MOVE) &&
		Target_Legal(u->NavCom)) {
		CELL nc = As_Cell(u->NavCom);
		int nx = Cell_X(nc);
		int ny = Cell_Y(nc);
		for (int i = 0; i < Vessels.Count(); i++) {
			VesselClass* v = Vessels.Ptr(i);
			if (!StratObjectAlive(v) || StratHouseOf(v) != h) continue;
			if (!LLMStrategist_IsAmphibWaveVessel(v)) continue;
			CELL vc = Coord_Cell(v->Center_Coord());
			if (StratCellGridDist(nx, ny, Cell_X(vc), Cell_Y(vc)) <= 1) return true;
		}
	}
	if (u->Mission == MISSION_MOVE && !Target_Legal(u->NavCom)) return true;
	// AIBoost 30.12.2026 (round 12, Fix A): the per-slot designation table
	// protects the tank even when every transient state above went false -
	// the 11:11 test froze 4 LSTs on one tank whose queued MOVE never
	// promoted (mission stuck at GUARD_AREA, NavCom thrashed by the
	// conflicting Assign_Destination calls of 4 sister designations). A
	// fresh record means THIS op still owns the tank: keep the vanilla
	// sweeps and AI_Attack loops away from it until the record dies.
	{
		StratAmphibOpState& stOwned = g_AmphibOp[h->ID];
		DWORD nowMs = GetTickCount();
		for (int w = 0; w < STRAT_AMPH_MAX; w++) {
			if (StratAmphibDesFresh(stOwned, w, u, nowMs)) return true;
		}
	}
	return false;
}

// AIBoost 30.12 (SPEC 2026-12-29 R4): the op's wave-state reset, shared by
// the no-live-LST path and the no-far-shore disarm path (verbatim the old
// inline waveN==0 block).
static void StratAmphibResetWaveState(StratAmphibOpState& st)
{
	st.waveCommitted = false;
	st.landing = TARGET_NONE;
	st.noProgressMs = 0;
	st.gatherSinceMs = 0;
	st.gatherOrders = 0;
	st.stuckSinceMs = 0;
	st.repositionMs = 0;
	st.loadSinceMs = 0;
	st.lastCargo = 0;
	st.repositionFails = 0;
	st.lastRepositionCargo = 0;
	for (int i = 0; i < STRAT_AMPH_MAX; i++) {
		st.stuckTgt[i] = TARGET_NONE; st.stuckMs[i] = 0;
		st.homeT[i] = TARGET_NONE; st.homeWho[i] = TARGET_NONE;
		st.sailTgt[i] = TARGET_NONE; st.sailMs[i] = 0;
		st.landT[i] = TARGET_NONE; st.landWho[i] = TARGET_NONE;
		st.seenCargo[i] = -1; st.seenWho[i] = TARGET_NONE; st.orderedUnloadMs[i] = 0;
		st.relocFromT[i] = TARGET_NONE; st.relocToT[i] = TARGET_NONE; st.relocN[i] = 0;
		// AIBoost 30.12.2026 (round 12): the designation table and the
		// unload-jam window die with the wave state - a reset (no live LST /
		// unreachable far shore) must not leave a tank "owned" by a wave
		// that no longer exists.
		st.desTank[i] = NULL; st.desId[i] = 0; st.desMs[i] = 0; st.desWho[i] = TARGET_NONE;
		st.unloadJamMs[i] = 0;
	}
}

static void StratOrderAmphibOp(HouseClass* house, HouseClass* enemy)
{
	if (house == NULL || enemy == NULL) return;
	if (!Rule.AIUseLLM) return;
	if (!LLMStrategist_BasesWaterSeparated(house)) return;

	StratAmphibOpState& st = g_AmphibOp[house->ID];

	// AIBoost 30.12 (SPEC 2026-12-29 R4): same disarm predicate as the
	// AmphibOpArmed gate (logged there, 60 s throttle) - when the water network
	// cannot reach the enemy shore, even a hand-built LST must not start a
	// pointless home-shore operation: reset and leave the wave alone.
	if (!StratFarShoreWaterReachable(house)) {
		StratAmphibResetWaveState(st);
		return;
	}

	// Our dock - the LSTs moor next to it and (indirectly) the force-build gate
	// in HouseClass::AI_Vessel needs it to exist. Allies: STRUCT_SHIP_YARD,
	// Soviets: STRUCT_SUB_PEN (StratFindNavalDock covers both - 29.12 USSR test).
	BuildingClass* dock = StratFindNavalDock(house);
	if (dock == NULL) return;
	CELL dc = Coord_Cell(dock->Center_Coord());

	// ---- collect the wave: every live own LST --------------------------------
	VesselClass* wave[STRAT_AMPH_MAX];
	int waveN = 0;
	int cargo[STRAT_AMPH_MAX];
	int totalCargo = 0;
	int totalMax = 0;
	for (int i = 0; i < Vessels.Count() && waveN < STRAT_AMPH_MAX; i++) {
		VesselClass* v = Vessels.Ptr(i);
		if (!StratObjectAlive(v) || StratHouseOf(v) != house) continue;
		if (*v != VESSEL_TRANSPORT || v->IsInLimbo) continue;
		wave[waveN] = v;
		cargo[waveN] = v->How_Many();
		totalCargo += cargo[waveN];
		totalMax += v->Class->Max_Passengers();
		waveN++;
	}

	if (waveN == 0) {
		// No live LST. Whether the dock should keep force-building transports
		// is decided EVERY TICK by the AI_Vessel gate (StratAmphibNeedsTransports:
		// stranded home-island tanks + safe naval situation), not by a timer here
		// (user 27.12: "три минуты слишком много"). The old blind 3-min defer was
		// re-armed forever by alive-count blips (27.12 game T454984: re-armed
		// 20:45:40, 20:45:44, 20:48:48 - zero further LSTs while tanks and money
		// waited); the stateless gate has no such failure mode.
		StratAmphibResetWaveState(st);
		return;
	}
	st.hadLst = true;

	// ---- mooring pool near the dock: one slot per LST -------------------------
	// Distinct, UNOCCUPIED slots keep the fleet from stacking on a single cell
	// while the wave boards; pool cells under a foreign vessel are skipped
	// (28.12.2026: "корабли иногда мешают"). Radius 12 and STRAT_AMPH_MAX slots
	// so the enlarged fleet (LLMStrategist_DesiredTransports) still spreads out.
	CELL pool[STRAT_AMPH_MAX];
	int poolN = StratCollectAmphibShoreCells(Cell_X(dc), Cell_Y(dc), 12, pool, STRAT_AMPH_MAX, wave, waveN);
	if (poolN == 0) return;	// no usable shore near the dock yet

	// Stable slot assignment: sort the wave by target so each LST keeps its
	// nearest free slot across ticks (insertion sort - std::sort's swap() is an
	// ambiguous overload in this TU, see StratAmphibLoadLST).
	// AIBoost 29.12.2026 (round 8) - CRITICAL FIX: cargo[] MUST travel with
	// wave[]. cargo[] is filled in Vessels-heap (ActivePointers) order at
	// collection (L5187), but the heap order diverges from object-ID order
	// whenever an LST is destroyed and a replacement is built (the freed ID slot
	// is recycled and the new craft is APPENDED to ActivePointers). This sort
	// reorders wave[] by ID; without moving cargo[] in lockstep every consumer
	// of cargo[w] (the committed cargo<=0 branch, the CARGO-CHANGE tracker, the
	// stale-contact breaker gate, the board gate, seedLst, anyUnloading) reads
	// the WRONG craft's How_Many(). 21:29 test proof: a craft with a CLOSED door
	// and mission MOVE/GUARD "lost" cargo (5->2->1) - impossible via the engine -
	// because the logged cargo belonged to a different LST; and an EMPTY craft
	// misread as loaded was ordered to UNLOAD, where Mission_Unload's INITIAL_CHECK
	// (VESSEL.CPP:1857, How_Many()==0 -> Assign_Mission(GUARD)) flipped it to
	// GUARD without ever opening the door - the "UNLOAD flip" root cause.
	for (int a = 1; a < waveN; a++) {
		VesselClass* key = wave[a];
		int keyCargo = cargo[a];
		int b = a;
		while (b > 0 && wave[b - 1]->As_Target() > key->As_Target()) {
			wave[b] = wave[b - 1];
			cargo[b] = cargo[b - 1];
			b--;
		}
		wave[b] = key;
		cargo[b] = keyCargo;
	}
	bool slotUsed[STRAT_AMPH_MAX] = { false };
	CELL usedCells[STRAT_AMPH_MAX];
	int usedN = 0;
	TARGET mooreTgt[STRAT_AMPH_MAX];
	// 28.12.2026 (user: "один раз высадил и все ... больше не грузятся" - the
	// wave froze at 10/15 with three LSTs stacked on ADJACENT cells): spread the
	// mooring slots - prefer the nearest FREE slot that is >= 2 cells away from
	// every already-assigned slot. Sister LSTs parked nose-to-tail block each
	// other's tank staging cells (VesselClass::Desired_Load_Dir finds no
	// tank-standable cell -> every boarder is rejected instantly and the wave
	// freezes with "no boarders en route"). Fall back to the plain nearest slot
	// when the cove is too narrow to space the fleet out.
	for (int w = 0; w < waveN; w++) {
		CELL wc = Coord_Cell(wave[w]->Center_Coord());
		int wx = Cell_X(wc);
		int wy = Cell_Y(wc);
		int best = -1;
		// AIBoost 29.12.2026 (round 5): THREE-tier separation. The 11:45 test
		// still stacked sister LSTs one cell apart ((35,69)+(35,70) at home,
		// (16,63)+(17,63) at the landing) because the old >=2 rule fell back
		// to the plain nearest slot whenever no slot passed the separation -
		// and stacked craft block each other's Desired_Load_Dir staging cells
		// (the tank gets OVER_OUT instead of a load cell, VESSEL.CPP:1595;
		// the UNLOAD placement flap, VESSEL.CPP:1923-1937). Prefer >=3 cells
		// from every assigned slot, then >=2, then the plain nearest.
		int best3 = -1, best3Dist = 0x7FFFFFFF;
		int best2 = -1, best2Dist = 0x7FFFFFFF;
		int fbBest = -1;
		int fbDist = 0x7FFFFFFF;
		for (int p = 0; p < poolN; p++) {
			if (slotUsed[p]) continue;
			int d = StratCellGridDist(wx, wy, Cell_X(pool[p]), Cell_Y(pool[p]));
			if (d < fbDist) { fbDist = d; fbBest = p; }
			int minSep = 0x7FFFFFFF;
			for (int q = 0; q < usedN; q++) {
				int sep = StratCellGridDist(Cell_X(pool[p]), Cell_Y(pool[p]),
					Cell_X(usedCells[q]), Cell_Y(usedCells[q]));
				if (sep < minSep) minSep = sep;
			}
			if (minSep >= 3 && d < best3Dist) { best3Dist = d; best3 = p; }
			if (minSep >= 2 && d < best2Dist) { best2Dist = d; best2 = p; }
		}
		if (best3 >= 0) best = best3;
		else if (best2 >= 0) best = best2;
		else best = fbBest;
		if (best < 0) best = 0;		// more LSTs than pool slots: share slot 0
		slotUsed[best] = true;
		usedCells[usedN++] = pool[best];
		mooreTgt[w] = ::As_Target(pool[best]);
	}

	DWORD now = GetTickCount();

	// AIBoost 30.12.2026 (round 12, Fix A): sweep the designation table. A
	// record dies when its tank is gone (engine recycles objects through
	// limbo - the stored id catches pointer reuse), when the craft it was
	// recorded for is destroyed / out of the wave, or when the TTL expires.
	// Without this a dead tank's record would keep blocking the picker (and
	// IsAmphibBoarder) until the next reset.
	for (int w = 0; w < STRAT_AMPH_MAX; w++) {
		if (st.desTank[w] == NULL || st.desMs[w] == 0) continue;
		bool dead = !StratObjectAlive(st.desTank[w]) || st.desId[w] != st.desTank[w]->ID;
		bool lstGone = st.desWho[w] != TARGET_NONE && !Target_Legal(st.desWho[w]);
		if (dead || lstGone || (LONG)(now - st.desMs[w]) >= STRAT_AMPH_DES_TTL_MS) {
			st.desTank[w] = NULL; st.desId[w] = 0; st.desMs[w] = 0; st.desWho[w] = TARGET_NONE;
		}
	}

	// Boarders en route across the WHOLE wave (Mission ENTER toward any of its
	// LSTs) - drives the jitter diagnostics and the reposition trigger.
	// AIBoost 29.12.2026 (round 6): staged boarders count too - a tank walking
	// (MISSION_MOVE) to its fresh approach cell next to a wave LST is as good
	// as en route; without them the 60 s stall window fires while the round-6
	// serial pipeline is still walking the designated tank in.
	int boarders = 0;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (u->Mission == MISSION_ENTER) {
			for (int w = 0; w < waveN; w++) {
				if (u->ArchiveTarget == wave[w]->As_Target()) { boarders++; break; }
			}
		} else if (u->Mission == MISSION_MOVE && Target_Legal(u->NavCom)) {
			CELL nc = As_Cell(u->NavCom);
			int nx = Cell_X(nc);
			int ny = Cell_Y(nc);
			for (int w = 0; w < waveN; w++) {
				CELL lcS = Coord_Cell(wave[w]->Center_Coord());
				if (StratCellGridDist(nx, ny, Cell_X(lcS), Cell_Y(lcS)) <= 1) {
					boarders++;
					break;
				}
			}
		}
	}

	// ---- wave commit decision (GATHER -> TRANSIT) ------------------------------
	// 28.12.2026 (user: "стоит 3 транспорта, загружает 2 не полностью и
	// отправляет, он должен грузить полностью и все разом отправлять", then
	// "один раз высадил и все ... больше не грузятся"): the wave leaves ONLY
	// when every craft is FULL, or nobody is left to load, or the handshake
	// stalled 60 s (cargo frozen with no boarder walking), or the 240 s
	// gathering cap hit. The old 25 s freeze window from the first cargo
	// committed the wave while half the fleet was still walking; the first
	// full-load rewrite then waited too long on a dead handshake (the engine
	// rejects boarding instantly, the 30 s reposition cycle never sees boarders
	// to move). See the stall / cap comments below.
	bool graceActive = (st.repositionMs != 0 && (LONG)(now - st.repositionMs) < 8000);
	if (!st.waveCommitted) {
		if (st.gatherSinceMs == 0) {			// GATHER phase start
			st.gatherSinceMs = now;
			st.gatherOrders = 0;
			st.repositionFails = 0;
			st.lastRepositionCargo = totalCargo;
		}
		bool allFull = true;
		for (int w = 0; w < waveN; w++) {
			if (cargo[w] < wave[w]->Class->Max_Passengers()) { allFull = false; break; }
		}
		// Units still eligible to board (same filter the board orders use) and
		// boarders already walking aboard: when both are empty the wave is as
		// full as it will ever get - depart together instead of waiting. The
		// funnel breaks the candidate count down by skip reason so a PARTIAL
		// commit says WHY nobody was left (28.12.2026: "отправил 5 танков на 2
		// транспортах, а должен 10" - the old line could not tell "no tanks
		// exist" from "tanks exist but are all busy / the orders never went
		// out").
		StratBoardFunnel funnel = StratCountBoardFunnel(house, wave, waveN);
		int candidates = funnel.clean;
		bool nobodyLeft = (totalCargo > 0 && !allFull && candidates == 0 && boarders == 0);
		// Stall watchdog (28.12.2026, user: "один раз высадил и все ... больше
		// не грузятся"): cargo frozen AND no boarder walking for 60 s = dead
		// handshake. The engine rejects boarding INSTANTLY (RADIO_NEGATIVE ->
		// Enter_Idle_Mode inside the order call), so the 30 s reposition cycle
		// never sees boarders to move and cannot fix it - only departing with
		// what is aboard helps. boarders > 0 disarms the window: walkers that
		// have not attached yet are the reposition cycle's job, not a stall
		// (28.12.2026: the window used to stay armed once set, so a wave that
		// resumed walking still stall-committed under it - the reason text
		// "no boarders" then lied).
		// totalCargo > 0 required: an empty wave with no candidates is the
		// production gate's problem, not a loading stall.
		// A relocating craft is under way to its fresh slot - movement IS
		// progress, the stall window must not fire on it (28.12.2026).
		bool anyLstDriving = false;
		for (int w = 0; w < waveN; w++) {
			if (wave[w]->IsDriving) { anyLstDriving = true; break; }
		}
		if (totalCargo != st.lastCargo) {
			st.noProgressMs = 0;
		} else if (boarders > 0 || anyLstDriving) {
			st.noProgressMs = 0;
		} else if (st.noProgressMs == 0 && totalCargo > 0 && totalCargo < totalMax) {
			st.noProgressMs = now;
		}
		bool stalled = (st.noProgressMs != 0 && (LONG)(now - st.noProgressMs) >= 60000);
		// AIBoost 30.12.2026 (round 10): EMPTY-wave reload stall window
		// (user: "высадил и не загрузил снова"). After discharging, the fleet
		// re-boards at home; the 23:38 test froze there - 259 board orders,
		// entering=0, cargo 0 for 2+ min - and NO watchdog could fire: the 30 s
		// reposition cycle needs boarders > 0, the stall window above needs
		// totalCargo > 0, only the 240 s cap remained. Mirror the stall window
		// for the empty case: orders flowing with zero cargo and zero boarders
		// for 45 s = force-relocate every craft to a fresh spread mooring slot
		// (geometry reset, one shot per gather; the enRoute guard inside is
		// bypassed via force because a freeze has no ENTER tanks); still zero
		// cargo 120 s in = commit the EMPTY wave so the fleet cycles (sails
		// out, discharges nothing, returns for a fresh gather) instead of
		// freezing the whole op. The window disarms on any boarding activity
		// (cargo gain or boarders walking) - craft under way to a fresh slot do
		// NOT disarm it, so the escape stays bounded at ~2 min.
		if (totalCargo == 0 && boarders == 0 && st.gatherOrders > 0) {
			if (st.emptyStallMs == 0) {
				st.emptyStallMs = now;
			}
			if (st.emptyRelocMs == 0 && (LONG)(now - st.emptyStallMs) >= 45000) {
				st.emptyRelocMs = now;
				for (int i = 0; i < STRAT_AMPH_MAX; i++) {
					st.stagedT[i] = TARGET_NONE; st.stagedMs[i] = 0; st.stagedLogMs[i] = 0;
				}
				int relocated = StratAmphibRelocateStuckLSTs(house, wave, waveN, pool, poolN, st, true);
				StratLogTransport("AmphibOp: house=%d reload freeze escape: cargo 0 for 45 s (%ld board orders, 0 boarders) - relocated %d craft to fresh mooring slots",
					house->ID, (long)st.gatherOrders, relocated);
			}
		} else {
			st.emptyStallMs = 0;
			st.emptyRelocMs = 0;
		}
		bool emptyStalled = (st.emptyStallMs != 0 && (LONG)(now - st.emptyStallMs) >= 120000);
		// Hard cap: 4 min of gathering no matter what, so a wave that trickles
		// forever (28.12 game: 3/10 -> 10/15 over 15 minutes, user quit watching)
		// still sails instead of freezing the whole op.
		bool timeUp = ((LONG)(now - st.gatherSinceMs) >= 240000);
		// 28.12.2026 (user: "отправил, но долго стояли"): two consecutive
		// repositions with ZERO cargo gain while boarders walk = the docking
		// handshake is dead (stacked LST / radio-contact deadlock - the LST
		// coordinates one ghost tank and answers everyone else "standby").
		// Depart with what is aboard instead of burning the 240 s cap; the
		// relocation attempt (streak 1) already had its chance by now.
		bool handshakeDead = (st.repositionFails >= 2);
		if (allFull || nobodyLeft || stalled || timeUp || handshakeDead || emptyStalled) {
			st.waveCommitted = true;
			st.transitSinceMs = now;
			st.loadSinceMs = 0;
			st.lastLogMs = 0;
			st.gatherSinceMs = 0;
			st.repositionFails = 0;
			st.lastRepositionCargo = 0;
			st.emptyStallMs = 0;
			st.emptyRelocMs = 0;
			st.rescueCargo = totalCargo;		// round 8: committed cargo-stall rescue window
			st.rescueSinceMs = now;
			for (int i = 0; i < STRAT_AMPH_MAX; i++) {
				st.stuckTgt[i] = TARGET_NONE; st.stuckMs[i] = 0;
				st.homeT[i] = TARGET_NONE; st.homeWho[i] = TARGET_NONE;
				st.sailTgt[i] = TARGET_NONE; st.sailMs[i] = 0;
				st.landT[i] = TARGET_NONE; st.landWho[i] = TARGET_NONE;
				st.unloadDiagMs[i] = 0; st.gatherDiagMs[i] = 0;
				st.relocFromT[i] = TARGET_NONE; st.relocToT[i] = TARGET_NONE; st.relocN[i] = 0;
				// AIBoost 30.12.2026 (round 10): the staged-pipeline trackers
				// survived every wave reset - a tank staged for a craft of the
				// PREVIOUS wave kept its slot record in the next gather (the
				// discharge reset had the same hole) and the 20 s blocked-walker
				// timer could fire against a tank that is no longer designated.
				st.stagedT[i] = TARGET_NONE; st.stagedMs[i] = 0; st.stagedLogMs[i] = 0;
				// AIBoost 30.12.2026 (round 12): the wave departs - every
				// designation dies with it. Tanks left on the home shore are
				// free agents again (the next wave re-designates them), and
				// IsAmphibBoarder stops shielding them from the vanilla
				// sweeps while the fleet is at sea.
				st.desTank[i] = NULL; st.desId[i] = 0; st.desMs[i] = 0; st.desWho[i] = TARGET_NONE;
				st.unloadJamMs[i] = 0;
			}
			StratLogTransport("AmphibOp: house=%d wave %s - %d LST(s), cargo %d/%d, board orders %ld, candidates %d (combat %d: harv %d attached %d entering %d attacking %d)",
				house->ID,
				allFull ? "committed FULL" :
				(nobodyLeft ? "committed - no boarders left" :
				(emptyStalled ? "committed EMPTY (reload stalled 120 s)" :
				(stalled ? "committed PARTIAL (loading stalled 60 s)" :
				(handshakeDead ? "committed PARTIAL (boarding handshake dead)" :
				"committed PARTIAL (gathering time limit 240 s)")))),
				waveN, totalCargo, totalMax, (long)st.gatherOrders, candidates,
				funnel.combat, funnel.harv, funnel.attached, funnel.entering, funnel.attacking);
			// Per-LST snapshot (28.12.2026): the PARTIAL commits could not say
			// WHY the wave left partial. Dump each craft's position / mission /
			// cargo / stale mooring NavCom / IsDriving / home distance / shore
			// flag so the log distinguishes "blocked off-slot and never got
			// board orders" from "healthy craft, no candidates".
			for (int w = 0; w < waveN; w++) {
				CELL lc2 = Coord_Cell(wave[w]->Center_Coord());
				int hd2 = StratCellGridDist(Cell_X(lc2), Cell_Y(lc2),
					Cell_X(As_Cell(mooreTgt[w])), Cell_Y(As_Cell(mooreTgt[w])));
				StratLogTransport("AmphibOp: house=%d   commit LST#%d id=%d pos(%d,%d) mission=%d cargo=%d navcomLegal=%d driving=%d homeDist=%d atShore=%d",
					house->ID, w, wave[w]->ID, Cell_X(lc2), Cell_Y(lc2), (int)wave[w]->Mission, cargo[w],
					Target_Legal(wave[w]->NavCom) ? 1 : 0, wave[w]->IsDriving ? 1 : 0, hd2,
					StratAmphibLstAtShore(wave[w]) ? 1 : 0);
			}
		}
	}

	// Pick (once) the shared enemy-bank discharge cell: a water cell touching
	// standable land near the enemy base, so Mission_Unload's Desired_Load_Dir
	// finds cells. Radius 15 - the enemy base might not have a perfect shore
	// cell right next to it, and the LSTs can sail a bit closer before unloading.
	// 27.12.2026: if the enemy base has no water anywhere near it (inland base
	// on a big landmass - the 27.12 game held in GUARD for a whole match), fall
	// back to the closest REACHABLE beachhead from the wave's own water network.
	if (st.waveCommitted && !Target_Legal(st.landing)) {
		int ex = 0, ey = 0;
		VesselClass* seedLst = wave[0];
		for (int w = 0; w < waveN; w++) {
			if (cargo[w] > 0) { seedLst = wave[w]; break; }
		}
		if (StratGetHouseBaseCell(enemy, ex, ey)) {
			CELL m = StratFindAmphibShoreCell(ex, ey, 15, house);
			if (m == 0) {
				m = StratFindReachableLandingCell(seedLst, ex, ey, mooreTgt[0]);
			}
			if (m) {
				st.landing = ::As_Target(m);
				StratLogInfo("AmphibOp: house=%d found landing cell (%d,%d) near enemy base (%d,%d)",
					house->ID, Cell_X(As_Cell(st.landing)), Cell_Y(As_Cell(st.landing)), ex, ey);
			}
		}
		// Per-LST discharge cells (28.12.2026): the whole fleet used to sail to
		// ONE cell and stack on the beach; the stacked craft's UNLOAD kept
		// aborting because every standable adjacent cell was occupied by the
		// sister's disembarking tanks (VesselClass::Desired_Load_Dir,
		// VESSEL.CPP:1721). Spread the fleet over distinct reachable shore
		// cells around the shared landing (st.landT[w]).
		if (Target_Legal(st.landing)) {
			CELL spots[STRAT_AMPH_MAX];
			CELL landingCell = As_Cell(st.landing);
			int spotN = StratCollectReachableShoreCells(landingCell, 8, spots, STRAT_AMPH_MAX, wave, waveN);
			bool spotUsed[STRAT_AMPH_MAX] = { false };
			CELL usedSpots[STRAT_AMPH_MAX];
			int usedSpotN = 0;
			for (int w = 0; w < waveN; w++) {
				st.landT[w] = TARGET_NONE;
				st.landWho[w] = TARGET_NONE;
				int pick = -1;
				// AIBoost 29.12.2026 (round 5): three-tier separation (>=3 ->
				// >=2 -> nearest), same rule the home mooring pool uses - the
				// 11:45 landing stacked (16,63)+(17,63) one cell apart and the
				// sisters' discharge cells contested each other's tank placement
				// (Mission_Unload re-attach flap, VESSEL.CPP:1923-1937).
				int pick3 = -1, pick3Dist = 0x7FFFFFFF;
				int pick2 = -1, pick2Dist = 0x7FFFFFFF;
				int fb = -1;
				int fbDist = 0x7FFFFFFF;
				for (int p = 0; p < spotN; p++) {
					if (spotUsed[p]) continue;
					int d = StratCellGridDist(Cell_X(spots[p]), Cell_Y(spots[p]),
						Cell_X(landingCell), Cell_Y(landingCell));
					if (d < fbDist) { fbDist = d; fb = p; }
					int minSep = 0x7FFFFFFF;
					for (int q = 0; q < usedSpotN; q++) {
						int sep = StratCellGridDist(Cell_X(spots[p]), Cell_Y(spots[p]),
							Cell_X(usedSpots[q]), Cell_Y(usedSpots[q]));
						if (sep < minSep) minSep = sep;
					}
					if (minSep >= 3 && d < pick3Dist) { pick3Dist = d; pick3 = p; }
					if (minSep >= 2 && d < pick2Dist) { pick2Dist = d; pick2 = p; }
				}
				if (pick3 >= 0) pick = pick3;
				else if (pick2 >= 0) pick = pick2;
				else pick = fb;
				if (pick < 0) continue;		// too few cells: share st.landing
				spotUsed[pick] = true;
				usedSpots[usedSpotN++] = spots[pick];
				st.landT[w] = ::As_Target(spots[pick]);
				st.landWho[w] = wave[w]->As_Target();
			}
		}
		if (!Target_Legal(st.landing)) {
			// No enemy-bank shore found yet: hold the wave, retry next tick.
			// Diagnostic: logged once per 30 s so the dead end is visible in
			// aiboost-action.log instead of failing silently.
			if (st.lastLogMs == 0) {
				st.lastLogMs = now;
			} else if ((LONG)(now - st.lastLogMs) >= 30000) {
				st.lastLogMs = 0;
				int ex2 = 0, ey2 = 0;
				StratGetHouseBaseCell(enemy, ex2, ey2);
				StratLogInfo("AmphibOp: house=%d wave(%d LSTs) no landing cell (enemy base (%d,%d), no reachable shore) - holding in GUARD",
					house->ID, waveN, ex2, ey2);
			}
			for (int w = 0; w < waveN; w++) {
				if (wave[w]->Mission != MISSION_GUARD) wave[w]->Assign_Mission(MISSION_GUARD);
			}
			return;
		}
	}

	// ---- per-LST orders --------------------------------------------------------
	for (int w = 0; w < waveN; w++) {
		VesselClass* lst = wave[w];
		CELL lc = Coord_Cell(lst->Center_Coord());
		int lx = Cell_X(lc);
		int ly = Cell_Y(lc);
		int maxP = lst->Class->Max_Passengers();
		TARGET lstTgt = lst->As_Target();

		// AIBoost 29.12.2026 (round 7): cargo-change tracker (committed phase
		// only). The 19:30 flip showed a STABLE cargo=2 that the engine cannot
		// leave UNLOAD from; a transient 2->0->2 (discharge + re-board) inside
		// the 5 s dump window would explain it. Log EVERY How_Many() change per
		// craft so the log shows whether cargo really stays 2 or pulses to 0
		// between ticks. seenWho guards against index shifts when the wave churns
		// (LSTs die / are force-built): a different craft in this slot just
		// re-baselines silently.
		if (st.waveCommitted) {
			if (st.seenWho[w] != lstTgt) {
				st.seenWho[w] = lstTgt;
				st.seenCargo[w] = cargo[w];
			} else if (st.seenCargo[w] != cargo[w]) {
				StratLogTransport("AmphibOp: house=%d CARGO-CHANGE LST id=%d pos(%d,%d) cargo %d->%d mission=%d queue=%d door(closed=%d open=%d) radio=%d",
					house->ID, lst->ID, lx, ly, st.seenCargo[w], cargo[w],
					(int)lst->Mission, (int)lst->MissionQueue,
					lst->Is_Door_Closed() ? 1 : 0, lst->Is_Door_Open() ? 1 : 0,
					lst->In_Radio_Contact() ? 1 : 0);
				st.seenCargo[w] = cargo[w];
			}
		}

		// A radio contact held by a tank that is no longer boarding THIS
		// craft would freeze every other poller on "standby" (VESSEL.CPP:
		// 1546-1570) and even blocks the unload door (VESSEL.CPP:1890 - the
		// UNLOADING state returns TICKS_PER_SECOND while In_Radio_Contact).
		// AIBoost 29.12.2026 (round 6, user: "все равно не очень высаживаются
		// танки"): a craft out of the gather phase AND still carrying cargo is
		// on TRANSIT / UNLOAD on the enemy bank, where a discharged tank stays
		// tethered to the craft (RADIO_TETHER, VESSEL.CPP:1909-1910) and parks
		// Mission_Unload in UNLOADING forever - the wave trickles one tank per
		// radio cycle. Force EVERY contact open there (beach=true) so the next
		// discharge unblocks immediately. At home (GATHER, or an empty craft
		// re-boarding stragglers) a legit ENTER partner stays valid and only
		// stale contacts are cut.
		StratAmphibBreakStaleContact(house, lst, st.waveCommitted && cargo[w] > 0);

		// AIBoost 29.12.2026 unload-speed fix (user: "podtuplivayut"): a
		// discharged tank gets MISSION_MOVE to the cell it ALREADY stands on
		// (VESSEL.CPP:1906-1907), so it parks on the placement cell and blocks
		// the next discharge - the wave unloads one tank per radio cycle. Point
		// every own combat vehicle within 8 cells of this LST at the enemy base
		// WHILE the craft is still unloading, so discharged tanks walk off the
		// beach immediately. Idempotent (already-attacking tanks are skipped)
		// and the target lookup is TTL-cached, so the per-tick call is cheap.
		if (st.waveCommitted && Target_Legal(st.landing)) {
			CELL lt = As_Cell(st.landing);
			if (StratCellGridDist(lx, ly, Cell_X(lt), Cell_Y(lt)) <= 10) {
				StratAmphibOrderDischargedToAttack(house, enemy, lc);
			}
		}

		// Sticky mooring home (relocation / reachable-shore rescue): drop it
		// when the sorted wave slot now holds a different craft.
		if (Target_Legal(st.homeT[w]) && st.homeWho[w] != lstTgt) {
			st.homeT[w] = TARGET_NONE;
			st.homeWho[w] = TARGET_NONE;
		}
		TARGET homeTgt = Target_Legal(st.homeT[w]) ? st.homeT[w] : mooreTgt[w];
		int homeDist = StratCellGridDist(lx, ly, Cell_X(As_Cell(homeTgt)), Cell_Y(As_Cell(homeTgt)));
		bool atHome = (homeDist <= 1);
		bool atShore = StratAmphibLstAtShore(lst);

		if (!st.waveCommitted) {
			// ---- GATHER ------------------------------------------------------
			// Boarding gate (28.12.2026 rewrite, user: "отправил 5 танков на 2
			// транспортах, а должен 10"): what tanks physically need is a craft
			// MOORED AGAINST STANDABLE LAND on OUR side of the water and
			// STATIONARY - being exactly on the assigned slot (atHome) is only
			// a tidiness rule. The old `!atHome || !atShore -> sail home` gate
			// let a craft that could not reach its slot (a sister blocking the
			// last cells; the engine clears the mooring NavCom only on EXACT
			// arrival) hover forever one cell short: no board orders for it,
			// the wave froze with "no boarders en route" and stall-committed
			// PARTIAL with tanks still standing at the factory. See
			// StratAmphibGatherGate: a craft stopped 1-3 cells off its slot is
			// pinned after 20 s and boards from there; a craft on the enemy
			// bank still sails home.
			// Over-ordering is throttled INSIDE StratAmphibLoadLST (toOrder =
			// freeSlots - enRoute), so fresh orders only revive idle/rejected
			// tanks and never double-order walkers. The 8 s reposition grace
			// lets moved boarders walk to their fresh approach cell before the
			// handshake retries.
			int gate = StratAmphibGatherGate(house, st, w, wave, waveN, lst, homeTgt,
					homeDist, atHome, atShore, now, Cell_X(dc), Cell_Y(dc));
			// AIBoost 29.12.2026 (round 5): the 11:45 test issued 760 board
			// orders yet sampled entering == 0 with 220 clean tanks - boarders
			// drop out of ENTER within seconds and the idle dump (pos /
			// navcomLegal / mission only) cannot say WHY. Dump the full engine
			// state per craft every 5 s during GATHER: door states / radio
			// partner / entering count / the Desired_Load_Dir staging-cell
			// result for the nearest candidate (freeCell == 0 = no tank can
			// reach the craft, the OVER_OUT branch of VESSEL.CPP:1595) / the
			// gate verdict - one run pinpoints the dead branch.
			if (st.gatherDiagMs[w] == 0) {
				st.gatherDiagMs[w] = now;
			} else if ((LONG)(now - st.gatherDiagMs[w]) >= 5000) {
				st.gatherDiagMs[w] = now;
				UnitClass* cand = NULL;
				int candDist = 0x7FFFFFFF;
				for (int i = 0; i < Units.Count(); i++) {
					UnitClass* u = Units.Ptr(i);
					if (!StratAmphibIsBoardCandidate(house, u, wave, waveN)) continue;
					CELL uc = Coord_Cell(u->Center_Coord());
					int d = StratCellGridDist(Cell_X(uc), Cell_Y(uc), lx, ly);
					if (d < candDist) { candDist = d; cand = u; }
				}
				CELL dldCell = 0;
				lst->Desired_Load_Dir(cand, dldCell);
				int enRoute = 0;
				for (int i = 0; i < Units.Count(); i++) {
					UnitClass* u = Units.Ptr(i);
					if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
					if (u->Mission == MISSION_ENTER && u->ArchiveTarget == lstTgt) enRoute++;
				}
				TechnoClass* rp = lst->In_Radio_Contact() ? lst->Contact_With_Whom() : NULL;
				StratLogTransport("AmphibOp: house=%d GATHER-state LST(%d,%d) id=%d cargo=%d gate=%d mission=%d queue=%d drive=%d rot=%d door(closed=%d open=%d opening=%d closing=%d) navcomLegal=%d radio=%d partner(rtti=%d mission=%d tethered=%d) entering=%d candDist=%d freeCell=%d homeDist=%d atShore=%d",
					house->ID, lx, ly, lst->ID, cargo[w], gate, (int)lst->Mission, (int)lst->MissionQueue,
					lst->IsDriving ? 1 : 0, lst->IsRotating ? 1 : 0,
					lst->Is_Door_Closed() ? 1 : 0, lst->Is_Door_Open() ? 1 : 0,
					lst->Is_Door_Opening() ? 1 : 0, lst->Is_Door_Closing() ? 1 : 0,
					Target_Legal(lst->NavCom) ? 1 : 0, rp != NULL ? 1 : 0,
					rp != NULL ? (int)rp->What_Am_I() : -1,
					rp != NULL ? (int)rp->Mission : -1,
					(rp != NULL && rp->IsTethered) ? 1 : 0,
					enRoute, cand != NULL ? candDist : -1, dldCell != 0 ? 1 : 0,
					homeDist, atShore ? 1 : 0);
			}
			if (gate == STRAT_AMPH_BOARD && cargo[w] < maxP && !graceActive) {
				int freeSlots = maxP - cargo[w];
				st.gatherOrders += StratAmphibLoadLST(house, st, w, lst, freeSlots, wave, waveN);
			}
			continue;
		}

		// ---- COMMITTED: TRANSIT + UNLOAD --------------------------------------
		if (cargo[w] <= 0) {
			// Discharged (or never loaded): sail home empty for the next cycle;
			// an empty craft moored at home keeps boarding so a straggler can
			// still fill up and join the next wave. Same blocked-approach
			// tolerance as GATHER (StratAmphibGatherGate) - a returning craft
			// stopped one-to-three cells short of its slot pins after 20 s
			// instead of hovering forever (28.12.2026).
			if (StratAmphibGatherGate(house, st, w, wave, waveN, lst, homeTgt,
					homeDist, atHome, atShore, now, Cell_X(dc), Cell_Y(dc)) == STRAT_AMPH_BOARD
				&& !graceActive) {
				int freeSlots = maxP - cargo[w];
				if (freeSlots > 0) {
					StratAmphibLoadLST(house, st, w, lst, freeSlots, wave, waveN);
				}
			}
			continue;
		}

		// Per-LST discharge cell (st.landT[w], 28.12.2026): distinct reachable
		// shore cells around the shared landing keep the fleet from stacking on
		// one beach cell (stacked craft could not unload - every standable
		// adjacent cell was taken by the sister's tanks).
		if (Target_Legal(st.landT[w]) && st.landWho[w] != lstTgt) {
			st.landT[w] = TARGET_NONE;
			st.landWho[w] = TARGET_NONE;
		}
		TARGET landTgt = Target_Legal(st.landT[w]) ? st.landT[w] : st.landing;
		int landDist = StratCellGridDist(lx, ly, Cell_X(As_Cell(landTgt)), Cell_Y(As_Cell(landTgt)));
		bool landShore = StratAmphibLstAtShore(lst);
		if (landDist > 1 || !landShore) {
			// Sail to the landing cell. Re-destine only while NOT already
			// unloading - interrupting an open-door unload closes the door on
			// the cargo.
			if (st.sailTgt[w] != landTgt) {
				st.sailTgt[w] = landTgt;
				st.sailMs[w] = now;
			}
			// AIBoost 29.12.2026 (round 8): also hold off while an UNLOAD is
			// ALREADY QUEUED (MissionQueue == UNLOAD). Assign_Mission is a
			// single-slot queue overwrite: with Mission == GUARD/MOVE a fresh
			// Assign_Mission(MISSION_MOVE) here would replace the queued UNLOAD
			// with MOVE and the craft would sail on without ever unloading. The
			// UNLOAD branch re-queues the order the moment the craft is at the
			// bank again, so skipping the re-task loses nothing.
			if (lst->Mission != MISSION_UNLOAD && lst->MissionQueue != MISSION_UNLOAD
				&& lst->NavCom != landTgt) {
				lst->Assign_Destination(landTgt);
				lst->Assign_Mission(MISSION_MOVE);
			}
			if (lst->IsDriving) {
				st.sailMs[w] = now;			// under way = progress
			} else if (lst->Mission != MISSION_UNLOAD && lst->MissionQueue != MISSION_UNLOAD
				&& (LONG)(now - st.sailMs[w]) >= 10000) {
				// Stopped short of the enemy-bank cell (occupied by another ship
				// / unreachable): try another reachable shore cell near the
				// shared landing instead of sitting there forever.
				CELL spots[STRAT_AMPH_MAX];
				int spotN = StratCollectReachableShoreCells(As_Cell(st.landing), 10, spots,
					STRAT_AMPH_MAX, wave, waveN);
				CELL curLand = As_Cell(landTgt);
				int best = -1;
				int bestDist = 0x7FFFFFFF;
				for (int p = 0; p < spotN; p++) {
					if (Cell_X(spots[p]) == Cell_X(curLand) && Cell_Y(spots[p]) == Cell_Y(curLand)) continue;
					bool sisterOn = false;
					for (int v = 0; v < waveN; v++) {
						if (wave[v] == NULL || wave[v] == lst) continue;
						CELL vc = Coord_Cell(wave[v]->Center_Coord());
						if (Cell_X(vc) == Cell_X(spots[p]) && Cell_Y(vc) == Cell_Y(spots[p])) { sisterOn = true; break; }
					}
					if (sisterOn) continue;
					int d = StratCellGridDist(lx, ly, Cell_X(spots[p]), Cell_Y(spots[p]));
					if (d < bestDist) { bestDist = d; best = p; }
				}
				if (best >= 0) {
					st.landT[w] = ::As_Target(spots[best]);
					st.landWho[w] = lstTgt;
					st.sailTgt[w] = st.landT[w];
					st.sailMs[w] = now;
					lst->Assign_Destination(st.landT[w]);
					lst->Assign_Mission(MISSION_MOVE);
					StratLogTransport("AmphibOp: house=%d LST(%d,%d) cannot reach landing cell (%d,%d) - new landing cell (%d,%d)",
						house->ID, lx, ly, Cell_X(curLand), Cell_Y(curLand),
						Cell_X(spots[best]), Cell_Y(spots[best]));
				} else {
					st.sailMs[w] = now;		// no alternative: retry later
				}
			}
		} else {
			st.sailTgt[w] = TARGET_NONE;
			st.sailMs[w] = 0;
			// At the enemy bank, moored against standable land: unload. The
			// vanilla engine owns the door / staging / re-attach state machine
			// (VesselClass::Mission_Unload, VESSEL.CPP:1832).
			//
			// AIBoost 29.12.2026 (round 5): the 11:45 test ordered UNLOAD every
			// 1-3 s yet cargo never dropped, with two distinct stalls in the log:
			// craft snapping back to GUARD(5) ((16,63)/(20,63)) and craft stuck in
			// UNLOAD(15) without discharging ((17,63)/(17,65)/(19,65)). The engine
			// only COMMENCEs a queued mission when !IsDriving && Is_Door_Closed()
			// (VESSEL.CPP:654/720); a door left open by the boarding phase (the
			// auto-close at 711 is vetoed by any lingering ENTER poller answering
			// RADIO_TRYING_TO_LOAD) freezes the craft in GUARD while we re-order.
			// Mission_Unload additionally parks on INITIAL_CHECK while
			// Desired_Load_Dir finds no standable neighbour (1850-1861) and
			// re-attaches a passenger it cannot place (1923-1937). None of that is
			// visible from the mission field alone, so dump the full engine state
			// per craft every 5 s while it sits here with cargo, shut a stray open
			// door, and hold the order until the craft has actually stopped.
			bool lstDriving = (lst->IsDriving != 0);
			bool doorClosed = lst->Is_Door_Closed();
			if (st.unloadDiagMs[w] == 0) {
				st.unloadDiagMs[w] = now;
			} else if ((LONG)(now - st.unloadDiagMs[w]) >= 5000) {
				st.unloadDiagMs[w] = now;
				CELL dldCell = 0;
				lst->Desired_Load_Dir(NULL, dldCell);
				StratLogTransport("AmphibOp: house=%d UNLOAD-state LST(%d,%d) id=%d cargo=%d mission=%d queue=%d status=%d height=%d str=%d drive=%d rot=%d door(closed=%d open=%d opening=%d closing=%d) radio=%d freeCell=%d navcomLegal=%d team=%d",
					house->ID, lx, ly, lst->ID, cargo[w], (int)lst->Mission, (int)lst->MissionQueue,
					(int)lst->Status, (int)lst->Height, lst->Strength,
					lstDriving ? 1 : 0, lst->IsRotating ? 1 : 0,
					doorClosed ? 1 : 0, lst->Is_Door_Open() ? 1 : 0,
					lst->Is_Door_Opening() ? 1 : 0, lst->Is_Door_Closing() ? 1 : 0,
					lst->In_Radio_Contact() ? 1 : 0, dldCell != 0 ? 1 : 0,
					Target_Legal(lst->NavCom) ? 1 : 0, lst->Team.Is_Valid() ? 1 : 0);
			}
			// AIBoost 30.12.2026 (round 12, Fix B): UNLOAD-jam re-destine. The
			// 11:11 test froze LST id=5 at the landing cell with cargo=5 and
			// freeCell=0 for minutes: Desired_Load_Dir finds no free adjacent
			// land cell (the beachhead clogged with wave-1 landed tanks), the
			// engine parks Mission_Unload on INITIAL_CHECK and NOTHING re-destines
			// the craft - only the 90 s force-rescue (below) would save it. After
			// 20 s with no free adjacent cell and the craft stationary, move it to
			// a fresh reachable shore cell that has a standable AND unoccupied
			// neighbour; the arrival re-issues UNLOAD from there.
			if (cargo[w] > 0 && !lstDriving && Target_Legal(st.landing)) {
				CELL dldJam = 0;
				lst->Desired_Load_Dir(NULL, dldJam);
				if (dldJam != 0) {
					st.unloadJamMs[w] = 0;		// unloadable: not jammed
				} else if (st.unloadJamMs[w] == 0) {
					st.unloadJamMs[w] = now;		// start the jam window
				} else if ((LONG)(now - st.unloadJamMs[w]) >= 20000) {
					static const int dx8j[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
					static const int dy8j[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
					CELL spots[STRAT_AMPH_MAX];
					int spotN = StratCollectReachableShoreCells(As_Cell(st.landing), 10, spots,
						STRAT_AMPH_MAX, wave, waveN);
					CELL curLand = As_Cell(st.landing);
					int best = -1;
					for (int p = 0; p < spotN; p++) {
						int px = Cell_X(spots[p]);
						int py = Cell_Y(spots[p]);
						if (px == Cell_X(curLand) && py == Cell_Y(curLand)) continue;	// the jammed cell itself
						bool sisterTaken = false;
						for (int v = 0; v < waveN; v++) {	// a sister's fresh discharge cell
							if (v == w || !Target_Legal(st.landT[v])) continue;
							CELL vc = As_Cell(st.landT[v]);
							if (Cell_X(vc) == px && Cell_Y(vc) == py) { sisterTaken = true; break; }
						}
						if (sisterTaken) continue;
						if (!StratAmphibLandingCellOnFarSide(house, px, py)) continue;
						bool freeStand = false;
						for (int k = 0; k < 8; k++) {
							int nx = px + dx8j[k];
							int ny = py + dy8j[k];
							if (!StratAmphibCellTankStandable(nx, ny)) continue;
							if (Map[XY_Cell(nx, ny)].Cell_Techno() != NULL) continue;	// tank parked there
							freeStand = true;
							break;
						}
						if (freeStand) { best = p; break; }
					}
					if (best >= 0) {
						st.landT[w] = spots[best];
						st.landWho[w] = lstTgt;
						st.sailTgt[w] = TARGET_NONE;		// sail branch re-destines to the new cell
						st.unloadJamMs[w] = 0;
						lst->Assign_Destination(st.landT[w]);
						lst->Assign_Mission(MISSION_MOVE);
						StratLogTransport("AmphibOp: house=%d LST(%d,%d) id=%d UNLOAD jammed 20 s (freeCell=0, cargo=%d) - re-destined to fresh shore cell (%d,%d)",
							house->ID, lx, ly, lst->ID, cargo[w], Cell_X(spots[best]), Cell_Y(spots[best]));
					} else {
						st.unloadJamMs[w] = now;			// nothing free in range: restart the window
					}
				}
			} else {
				st.unloadJamMs[w] = 0;
			}
			// Shut a stray open door so the Commence gate can fire; never touch a
			// craft that is already unloading (its door is mid-cycle).
			if (!doorClosed && lst->Mission != MISSION_UNLOAD) {
				lst->LST_Close_Door();
			}
			if (!lstDriving && lst->Mission != MISSION_UNLOAD) {
				// AIBoost 29.12.2026 (round 7): full post-flip snapshot. The 19:30
				// test showed mission=5 queue=-1 cargo=2 door closed freeCell=1
				// every 1-2 s - a state Mission_Unload cannot legitimately leave
				// from (both GUARD paths need How_Many()==0). This line fires every
				// tick while the craft sits at the landing cell OUT of UNLOAD, so it
				// IS the flip snapshot at 1-2 s resolution: Height/Strength rule out
				// the MissionClass::AI early-return (MISSION.CPP:221) and the
				// Strength gate; Status/door/rot show whether the VesselClass::AI
				// Commence gate (!IsDriving && Is_Door_Closed, VESSEL.CPP:654/720)
				// could fire; the partner exposes a lingering discharged/tethered
				// tank; freeCell re-confirms Desired_Load_Dir at order time.
				int navX = -1, navY = -1;
				if (lst->NavCom != TARGET_NONE) {
					CELL nc = As_Cell(lst->NavCom);
					navX = Cell_X(nc);
					navY = Cell_Y(nc);
				}
				TechnoClass* op = lst->In_Radio_Contact() ? lst->Contact_With_Whom() : NULL;
				CELL dldOrd = 0;
				lst->Desired_Load_Dir(NULL, dldOrd);
				StratLogTransport("AmphibOp: house=%d LST(%d,%d) id=%d at landing cell (%d,%d), ordering UNLOAD (cargo=%d) pre: mission=%d queue=%d status=%d height=%d str=%d drive=%d rot=%d door(closed=%d open=%d opening=%d closing=%d) radio=%d partner(rtti=%d mission=%d tethered=%d) freeCell=%d navcom=(%d,%d)",
					house->ID, lx, ly, lst->ID, Cell_X(As_Cell(landTgt)), Cell_Y(As_Cell(landTgt)), cargo[w],
					(int)lst->Mission, (int)lst->MissionQueue, (int)lst->Status,
					(int)lst->Height, lst->Strength, lstDriving ? 1 : 0, lst->IsRotating ? 1 : 0,
					doorClosed ? 1 : 0, lst->Is_Door_Open() ? 1 : 0,
					lst->Is_Door_Opening() ? 1 : 0, lst->Is_Door_Closing() ? 1 : 0,
					lst->In_Radio_Contact() ? 1 : 0,
					op != NULL ? (int)op->What_Am_I() : -1,
					op != NULL ? (int)op->Mission : -1,
					(op != NULL && op->IsTethered) ? 1 : 0,
					dldOrd != 0 ? 1 : 0, navX, navY);
				lst->Assign_Mission(MISSION_UNLOAD);
				st.orderedUnloadMs[w] = now;
				// Post-order confirmation: the queue MUST read MISSION_UNLOAD here.
				// If it does not, Assign_Mission was a no-op or the queue was
				// overwritten inside this same tick - the flipper is then in our own
				// code path, not the engine's.
				StratLogTransport("AmphibOp: house=%d LST id=%d post-order UNLOAD queue=%d mission=%d",
					house->ID, lst->ID, (int)lst->MissionQueue, (int)lst->Mission);
			}
		}
	}

	// ---- wave diagnostics + release --------------------------------------------
	if (!st.waveCommitted) {
		// GATHER: loading-progress watchdog and the boarder-jitter fix.
		if (totalCargo != st.lastCargo) {
			st.stuckSinceMs = 0;				// cargo attached - progress
		} else if (boarders > 0 && !graceActive) {
			if (st.stuckSinceMs == 0) {
				st.stuckSinceMs = now;
			} else if ((LONG)(now - st.stuckSinceMs) >= 30000) {
				// 27.12.2026 jitter fix: boarders have been walking / flapping
				// for 30 s without anything attaching. Move every boarder to a
				// fresh approach cell next to its LST; the 8 s grace lets them
				// walk, then StratAmphibLoadLST retries the handshake.
				// 28.12.2026: also relocate the STUCK CRAFT itself to a free
				// spread mooring slot (StratAmphibRelocateStuckLSTs) - moving
				// boarders cannot reset the LST side of the docking handshake.
				// A reposition that yields no cargo gain counts toward the
				// dead-handshake commit streak (repositionFails >= 2).
				int moved = StratAmphibRepositionBoarders(house, wave, waveN);
				int relocated = StratAmphibRelocateStuckLSTs(house, wave, waveN, pool, poolN, st);
				if (totalCargo > st.lastRepositionCargo) {
					st.repositionFails = 0;
				} else {
					st.repositionFails++;
				}
				st.lastRepositionCargo = totalCargo;
				st.loadAttempts++;
				st.stuckSinceMs = 0;
				st.repositionMs = now;
				StratLogTransport("AmphibOp: house=%d loading stuck (cargo %d/%d, %d boarders) - repositioned %d, relocated %d, retrying boarding (attempt %ld, fail streak %d)",
					house->ID, totalCargo, totalMax, boarders, moved, relocated, (long)st.loadAttempts, st.repositionFails);
				// Per-LST snapshot so a recurring stall is diagnosable from the
				// log alone: position, mission, cargo, whether a stale mooring
				// NavCom still blocks RADIO_DOCKING, the home/shore flags the
				// GATHER phase keys on, and the mooring pool size (a pool smaller
				// than the wave forces slot sharing -> blocked crafts).
				StratLogTransport("AmphibOp: house=%d stuck wave: %d LST(s), mooring pool %d cell(s)", house->ID, waveN, poolN);
				for (int w = 0; w < waveN; w++) {
					CELL lc2 = Coord_Cell(wave[w]->Center_Coord());
					int hd = StratCellGridDist(Cell_X(lc2), Cell_Y(lc2),
						Cell_X(As_Cell(mooreTgt[w])), Cell_Y(As_Cell(mooreTgt[w])));
					StratLogTransport("AmphibOp: house=%d   LST#%d pos(%d,%d) mission=%d cargo=%d navcomLegal=%d homeDist=%d atShore=%d",
						house->ID, w, Cell_X(lc2), Cell_Y(lc2), (int)wave[w]->Mission, cargo[w],
						Target_Legal(wave[w]->NavCom) ? 1 : 0, hd,
						StratAmphibLstAtShore(wave[w]) ? 1 : 0);
				}
			}
		} else if (boarders == 0) {
			st.stuckSinceMs = 0;
			// Nothing boarding at all: once per 30 s so an idle wave stays
			// visible in the log. The funnel breakdown says whether eligible
			// tanks exist at all (clean > 0 with board orders flowing = the
			// engine/mooring eats the orders; clean == 0 = every tank is busy
			// somewhere else) - the 28.12 PARTIAL-commit mystery in one line.
			if (st.lastLogMs == 0) {
				st.lastLogMs = now;
			} else if ((LONG)(now - st.lastLogMs) >= 30000) {
				st.lastLogMs = 0;
				StratBoardFunnel funnel = StratCountBoardFunnel(house, wave, waveN);
				StratLogTransport("AmphibOp: house=%d wave idle (cargo %d/%d, no boarders en route, board orders %ld; combat %d: clean %d harv %d attached %d entering %d attacking %d)",
					house->ID, totalCargo, totalMax, (long)st.gatherOrders, funnel.combat,
					funnel.clean, funnel.harv, funnel.attached, funnel.entering, funnel.attacking);
				// AIBoost 29.12.2026: per-LST readiness snapshot - "orders flow but
				// entering 0" needs to say WHICH craft eats them: a moored craft
				// with free slots and a legal NavCom answers RADIO_NEGATIVE to every
				// poll (the 29.12 dead-handshake signature), a full craft just
				// rejects. free=0 everywhere with entering 0 = orders went elsewhere.
				for (int w = 0; w < waveN; w++) {
					CELL lc3 = Coord_Cell(wave[w]->Center_Coord());
					StratLogTransport("AmphibOp: house=%d   idle LST#%d pos(%d,%d) free=%d navcomLegal=%d mission=%d cargo=%d",
						house->ID, w, Cell_X(lc3), Cell_Y(lc3),
						wave[w]->Class->Max_Passengers() - cargo[w],
						Target_Legal(wave[w]->NavCom) ? 1 : 0, (int)wave[w]->Mission, cargo[w]);
				}
			}
		}
		st.lastCargo = totalCargo;
		return;
	}

	st.lastCargo = totalCargo;

	// UNLOAD-stuck window (wave level): any craft unloading with cargo left.
	bool anyUnloading = false;
	for (int w = 0; w < waveN; w++) {
		if (wave[w]->Mission == MISSION_UNLOAD && cargo[w] > 0) { anyUnloading = true; break; }
	}
	if (anyUnloading) {
		if (st.loadSinceMs == 0) {
			st.loadSinceMs = now;			// start the unload-stuck window
		} else if ((LONG)(now - st.loadSinceMs) >= 20000) {
			StratLogTransport("AmphibOp: house=%d UNLOAD stuck (wave cargo=%d, 20s elapsed) - no suitable adjacent cell?",
				house->ID, totalCargo);
			st.loadSinceMs = 0;
		}
	} else {
		st.loadSinceMs = 0;
	}

	// Release: every craft empty -> the discharged tanks attack the player base,
	// the wave state resets and the fleet sails home to reload (next cycle).
	bool allEmpty = true;
	for (int w = 0; w < waveN; w++) {
		if (cargo[w] > 0) { allEmpty = false; break; }
	}
	// AIBoost 29.12.2026 (round 8): cargo-stall rescue. A committed craft that
	// cannot discharge (every standable neighbour taken by a sister's tanks, or
	// the UNLOAD->GUARD flip) keeps cargo > 0 forever; allEmpty then never fires
	// and the NEXT wave never loads (user 21:21 "не загружает следующую волну,
	// танков огромное количество"). If a craft is already within 2 cells of the
	// landing cell and the wave's total cargo has not moved for 90 s, force the
	// release anyway: the stranded tanks are ordered to attack (they are behind
	// enemy lines regardless) and the craft sails home to reload next cycle. The
	// window only counts once a craft has ARRIVED at the landing, so a wave still
	// in transit is never abandoned.
	bool forceRescue = false;
	if (st.waveCommitted && totalCargo > 0 && Target_Legal(st.landing)) {
		CELL landCellR = As_Cell(st.landing);
		bool craftAtLanding = false;
		for (int w = 0; w < waveN; w++) {
			CELL wc = Coord_Cell(wave[w]->Center_Coord());
			if (StratCellGridDist(Cell_X(wc), Cell_Y(wc), Cell_X(landCellR), Cell_Y(landCellR)) <= 2) {
				craftAtLanding = true; break;
			}
		}
		if (craftAtLanding) {
			if (totalCargo != st.rescueCargo) {
				st.rescueCargo = totalCargo;
				st.rescueSinceMs = now;
			} else if (st.rescueSinceMs != 0 && (LONG)(now - st.rescueSinceMs) >= 90000) {
				forceRescue = true;
			}
		} else {
			st.rescueSinceMs = 0;			// still in transit: do not count the window
		}
	} else {
		st.rescueSinceMs = 0;
		st.rescueCargo = totalCargo;
	}
	// AIBoost 30.12.2026 (round 10): the release gate below is cargo-only -
	// an EMPTY committed wave (the reload-freeze escape, 120 s) would release
	// on the VERY tick it commits (allEmpty is already true with zero cargo),
	// so the fleet would never sail and the op would reset-loop gather->commit
	// ->release forever. Require the craft to ARRIVE at the landing (within
	// the 8-cell release radius) before an empty wave releases. A wave that
	// ever carried cargo can only be empty AFTER discharging at the landing,
	// so the gate never delays a normal release.
	bool emptyReleaseOk = true;
	if (allEmpty && totalCargo == 0 && Target_Legal(st.landing)) {
		CELL landCellE = As_Cell(st.landing);
		emptyReleaseOk = false;
		for (int w = 0; w < waveN; w++) {
			CELL wc = Coord_Cell(wave[w]->Center_Coord());
			if (StratCellGridDist(Cell_X(wc), Cell_Y(wc), Cell_X(landCellE), Cell_Y(landCellE)) <= 8) {
				emptyReleaseOk = true;
				break;
			}
		}
	}
	if ((allEmpty && emptyReleaseOk) || forceRescue) {
		if (Target_Legal(st.landing)) {
			CELL landCell = As_Cell(st.landing);
			for (int w = 0; w < waveN; w++) {
				CELL wc = Coord_Cell(wave[w]->Center_Coord());
				if (StratCellGridDist(Cell_X(wc), Cell_Y(wc), Cell_X(landCell), Cell_Y(landCell)) <= 8) {
					StratAmphibOrderDischargedToAttack(house, enemy, wc);
				}
			}
		}
		st.waveCommitted = false;
		st.landing = TARGET_NONE;
		st.noProgressMs = 0;
		st.gatherSinceMs = 0;
		st.stuckSinceMs = 0;
		st.repositionMs = 0;
		st.loadSinceMs = 0;
		st.lastCargo = 0;
		st.repositionFails = 0;
		st.lastRepositionCargo = 0;
		st.emptyStallMs = 0;
		st.emptyRelocMs = 0;
		for (int i = 0; i < STRAT_AMPH_MAX; i++) {
			st.stuckTgt[i] = TARGET_NONE; st.stuckMs[i] = 0;
			st.homeT[i] = TARGET_NONE; st.homeWho[i] = TARGET_NONE;
			st.sailTgt[i] = TARGET_NONE; st.sailMs[i] = 0;
			st.landT[i] = TARGET_NONE; st.landWho[i] = TARGET_NONE;
			st.relocFromT[i] = TARGET_NONE; st.relocToT[i] = TARGET_NONE; st.relocN[i] = 0;
			// AIBoost 30.12.2026 (round 10): the discharge reset cleared every
			// per-slot tracker EXCEPT the round-9 staged pipeline - a tank
			// staged for the discharged wave kept its slot record into the
			// reload gather (stale stagedT[w] blocked the fresh designation of
			// that craft's slot until the 20 s timer or a ringDeparture cleared
			// it). Clear it with the rest.
			st.stagedT[i] = TARGET_NONE; st.stagedMs[i] = 0; st.stagedLogMs[i] = 0;
			// AIBoost 30.12.2026 (round 12): same hole for the round-12
			// designation table and the unload-jam window - the discharged
			// wave's records must not shield tanks from the vanilla sweeps
			// during the home voyage / fresh gather.
			st.desTank[i] = NULL; st.desId[i] = 0; st.desMs[i] = 0; st.desWho[i] = TARGET_NONE;
			st.unloadJamMs[i] = 0;
		}
		StratLogTransport("AmphibOp: house=%d wave discharged (%d LSTs) - fleet sailing home to reload",
			house->ID, waveN);
	}
}

//----------------------------------------------------------------------------
// AIBoost 27.12.2026 - conditional LST-production gate (user: "три минуты
// слишком много. Транспорт надо строить, если есть танки, которые остались на
// острове и не могут двигаться, а кораблей достаточно, больше чем у противника
// или они далеко").
//
// Land-mass mask around OUR base, computed once per match with a BFS over
// passable land (same water definition as StratLandPathExists). Units standing
// on a masked cell are on the home island - with water-separated bases they
// can NEVER reach the enemy without a fleet, so every combat vehicle there is
// a stranded boarder candidate ("танки, которые остались на острове и не могут
// двигаться").
//----------------------------------------------------------------------------
static int g_IslandMaskMatchId = -1;
static int g_IslandMaskBaseX = -1;
static int g_IslandMaskBaseY = -1;
static std::vector<char> g_IslandMask;

static bool StratHomeIslandMask(HouseClass* house, int bx, int by)
{
	long cur = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	if (g_IslandMaskMatchId == cur && g_IslandMaskBaseX == bx &&
		g_IslandMaskBaseY == by && !g_IslandMask.empty()) {
		return true;
	}

	long mapW = (Map.MapCellWidth > 0) ? (long)Map.MapCellWidth : 0L;
	long mapH = (Map.MapCellHeight > 0) ? (long)Map.MapCellHeight : 0L;
	if (mapW <= 0 || mapH <= 0) return false;
	int ox = (int)Map.MapCellX;
	int oy = (int)Map.MapCellY;

	auto passable = [&](int x, int y) -> bool {
		if (x < ox || y < oy || x >= ox + (int)mapW || y >= oy + (int)mapH) return false;
		LandType land = Map[XY_Cell(x, y)].Land_Type();
		return land != LAND_WATER && land != LAND_RIVER &&
			land != LAND_ROCK && land != LAND_WALL && land != LAND_NONE;
	};

	int sxr = bx - ox, syr = by - oy;
	if (sxr < 0 || syr < 0 || sxr >= (int)mapW || syr >= (int)mapH) return false;

	std::vector<char> mask((size_t)mapW * (size_t)mapH, 0);
	std::vector<int> queue;
	queue.reserve((size_t)mapW * (size_t)mapH / 4 + 16);
	mask[syr * (int)mapW + sxr] = 1;
	queue.push_back(syr * (int)mapW + sxr);
	static const int dx[4] = { 1, -1, 0, 0 };
	static const int dy[4] = { 0, 0, 1, -1 };
	for (size_t head = 0; head < queue.size(); head++) {
		int curIdx = queue[head];
		int cx = curIdx % (int)mapW;
		int cy = curIdx / (int)mapW;
		for (int k = 0; k < 4; k++) {
			int nx = cx + dx[k];
			int ny = cy + dy[k];
			if (nx < 0 || ny < 0 || nx >= (int)mapW || ny >= (int)mapH) continue;
			if (!passable(ox + nx, oy + ny)) continue;
			int idx = ny * (int)mapW + nx;
			if (mask[idx]) continue;
			mask[idx] = 1;
			queue.push_back(idx);
		}
	}

	g_IslandMask.swap(mask);
	g_IslandMaskMatchId = (int)cur;
	g_IslandMaskBaseX = bx;
	g_IslandMaskBaseY = by;
	return true;
}

// True when the home-island tanks still NEED the fleet AND the naval situation
// is safe enough to send more LSTs in:
//  - stranded > 0: own alive combat vehicles stand on the home island;
//  - safe: our vessel count exceeds the enemy's, OR the enemy has no vessels,
//    OR the nearest enemy vessel is far from our base (>= 20 cells).
// Any failure -> false: the dock should spend its time on other naval units.
static bool StratAmphibNeedsTransports(HouseClass* house, HouseClass* enemy,
	int& strandedOut, int& myShipsOut, int& enemyShipsOut, int& enemyDistOut)
{
	strandedOut = 0;
	myShipsOut = 0;
	enemyShipsOut = 0;
	enemyDistOut = 9999;

	int bx = 0, by = 0;
	if (!StratGetHouseBaseCell(house, bx, by)) return false;
	if (!StratHomeIslandMask(house, bx, by)) return false;

	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (!StratIsCombatVehicle(u->Class->Type)) continue;
		CELL uc = Coord_Cell(u->Center_Coord());
		int ux = Cell_X(uc) - (int)Map.MapCellX;
		int uy = Cell_Y(uc) - (int)Map.MapCellY;
		if (ux < 0 || uy < 0 ||
			ux >= (int)Map.MapCellWidth || uy >= (int)Map.MapCellHeight) continue;
		if (g_IslandMask[uy * (int)Map.MapCellWidth + ux]) strandedOut++;
	}

	for (int i = 0; i < Vessels.Count(); i++) {
		VesselClass* v = Vessels.Ptr(i);
		if (!StratObjectAlive(v) || v->IsInLimbo) continue;
		if (StratHouseOf(v) == house) {
			myShipsOut++;
		} else if (enemy != NULL && StratHouseOf(v) == enemy) {
			enemyShipsOut++;
			int d = StratCellGridDist(Cell_X(Coord_Cell(v->Center_Coord())),
				Cell_Y(Coord_Cell(v->Center_Coord())), bx, by);
			if (d < enemyDistOut) enemyDistOut = d;
		}
	}

	bool safe = (myShipsOut > enemyShipsOut) || (enemyShipsOut == 0) ||
		(enemyDistOut >= 20);
	return (strandedOut > 0) && safe;
}

//----------------------------------------------------------------------------
// Gate for HouseClass::AI_Vessel (HOUSE.CPP): true while this AI house should
// keep forcing LST production for the amphib op - water-separated bases, a
// live shipyard and the LST build not banned by the production watchdog.
// After a TOTAL LST loss the gate turns CONDITIONAL (user 27.12: "три минуты
// слишком много"): force-build only while StratAmphibNeedsTransports says the
// stranded home-island tanks still need a fleet and our naval situation is
// safe (more vessels than the enemy, or the enemy fleet is far). hadLst keeps
// the fresh-match case open: before the FIRST LST ever exists the gate must
// not defer (the op would never build a transport at all).
//----------------------------------------------------------------------------
bool LLMStrategist_AmphibOpArmed(HouseClass* house)
{
	if (house == NULL || house->IsHuman) return false;
	if (!Rule.AIUseLLM) return false;
	if (!LLMStrategist_BasesWaterSeparated(house)) return false;
	// 29.12.2026: naval dock = shipyard (Allies) OR sub pen (Soviets); the
	// old SHIP_YARD-only check made the gate invisible to the whole USSR side.
	if (StratFindNavalDock(house) == NULL) return false;
	if (house->Is_Vessel_Build_Banned(VESSEL_TRANSPORT)) return false;

	// AIBoost 30.12 (SPEC 2026-12-29 R4): river map WITHOUT a water crossing -
	// the water flood never leaves our bank, so any "landing" would beach the
	// wave on our own doorstep (28.12 game: every landing cell on the HOME
	// shore while the enemy base sat across the river). Disarm: no force-built
	// LSTs, the ground wave handles the map instead (a bridge there means
	// BasesWaterSeparated is already false and we never get here).
	if (!StratFarShoreWaterReachable(house)) {
		static DWORD lastNoFarLog[HOUSE_COUNT] = {};
		int nid = house->ID;
		if (nid >= 0 && nid < (int)HOUSE_COUNT) {
			DWORD nowNf = GetTickCount();
			if (lastNoFarLog[nid] == 0 || (LONG)(nowNf - lastNoFarLog[nid]) >= 60000) {
				lastNoFarLog[nid] = nowNf;
				StratLogInfo("AmphibOp: house=%d no far-shore landing reachable - disarmed", nid);
			}
		}
		return false;
	}

	// Conditional defer: no live LST + op already had one -> keep building only
	// while transports are needed. Stateless (no timer), so production resumes
	// the moment stranded tanks reappear or the enemy fleet backs off.
	StratAmphibOpState& st = g_AmphibOp[house->ID];
	static DWORD lastDeferLog[HOUSE_COUNT];
	if (st.hadLst && LLMStrategist_CountLiveTransports(house) == 0) {
		HouseClass* enemy = StratFindEnemyHouse(house);
		int stranded = 0, myShips = 0, enemyShips = 0, enemyDist = 0;
		if (enemy != NULL &&
			!StratAmphibNeedsTransports(house, enemy, stranded, myShips, enemyShips, enemyDist)) {
			DWORD now = GetTickCount();
			if (lastDeferLog[house->ID] == 0 || (LONG)(now - lastDeferLog[house->ID]) >= 30000) {
				lastDeferLog[house->ID] = now;
				StratLogInfo("AmphibOp: house=%d no LSTs but transports not needed (stranded tanks=%d, vessels mine=%d enemy=%d enemyDist=%d) - dock builds other naval",
					(int)house->ID, stranded, myShips, enemyShips, enemyDist);
			}
			return false;
		}
		lastDeferLog[house->ID] = 0;	// needed again: reset the log throttle
	}

	return true;
}

//----------------------------------------------------------------------------
// AIBoost 27.12.2026 - live own-LST count for the AI_Vessel force-build gate.
// Counts EXACTLY what StratOrderAmphibOp waves over (alive, own house, not in
// limbo) - NOT Is_Recruitable: a wave LST holding in MISSION_GUARD is not
// recruitable under some rules.ini mission tables, and the old recruitable-
// based count made the gate believe live LSTs=0 next to living transports and
// force-build duplicates (27.12 game: 4 LSTs built, 1 ever used).
//----------------------------------------------------------------------------
int LLMStrategist_CountLiveTransports(HouseClass* house)
{
	if (house == NULL) return 0;
	int n = 0;
	for (int i = 0; i < Vessels.Count(); i++) {
		VesselClass* v = Vessels.Ptr(i);
		if (!StratObjectAlive(v) || StratHouseOf(v) != house) continue;
		if (*v != VESSEL_TRANSPORT) continue;
		n++;
	}
	return n;
}

//----------------------------------------------------------------------------
// AIBoost 28.12.2026 (user: "пару волн по три транспорта отправил, но танков
// огромное количество, а они не грузятся, не понятно почему транспорт стоит
// и его мало так") - how many LSTs this house wants alive. One LST carries 5
// tanks (Max_Passengers), so the fleet target is ceil(stranded / 5), clamped
// to [3, 8]: the old fixed cap of 3 left a 30-40 tank home-island army
// behind after two waves. 8 stays inside the wave trackers (STRAT_AMPH_MAX =
// 12) and the expanded mooring pool. Falls back to 3 when the stranded count
// is unavailable (no enemy / no home-island mask yet).
//----------------------------------------------------------------------------
int LLMStrategist_DesiredTransports(HouseClass* house)
{
	if (house == NULL) return 3;
	int stranded = 0, myShips = 0, enemyShips = 0, enemyDist = 0;
	HouseClass* enemy = StratFindEnemyHouse(house);
	if (enemy != NULL) {
		// strandedOut is filled before the safety test, so it is valid even
		// when StratAmphibNeedsTransports returns false (enemy fleet close).
		StratAmphibNeedsTransports(house, enemy, stranded, myShips, enemyShips, enemyDist);
	}
	int wanted = (stranded + 4) / 5;
	if (wanted < 3) wanted = 3;
	if (wanted > 8) wanted = 8;
	return wanted;
}

static BuildingClass* StratFindAirBase(HouseClass* house)
{
	BuildingClass* b = StratFindBuildingOfType(house, STRUCT_HELIPAD);
	if (b == NULL) b = StratFindBuildingOfType(house, STRUCT_AIRSTRIP);
	return b;
}

// Finds a clear landing cell within a few cells of center (Is_LZ_Clear rejects
// occupied/blocked cells, which is why handing the building's own cell to
// Mission_Unload used to fall back to the reinforcement waypoint).
// minRadius skips the inner rings around center: home landings pass 2 so the
// Chinook never sits ON the helipad footprint (a pad-docked Chinook is tethered
// and its RADIO_DOCKING handler refuses passengers - see StratOrderTanyaDrop).
// All home-landing callers must use the SAME minRadius, otherwise the airborne
// re-route would keep overriding the park destination and the transport would
// oscillate between pad and park cell forever.
static CELL StratFindLandingCellNear(CELL center, AircraftClass* a, int minRadius = 1)
{
	for (int radius = minRadius; radius <= 8; radius++) {
		int cx = Cell_X(center);
		int cy = Cell_Y(center);
		for (int dy = -radius; dy <= radius; dy++) {
			for (int dx = -radius; dx <= radius; dx++) {
				if (dx != -radius && dx != radius && dy != -radius && dy != radius) continue;
				int x = cx + dx;
				int y = cy + dy;
				if (!StratCellInBounds(x, y)) continue;
				CELL c = XY_Cell(x, y);
				if (a == NULL || a->Is_LZ_Clear(::As_Target(c))) return c;
			}
		}
	}
	return center;
}

//----------------------------------------------------------------------------
// LLMStrategist_GoodFireLocation -- threat-aware replacement for the stock
// AircraftClass::Good_Fire_Location ring scan (AIRCRAFT.CPP).
//
// The stock scan walks rings from weapon range inward and takes the FIRST
// valid cell, so an attack helicopter happily hovers straight over SAM
// sites and rocket soldiers. This variant keeps the same ring geometry but
// scores every candidate by clearance from all enemy AA sources - both the
// firing spot itself (the heli parks there while it shoots) and the straight
// corridor flown from its current position - and attacks from the least
// defended side ("облетал, заходил с другой стороны").
//
// Returns 0 (TARGET_NONE) when there is nothing to avoid (no enemy AA on the
// map) or nothing usable; the caller then falls back to the stock routine.
// Called from Mission_Attack's PICK_ATTACK_LOCATION for non-human aircraft
// while the LLM strategist is active.
//----------------------------------------------------------------------------
long LLMStrategist_GoodFireLocation(AircraftClass* a, long targetIn)
{
	TARGET target = (TARGET)targetIn;
	if (a == NULL || !Target_Legal(target)) return 0;
	if (a->Class->IsFixedWing) return 0;   // fixed-wing fly Mission_Hunt instead
	// a->House is a CCPtr<HouseClass>: comparing it against NULL/pointers is
	// ambiguous for MSVC (see StratHouseOf), so go through the helper.
	HouseClass* selfHouse = StratHouseOf(a);
	if (selfHouse == NULL) return 0;

	int range = a->Weapon_Range(0);        // leptons
	if (range <= 0x200) return 0;          // too short to stand off from

	StratAAThreat threats[STRAT_AA_THREAT_MAX];
	int nThreats = StratGatherAAThreats(selfHouse, threats, STRAT_AA_THREAT_MAX);
	if (nThreats == 0) return 0;           // nothing to avoid -> stock behaviour

	COORDINATE tcoord = ::As_Coord(target);
	CELL acell = Coord_Cell(a->Center_Coord());
	int ax = Cell_X(acell);
	int ay = Cell_Y(acell);

	CELL bestcell = 0;
	long bestScore = -0x7fffffffL;

	// Same ring walk as Good_Fire_Location: outside-in, 16 headings, one
	// cell per ring. Outside-in plus a strict ">" keeps the stand-off ring
	// on ties, exactly like the stock routine's first-valid-ring behaviour.
	for (int r = range - 0x100; r > 0x100; r -= 0x100) {
		for (int face = 0; face < 255; face += 16) {
			COORDINATE newcoord = Coord_Move(tcoord, (DirType)face, r);
			CELL newcell = Coord_Cell(newcoord);
			if (!StratCellInBounds(Cell_X(newcell), Cell_Y(newcell))) continue;
			// strict=false: another aircraft's heading/position blocks the
			// cell, but our own current heading must not - otherwise every
			// re-pick (SmarterAircrafts re-checks every 120 ticks) would
			// bounce the heli between two equally good spots.
			if (!a->Cell_Seems_Ok(newcell, false)) continue;
			int nx = Cell_X(newcell);
			int ny = Cell_Y(newcell);
			long score = StratCellClearanceSq(nx, ny, threats, nThreats);
			long corridor = StratCorridorClearanceSq(ax, ay, nx, ny, threats, nThreats);
			if (corridor < score) score = corridor;
			if (score > bestScore) {
				bestScore = score;
				bestcell = newcell;
			}
		}
	}
	if (bestcell == 0) return 0;
	return (long)::As_Target(bestcell);
}

//----------------------------------------------------------------------------
// Threat-aware landing-cell scan for the Tanya drop (AIBoost 27.12).
// The loaded Chinook used to die seconds after launch: the LZ was the first
// clear cell hugging the target building, right inside the SAM / rocket
// soldier belt. This scan picks the clear cell that maximises clearance from
// every enemy AA source - the pad itself AND the straight corridor flown
// from home - so the drop happens on the least defended side. With no enemy
// AA on the map it degrades to the classic StratFindLandingCellNear result.
//----------------------------------------------------------------------------
#define TANYA_DROP_HOLD_MS 120000   // force the drop after 2 min of holding

struct StratSafeDropScan {
	CELL cell;        // best landing cell (0 = no clear cell found at all)
	bool found;       // a clear cell exists
	bool safe;        // best cell clear of every AA reach (pad AND corridor)
	int  nThreats;    // enemy AA sources considered
	long bestScore;   // clearance of the best cell (squared cell units)
};

static StratSafeDropScan StratScanSafeDropCell(CELL center, AircraftClass* a,
                                               HouseClass* house, CELL corridorStart, int maxRadius)
{
	StratSafeDropScan r;
	r.cell = 0;
	r.found = false;
	r.safe = false;
	r.nThreats = 0;
	r.bestScore = -0x7fffffffL;

	StratAAThreat threats[STRAT_AA_THREAT_MAX];
	r.nThreats = StratGatherAAThreats(house, threats, STRAT_AA_THREAT_MAX);

	if (r.nThreats == 0) {
		// No enemy AA anywhere: keep the classic behaviour exactly.
		r.cell = StratFindLandingCellNear(center, a, 1);
		r.found = (r.cell != 0);
		r.safe = true;
		r.bestScore = 0;
		return r;
	}

	int cx = Cell_X(center);
	int cy = Cell_Y(center);
	int sx = Cell_X(corridorStart);
	int sy = Cell_Y(corridorStart);
	for (int radius = 1; radius <= maxRadius; radius++) {
		for (int dy = -radius; dy <= radius; dy++) {
			for (int dx = -radius; dx <= radius; dx++) {
				if (dx != -radius && dx != radius && dy != -radius && dy != radius) continue;
				int x = cx + dx;
				int y = cy + dy;
				if (!StratCellInBounds(x, y)) continue;
				CELL c = XY_Cell(x, y);
				if (a != NULL && !a->Is_LZ_Clear(::As_Target(c))) continue;
				// The Chinook must survive the whole run: the pad it lands
				// on AND the straight corridor it flies from home both have
				// to stay clear of every AA circle. Worst phase wins.
				long pad = StratCellClearanceSq(x, y, threats, r.nThreats);
				long corridor = StratCorridorClearanceSq(sx, sy, x, y, threats, r.nThreats);
				long score = (pad < corridor) ? pad : corridor;
				if (!r.found || score > r.bestScore) {
					r.found = true;
					r.bestScore = score;
					r.cell = c;
				}
			}
		}
	}
	r.safe = (r.found && r.bestScore >= 0);
	return r;
}

static void StratOrderTanyaDrop(HouseClass* house, HouseClass* enemy, const StrategicDirective& d)
{
	int id = house->ID;

	BuildingClass* tb = StratFindTargetBuilding(enemy, d.air_target_type);
	CELL destCell = 0;
	bool haveDest = false;
	if (tb != NULL) {
		destCell = Coord_Cell(tb->Center_Coord());
		haveDest = true;
	} else {
		int ex = 0, ey = 0;
		if (StratGetHouseBaseCell(enemy, ex, ey)) {
			destCell = XY_Cell(ex, ey);
			haveDest = true;
		}
	}
	// AIBoost 24.12 (user): the directive's enemy can be a dead/empty house
	// (24.12 18:56 game: enemy_state all zeros -> haveDest=false -> the loaded
	// Chinook sat on the field forever, "чинук так и не полетел"). Fall back to
	// ANY living non-ally house that still has a base.
	if (!haveDest) {
		for (int hi = 0; hi < (int)HOUSE_COUNT; hi++) {
			HouseClass* h = HouseClass::As_Pointer((HousesType)hi);
			if (h == NULL || h == house || house->Is_Ally(h)) continue;
			BuildingClass* fb = StratFindTargetBuilding(h, d.air_target_type);
			if (fb != NULL) {
				enemy = h;
				destCell = Coord_Cell(fb->Center_Coord());
				haveDest = true;
				break;
			}
			int fx = 0, fy = 0;
			if (StratGetHouseBaseCell(h, fx, fy)) {
				enemy = h;
				destCell = XY_Cell(fx, fy);
				haveDest = true;
				break;
			}
		}
	}

	BuildingClass* home = StratFindAirBase(house);
	DWORD now = GetTickCount();
	bool foundTransport = false;
	bool anyCargo = false;

	for (int i = 0; i < Aircraft.Count(); i++) {
		AircraftClass* a = Aircraft.Ptr(i);
		if (!StratObjectAlive(a) || StratHouseOf(a) != house) continue;
		if (a->Class->Type != AIRCRAFT_TRANSPORT) continue;
		foundTransport = true;
		if (a->Team) a->Team->Remove(a);

		bool hasCargo = (a->Is_Something_Attached() || a->How_Many() > 0);
		if (hasCargo) {
			anyCargo = true;
			g_TanyaDropIdleSinceMs[id] = 0;   // transport is busy, not idle at base
			if (!g_TanyaDropLoaded[id]) {
				g_TanyaDropLoaded[id] = true;
				StratLogTransport("TanyaDrop: house=%d Chinook loaded, flying to LZ", id);
			}
			if (!haveDest) {
				// Every non-ally house is base-less (or the directive enemy is a
				// ghost): nothing to fly to. Log throttled instead of silently
				// parking the loaded Chinook forever (24.12 18:56 game).
				if ((DWORD)(now - g_TanyaDropNoDestLogMs[id]) >= 10000u) {
					g_TanyaDropNoDestLogMs[id] = now;
					StratLogTransport("TanyaDrop: house=%d Chinook loaded but NO enemy destination - holding", id);
				}
				continue;
			}
			// AIBoost 27.12 (user): the loaded Chinook died to AA seconds
			// after launch ("Chinook LOST with passenger aboard") because the
			// LZ was the first clear cell hugging the target building - right
			// inside the SAM / rocket-soldier belt. Pick the landing cell that
			// maximises clearance from every enemy AA source, pad AND the
			// straight corridor flown from home, so the drop happens on the
			// least defended side. If nothing is clear of AA, HOLD (retreat
			// any Chinook away from home) instead of feeding it to the guns;
			// after TANYA_DROP_HOLD_MS of holding, force the least-bad cell
			// so the cycle can never stall forever.
			int dHomeNow = 0x7fffffff;
			if (home != NULL) {
				dHomeNow = StratCoordGridDist(a->Center_Coord(), Cell_Coord(Coord_Cell(home->Center_Coord())));
			}
			CELL corridorStart = (home != NULL) ? Coord_Cell(home->Center_Coord())
			                                     : Coord_Cell(a->Center_Coord());
			StratSafeDropScan drop = StratScanSafeDropCell(destCell, a, house, corridorStart, 12);

			bool holdDrop = false;
			bool forceDrop = false;
			if (!drop.found) {
				// No clear cell at all near the target: hold, but after
				// TANYA_DROP_HOLD_MS force the classic pick (which falls
				// back to the target cell itself when nothing is clear) so
				// a fully-blocked area can never stall the cycle forever.
				if (g_TanyaDropHoldSinceMs[id] == 0) g_TanyaDropHoldSinceMs[id] = now;
				if ((DWORD)(now - g_TanyaDropHoldSinceMs[id]) < TANYA_DROP_HOLD_MS) {
					holdDrop = true;
				} else {
					forceDrop = true;
				}
			} else if (!drop.safe) {
				if (g_TanyaDropHoldSinceMs[id] == 0) g_TanyaDropHoldSinceMs[id] = now;
				if ((DWORD)(now - g_TanyaDropHoldSinceMs[id]) < TANYA_DROP_HOLD_MS) {
					holdDrop = true;
				} else {
					forceDrop = true;                // held long enough - take the least-bad cell
				}
			}
			if (holdDrop) {
				if (home != NULL && dHomeNow > 8) {
					// Away from the home area (airborne or parked at a stale
					// LZ): peel off and head home rather than wait inside the
					// AA belt. Threshold 8 = the park scan's max radius, so a
					// legitimately parked Chinook near the pad is left alone.
					// Same minRadius as every other home-landing caller.
					CELL retreatLz = StratFindLandingCellNear(Coord_Cell(home->Center_Coord()), a, 2);
					TARGET retreatTgt = ::As_Target(retreatLz);
					if (a->Mission != MISSION_MOVE || a->NavCom != retreatTgt) {
						a->Assign_Destination(retreatTgt);
						a->Assign_Mission(MISSION_MOVE);
					}
				}
				if ((DWORD)(now - g_TanyaDropHoldLogMs[id]) >= 10000u) {
					g_TanyaDropHoldLogMs[id] = now;
					StratLogTransport("TanyaDrop: house=%d HOLDING drop - no LZ clear of enemy AA (threats=%d, bestScore=%ld, held=%lds%s)",
						id, drop.nThreats, drop.bestScore,
						(long)((now - g_TanyaDropHoldSinceMs[id]) / 1000),
						drop.found ? "" : ", no clear cell near target");
				}
				continue;
			}
			if (forceDrop && (DWORD)(now - g_TanyaDropHoldLogMs[id]) >= 10000u) {
				g_TanyaDropHoldLogMs[id] = now;
				StratLogTransport("TanyaDrop: house=%d FORCING drop at least-bad LZ after %lds of holding (threats=%d, bestScore=%ld%s)",
					id, (long)((now - g_TanyaDropHoldSinceMs[id]) / 1000), drop.nThreats, drop.bestScore,
					drop.found ? "" : ", no clear cell near target");
			}
			g_TanyaDropHoldSinceMs[id] = 0;          // lane clear - proceed

			// When forced without any clear cell (fully-blocked target
			// area), fall back to the classic scan - it returns the target
			// cell itself when nothing is clear, the pre-AIBoost behaviour
			// the engine's Mission_Unload reroute copes with.
			CELL lz = drop.found ? drop.cell : StratFindLandingCellNear(destCell, a, 1);
			TARGET lzTgt = ::As_Target(lz);
			// Mission_Move on a helicopter means "fly there and land";
			// Mission_Unload unloads wherever the Chinook currently sits when
			// Height == 0 - so only a Chinook that already stands on (or next
			// to) its LZ unloads here. Everything else - still on its home
			// field, parked off the pad, or sitting at a stale LZ - flies to
			// the LZ first (Mission_Move) and unloads on a later pass once it
			// is on the ground at the LZ. An airborne Chinook gets
			// Mission_Unload: it runs the whole take-off / fly / land / unload
			// sequence in one go.
			int distLz = StratCoordGridDist(a->Center_Coord(), Cell_Coord(lz));
			if (a->Height == 0 && distLz > 2) {
				if (a->Mission != MISSION_MOVE || a->NavCom != lzTgt) {
					a->Assign_Destination(lzTgt);
					a->Assign_Mission(MISSION_MOVE);
				}
			} else {
				if (a->Mission != MISSION_UNLOAD || a->NavCom != lzTgt) {
					a->Assign_Destination(lzTgt);
					a->Assign_Mission(MISSION_UNLOAD);
				}
			}
			// Do not start loading another Tanya until this drop is complete.
			g_TanyaDropReadyMs[id] = now + 60000;
			continue;
		}

		// Empty transport: return to the air base first. The Tanya that was
		// just dropped at the enemy base stays there and fights (she is only
		// re-assigned a target below); a new passenger is recalled separately
		// once the Chinook sits idle at home.
		if (home != NULL) {
			CELL homeCell = Coord_Cell(home->Center_Coord());
			int dHome = StratCoordGridDist(a->Center_Coord(), Cell_Coord(homeCell));
			if (dHome > 14) {
				// The transport is away from home with an empty hold: it has just
				// dropped its passenger. Send a dropped Tanya (or other bomber
				// infantry) at the priority building; InfantryClass::Mission_Attack
				// converts that into MISSION_SABOTAGE (C4) for buildings.
				if (tb != NULL) {
					TARGET bt = tb->As_Target();
					for (int ii = 0; ii < Infantry.Count(); ii++) {
						InfantryClass* inf = Infantry.Ptr(ii);
						if (!StratObjectAlive(inf) || StratHouseOf(inf) != house) continue;
						if (!inf->Class->IsBomber) continue;
						if (StratInfantryBoardingTransport(inf)) continue;	// walking to a Chinook - not a drop payload right now
						if (inf->Mission == MISSION_ATTACK && inf->TarCom == bt) continue;
						if (inf->Mission == MISSION_SABOTAGE && inf->NavCom == bt) continue;
						if (StratCoordGridDist(inf->Center_Coord(), Cell_Coord(destCell)) > 16) continue;
						inf->Assign_Target(bt);
						inf->Assign_Mission(MISSION_ATTACK);
					}
				}
				CELL homeLz = StratFindLandingCellNear(homeCell, a, 2);
				TARGET hTgt = ::As_Target(homeLz);
				if (a->Mission != MISSION_MOVE || a->NavCom != hTgt) {
					a->Assign_Destination(hTgt);
					a->Assign_Mission(MISSION_MOVE);
				}
				continue;
			}
		}
		if (g_TanyaDropReadyMs[id] != 0 && (LONG)(now - g_TanyaDropReadyMs[id]) < 0) continue;

		if (a->Height > 0) {
			if (home != NULL) {
				CELL homeCell = Coord_Cell(home->Center_Coord());
				CELL homeLz = StratFindLandingCellNear(homeCell, a, 2);
				TARGET hTgt = ::As_Target(homeLz);
				if (a->Mission != MISSION_MOVE || a->NavCom != hTgt) {
					a->Assign_Destination(hTgt);
					a->Assign_Mission(MISSION_MOVE);
				}
			}
			// A Chinook that never seems to "sit" on the pad is usually stuck
			// airborne here: boarding requires Height == 0 (the transport's
			// RADIO_DOCKING handler refuses while flying). Log it, throttled.
			if ((DWORD)(now - g_TanyaDropHeightLogMs[id]) >= 10000u) {
				g_TanyaDropHeightLogMs[id] = now;
				StratLogTransport("TanyaDrop: house=%d Chinook airborne (Height=%d, mission=%d, tethered=%d), routing home to land before boarding",
					id, a->Height, a->Mission, a->IsTethered ? 1 : 0);
			}
			continue;
		}

		// Park OFF the helipad first. A Chinook sitting on the pad is tethered
		// to it (the pad's Unlimbo sends RADIO_HELLO + RADIO_TETHER, BUILDING.CPP;
		// a landed aircraft also radios RADIO_TETHER, AIRCRAFT.CPP) and its
		// RADIO_DOCKING handler refuses to stage passengers while IsTethered
		// (AIRCRAFT.CPP:3167) - yet it still answers RADIO_ROGER (3205), so a
		// recalled Tanya polls a tethered Chinook forever and never boards
		// (24.12 game: "Tanya stands next to the pad-parked Chinook"). Moving
		// the Chinook to a clear cell nearby fixes both: takeoff breaks the pad
		// radio contact (AIRCRAFT.CPP:3669 RADIO_OVER_OUT, which also clears the
		// tether via TECHNO.CPP RADIO_OVER_OUT -> RADIO_UNTETHER), and on open
		// ground Desired_Load_Dir always finds staging cells. Recall waits until
		// the Chinook has settled off the pad.
		if (home != NULL) {
			CELL homeCell = Coord_Cell(home->Center_Coord());
			int dHome = StratCoordGridDist(a->Center_Coord(), Cell_Coord(homeCell));
			// Interfere only while the Chinook still sits on the pad or its
			// immediate surroundings (pad footprint is at most 3x3 -> Chebyshev
			// distance <= 1 from the centre cell) or is tethered to anything.
			// Once it stands clear and untethered, leave it alone - otherwise
			// the park search would keep chasing fresh clear cells forever.
			if (dHome <= 1 || a->IsTethered) {
				// Park at least 2 cells from the pad centre (the pad footprint
				// itself is a few cells wide). Same scan the home re-route uses,
				// so destination and re-route always agree.
				CELL parkCell = StratFindLandingCellNear(homeCell, a, 2);
				if (parkCell != homeCell && parkCell != Coord_Cell(a->Center_Coord())) {
					TARGET parkTgt = ::As_Target(parkCell);
					if (a->Mission != MISSION_MOVE || a->NavCom != parkTgt) {
						a->Assign_Destination(parkTgt);
						a->Assign_Mission(MISSION_MOVE);
					}
					if ((DWORD)(now - g_TanyaDropParkLogMs[id]) >= 10000u) {
						g_TanyaDropParkLogMs[id] = now;
						StratLogTransport("TanyaDrop: house=%d moving Chinook off helipad to park cell (dHome=%d, tethered=%d) - recall waits until it lands clear",
							id, dHome, a->IsTethered ? 1 : 0);
					}
					continue;
				}
			}
		}

		// Boarding / recall: the Chinook actively fetches the nearest available
		// Tanya. Mission_Enter works from any distance (the infantry walks to
		// the transport on its own), so the old "only Tanys already within 20
		// cells board" gate meant a Tanya fighting far from the helipad never
		// boarded and the Chinook sat idle until the match ended. Tanys
		// engaged on the ground keep fighting (dual-role: ground attack AND
		// drop payload) unless this transport has been idle for a long time -
		// then even they are recalled, so a prepared Chinook is never left
		// sitting around while Tanys fight elsewhere.
		if (g_TanyaDropIdleSinceMs[id] == 0) g_TanyaDropIdleSinceMs[id] = now;
		bool recallEngaged = ((DWORD)(now - g_TanyaDropIdleSinceMs[id]) >= 60000u);

		InfantryClass* best = NULL;
		int bestDist = 0x7fffffff;
		bool boardingInProgress = false;
		int freeCount = 0, engagedCount = 0;
		for (int ii = 0; ii < Infantry.Count(); ii++) {
			InfantryClass* inf = Infantry.Ptr(ii);
			if (!StratObjectAlive(inf) || StratHouseOf(inf) != house) continue;
			// The Chinook drop is for Tanya (bomber infantry), not for random
			// engineers/spies that happen to stand near the helipad.
			if (!(inf->Class->IsBomber || inf->Class->Type == INFANTRY_TANYA)) continue;
			// Already walking into this Chinook - nothing to do.
			if (inf->Mission == MISSION_ENTER && inf->ArchiveTarget == a->As_Target()) {
				boardingInProgress = true;
				continue;
			}
			if (StratInfantryEngaged(inf)) {
				engagedCount++;
				if (!recallEngaged) continue;
			} else {
				freeCount++;
			}
			int dist = StratCoordGridDist(inf->Center_Coord(), a->Center_Coord());
			if (dist < bestDist) {
				bestDist = dist;
				best = inf;
			}
		}

		if (boardingInProgress) {
			g_TanyaDropIdleSinceMs[id] = 0;   // passenger on the way, not idle
		} else if (best != NULL) {
			StratOrderLoadPassenger(best, a);
			if ((DWORD)(now - g_TanyaRecallLogMs[id]) >= 10000u) {
				g_TanyaRecallLogMs[id] = now;
				StratLogTransport("TanyaDrop: house=%d recalling Tanya to idle Chinook (dist=%d, free=%d engaged=%d%s)",
					id, bestDist, freeCount, engagedCount, recallEngaged ? ", engaged recalled: idle > 60s" : "");
			}
		} else if ((DWORD)(now - g_TanyaDropIdleLogMs[id]) >= 10000u) {
			g_TanyaDropIdleLogMs[id] = now;
			StratLogTransport("TanyaDrop: house=%d Chinook idle at base but no Tanya available (free=%d engaged=%d boarding=%d chinkH=%d chinkMission=%d tethered=%d)",
				id, freeCount, engagedCount, boardingInProgress ? 1 : 0, a->Height, a->Mission, a->IsTethered ? 1 : 0);
		}
	}

	// Drop lifecycle log: the LOADED line above fires once per cycle; close it
	// out when the hold is empty again - either the passenger was dropped at
	// the target (transport alive) or the Chinook was shot down with the cargo
	// aboard (transport gone).
	if (g_TanyaDropLoaded[id] && !anyCargo) {
		g_TanyaDropLoaded[id] = false;
		StratLogTransport(foundTransport
			? "TanyaDrop: house=%d drop cycle complete (passenger unloaded, Chinook empty again)"
			: "TanyaDrop: house=%d Chinook LOST with passenger aboard",
			id);
	}

	if (!foundTransport && AILog.IsEnabled()) {
		static unsigned long last_no_transport_log = 0;
		unsigned long t = GetTickCount();
		if ((unsigned long)(t - last_no_transport_log) >= 10000u) {
			last_no_transport_log = t;
			AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
				"TanyaDrop: no transport aircraft yet for house=%d (helipad=%d airstrip=%d tanya=%d)",
				id, house->QuantityB(STRUCT_HELIPAD), house->QuantityB(STRUCT_AIRSTRIP),
				house->QuantityI(INFANTRY_TANYA));
		}
	}
}

static void StratOrderDefend(HouseClass* house, HouseClass* enemy)
{
	int bx = 0, by = 0;
	if (!StratGetHouseBaseCell(house, bx, by)) return;
	COORDINATE baseCoord = Cell_Coord(XY_Cell(bx, by));

	// Find any enemy unit within 20 cells of our base.
	UnitClass* threatUnit = NULL;
	int bestDist = 21;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != enemy) continue;
		int d = StratCoordGridDist(u->Center_Coord(), baseCoord);
		if (d < bestDist) {
			bestDist = d;
			threatUnit = u;
		}
	}
	TARGET threatTarget = (threatUnit != NULL) ? threatUnit->As_Target() : TARGET_NONE;
	// AIBoost 02.01 (SPEC 2027-01-01 FIX-7): home guards hold on the spread
	// assembly slots outside the base, not on the conyard cell (same jam fix
	// as the tank-wave reserve - StratOrderHoldAtAssembly).
	StratAssemblyPlan plan;
	StratBuildAssemblyPlan(house, enemy, plan);
	bool slotUsed[STRAT_ASSEMBLY_SLOTS] = {};
	// AIBoost 30.12 (SPEC 2026-12-29 R2): under DEFEND the home-guard sweep must
	// not recall units that already crossed the water barrier - they keep
	// fighting, or get the priority target (enemy base) when idle. The 28.12
	// log: a directive flip to DEFEND walked the whole bridgehead back over the
	// river while the enemy sat on its own soil.
	TARGET farTgt = TARGET_NONE;
	{
		int ebx = 0, eby = 0;
		if (StratGetHouseBaseCell(enemy, ebx, eby)) {
			farTgt = ::As_Target(XY_Cell(ebx, eby));
		}
	}

	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (u->Team) continue;
		if (LLMStrategist_IsAmphibBoarder(u)) continue;	// boarding / staged for an LST (amphib op) - the op owns it, same skip as StratOrderTankRush
		if (!StratIsCombatVehicle(u->Class->Type)) continue;
		if (threatTarget != TARGET_NONE) {
			if (u->Mission == MISSION_ATTACK && u->TarCom == threatTarget) continue;
			u->Assign_Target(threatTarget);
			u->Assign_Mission(MISSION_ATTACK);
		} else {
			if (StratUnitSide(house, u) != SIDE_HOME) {
				// Across the barrier: never GUARD_AREA our own base - attack the
				// priority target instead (no recall mid-match).
				if (farTgt != TARGET_NONE && (u->Mission != MISSION_ATTACK || u->TarCom != farTgt)) {
					u->Assign_Target(farTgt);
					u->Assign_Mission(MISSION_ATTACK);
				}
				continue;
			}
			StratOrderHoldAtAssembly(u, plan, slotUsed, bx, by);
		}
	}
}

static void StratOrderPhaseInfiltration(HouseClass* house, HouseClass* enemy, const StrategicDirective& d)
{
	BuildingClass* tb = StratFindTargetBuilding(enemy, d.air_target_type);
	CELL destCell = 0;
	bool haveDest = false;
	if (tb != NULL) {
		destCell = Coord_Cell(tb->Center_Coord());
		haveDest = true;
	} else {
		int ex = 0, ey = 0;
		if (StratGetHouseBaseCell(enemy, ex, ey)) {
			destCell = XY_Cell(ex, ey);
			haveDest = true;
		}
	}

	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		UnitType type = u->Class->Type;
		bool transport = false;
#ifdef FIXIT_PHASETRANSPORT
		if (type == UNIT_PHASE) transport = true;
#endif
		if (type == UNIT_APC) transport = true;
		if (!transport) continue;
		if (u->Team) u->Team->Remove(u);

		if (u->Is_Something_Attached() || u->How_Many() > 0) {
			if (!haveDest) continue;
			TARGET dt = ::As_Target(destCell);
			if (u->Mission != MISSION_UNLOAD) {
				u->Assign_Destination(dt);
				u->Assign_Mission(MISSION_UNLOAD);
			}
		} else {
			for (int ii = 0; ii < Infantry.Count(); ii++) {
				InfantryClass* inf = Infantry.Ptr(ii);
				if (!StratObjectAlive(inf) || StratHouseOf(inf) != house) continue;
				if (!StratIsPassengerInfantry(inf)) continue;
				if (StratInfantryBoardingTransport(inf)) continue;	// already recalled by the Chinook drop
				StratOrderLoadPassenger(inf, u);
			}
		}
	}
}

static void StratOrderCruiserSiege(HouseClass* house, HouseClass* enemy, const StrategicDirective& d)
{
	BuildingClass* tb = StratFindTargetBuilding(enemy, d.air_target_type);
	if (tb == NULL) return;
	TARGET tgt = tb->As_Target();

	for (int i = 0; i < Vessels.Count(); i++) {
		VesselClass* v = Vessels.Ptr(i);
		if (!StratObjectAlive(v) || StratHouseOf(v) != house) continue;
		// AIBoost 29.12.2026: amphib-op LSTs belong to the op - re-tasking
		// them onto the cruiser-siege target tears down their UNLOAD /
		// boarding state machine mid-cycle (the wave flaps load/unload).
		if (LLMStrategist_IsAmphibWaveVessel(v)) continue;
		if (!v->Is_Weapon_Equipped()) continue;
		if (v->Team) v->Team->Remove(v);
		if (v->Mission == MISSION_ATTACK && v->TarCom == tgt) continue;
		v->Assign_Target(tgt);
		v->Assign_Mission(MISSION_ATTACK);
	}
}

static void StratOrderSpySabotage(HouseClass* house, HouseClass* enemy, const StrategicDirective& d)
{
	if (!LLMStrategist_WantsSpySabotage()) return;
	BuildingClass* tb = StratFindTargetBuilding(enemy, d.air_target_type);
	if (tb == NULL) return;
	TARGET tgt = tb->As_Target();

	for (int i = 0; i < Infantry.Count(); i++) {
		InfantryClass* inf = Infantry.Ptr(i);
		if (!StratObjectAlive(inf) || StratHouseOf(inf) != house) continue;
		if (inf->Class->Type != INFANTRY_SPY) continue;
		if (inf->Team) inf->Team->Remove(inf);
		if (inf->Mission == MISSION_CAPTURE && inf->TarCom == tgt) continue;
		inf->Assign_Target(tgt);
		inf->Assign_Destination(tgt);
		inf->Assign_Mission(MISSION_CAPTURE);
	}
}

static void StratOrderChronoFlank(HouseClass* house, HouseClass* enemy, const StrategicDirective& d)
{
	BuildingClass* tb = StratFindTargetBuilding(enemy, d.air_target_type);
	if (tb == NULL) return;
	TARGET tgt = tb->As_Target();
	COORDINATE targetCoord = tb->Center_Coord();

	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (u->Class->Type != UNIT_CHRONOTANK) continue;
		if (u->Team) u->Team->Remove(u);

		int dist = StratCoordGridDist(u->Center_Coord(), targetCoord);
		if (dist <= 20) {
			if (u->Mission == MISSION_ATTACK && u->TarCom == tgt) continue;
			u->Assign_Target(tgt);
			u->Assign_Mission(MISSION_ATTACK);
		} else if (!u->MoebiusCountDown) {
			CELL targetCell = Coord_Cell(targetCoord);
			CELL freeCell = Map.Nearby_Location(targetCell, SPEED_WHEEL, -1, MZONE_NORMAL, false);
			if (freeCell == 0) continue;
			u->MoebiusCell = Coord_Cell(u->Coord);
			u->Teleport_To(freeCell);
			u->MoebiusCountDown = ChronoTankDuration * TICKS_PER_MINUTE;
			Scen.Do_BW_Fade();
			Sound_Effect(VOC_CHRONOTANK1, u->Coord);
			u->Assign_Target(tgt);
			u->Assign_Mission(MISSION_ATTACK);
		}
	}
}

//============================================================================
// CHRONOSPHERE trap script (AIBoost 25.12, user requirement).
//
// While the CHRONOSPHERE directive is active and the Chronosphere is charged,
// one key enemy unit is removed from the fight:
//   1. Enemy MCV present  -> the MCV is the target.
//   2. No MCV but the enemy owns a repair depot: it may rebuild an MCV, so
//      the trap waits up to 2x the MCV build time (g_ChronoTrapWait*) before
//      it settles for the ore truck.
//   3. No MCV (no depot, or the wait expired): the same script runs on an ore
//      truck (harvester).
// The target is ALWAYS teleported right under our own tanks and the nearby
// combat vehicles are ordered to shoot it down (no on-the-spot destruction:
// the engine cannot drown land units through the teleport anyway).
//============================================================================

static UnitClass* StratFindEnemyMCV(HouseClass* enemy)
{
	if (enemy == NULL) return NULL;
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != enemy) continue;
		if (u->Class->Type == UNIT_MCV) return u;
	}
	return NULL;
}

// Our combat vehicle closest to `nearTo` - the anchor for the "drop under our
// tanks" destination.
static UnitClass* StratFindNearestOwnCombatVehicle(HouseClass* house, UnitClass* nearTo)
{
	if (house == NULL || nearTo == NULL) return NULL;
	UnitClass* best = NULL;
	int bestDist = 0x7FFFFFFF;
	COORDINATE nearCoord = nearTo->Center_Coord();
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (!StratIsCombatVehicle(u->Class->Type)) continue;
		if (LLMStrategist_IsAmphibBoarder(u)) continue;	// amphib op pipeline: leave for boarding
		int d = StratCoordGridDist(u->Center_Coord(), nearCoord);
		if (d < bestDist) {
			bestDist = d;
			best = u;
		}
	}
	return best;
}

// AIBoost 30.12: the trap fires under the same conditions that now BUILD the
// Chronosphere (the HIGH tie rule in AI_Building): an explicit chrono
// directive (CHRONOSPHERE / CHRONO_FLANK) OR the late game with a healthy
// economy. Before this the trap only ran under an explicit CHRONOSPHERE
// directive - the LLM rarely picked it (chronoStrat=0 in the 30.12 15:33
// match) - so the late-game rule built the Chronosphere and the charge was
// then wasted by the vanilla Special_Weapon_AI ("Mini Franki" teleports the
// bot's OWN MCV / cruiser to a semi-random spot and never discharges the
// charge): "the bot used the Chronosphere but who knows where - my MCV and
// ore truck are still in place" (user report).
static bool StratChronoTrapWarranted(HouseClass* house)
{
	if (LLMStrategist_StrategyIs(LLM_STRAT_CHRONOSPHERE)
		|| LLMStrategist_StrategyIs(LLM_STRAT_CHRONO_FLANK)) {
		return true;
	}
	return (house->AI_Build_Order_Phase() >= AI_BUILD_ORDER_DONE
		&& LLMStrategist_EconomyHealthy(house));
}

static void StratFireChronoTrap(HouseClass* house, HouseClass* enemy)
{
	if (house == NULL || enemy == NULL || house->IsHuman) return;
	if (!StratChronoTrapWarranted(house)) return;
	// Allies only.
	if (house->ActLike == HOUSE_USSR || house->ActLike == HOUSE_UKRAINE || house->ActLike == HOUSE_BAD) {
		return;
	}
	// The Chronosphere must exist and be charged.
	if (!house->SuperWeapon[SPC_CHRONOSPHERE].Is_Present()) return;
	if (!house->SuperWeapon[SPC_CHRONOSPHERE].Is_Ready()) return;

	int id = house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return;

	// 1) Enemy MCV first.
	UnitClass* target = StratFindEnemyMCV(enemy);
	if (target != NULL) {
		// An MCV is on the field: any pending "wait for a rebuild" window ends.
		g_ChronoTrapWaitActive[id] = false;
		g_ChronoTrapWaitUntilMs[id] = 0;
	} else {
		// 2) No MCV: with a repair depot the enemy can rebuild one - wait up to
		//    2x the MCV build time before settling for the ore truck.
		if (StratHouseHasBuilding(enemy, STRUCT_REPAIR)) {
			DWORD now = GetTickCount();
			if (!g_ChronoTrapWaitActive[id]) {
				g_ChronoTrapWaitActive[id] = true;
				int mcvTicks = UnitTypeClass::As_Reference(UNIT_MCV).Time_To_Build(enemy->ActLike);
				if (mcvTicks <= 0) mcvTicks = 90 * TICKS_PER_SECOND;
				DWORD waitMs = (DWORD)(((DWORD)mcvTicks * 2 * 1000) / TICKS_PER_SECOND);
				g_ChronoTrapWaitUntilMs[id] = now + waitMs;
				StratLogInfo("ChronoTrap: house=%d no enemy MCV but repair depot present - waiting %lu ms (2x MCV build time) for a rebuild",
					id, (unsigned long)waitMs);
			}
			if ((LONG)(now - g_ChronoTrapWaitUntilMs[id]) < 0) {
				return;	// still inside the wait window: keep the charge
			}
			StratLogInfo("ChronoTrap: house=%d rebuild wait expired - falling back to the ore truck", id);
		}
		// 3) Ore truck (harvester) as the fallback target.
		target = StratFindAnyHarvester(enemy);
	}
	if (target == NULL) return;

	const char* tname = (target->Class->Type == UNIT_MCV) ? "MCV" : "ore truck";

	// Drop the target right under our own tanks so they can shoot it.
	CELL destCell = 0;
	UnitClass* anchor = StratFindNearestOwnCombatVehicle(house, target);
	if (anchor != NULL) {
		CELL anchorCell = Coord_Cell(anchor->Center_Coord());
		// First free cell adjacent to the anchor tank.
		static const int dxs[8] = { -1, 0, 1, -1, 1, -1, 0, 1 };
		static const int dys[8] = { -1, -1, -1, 0, 0, 1, 1, 1 };
		for (int f = 0; f < 8; f++) {
			int x = Cell_X(anchorCell) + dxs[f];
			int y = Cell_Y(anchorCell) + dys[f];
			if (x < Map.MapCellX || y < Map.MapCellY) continue;
			if (x >= Map.MapCellX + Map.MapCellWidth || y >= Map.MapCellY + Map.MapCellHeight) continue;
			CELL c = XY_Cell(x, y);
			if (!Map.In_Radar(c)) continue;
			if (target->Can_Enter_Cell(c) == MOVE_OK) {
				destCell = c;
				break;
			}
		}
		if (destCell == 0) {
			destCell = Map.Nearby_Location(anchorCell, SPEED_WHEEL, -1, MZONE_NORMAL, false);
		}
	}
	if (destCell == 0) {
		// No combat vehicle anywhere: drop near our base instead.
		int bx = 0, by = 0;
		if (!StratGetHouseBaseCell(house, bx, by)) return;
		destCell = Map.Nearby_Location(XY_Cell(bx, by), SPEED_WHEEL, -1, MZONE_NORMAL, false);
	}
	if (destCell == 0) return;

	// Fire: consume the charge, flash, teleport the target onto the drop cell.
	house->SuperWeapon[SPC_CHRONOSPHERE].Discharged(false);
	target->Teleport_To(destCell);
	Scen.Do_BW_Fade();
	Sound_Effect(VOC_CHRONO, target->Center_Coord());

	// Order the nearby combat vehicles to shoot the dropped unit down.
	TARGET tt = target->As_Target();
	COORDINATE dropCoord = Cell_Coord(destCell);
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass* u = Units.Ptr(i);
		if (!StratObjectAlive(u) || StratHouseOf(u) != house) continue;
		if (!StratIsCombatVehicle(u->Class->Type)) continue;
		if (StratCoordGridDist(u->Center_Coord(), dropCoord) > 20) continue;
		if (LLMStrategist_IsAmphibBoarder(u)) continue;	// amphib op pipeline: leave for boarding
		if (u->Team) u->Team->Remove(u);
		u->Assign_Target(tt);
		u->Assign_Mission(MISSION_ATTACK);
	}
	StratLogInfo("ChronoTrap: house=%d dropped enemy %s under our tanks at cell (%d,%d)",
		id, tname, Cell_X(destCell), Cell_Y(destCell));
}

//----------------------------------------------------------------------------
// AIBoost 30.12: exported gate for HOUSE.CPP - when the mod's ChronoTrap
// script owns a house's Chronosphere, the vanilla Special_Weapon_AI use
// ("Mini Franki") is suppressed there, so the charge is spent on the enemy
// MCV / ore truck instead of teleporting the bot's own MCV / cruiser off to
// who-knows-where.
// AIBoost 30.12 (fix): ownership is now an economy-INDEPENDENT test - any
// Allied AI house that OWNS a Chronosphere keeps it exclusively for the
// trap. The old gate delegated to StratChronoTrapWarranted, whose economy
// health check flickers (power dips below drain, a harvester dies): the
// instant it did, the vanilla Special_Weapon_AI fired at 25% per frame and
// teleported the bot's OWN MCV (second base via NavCom) or cruiser (water
// dash) with no log - the user's "unexplained teleports" after the 19:36
// match. Mini Franki never discharges the charge anyway, so letting it run
// only scrambles the bot's own forces. With the trap as the sole consumer a
// charge the trap cannot use yet (waiting for a rebuild / no target) stays
// idle instead of being wasted - it is never spent on own units.
//----------------------------------------------------------------------------
bool LLMStrategist_AIChronoTrapOwns(HouseClass* house)
{
	if (house == NULL || house->IsHuman) return false;
	if (!Rule.AIUseLLM) return false;
	// Allies only (mirrors StratFireChronoTrap).
	if (house->ActLike == HOUSE_USSR || house->ActLike == HOUSE_UKRAINE || house->ActLike == HOUSE_BAD) {
		return false;
	}
	// Economy-independent: simply owning the Chronosphere makes the trap its
	// sole consumer. HOUSE.CPP only consults this while the charge is ready,
	// and the trap re-checks warrant / targets before spending it.
	return house->SuperWeapon[SPC_CHRONOSPHERE].Is_Present();
}

//----------------------------------------------------------------------------
// SPEC 2027-01-01 (strategy pipeline): the deterministic Tanya-drop delivery
// algorithm - NO LLM (user: "дроп тани по воздуху или по земле по алгоритмам
// расстояния и наличия дотов вышек огненных"). Recomputed per house at most
// every ~5 s by HouseClass::AI (outside the Rule.AIUseLLM gate):
//   - Midgame trigger (user: "после установки 2ого военного завода и радара"):
//     second war factory + radar. Below the trigger -> advice -1 (none) and
//     the legacy one-shot map scan keeps gating drops (big / water / island
//     maps must not regress while waiting for the second WF).
//   - Bases water-separated -> AIR (the strongest justification, 26.12).
//   - Otherwise: Chebyshev base distance + the enemy's defensive structure
//     count (pillbox / gun turret / flame tower / tesla coil):
//     AIR when dist > Rule.AIDropAirMaxDist OR defenses >= Rule.AIDropAirMinDefenses,
//     GROUND otherwise (Tanya walks with the tank wave - StratOrderTanyaWalk).
//----------------------------------------------------------------------------
#define DROP_ADVICE_PERIOD_MS 5000

void LLMStrategist_UpdateDropAdvice(HouseClass* house)
{
	if (house == NULL || house->IsHuman) return;
	int id = (int)house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return;

	ULONG now = GetTickCount();
	if (g_DropAdviceTick[id] != 0 && (LONG)(now - g_DropAdviceTick[id]) < DROP_ADVICE_PERIOD_MS) return;
	g_DropAdviceTick[id] = now;

	LONG cur = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	LONG prevMatch = InterlockedCompareExchange(&g_DropAdviceMatch[id], 0, 0);
	int prev = (prevMatch == cur) ? (int)InterlockedCompareExchange(&g_DropAdvice[id], 0, 0) : -99;

	// --- Midgame trigger: 2nd war factory + radar ----------------------------
	if ((int)house->QuantityB(STRUCT_WEAP) < 2 || (int)house->QuantityB(STRUCT_RADAR) < 1) {
		if (prev != -1) {
			InterlockedExchange(&g_DropAdvice[id], -1);
			InterlockedExchange(&g_DropAdviceMatch[id], cur);
			if (prev >= 0) {
				StratLogInfo("DropAdvice: house=%d match=%ld trigger LOST (WF<2 or no radar) - advice cleared, legacy map scan gates the drop",
					id, (long)cur);
			}
		}
		return;
	}

	// --- Decision -------------------------------------------------------------
	int advice = 0;			// GROUND
	int dist = -1;
	int defenses = 0;
	bool separated = LLMStrategist_BasesWaterSeparated(house);
	HouseClass* enemy = StratFindEnemyHouse(house);
	if (separated) {
		advice = 1;			// AIR - the ground wave can never cross
	} else if (enemy != NULL) {
		int mx = 0, my = 0, ex = 0, ey = 0;
		if (LLMStrategist_FindBaseCell(house, mx, my) && LLMStrategist_FindBaseCell(enemy, ex, ey)) {
			int dx = mx - ex; if (dx < 0) dx = -dx;
			int dy = my - ey; if (dy < 0) dy = -dy;
			dist = (dx > dy) ? dx : dy;
		}
		defenses = (int)enemy->QuantityB(STRUCT_PILLBOX)
			     + (int)enemy->QuantityB(STRUCT_TURRET)
			     + (int)enemy->QuantityB(STRUCT_FLAME_TURRET)
			     + (int)enemy->QuantityB(STRUCT_TESLA);
		if ((dist >= 0 && dist > Rule.AIDropAirMaxDist) || defenses >= Rule.AIDropAirMinDefenses) {
			advice = 1;		// AIR
		}
	}

	InterlockedExchange(&g_DropAdvice[id], advice);
	InterlockedExchange(&g_DropAdviceMatch[id], cur);
	if (prev != advice) {
		StratLogInfo("DropAdvice: house=%d match=%ld trigger=WF2+RADAR dist=%d enemy_defenses=%d water_separated=%d -> %s",
			id, (long)cur, dist, defenses, separated ? 1 : 0,
			advice == 1 ? "AIR (Chinook drop)" : "GROUND (Tanya walks with the wave)");
	}
}

int LLMStrategist_DropAdvice(HouseClass* house)
{
	if (house == NULL || house->IsHuman) return -1;
	int id = (int)house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return -1;
	LONG cur = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	if (InterlockedCompareExchange(&g_DropAdviceMatch[id], 0, 0) != cur) return -1;
	return (int)InterlockedCompareExchange(&g_DropAdvice[id], 0, 0);
}

bool LLMStrategist_DropAdviceAir(HouseClass* house)
{
	return (LLMStrategist_DropAdvice(house) == 1);
}

bool LLMStrategist_DropAdviceGround(HouseClass* house)
{
	return (LLMStrategist_DropAdvice(house) == 0);
}

//----------------------------------------------------------------------------
// AIBoost 25.12 (user): "он почему-то дропнул таню, хотя можно было по земле"
// - a Chinook drop only pays off when the enemy cannot be reached on foot: a
// large map or water-separated bases. On a small land map Tanya walks with the
// tank wave instead (StratOrderTanyaWalk). The map is scanned once per match
// with a stride-2 pass over the full cell array; cells with LAND_NONE are
// outside the playable area and are skipped.
//----------------------------------------------------------------------------
static bool StratTanyaDropJustified(HouseClass* house)
{
	// SPEC 2027-01-01 (strategy pipeline): once the midgame trigger (2nd war
	// factory + radar) is up, the deterministic drop-advice algorithm decides
	// the delivery (distance + enemy defensive structures; user: "дроп тани по
	// воздуху или по земле по алгоритмам расстояния и наличия дотов вышек
	// огненных"). Before the trigger the legacy one-shot map scan below keeps
	// gating (big / water / island maps must not regress while waiting for the
	// second war factory).
	int advice = LLMStrategist_DropAdvice(house);
	if (advice >= 0) {
		return (advice == 1);
	}

	static long cachedMatchId = -1;
	static bool cached = false;
	long cur = InterlockedCompareExchange(&g_CurrentMatchId, 0, 0);
	if (cachedMatchId == cur) return cached;

	bool ok = false;
	int step = 2;
	int inMap = 0, water = 0;
	int minX = MAP_CELL_W, maxX = -1, minY = MAP_CELL_H, maxY = -1;
	for (int y = 0; y < MAP_CELL_H; y += step) {
		for (int x = 0; x < MAP_CELL_W; x += step) {
			LandType land = Map[XY_Cell(x, y)].Land_Type();
			if (land == LAND_NONE) continue;	// outside the playable map
			inMap++;
			if (land == LAND_WATER) water++;
			if (x < minX) minX = x;
			if (x > maxX) maxX = x;
			if (y < minY) minY = y;
			if (y > maxY) maxY = y;
		}
	}
	if (inMap > 0 && maxX >= minX && maxY >= minY) {
		long area = (long)inMap * step * step;				// real map cells
		long w = (long)(maxX - minX + 1) * step;
		long h = (long)(maxY - minY + 1) * step;
		int waterPct = water * 100 / inMap;
		bool waterMap = (waterPct >= 8);					// real water separation
		bool bigMap = (area >= (96L * 96L));				// long walks justify the Chinook
		// AIBoost 26.12 (user): bases on separate land masses ("острова") is the
		// strongest justification - a small island map with 3% water still needs
		// the Chinook, because the tank wave physically cannot cross.
		bool separated = LLMStrategist_BasesWaterSeparated(house);
		ok = waterMap || bigMap || separated;
		StratLogInfo("TanyaDrop gate: match=%ld map=%ldx%ld water%%=%d%% drop=%s",
			(long)cur, w, h, waterPct, ok ? "justified" : "BLOCKED - Tanya walks with the wave");
	}
	cached = ok;
	cachedMatchId = cur;
	return cached;
}

static void StratApplyDirective(HouseClass* house)
{
	if (house == NULL || house->IsHuman) return;
	if (!LLMStrategist_DirectiveActive()) return;

	int id = house->ID;
	if (id < 0 || id >= (int)HOUSE_COUNT) return;
	long frame = Frame;
	if (frame <= 0) return;

	long last = InterlockedCompareExchange(&g_LastOrderFrame[id], 0, 0);
	if (last > 0 && (frame - last) < 90) return;
	InterlockedExchange(&g_LastOrderFrame[id], (LONG)frame);

	StrategicDirective d;
	if (!LLMStrategist_TryGetDirective(d)) return;
	int code = StratCodeFromName(d.strategy);
	if (code == LLM_STRAT_NONE) return;

	// Doctrine targets: the aviation strategy always strikes the enemy main
	// building, and the harvester hunt sends the air wing after ore trucks too.
	if (code == LLM_STRAT_AIR_STRIKE) {
		d.air_target_type = "CONYARD";
	} else if (code == LLM_STRAT_HUNT_HARVESTERS) {
		d.air_target_type = "HARVESTERS";
	}

	HouseClass* enemy = StratFindEnemyHouse(house);
	if (enemy == NULL) return;

	switch (code) {
		case LLM_STRAT_TANK_RUSH:
			StratOrderTankRush(house, enemy, d);
			break;
		case LLM_STRAT_TANYA_GROUND:
			// Tanks assault exactly as in TANK_RUSH; Tanya walks with the wave
			// on foot once the reliable-economy gate opens (StratOrderTanyaGround
			// is a no-op until then, so the directive degrades to a plain rush).
			StratOrderTankRush(house, enemy, d);
			StratOrderTanyaGround(house, enemy, d);
			break;
		case LLM_STRAT_HUNT_HARVESTERS:
			StratOrderHuntHarvesters(house, enemy);
			break;
		case LLM_STRAT_AIR_STRIKE:
			StratOrderAirStrike(house, enemy, d);
			break;
		case LLM_STRAT_TANYA_DROP:
			// Handled by the unconditional StratOrderTanyaDrop call below, which
			// runs under every directive (including this one).
			break;
		case LLM_STRAT_DEFEND:
			StratOrderDefend(house, enemy);
			break;
		case LLM_STRAT_PHASE_INFILTRATION:
			StratOrderPhaseInfiltration(house, enemy, d);
			break;
		case LLM_STRAT_CRUISER_SIEGE:
			StratOrderCruiserSiege(house, enemy, d);
			break;
		case LLM_STRAT_SPY_SABOTAGE:
			StratOrderSpySabotage(house, enemy, d);
			break;
		case LLM_STRAT_CHRONO_FLANK:
			StratOrderChronoFlank(house, enemy, d);
			break;
		case LLM_STRAT_CHRONOSPHERE:
			// Trap script: charged Chronosphere removes the enemy MCV (or ore
			// truck) - teleported under our tanks and shot down.
			StratFireChronoTrap(house, enemy);
			break;
		default:
			break;
	}

	// Combat aircraft always attack the directive's priority target for every
	// offensive strategy (not only when the LLM set build_air_combat), and are
	// left alone during DEFEND.
	if (code != LLM_STRAT_DEFEND) {
		StratOrderAirStrike(house, enemy, d);
	}

	// The Chinook+Tanya drop is a self-contained parallel operation: once a
	// transport and a Tanya exist it runs to completion under EVERY directive -
	// including DEFEND - so an LLM strategy flip never cancels a prepared drop
	// (the macro layer picks TANK_RUSH/DEFEND far more often than TANYA_DROP).
	// Only the death of the Chinook/Tanya or a finished drop cycle ends it; the
	// next cycle then reloads while the new directive is being executed in
	// parallel.
	// AIBoost 25.12 (user): the drop only runs where it makes sense. On a small
	// land map (no water, enemy reachable on foot) Tanya walks with the tank
	// wave instead of being flown by a Chinook - see StratTanyaDropJustified.
	// AIBoost test flag (STRATEGY_SETTINGS.INI [AITestFlags] DisableTanyaDrop=true): the
	// Chinook drop operation is off - Tanya degrades to the on-foot walk attack
	// (she keeps fighting on the ground; only the airdrop is suppressed).
	if (!Rule.AITestDisableTanyaDrop && StratTanyaDropJustified(house)) {
		StratOrderTanyaDrop(house, enemy, d);
	} else {
		StratOrderTanyaWalk(house, enemy, d);
	}

	// AIBoost 26.12 (SPEC 2026-12-26-water-transport-landing): the amphibious
	// landing op is a second self-contained parallel operation. On water-
	// separated (island) maps it force-builds LSTs (HouseClass::AI_Vessel) and
	// ferries combat vehicles across the water under EVERY directive; on normal
	// maps LLMStrategist_BasesWaterSeparated() inside makes it a no-op.
	StratOrderAmphibOp(house, enemy);
}

void LLMStrategist_HouseTick(HouseClass* house)
{
	if (house == NULL || house->IsHuman) return;
	if (!Rule.AIUseLLM) return;

	StratEnsureWorker();

	// Pick the primary AI house whose perspective the snapshot represents.
	LONG active = InterlockedCompareExchange(&g_ActiveHouseId, 0, 0);
	if (active < 0) {
		InterlockedCompareExchange(&g_ActiveHouseId, (LONG)house->ID, -1);
	}

	// Dispatch a fresh snapshot on the macro interval when the worker is idle.
	long frame = Frame;
	long lastFrame = InterlockedCompareExchange(&g_LastSnapshotFrame, 0, 0);
	ULONG retryAt = (ULONG)InterlockedCompareExchange(&g_RetryNotBeforeTick, 0, 0);
	ULONG now = GetTickCount();
	bool retryPending = (retryAt != 0 && (LONG)(now - retryAt) < 0);
	bool due = (frame >= 0 && (frame - lastFrame) >= STRAT_SNAPSHOT_INTERVAL_FRAMES);

	if (due && !retryPending && (int)house->ID == (int)InterlockedCompareExchange(&g_ActiveHouseId, 0, 0)) {
		if (InterlockedCompareExchange(&g_WorkerBusy, 1, 0) == 0) {
			GameSnapshot snap;
			if (StratBuildSnapshot(house, snap)) {
				bool queued = false;
				{
					std::lock_guard<std::mutex> lock(g_MailboxMutex);
					if (!g_HasPendingSnapshot && !g_WorkerStop) {
						g_PendingSnapshot = std::move(snap);
						g_HasPendingSnapshot = true;
						queued = true;
					}
				}
				if (queued) {
					InterlockedExchange(&g_LastSnapshotFrame, (LONG)frame);
					g_MailboxCv.notify_one();
				} else {
					InterlockedExchange(&g_WorkerBusy, 0);
				}
			} else {
				InterlockedExchange(&g_WorkerBusy, 0);
			}
		}
	}

	// AIBoost 25.12 (user): harvester protection runs on its own cadence and
	// independently of the LLM directive (also before the first directive).
	StratUpdateHarvesterGuards(house);

	// AIBoost 31.12 (3): wall breach - send wall-destroying units at the walls
	// sealing our gem fields so the harvesters can drive in (2-wide doorway).
	StratWallBreach(house);

	// AIBoost 27.12: MIG detour - flip staged planes onto the attack run once
	// they near the staging cell (per-frame, cheap scan; see StratStageSwitchTick).
	StratStageSwitchTick(house);

	// Apply the currently published directive to this house's forces.
	StratApplyDirective(house);

	// AIBoost 30.12: the ChronoTrap also runs WITHOUT an explicit CHRONOSPHERE
	// directive: the Chronosphere is now built by the late-game HIGH tie rule
	// too (AI_Building), and for the houses the trap owns the vanilla
	// Special_Weapon_AI use is suppressed (LLMStrategist_AIChronoTrapOwns) -
	// this is the only consumer of the charge. Is_Present() gates the scans;
	// StratFireChronoTrap re-checks the charge, the rebuild wait window and
	// the MCV / ore truck targets.
	if (house->SuperWeapon[SPC_CHRONOSPHERE].Is_Present()) {
		StratFireChronoTrap(house, StratFindEnemyHouse(house));
	}
}

