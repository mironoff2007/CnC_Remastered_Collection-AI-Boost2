//
// Copyright 2020 Electronic Arts Inc.
//
// TiberianDawn.DLL and RedAlert.dll and corresponding source code is free 
// software: you can redistribute it and/or modify it under the terms of 
// the GNU General Public License as published by the Free Software Foundation, 
// either version 3 of the License, or (at your option) any later version.

// TiberianDawn.DLL and RedAlert.dll and corresponding source code is distributed 
// in the hope that it will be useful, but with permitted additional restrictions 
// under Section 7 of the GPL. See the GNU General Public License in LICENSE.TXT 
// distributed with this program. You should have received a copy of the 
// GNU General Public License along with permitted additional restrictions 
// with this program. If not, see https://github.com/electronicarts/CnC_Remastered_Collection

/* $Header: /counterstrike/HOUSE.CPP 4     3/13/97 7:11p Steve_tall $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S               ***
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer                                            *
 *                                                                                             *
 *                    File Name : HOUSE.CPP                                                    *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic                                                *
 *                                                                                             *
 *                   Start Date : May 21, 1994                                                 *
 *                                                                                             *
 *                  Last Update : November 4, 1996 [JLB]                                       *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 *   HouseClass::AI -- Process house logic.                                                    *
 *   HouseClass::AI_Aircraft -- Determines what aircraft to build next.                        *
 *   HouseClass::AI_Attack -- Handles offensive attack logic.                                  *
 *   HouseClass::AI_Base_Defense -- Handles maintaining a strong base defense.                 *
 *   HouseClass::AI_Building -- Determines what building to build.                             *
 *   HouseClass::AI_Fire_Sale -- Check for and perform a fire sale.                            *
 *   HouseClass::AI_Infantry -- Determines the infantry unit to build.                         *
 *   HouseClass::AI_Money_Check -- Handles money production logic.                             *
 *   HouseClass::AI_Power_Check -- Handle the power situation.                                 *
 *   HouseClass::AI_Unit -- Determines what unit to build next.                                *
 *   HouseClass::Abandon_Production -- Abandons production of item type specified.             *
 *   HouseClass::Active_Add -- Add an object to active duty for this house.                    *
 *   HouseClass::Active_Remove -- Remove this object from active duty for this house.          *
 *   HouseClass::Adjust_Capacity -- Adjusts the house Tiberium storage capacity.               *
 *   HouseClass::Adjust_Drain -- Adjust the power drain value of the house.                    *
 *   HouseClass::Adjust_Power -- Adjust the power value of the house.                          *
 *   HouseClass::Adjust_Threat -- Adjust threat for the region specified.                      *
 *   HouseClass::As_Pointer -- Converts a house number into a house object pointer.            *
 *   HouseClass::Assign_Handicap -- Assigns the specified handicap rating to the house.        *
 *   HouseClass::Attacked -- Lets player know if base is under attack.                         *
 *   HouseClass::Available_Money -- Fetches the total credit worth of the house.               *
 *   HouseClass::Begin_Production -- Starts production of the specified object type.           *
 *   HouseClass::Blowup_All -- blows up everything                                             *
 *   HouseClass::Can_Build -- General purpose build legality checker.                          *
 *   HouseClass::Clobber_All -- removes all objects for this house                             *
 *   HouseClass::Computer_Paranoid -- Cause the computer players to becom paranoid.            *
 *   HouseClass::Debug_Dump -- Dumps the house status data to the mono screen.                 *
 *   HouseClass::Detach -- Removes specified object from house tracking systems.               *
 *   HouseClass::Do_All_To_Hunt -- Send all units to hunt.                                     *
 *   HouseClass::Does_Enemy_Building_Exist -- Checks for enemy building of specified type.     *
 *   HouseClass::Expert_AI -- Handles expert AI processing.                                    *
 *   HouseClass::Factory_Count -- Fetches the number of factories for specified type.          *
 *   HouseClass::Factory_Counter -- Fetches a pointer to the factory counter value.            *
 *   HouseClass::Fetch_Factory -- Finds the factory associated with the object type specified. *
 *   HouseClass::Find_Build_Location -- Finds a suitable building location.                    *
 *   HouseClass::Find_Building -- Finds a building of specified type.                          *
 *   HouseClass::Find_Cell_In_Zone -- Finds a legal placement cell within the zone.            *
 *   HouseClass::Find_Juicy_Target -- Finds a suitable field target.                           *
 *   HouseClass::Fire_Sale -- Cause all buildings to be sold.                                  *
 *   HouseClass::Flag_Attach -- Attach flag to specified cell (or thereabouts).                *
 *   HouseClass::Flag_Attach -- Attaches the house flag the specified unit.                    *
 *   HouseClass::Flag_Remove -- Removes the flag from the specified target.                    *
 *   HouseClass::Flag_To_Die -- Flags the house to blow up soon.                               *
 *   HouseClass::Flag_To_Lose -- Flags the house to die soon.                                  *
 *   HouseClass::Flag_To_Win -- Flags the house to win soon.                                   *
 *   HouseClass::Get_Quantity -- Fetches the total number of aircraft of the specified type.   *
 *   HouseClass::Get_Quantity -- Gets the quantity of the building type specified.             *
 *   HouseClass::Harvested -- Adds Tiberium to the harvest storage.                            *
 *   HouseClass::HouseClass -- Constructor for a house object.                                 *
 *   HouseClass::Init -- init's in preparation for new scenario                                *
 *   HouseClass::Init_Data -- Initializes the multiplayer color data.                          *
 *   HouseClass::Is_Allowed_To_Ally -- Determines if this house is allied to make allies.      *
 *   HouseClass::Is_Ally -- Checks to see if the object is an ally.                            *
 *   HouseClass::Is_Ally -- Determines if the specified house is an ally.                      *
 *   HouseClass::Is_Hack_Prevented -- Is production of the specified type and id prohibted?    *
 *   HouseClass::Is_No_YakMig -- Determines if no more yaks or migs should be allowed.         *
 *   HouseClass::MPlayer_Defeated -- multiplayer; house is defeated                            *
 *   HouseClass::Make_Ally -- Make the specified house an ally.                                *
 *   HouseClass::Make_Enemy -- Make an enemy of the house specified.                           *
 *   HouseClass::Manual_Place -- Inform display system of building placement mode.             *
 *   HouseClass::One_Time -- Handles one time initialization of the house array.               *
 *   HouseClass::Place_Object -- Places the object (building) at location specified.           *
 *   HouseClass::Place_Special_Blast -- Place a special blast effect at location specified.    *
 *   HouseClass::Power_Fraction -- Fetches the current power output rating.                    *
 *   HouseClass::Production_Begun -- Records that production has begun.                        *
 *   HouseClass::Read_INI -- Reads house specific data from INI.                               *
 *   HouseClass::Recalc_Attributes -- Recalcs all houses existence bits.                       *
 *   HouseClass::Recalc_Center -- Recalculates the center point of the base.                   *
 *   HouseClass::Refund_Money -- Refunds money to back to the house.                           *
 *   HouseClass::Remap_Table -- Fetches the remap table for this house object.                 *
 *   HouseClass::Sell_Wall -- Tries to sell the wall at the specified location.                *
 *   HouseClass::Set_Factory -- Assign specified factory to house tracking.                    *
 *   HouseClass::Silo_Redraw_Check -- Flags silos to be redrawn if necessary.                  *
 *   HouseClass::Special_Weapon_AI -- Fires special weapon.                                    *
 *   HouseClass::Spend_Money -- Removes money from the house.                                  *
 *   HouseClass::Suggest_New_Building -- Examines the situation and suggests a building.       *
 *   HouseClass::Suggest_New_Object -- Determine what would the next buildable object be.      *
 *   HouseClass::Suggested_New_Team -- Determine what team should be created.                  *
 *   HouseClass::Super_Weapon_Handler -- Handles the super weapon charge and discharge logic.  *
 *   HouseClass::Suspend_Production -- Temporarily puts production on hold.                    *
 *   HouseClass::Tally_Score -- Fills in the score system for this round                       *
 *   HouseClass::Tiberium_Fraction -- Calculates the tiberium fraction of capacity.            *
 *   HouseClass::Tracking_Add -- Informs house of new inventory item.                          *
 *   HouseClass::Tracking_Remove -- Remove object from house tracking system.                  *
 *   HouseClass::Where_To_Go -- Determines where the object should go and wait.                *
 *   HouseClass::Which_Zone -- Determines what zone a coordinate lies in.                      *
 *   HouseClass::Which_Zone -- Determines which base zone the specified cell lies in.          *
 *   HouseClass::Which_Zone -- Determines which base zone the specified object lies in.        *
 *   HouseClass::Write_INI -- Writes the house data to the INI database.                       *
 *   HouseClass::Zone_Cell -- Finds the cell closest to the center of the zone.                *
 *   HouseClass::delete -- Deallocator function for a house object.                            *
 *   HouseClass::new -- Allocator for a house class.                                           *
 *   HouseClass::operator HousesType -- Conversion to HousesType operator.                     *
 *   HouseClass::~HouseClass -- Default destructor for a house object.                         *
 *   HouseStaticClass::HouseStaticClass -- Default constructor for house static class.         *
 *   HouseClass::AI_Raise_Power -- Try to raise power levels by selling off buildings.         *
 *   HouseClass::AI_Raise_Money -- Raise emergency cash by selling buildings.                  *
 *   HouseClass::Random_Cell_In_Zone -- Find a (technically) legal cell in the zone specified. *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include	"function.h"
#include	"vortex.h"
#include	"LLMStrategy.h"
#include	"LLMStrategist.h"
#include	"AIBOOST_LOG.H"

//#include "WolDebug.h"

//#include "CFEDEBUG.H"

/*
** New sidebar for GlyphX multiplayer. ST - 8/7/2019 10:10AM
*/
#include "SidebarGlyphx.h"

// ============================================================================
// AIBoost Logger integration for HOUSE
// ============================================================================

// Global AILog instance is defined in AIBOOST_LOG.CPP

// Log AI tick for houses
static int g_house_ai_log_counter = 0;

// AIBOOST 26.12 (user): silo deferral - "вечно строит ore silo и забивает очередь
// строительства, пусть на пару ходов его откладывает, ставит несколько штук, потом
// пауза на 3 здания". Batch size and pause length of the deferral state machine
// (HouseClass::AISiloBatchCount / AISiloPauseBuildings, counted in
// HouseClass::Production_Begun, enforced by the storage-full silo rule in
// AI_Building). The naval dock-path chain silos are exempt (dock access
// mechanism); a dock entering production resets the batch and re-arms the pause.
static int const g_AISiloBatchSize = 2;
static int const g_AISiloPauseBuildings = 3;

TFixedIHeapClass<HouseClass::BuildChoiceClass> HouseClass::BuildChoice;

int TFixedIHeapClass<HouseClass::BuildChoiceClass>::Save(Pipe &) const
{
	return(true);
}

int TFixedIHeapClass<HouseClass::BuildChoiceClass>::Load(Straw &)
{
	return(0);
}

void TFixedIHeapClass<HouseClass::BuildChoiceClass>::Code_Pointers(void)
{
}

void TFixedIHeapClass<HouseClass::BuildChoiceClass>::Decode_Pointers(void)
{
}

/*
**	AIBOOST 01.01 (user): base expansion for space-starved bases.
**	"бот не строил здания, ему не хватало места ... надо чтобы он мог и через
**	сужение поставить silo и вынести базу из узкого места где была руда и ор
**	траки создали землю, аналогично как док ставится".
**
**	Mirror of the naval dock chain (silo chain toward a goal + MCV redeploy
**	fallback), driven by lack of legal placement room inside the current base
**	zones instead of a dock demand. The state lives in a module-static array per
**	house (NOT HouseClass data members) so sizeof(HouseClass) stays identical to
**	older builds (raw save / battle-load copy in TFixedIHeapClass::Load). Zeroed
**	by AI_BaseExpansion_ResetAll() from HouseClass::Init.
*/
struct AIBaseExpansionState {
	bool Active;			// silo chain walking toward Goal
	bool Failed;			// chain exhausted / timed out -> MCV fallback
	bool MCVDeployMode;		// route a free MCV to the goal and deploy there
	bool BuildMCV;			// no free MCV: queue building one (needs repair bay)
	bool MCVPending;		// waiting for MCV prerequisites (repair bay)
	bool GiveUp;			// expansion attempts exhausted for this game
	bool Starved;			// cached scan: ordered building has no legal cell
	int ChainCount;			// ore silos placed this chain attempt
	int ChainStartSilos;	// ore silos at chain activation (delta count)
	int ChainAttempts;		// chain attempts this game (diagnostics)
	int ChainMaxPlants;		// silo budget for this chain attempt
	int StarvedScans;		// consecutive starved scans (debounce)
	unsigned long SpotCheckTick;		// heavy scan throttle (GetTickCount)
	unsigned long ModeStartMs;			// current mode start (timeouts)
	unsigned long LogTick;				// progress log throttle
	unsigned long ForceStarvedUntilMs;	// placement failure forces starvation
	COORDINATE Goal;		// open-area goal coordinate (0 = none)
	COORDINATE Anchor;		// Center at chain start
	CELL TargetCell;		// MCV deploy cell (NW neighbour = CONST placement)
	// AIBOOST 01.01 (user fix 2): harvester-clear gate + outward-chain cache.
	// "бот должен траками собрать руду и расчистить себе место, как там появится
	// место двигать туда новые постройки, если не встают туда, то двигаться
	// через дорожку silo". ClearedCells/ClearedInit track how much buildable land
	// the zone has: while the count GROWS the harvesters are clearing ore, so the
	// chain is deferred and the normal build path places buildings on the freshly
	// cleared land. Only a plateau (trucks did what they can) + still-starved
	// launches the silo chain. ChainCellReady caches "an OUTWARD chain cell exists
	// right now" so AI_Building never queues a chain silo that would have to fall
	// back into an inside-the-base gap (the 01.01 23:55 base-filling bug).
	bool ClearedInit;			// ClearedCells sampled at least once
	int ClearedCells;			// buildable (clear-to-build) cells in the base zones
	unsigned long ClearedGrowthMs;	// last tick the cleared count grew (harvester progress)
	bool ChainCellReady;			// cached: Find_Base_Chain_Cell has an outward cell
	// AIBOOST 01.02 (user fix 3): "бот застроил проход и застрял ... их смысл
	// ставить чтобы узкой проход дорожкой пройти". StarvedSinceMs bounds the
	// harvester-clear wait (the 02.01 10:44-10:51 houses 14/15 waited 7+ min
	// because the cleared count kept creeping up, so the 45 s plateau never came).
	// ChainStartDist detects a dead-end chain walk (6+ silos, goal still ~as far
	// -> fail over to the MCV fallback instead of sealing ground with silos).
	unsigned long StarvedSinceMs;	// first starved scan of this episode (0 = not starved)
	int ChainStartDist;		// Center->goal distance when the chain started
};

static AIBaseExpansionState g_AIBaseExpansion[HOUSE_COUNT];

// AIBOOST 02.02 (user fix 4): chain walkway discipline + stall debounces.
// g_BaseExpChainLastPick = cell of the last chain silo the walker picked, so the
// next silo must step off it (a connected outward snake, "узкой проход дорожкой"),
// never a cluster packing the pass mouth (02.01 13:49-13:52: 9-12 silos in a block).
// g_BaseExpChainLastCount/NoProgressMs = chain-mode no-progress stall cap.
// g_BaseExpNonStarvedStreak debounces transient non-starved scans so the 90 s
// harvester-wait clock and the room-available reset survive oscillation.
static CELL g_BaseExpChainLastPick[HOUSE_COUNT];
static int  g_BaseExpChainLastCount[HOUSE_COUNT];
static unsigned long g_BaseExpChainNoProgressMs[HOUSE_COUNT];
static int  g_BaseExpNonStarvedStreak[HOUSE_COUNT];

static AIBaseExpansionState & BaseExpState(int house)
{
	if (house < 0 || house >= HOUSE_COUNT) house = 0;
	return(g_AIBaseExpansion[house]);
}

static void AI_BaseExpansion_ResetAll(void)
{
	memset(g_AIBaseExpansion, 0, sizeof(g_AIBaseExpansion));
	memset(g_BaseExpChainLastPick, 0, sizeof(g_BaseExpChainLastPick));
	memset(g_BaseExpChainLastCount, 0, sizeof(g_BaseExpChainLastCount));
	memset(g_BaseExpChainNoProgressMs, 0, sizeof(g_BaseExpChainNoProgressMs));
	memset(g_BaseExpNonStarvedStreak, 0, sizeof(g_BaseExpNonStarvedStreak));
}

extern bool RedrawOptionsMenu;

/***********************************************************************************************
 * HouseClass::operator HousesType -- Conversion to HousesType operator.                       *
 *                                                                                             *
 *    This operator will automatically convert from a houses class object into the HousesType  *
 *    enumerated value.                                                                        *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Returns with the object's HousesType value.                                        *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   01/23/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
HouseClass::operator HousesType(void) const
{
	assert(Houses.ID(this) == ID);

	return(Class->House);
}


/***********************************************************************************************
 * HouseClass::Tiberium_Fraction -- Calculates the tiberium fraction of capacity.              *
 *                                                                                             *
 *    This will calculate the current tiberium (gold) load as a ratio of the maximum storage   *
 *    capacity.                                                                                *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Returns the current tiberium storage situation as a ratio of load over capacity.   *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/31/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
fixed HouseClass::Tiberium_Fraction(void) const
{
	if (Tiberium == 0) {
		return(0);
	}
	return(fixed(Tiberium, Capacity));
}


/***********************************************************************************************
 * HouseClass::As_Pointer -- Converts a house number into a house object pointer.              *
 *                                                                                             *
 *    Use this routine to convert a house number into the house pointer that it represents.    *
 *    A simple index into the Houses template array is not sufficient, since the array order   *
 *    is arbitrary. An actual scan through the house object is required in order to find the   *
 *    house object desired.                                                                    *
 *                                                                                             *
 * INPUT:   house -- The house type number to look up.                                         *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the house object that the house number represents.       *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   01/23/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
HouseClass * HouseClass::As_Pointer(HousesType house)
{
	if (house != HOUSE_NONE) {
		for (int index = 0; index < Houses.Count(); index++) {
			if (Houses.Ptr(index)->Class->House == house) {
				return(Houses.Ptr(index));
			}
		}
	}
	return(0);
}


/***********************************************************************************************
 * HouseClass::One_Time -- Handles one time initialization of the house array.                 *
 *                                                                                             *
 *    This basically calls the constructor for each of the houses in the game. All other       *
 *    data specific to the house is initialized when the scenario is loaded.                   *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   Only call this ONCE at the beginning of the game.                               *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   12/09/1994 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::One_Time(void)
{
	BuildChoice.Set_Heap(STRUCT_COUNT);
}


/***********************************************************************************************
 * HouseClass::Assign_Handicap -- Assigns the specified handicap rating to the house.          *
 *                                                                                             *
 *    The handicap rating will affect combat, movement, and production for the house. It can   *
 *    either make it more or less difficult for the house (controlled by the handicap value).  *
 *                                                                                             *
 * INPUT:   handicap -- The handicap value to assign to this house. The default value for      *
 *                      a house is DIFF_NORMAL.                                                *
 *                                                                                             *
 * OUTPUT:  Returns with the old handicap value.                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/09/1996 JLB : Created.                                                                 *
 *   10/22/1996 JLB : Uses act like value for multiplay only.                                  *
 *=============================================================================================*/
DiffType HouseClass::Assign_Handicap(DiffType handicap)
{
	DiffType old = Difficulty;
	Difficulty = handicap;

	if (Session.Type != GAME_NORMAL) {
		HouseTypeClass const * hptr = &HouseTypeClass::As_Reference(ActLike);
		FirepowerBias = hptr->FirepowerBias * Rule.Diff[handicap].FirepowerBias;
		GroundspeedBias = hptr->GroundspeedBias * Rule.Diff[handicap].GroundspeedBias * Rule.GameSpeedBias;
		AirspeedBias = hptr->AirspeedBias * Rule.Diff[handicap].AirspeedBias * Rule.GameSpeedBias;
		ArmorBias = hptr->ArmorBias * Rule.Diff[handicap].ArmorBias;
		ROFBias = hptr->ROFBias * Rule.Diff[handicap].ROFBias;
		CostBias = hptr->CostBias * Rule.Diff[handicap].CostBias;
		RepairDelay = Rule.Diff[handicap].RepairDelay;
		BuildDelay = Rule.Diff[handicap].BuildDelay;
		BuildSpeedBias = hptr->BuildSpeedBias * Rule.Diff[handicap].BuildSpeedBias * Rule.GameSpeedBias;
	} else {
		FirepowerBias = Rule.Diff[handicap].FirepowerBias;
		GroundspeedBias = Rule.Diff[handicap].GroundspeedBias * Rule.GameSpeedBias;
		AirspeedBias = Rule.Diff[handicap].AirspeedBias * Rule.GameSpeedBias;
		ArmorBias = Rule.Diff[handicap].ArmorBias;
		ROFBias = Rule.Diff[handicap].ROFBias;
		CostBias = Rule.Diff[handicap].CostBias;
		RepairDelay = Rule.Diff[handicap].RepairDelay;
		BuildDelay = Rule.Diff[handicap].BuildDelay;
		BuildSpeedBias = Rule.Diff[handicap].BuildSpeedBias * Rule.GameSpeedBias;
	}

	/*
	**	AIBOOST (25.12): Skirmish / online economy parity.
	**
	**	Computer houses no longer carry hidden economic advantages in
	**	skirmish and multiplayer: they pay and build with exactly the same
	**	cost / build-time multipliers as the human player (including the
	**	faction bias the human picked - the Soviet 10% cost discount only
	**	applies when the human plays Soviet too). The only deliberate
	**	advantage left is on the hardest setting (bot handicap == DIFF_EASY,
	**	i.e. skirmish "Hard"): a 25% economy boost - pays 25% less and
	**	builds 25% faster. Combat biases (firepower / armor / ROF / speed)
	**	stay exactly as assigned above, so difficulty still shapes combat
	**	strength. Campaign (GAME_NORMAL) keeps the original behaviour.
	*/
	if (Session.Type != GAME_NORMAL && !IsHuman) {
		fixed boost = (handicap == DIFF_EASY) ? fixed(3, 4) : fixed(1);
		HouseClass const * human = NULL;
		for (HousesType h = HOUSE_FIRST; h < HOUSE_COUNT; h++) {
			HouseClass const * hp = HouseClass::As_Pointer(h);
			if (hp != NULL && hp->IsHuman && !hp->IsDefeated) {
				human = hp;
				break;
			}
		}
		if (human != NULL) {
			CostBias = human->CostBias * boost;
			BuildSpeedBias = human->BuildSpeedBias * boost;
		} else {
			// No human house assigned yet (e.g. the call from HouseClass::Create
			// during scenario init): fall back to the scenario's player-side
			// difficulty values so the result is still parity-based. The real
			// assignment in SCENARIO.CPP / the DLL interface overwrites this.
			CostBias = Rule.Diff[Scen.Difficulty].CostBias * boost;
			BuildSpeedBias = Rule.Diff[Scen.Difficulty].BuildSpeedBias * Rule.GameSpeedBias * boost;
		}
	}

	return(old);
}



#ifdef CHEAT_KEYS

void HouseClass::Print_Zone_Stats(int x, int y, ZoneType zone, MonoClass * mono) const
{
	mono->Set_Cursor(x, y);
	mono->Printf("A:%-5d I:%-5d V:%-5d", ZoneInfo[zone].AirDefense, ZoneInfo[zone].InfantryDefense, ZoneInfo[zone].ArmorDefense);
}


/***********************************************************************************************
 * HouseClass::Debug_Dump -- Dumps the house status data to the mono screen.                   *
 *                                                                                             *
 *    This utility function will output the current status of the house class to the mono      *
 *    screen. Through this information bugs may be fixed or detected.                          *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/31/1994 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Debug_Dump(MonoClass * mono) const
{
	mono->Set_Cursor(0, 0);
	mono->Print(Text_String(TXT_DEBUG_HOUSE));

	mono->Set_Cursor(1, 1);mono->Printf("[%d]%14.14s", Class->House, Name());
	mono->Set_Cursor(20, 1);mono->Printf("[%d]%13.13s", ActLike, HouseTypeClass::As_Reference(ActLike).Name());
	mono->Set_Cursor(39, 1);mono->Printf("%2d", Control.TechLevel);
	mono->Set_Cursor(45, 1);mono->Printf("%2d", Difficulty);
	mono->Set_Cursor(52, 1);mono->Printf("%2d", State);
	mono->Set_Cursor(58, 1);mono->Printf("%2d", Blockage);
	mono->Set_Cursor(65, 1);mono->Printf("%2d", IQ);
	mono->Set_Cursor(72, 1);mono->Printf("%5d", (long)RepairTimer);

	mono->Set_Cursor(1, 3);mono->Printf("%08X", AScan);
	mono->Set_Cursor(10, 3);mono->Printf("%8.8s", (BuildAircraft == AIRCRAFT_NONE) ? " " : AircraftTypeClass::As_Reference(BuildAircraft).Graphic_Name());
	mono->Set_Cursor(21, 3);mono->Printf("%3d", CurAircraft);
	mono->Set_Cursor(27, 3);mono->Printf("%8d", Credits);
	mono->Set_Cursor(37, 3);mono->Printf("%5d", Power);
	mono->Set_Cursor(45, 3);mono->Printf("%04X", RadarSpied);
	mono->Set_Cursor(52, 3);mono->Printf("%5d", PointTotal);
	mono->Set_Cursor(62, 3);mono->Printf("%5d", (long)TeamTime);
	mono->Set_Cursor(71, 3);mono->Printf("%5d", (long)AlertTime);

	mono->Set_Cursor(1, 5);mono->Printf("%08X", BScan);
	mono->Set_Cursor(10, 5);mono->Printf("%8.8s", (BuildStructure == STRUCT_NONE) ? " " : BuildingTypeClass::As_Reference(BuildStructure).Graphic_Name());
	mono->Set_Cursor(21, 5);mono->Printf("%3d", CurBuildings);
	mono->Set_Cursor(27, 5);mono->Printf("%8d", Tiberium);
	mono->Set_Cursor(37, 5);mono->Printf("%5d", Drain);
	mono->Set_Cursor(44, 5);mono->Printf("%16.16s", QuarryName[PreferredTarget]);
	mono->Set_Cursor(62, 5);mono->Printf("%5d", (long)TriggerTime);
	mono->Set_Cursor(71, 5);mono->Printf("%5d", (long)BorrowedTime);

	mono->Set_Cursor(1, 7);mono->Printf("%08X", UScan);
	mono->Set_Cursor(10, 7);mono->Printf("%8.8s", (BuildUnit == UNIT_NONE) ? " " : UnitTypeClass::As_Reference(BuildUnit).Graphic_Name());
	mono->Set_Cursor(21, 7);mono->Printf("%3d", CurUnits);
	mono->Set_Cursor(27, 7);mono->Printf("%8d", Control.InitialCredits);
	mono->Set_Cursor(38, 7);mono->Printf("%5d", UnitsLost);
	mono->Set_Cursor(44, 7);mono->Printf("%08X", Allies);
	mono->Set_Cursor(71, 7);mono->Printf("%5d", (long)Attack);

	mono->Set_Cursor(1, 9);mono->Printf("%08X", IScan);
	mono->Set_Cursor(10, 9);mono->Printf("%8.8s", (BuildInfantry == INFANTRY_NONE) ? " " : InfantryTypeClass::As_Reference(BuildInfantry).Graphic_Name());
	mono->Set_Cursor(21, 9);mono->Printf("%3d", CurInfantry);
	mono->Set_Cursor(27, 9);mono->Printf("%8d", Capacity);
	mono->Set_Cursor(38, 9);mono->Printf("%5d", BuildingsLost);
	mono->Set_Cursor(45, 9);mono->Printf("%4d", Radius / CELL_LEPTON_W);
	mono->Set_Cursor(71, 9);mono->Printf("%5d", (long)AITimer);

	mono->Set_Cursor(1, 11);mono->Printf("%08X", VScan);
	mono->Set_Cursor(10, 11);mono->Printf("%8.8s", (BuildVessel == VESSEL_NONE) ? " " : VesselTypeClass::As_Reference(BuildVessel).Graphic_Name());
	mono->Set_Cursor(21, 11);mono->Printf("%3d", CurVessels);
	mono->Set_Cursor(54, 11);mono->Printf("%04X", Coord_Cell(Center));
	mono->Set_Cursor(71, 11);mono->Printf("%5d", (long)DamageTime);


	for (int index = 0; index < ARRAY_SIZE(Scen.GlobalFlags); index++) {
		mono->Set_Cursor(1+index, 15);
		if (Scen.GlobalFlags[index] != 0) {
			mono->Print("1");
		} else {
			mono->Print("0");
		}
		if (index >= 24) break;
	}
	if (Enemy != HOUSE_NONE) {
		char const * name = "";
		name = HouseClass::As_Pointer(Enemy)->Name();
		mono->Set_Cursor(53, 15);mono->Printf("[%d]%21.21s", Enemy, HouseTypeClass::As_Reference(Enemy).Name());
	}

	Print_Zone_Stats(27, 11, ZONE_NORTH, mono);
	Print_Zone_Stats(27, 13, ZONE_CORE, mono);
	Print_Zone_Stats(27, 15, ZONE_SOUTH, mono);
	Print_Zone_Stats(1, 13, ZONE_WEST, mono);
	Print_Zone_Stats(53, 13, ZONE_EAST, mono);

	mono->Fill_Attrib(1, 17, 12, 1, IsActive ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(1, 18, 12, 1, IsHuman ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(1, 19, 12, 1, IsPlayerControl ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(1, 20, 12, 1, IsAlerted ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(1, 21, 12, 1, IsDiscovered ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(1, 22, 12, 1, IsMaxedOut ? MonoClass::INVERSE : MonoClass::NORMAL);

	mono->Fill_Attrib(14, 17, 12, 1, IsDefeated ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(14, 18, 12, 1, IsToDie ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(14, 19, 12, 1, IsToWin ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(14, 20, 12, 1, IsToLose ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(14, 21, 12, 1, IsCivEvacuated ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(14, 22, 12, 1, IsRecalcNeeded ? MonoClass::INVERSE : MonoClass::NORMAL);

	mono->Fill_Attrib(27, 17, 12, 1, IsVisionary ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(27, 18, 12, 1, IsTiberiumShort ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(27, 19, 12, 1, IsSpied ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(27, 20, 12, 1, IsThieved ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(27, 21, 12, 1, IsGPSActive ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(27, 22, 12, 1, IsStarted ? MonoClass::INVERSE : MonoClass::NORMAL);

	mono->Fill_Attrib(40, 17, 12, 1, IsResigner ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(40, 18, 12, 1, IsGiverUpper ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(40, 19, 12, 1, IsBuiltSomething ? MonoClass::INVERSE : MonoClass::NORMAL);
	mono->Fill_Attrib(40, 20, 12, 1, IsBaseBuilding ? MonoClass::INVERSE : MonoClass::NORMAL);
}
#endif


/***********************************************************************************************
 * HouseClass::new -- Allocator for a house class.                                             *
 *                                                                                             *
 *    This is the allocator for a house class. Since there can be only                         *
 *    one of each type of house, this is allocator has restricted                              *
 *    functionality. Any attempt to allocate a house structure for a                           *
 *    house that already exists, just returns a pointer to the previously                      *
 *    allocated house.                                                                         *
 *                                                                                             *
 * INPUT:   house -- The house to allocate a class object for.                                 *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the allocated class object.                              *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/22/1994 JLB : Created.                                                                 *
 *=============================================================================================*/
void * HouseClass::operator new(size_t)
{
	void * ptr = Houses.Allocate();
	if (ptr) {
		((HouseClass *)ptr)->IsActive = true;
	}
	return(ptr);
}


/***********************************************************************************************
 * HouseClass::delete -- Deallocator function for a house object.                              *
 *                                                                                             *
 *    This function marks the house object as "deallocated". Such a                            *
 *    house object is available for reallocation later.                                        *
 *                                                                                             *
 * INPUT:   ptr   -- Pointer to the house object to deallocate.                                *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/22/1994 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::operator delete(void * ptr)
{
	if (ptr) {
		((HouseClass *)ptr)->IsActive = false;
	}
	Houses.Free((HouseClass *)ptr);
}


/***********************************************************************************************
 * HouseClass::HouseClass -- Constructor for a house object.                                   *
 *                                                                                             *
 *    This function is the constructor and it marks the house object                           *
 *    as being allocated.                                                                      *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/22/1994 JLB : Created.                                                                 *
 *=============================================================================================*/
#define 	VOX_NOT_READY	VOX_NONE
HouseClass::HouseClass(HousesType house) :
	RTTI(RTTI_HOUSE),
	ID(Houses.ID(this)),
	Class(HouseTypes.Ptr(house)),
	Difficulty(Scen.CDifficulty),
	FirepowerBias(1),
	GroundspeedBias(1),
	AirspeedBias(1),
	ArmorBias(1),
	ROFBias(1),
	CostBias(1),
	BuildSpeedBias(1),
	RepairDelay(0),
	BuildDelay(0),
	ActLike(Class->House),
	IsHuman(false),
	WasHuman(false),
	IsPlayerControl(false),
	IsStarted(false),
	IsAlerted(false),
	IsBaseBuilding(false),
	IsDiscovered(false),
	IsMaxedOut(false),
	IsDefeated(false),
	IsToDie(false),
	IsToLose(false),
	IsToWin(false),
	IsCivEvacuated(false),
	IsRecalcNeeded(true),
	IsVisionary(false),
	IsTiberiumShort(false),
	IsSpied(false),
	IsThieved(false),
	IsGPSActive(false),
	IsBuiltSomething(false),
	IsResigner(false),
	IsGiverUpper(false),
	IsParanoid(false),
	IsToLook(true),
	IsQueuedMovementToggle(false),
	DidRepair(false),
	IQ(Control.IQ),
	State(STATE_BUILDUP),
	JustBuiltStructure(STRUCT_NONE),
	JustBuiltInfantry(INFANTRY_NONE),
	JustBuiltUnit(UNIT_NONE),
	JustBuiltAircraft(AIRCRAFT_NONE),
	JustBuiltVessel(VESSEL_NONE),
	Blockage(0),
	RepairTimer(0),
	AlertTime(0),
	BorrowedTime(0),
	BScan(0),
	ActiveBScan(0),
	OldBScan(0),
	UScan(0),
	ActiveUScan(0),
	OldUScan(0),
	IScan(0),
	ActiveIScan(0),
	OldIScan(0),
	AScan(0),
	ActiveAScan(0),
	OldAScan(0),
	VScan(0),
	ActiveVScan(0),
	OldVScan(0),
	CreditsSpent(0),
	HarvestedCredits(0),
	StolenBuildingsCredits(0),
	CurUnits(0),
	CurBuildings(0),
	CurInfantry(0),
	CurVessels(0),
	CurAircraft(0),
	Tiberium(0),
	Credits(0),
	Capacity(0),
	AircraftTotals(NULL),
	InfantryTotals(NULL),
	UnitTotals(NULL),
	BuildingTotals(NULL),
	VesselTotals(NULL),
	DestroyedAircraft(NULL),
	DestroyedInfantry(NULL),
	DestroyedUnits(NULL),
	DestroyedBuildings(NULL),
	DestroyedVessels(NULL),
	CapturedBuildings(NULL),
	TotalCrates(NULL),
	AircraftFactories(0),
	InfantryFactories(0),
	UnitFactories(0),
	BuildingFactories(0),
	VesselFactories(0),
	Power(0),
	Drain(0),
	AircraftFactory(-1),
	InfantryFactory(-1),
	UnitFactory(-1),
	BuildingFactory(-1),
	VesselFactory(-1),
	Radar(RADAR_NONE),
	FlagLocation(TARGET_NONE),
	FlagHome(0),
	UnitsLost(0),
	BuildingsLost(0),
	WhoLastHurtMe(house),
	StartLocationOverride(-1),
	Center(0),
	Radius(0),
	LATime(0),
	LAType(RTTI_NONE),
	LAZone(ZONE_NONE),
	LAEnemy(HOUSE_NONE),
	ToCapture(TARGET_NONE),
	RadarSpied(0),
	PointTotal(0),
	PreferredTarget(QUARRY_ANYTHING),
	ScreenShakeTime(0),
	Attack(0),
	Enemy(HOUSE_NONE),
	AITimer(0),
	UnitToTeleport(0),
	BuildStructure(STRUCT_NONE),
	BuildUnit(UNIT_NONE),
	BuildInfantry(INFANTRY_NONE),
	BuildAircraft(AIRCRAFT_NONE),
	BuildVessel(VESSEL_NONE),
	NukeDest(0),
	Allies(0),
	DamageTime(TICKS_PER_MINUTE * Rule.DamageDelay),
	TeamTime(TICKS_PER_MINUTE * Rule.TeamDelay),
	TriggerTime(0),
	SpeakAttackDelay(1),
	SpeakPowerDelay(1),
	SpeakMoneyDelay(1),
	SpeakMaxedDelay(1),
	RemapColor(Class->RemapColor),
	DebugUnlockBuildables(false)
{
	/*
	**	Explicit in-place construction of the super weapons is
	**	required here because the default constructor for super
	**	weapons must serve as a no-initialization constructor (save/load reasons).
	*/
	new (&SuperWeapon[SPC_NUCLEAR_BOMB]) SuperClass(TICKS_PER_MINUTE * Rule.NukeTime, true, VOX_ABOMB_PREPPING, VOX_ABOMB_READY, VOX_NOT_READY, VOX_INSUFFICIENT_POWER);
	new (&SuperWeapon[SPC_SONAR_PULSE]) SuperClass(TICKS_PER_MINUTE * Rule.SonarTime, false, VOX_NONE, VOX_SONAR_AVAILABLE, VOX_NOT_READY, VOX_NOT_READY);
	new (&SuperWeapon[SPC_CHRONOSPHERE]) SuperClass(TICKS_PER_MINUTE * Rule.ChronoTime, true, VOX_CHRONO_CHARGING, VOX_CHRONO_READY, VOX_NOT_READY, VOX_INSUFFICIENT_POWER);
	new (&SuperWeapon[SPC_PARA_BOMB]) SuperClass(TICKS_PER_MINUTE * Rule.ParaBombTime, false, VOX_NONE, VOX_NONE, VOX_NOT_READY, VOX_NOT_READY);
	new (&SuperWeapon[SPC_PARA_INFANTRY]) SuperClass(TICKS_PER_MINUTE * Rule.ParaInfantryTime, false, VOX_NONE, VOX_NONE, VOX_NOT_READY, VOX_NOT_READY);
	new (&SuperWeapon[SPC_SPY_MISSION]) SuperClass(TICKS_PER_MINUTE * Rule.SpyTime, false, VOX_NONE, VOX_SPY_PLANE, VOX_NOT_READY, VOX_NOT_READY);
	new (&SuperWeapon[SPC_IRON_CURTAIN]) SuperClass(TICKS_PER_MINUTE * Rule.IronCurtainTime, true, VOX_IRON_CHARGING, VOX_IRON_READY, VOX_NOT_READY, VOX_INSUFFICIENT_POWER);
	new (&SuperWeapon[SPC_GPS]) SuperClass(TICKS_PER_MINUTE * Rule.GPSTime, true, VOX_NONE, VOX_NONE, VOX_NOT_READY, VOX_INSUFFICIENT_POWER);

    // Chthon CFE Note: Change the recharges on Chronosphere and Iron Curtain if OpenRA-style supers are enabled
    if (Rule.EnableQuickSupers){
        SuperWeapon[SPC_CHRONOSPHERE].Set_Recharge_Time(2 * TICKS_PER_MINUTE);
        SuperWeapon[SPC_IRON_CURTAIN].Set_Recharge_Time(2 * TICKS_PER_MINUTE);
    }
    
	memset(UnitsKilled, '\0', sizeof(UnitsKilled));
	memset(BuildingsKilled, '\0', sizeof(BuildingsKilled));
	memset(BQuantity, '\0', sizeof(BQuantity));
	memset(UQuantity, '\0', sizeof(UQuantity));
	memset(IQuantity, '\0', sizeof(IQuantity));
	memset(AQuantity, '\0', sizeof(AQuantity));
	memset(VQuantity, '\0', sizeof(VQuantity));
	memset(AIBuildFailCount, '\0', sizeof(AIBuildFailCount));
	memset(AIBuildBanUntilMs, '\0', sizeof(AIBuildBanUntilMs));
	memset(AIBuildFailCountU, '\0', sizeof(AIBuildFailCountU));
	memset(AIBuildBanUntilMsU, '\0', sizeof(AIBuildBanUntilMsU));
	memset(AIBuildFailCountV, '\0', sizeof(AIBuildFailCountV));
	memset(AIBuildBanUntilMsV, '\0', sizeof(AIBuildBanUntilMsV));
	strcpy(IniName, Text_String(TXT_COMPUTER));	// Default computer name.
	HouseTriggers[house].Clear();
	memset((void *)&Regions[0], 0x00, sizeof(Regions));
	Make_Ally(house);
	Assign_Handicap(Scen.CDifficulty);

	/*
	**	Set the time of the first AI attack.
	*/
	//Attack = Rule.AttackDelay * Random_Pick(TICKS_PER_MINUTE/2, TICKS_PER_MINUTE*2);
	//Delay First Attack, by Bast75
	Attack = Rule.AIAttackFirstTime * Random_Pick(TICKS_PER_MINUTE / 2, TICKS_PER_MINUTE * 2);

	Init_Unit_Trackers();
}


/***********************************************************************************************
 * HouseClass::~HouseClass -- House class destructor                                           *
 *                                                                                             *
 *                                                                                             *
 *                                                                                             *
 * INPUT:    Nothing                                                                           *
 *                                                                                             *
 * OUTPUT:   Nothing                                                                           *
 *                                                                                             *
 * WARNINGS: None                                                                              *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *    8/6/96 4:48PM ST : Created                                                               *
 *=============================================================================================*/
HouseClass::~HouseClass (void)
{
	Class = 0;

	Free_Unit_Trackers();
}


/***********************************************************************************************
 * HouseStaticClass::HouseStaticClass -- Default constructor for house static class.           *
 *                                                                                             *
 *    This is the default constructor that initializes all the values to their default         *
 *    settings.                                                                                *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/31/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
HouseStaticClass::HouseStaticClass(void) :
	IQ(0),
	TechLevel(1),
	Allies(0),
	MaxUnit(Rule.UnitMax/6),
	MaxBuilding(Rule.BuildingMax/6),
	MaxInfantry(Rule.InfantryMax/6),
	MaxVessel(Rule.VesselMax/6),
	MaxAircraft(Rule.UnitMax/6),
	InitialCredits(0),
	Edge(SOURCE_NORTH)
{
}

//By Bast75, Change house to Stolen Tech House
void HouseClass::SetStolenTech() {
	if (Rule.AllowTechStealing) {
		HasStolenTech = 1;
		ActLike = HOUSE_JP;
		for (int indexOwn = 0; indexOwn < Buildings.Count(); indexOwn++) {
			BuildingClass * OwnBuilding = Buildings.Ptr(indexOwn);
			if (OwnBuilding != NULL && OwnBuilding->House == this && OwnBuilding->Strength > 0) {
				OwnBuilding->House->ActLike = HOUSE_JP;
				OwnBuilding->House->HasStolenTech = 1;
			}
		}
		if (IsHuman) {
			//How do we reset the sidebar? Now the Human has to redeploy Contruction Yard to MCV and back to update the sidebar.
			IsRecalcNeeded = true; //this should start a recalculation of the buildable objects.
		}
	}
}

/***********************************************************************************************
 * HouseClass::Can_Build -- General purpose build legality checker.                            *
 *                                                                                             *
 *    This routine is called when it needs to be determined if the specified object type can   *
 *    be built by this house. Production and sidebar maintenance use this routine heavily.     *
 *                                                                                             *
 * INPUT:   type  -- Pointer to the type of object that legality is to be checked for.         *
 *                                                                                             *
 *          house -- This is the house to check for legality against. Note that this might     *
 *                   not be 'this' house since the check could be from a captured factory.     *
 *                   Captured factories build what the original owner of them could build.     *
 *                                                                                             *
 * OUTPUT:  Can the specified object be built?                                                 *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/04/1995 JLB : Created.                                                                 *
 *   08/12/1995 JLB : Updated for GDI building sandbag walls in #9.                            *
 *   10/23/1996 JLB : Hack to allow Tanya to both sides in multiplay.                          *
 *   11/04/1996 JLB : Computer uses prerequisite record.                                       *
 *=============================================================================================*/
bool HouseClass::Can_Build(ObjectTypeClass const * type, HousesType house) const
{
	assert(Houses.ID(this) == ID);
	assert(type != NULL);

	/*
	**	An object with a prohibited tech level availability will never be allowed, regardless
	**	of who requests it.
	*/
	if (((TechnoTypeClass const *)type)->Level == -1) return(false);

#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
	/*
	** If this is a CounterStrike II-only unit, and we're playing a multiplayer
	** game in 'downshifted' mode against CounterStrike or Red Alert, then
	** don't allow building this unit.
	*/
	if (!NewUnitsEnabled) {
		switch(type->What_Am_I()) {
			case RTTI_INFANTRYTYPE:
				if ( ((InfantryTypeClass *)type)->ID >= INFANTRY_RA_COUNT)
					return(false);
				break;
			case RTTI_UNITTYPE:
				if ( ((UnitTypeClass *)type)->ID >= UNIT_RA_COUNT)
					return(false);
				break;
			case RTTI_VESSELTYPE:
				if ( ((VesselTypeClass *)type)->ID >= VESSEL_RA_COUNT)
					return(false);
				break;
			default:
				break;
		}
	}
#endif

	/*
	**	The computer can always build everything.
	*/
	if (!IsHuman && Session.Type == GAME_NORMAL) return(true);

	/*
	**	Special hack to get certain objects to exist for both sides in the game.
	*/
	int own = type->Get_Ownable();

	/*
	**	Check to see if this owner can build the object type specified.
	*/
	if (((1L << house) & own) == 0) {
		return(false);
	}

	/*
	**	Perform some equivalency fixups for the building existence flags.
	*/
	long flags = ActiveBScan;

	/*
	**	The computer records prerequisite buildings because it can't relay on the
	**	sidebar to keep track of this information.
	*/
	if (!IsHuman) {
		flags = OldBScan;
	}

	int pre = ((TechnoTypeClass const *)type)->Prerequisite;

	/*
	**	Advanced power also serves as a prerequisite for normal power.
	*/
	if (flags & STRUCTF_ADVANCED_POWER) flags |= STRUCTF_POWER;

	/*
	**	Either tech center counts as a prerequisite.
	*/
	if (Session.Type != GAME_NORMAL) {
		if ((flags & (STRUCTF_SOVIET_TECH|STRUCTF_ADVANCED_TECH)) != 0) flags |= STRUCTF_SOVIET_TECH|STRUCTF_ADVANCED_TECH;
	}

	int level = Control.TechLevel;
#ifdef CHEAT_KEYS
	if (Debug_Cheat) {
		level = 98;
		pre = 0;
	}
#endif

	// ST - 8/23/2019 4:53PM
	if (DebugUnlockBuildables) {
		level = 98;
		pre = 0;
	}			

	/*
	**	See if the prerequisite requirements have been met.
	*/
	return((pre & flags) == pre && ((TechnoTypeClass const *)type)->Level <= (unsigned)level);
}


/***************************************************************************
 * HouseClass::Init -- init's in preparation for new scenario              *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   12/07/1994 BR : Created.                                              *
 *   12/17/1994 JLB : Resets tracker bits.                                 *
 *=========================================================================*/
void HouseClass::Init(void)
{
	Houses.Free_All();

	for (HousesType index = HOUSE_FIRST; index < HOUSE_COUNT; index++) {
		HouseTriggers[index].Clear();
	}

	LLMStrategy_Reset();
	LLMStrategist_NewMatch();
	AI_BaseExpansion_ResetAll();
}

// Object selection list is switched with player context for GlyphX. ST - 8/7/2019 10:11AM
extern void Logic_Switch_Player_Context(HouseClass *house);
extern bool MPSuperWeaponDisable;

/***********************************************************************************************
 * HouseClass::AI -- Process house logic.                                                      *
 *                                                                                             *
 *    This handles the AI for the house object. It should be called once per house per game    *
 *    tick. It processes all house global tasks such as low power damage accumulation and      *
 *    house specific trigger events.                                                           *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   12/27/1994 JLB : Created.                                                                 *
 *   07/17/1995 JLB : Limits EVA speaking unless the player can do something.                  *
 *=============================================================================================*/
extern void Recalculate_Placement_Distances();

// ---------------------------------------------------------------------------
// AIBOOST 31.12 (user): INFANTRY RUSH (mode 5) tank fallback -
// "если 2-3 волны пехоты не победили надо переходить в танки". When the
// composed waves fail to break the enemy defence, the doctrine pivots to
// armor: the war factory cap unlocks, the tank cap unlocks, the AI_Unit
// main-battle-tank doctrine opens and the barracks goes quiet so every
// credit flows into the tank stream. The wave counter lives in a MODULE
// array because the HouseClass layout is frozen (save compatibility,
// fbe62084); it resets to zero on process restart / save load, which is
// acceptable - the fallback simply re-arms after that many more waves.
// ---------------------------------------------------------------------------
// SPEC 2027-01-01 (user): "сократи до 2х волн, потом танковый раш" - the
// infantry-rush doctrine pivots to armor after TWO waves instead of three.
// SPEC 2027-01-01 (user): "AIB_TANK_FALLBACK_WAVES вынеси в ini" - the
// threshold now lives in STRATEGY_SETTINGS.INI [StrategySettings] as
// AITankFallbackWaves (default 2, clamped to >= 1 in ProcessStrategySettings).
#define AIB_TANK_FALLBACK_WAVES Rule.AITankFallbackWaves
// AIBOOST 31.12 (user, round 7): "волну надо не растягивать, их надо иногда
// подсобирать в кучу, бегут с разной скоростью" - every AIB_RALLY_PERIOD
// seconds the hammer opens a one-second rally window (stateless timing via
// the global ::Frame) and pulls stragglers back onto the pack's target.
#define AIB_RALLY_PERIOD 20 // seconds
static int  aibRushWavesSent[HOUSE_COUNT] = {0};
static bool aibTankFallbackAnnounced[HOUSE_COUNT] = {false};
// SPEC 2027-01-01 (strategy pipeline): one-shot log mask for the mode-5 release
// (tank fallback + radar -> back to the dynamic game). Module array because the
// HouseClass layout is frozen.
static bool aibRushReleased[HOUSE_COUNT] = {false};

static inline bool AIB_TankFallback(HouseClass * house) {
	return (house != NULL && house->ID >= 0 && house->ID < HOUSE_COUNT &&
		aibRushWavesSent[house->ID] >= AIB_TANK_FALLBACK_WAVES);
}

void HouseClass::AI(void)
{
	assert(Houses.ID(this) == ID);
	
	// Log house AI tick every 30 frames
	g_house_ai_log_counter++;
	if (g_house_ai_log_counter >= 30 && AILog.IsEnabled()) {
		g_house_ai_log_counter = 0;
		AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
			"House AI: name=%s IsHuman=%d IsBaseBuilding=%d IQ=%d Credits=%ld",
			Name(), IsHuman, IsBaseBuilding, IQ, Credits);
	}

	// Set PlayerPtr to be this house. ST - 8/7/2019 10:12AM
	Logic_Switch_Player_Context(this);

	/*
	**	If base building has been turned on by a trigger, then force the house to begin
	**	production and team creation as well. This is also true if the IQ is high enough to
	**	being base building.
	*/
	if (!IsHuman && (IsBaseBuilding || IQ >= Rule.IQProduction)) {
		IsBaseBuilding = true;
		IsStarted = true;
		IsAlerted = true;
		
		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
				"House %s: base building ENABLED (IQ=%d >= Rule.IQProduction=%d)",
				Name(), IQ, Rule.IQProduction);
		}
	}
	if (!IsHuman) {
		// SPEC 2026-12-30: one-shot start-of-match INFANTRY RUSH decision.
		// Deliberately OUTSIDE the Rule.AIUseLLM gate below: the hard test flags
		// in STRATEGY_SETTINGS.INI (ForceInfantryRush / DisableInfantryRush) must work
		// even with the LLM disabled. The LLM path inside additionally requires
		// AIUseLLM + AILLMApplyStrategy + AIStrategyMode==0 and only queries when
		// the two starting bases are close (AILLMInfantryRushMaxBaseDist).
		AI_UpdateLLMRushAnalysis();
		// SPEC 2027-01-01 (strategy pipeline): the deterministic Tanya-drop delivery
		// advice (2nd war factory + radar trigger; base distance + enemy defensive
		// structures -> AIR Chinook drop or GROUND walk). Deliberately OUTSIDE the
		// Rule.AIUseLLM gate below - user: "дроп выбирает чисто алгоритм (дистанция+
		// доты, без LLM)". Throttled internally to one evaluation per ~5 s per house.
		LLMStrategist_UpdateDropAdvice(this);
		// SPEC 2027-01-02 (fire-rate micro, round 7): shot-driven target
		// rotation - when a bot tank fires (LLMStrategist_OnTankFired, hooked
		// from UnitClass::Firing_AI), the next due tick switches it to a
		// DIFFERENT nearby enemy and resets the reload (Arm = 0), imitating the
		// human "click after every shot" rhythm; tanks with a dead/cleared/CELL
		// TarCom re-acquire a live enemy instead of freezing ("shoots one spot
		// without turret rotation" state). Deliberately OUTSIDE the
		// Rule.AIUseLLM gate below: it must work even with the LLM disabled. No
		// movement / mission changes; per-tank pacing and slot cap enforced
		// internally.
		LLMStrategist_UnitMicroTick(this);
	}
	if (!IsHuman && Rule.AIUseLLM) {
		// One-time global tactic decision (play navy or not): ALWAYS request the
		// LM Studio analysis as soon as the map starts - independent of base
		// building state / IQ. The request itself is sent only once per house.
		AI_UpdateLLMNavyAnalysis();
		LLMStrategist_HouseTick(this);
		// One-shot radar tactic plan (USSR only): the moment the radar goes up
		// (queued or built - BQuantity counts both), ask the LLM to rank
		// TANYA_DROP / MIG_SQUAD / NAVAL_PUSH for the rest of the match. The
		// call is one-shot per house per match and skips Allied houses and
		// rush doctrines internally.
		// if (BQuantity[STRUCT_RADAR] >= 1) {
			// LLMStrategist_RequestRadarTacticPlan(this);
		// }
	}

	/*
	**	Check to see if the house wins.
	*/
	if (Session.Type == GAME_NORMAL && IsToWin && BorrowedTime == 0 && Blockage <= 0) {
		IsToWin = false;
		if (this == PlayerPtr) {
			PlayerWins = true;
		} else {
			PlayerLoses = true;
		}
	}

	/*
	**	Check to see if the house loses.
	*/
	if (Session.Type == GAME_NORMAL && IsToLose && BorrowedTime == 0) {
		IsToLose = false;
		if (this == PlayerPtr) {
			PlayerLoses = true;
		} else {
			PlayerWins = true;
		}
	}

	/*
	**	Check to see if all objects of this house should be blown up.
	*/
	if (IsToDie && BorrowedTime == 0) {
		IsToDie = false;
		Blowup_All();
		if (Session.Type == GAME_GLYPHX_MULTIPLAYER) {
			MPlayer_Defeated();
		}
	}

	/*
	**	Double check power values to correct illegal conditions. It is possible to
	**	get a power output of negative (one usually) as a result of damage sustained
	**	and the fixed point fractional math involved with power adjustments. If the
	**	power rating drops below zero, then make it zero.
	*/
	Power = max(Power, 0);
	Drain = max(Drain, 0);

	/*
	**	If the base has been alerted to the enemy and should be attacking, then
	**	see if the attack timer has expired. If it has, then create the attack
	**	teams.
	*/
	if (IsAlerted && AlertTime == 0) {

		/*
		**	Adjusted to reduce maximum number of teams created.
		*/
		int maxteams = Random_Pick(2, (int)(((Control.TechLevel-1)/3)+1));
		for (int index = 0; index < maxteams; index++) {
			TeamTypeClass const * ttype = Suggested_New_Team(true);
			if (ttype != NULL) {
				ScenarioInit++;
				ttype->Create_One_Of();
				ScenarioInit--;
			}
		}
		AlertTime = Rule.AutocreateTime * Random_Pick(TICKS_PER_MINUTE/2, TICKS_PER_MINUTE*2);
//		int mintime = Rule.AutocreateTime * (TICKS_PER_MINUTE/2);
//		int maxtime = Rule.AutocreateTime * (TICKS_PER_MINUTE*2);
//		AlertTime = Random_Pick(mintime, maxtime);
	}

	/*
	**	If this house's flag waypoint is a valid cell, see if there's
	**	someone sitting on it.  If so, make the scatter.
	*/
	if (FlagHome != 0 && (Frame % TICKS_PER_SECOND) == 0) {

		TechnoClass * techno = Map[FlagHome].Cell_Techno();
		if (techno != NULL) {
			bool moving = false;
			if (techno->Is_Foot()) {
				if (Target_Legal(((FootClass *)techno)->NavCom)) {
					moving = true;
				}
			}

			if (!moving) {
				techno->Scatter(0, true, true);
			}
		}
	}

	/*
	**	Create teams for this house if necessary.
	** (Use the same timer for some extra capture-the-flag logic.)
	*/
	if (!IsAlerted && !TeamTime) {

		TeamTypeClass const * ttype = Suggested_New_Team(false);
		if (ttype) {
			ttype->Create_One_Of();
		}

		TeamTime = Rule.TeamDelay * TICKS_PER_MINUTE;
	}

	/*
	**	If there is insufficient power, then all buildings that are above
	**	half strength take a little bit of damage.
	*/
	if (DamageTime == 0) {

		/*
		**	When the power is below required, then the buildings will take damage over
		**	time.
		*/
		if (Power_Fraction() < 1) {
			for (int index = 0; index < Buildings.Count(); index++) {
				BuildingClass & b = *Buildings.Ptr(index);

				if (b.House == this && b.Health_Ratio() > Rule.ConditionYellow) {
					// BG: Only damage buildings that require power, to keep the
					//     land mines from blowing up under low-power conditions
					if (b.Class->Drain) {
						int damage = 1;
						b.Take_Damage(damage, 0, WARHEAD_AP, 0);
					}
				}
			}
		}
		DamageTime = TICKS_PER_MINUTE * Rule.DamageDelay;
	}

	/*
	**	If there are no more buildings to sell, then automatically cancel the
	**	sell mode.
	*/
	if (PlayerPtr == this && !ActiveBScan && Map.IsSellMode) {
		Map.Sell_Mode_Control(0);
	}

	/*
	**	Various base conditions may be announced to the player. Typically, this would be
	**	low tiberium capacity or low power.
	*/
	if (PlayerPtr == this) {

		if (SpeakMaxedDelay == 0 && Available_Money() < 100 && UnitFactories+BuildingFactories+InfantryFactories > 0) {
			Speak(VOX_NEED_MO_MONEY);
			Map.Flash_Money();
			SpeakMaxedDelay = Options.Normalize_Delay(TICKS_PER_MINUTE * Rule.SpeakDelay);

			int text_id = TXT_INSUFFICIENT_FUNDS;
			char const * text = Text_String(TXT_INSUFFICIENT_FUNDS);
			if (text != NULL) {
				Session.Messages.Add_Message(NULL, text_id, text, PCOLOR_GREEN, TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW, Rule.MessageDelay * TICKS_PER_MINUTE);
			}
		}

		if (SpeakMaxedDelay == 0 && IsMaxedOut) {
			IsMaxedOut = false;
			if ((Capacity - Tiberium) < 300 && Capacity > 500 && (ActiveBScan & (STRUCTF_REFINERY | STRUCTF_CONST))) {
 				Speak(VOX_NEED_MO_CAPACITY);
				SpeakMaxedDelay = Options.Normalize_Delay(TICKS_PER_MINUTE * Rule.SpeakDelay);
			}
		}
		if (SpeakPowerDelay == 0 && Power_Fraction() < 1) {
			if (ActiveBScan & STRUCTF_CONST) {
				Speak(VOX_LOW_POWER);
				SpeakPowerDelay = Options.Normalize_Delay(TICKS_PER_MINUTE * Rule.SpeakDelay);
				Map.Flash_Power();

				int text_id = -1;
				char const * text = NULL;
				if (BQuantity[STRUCT_AAGUN] > 0) {
					text = Text_String(TXT_POWER_AAGUN);
					text_id = TXT_POWER_AAGUN;
				}
				if (BQuantity[STRUCT_TESLA] > 0) {
					text = Text_String(TXT_POWER_TESLA);
					text_id = TXT_POWER_TESLA;
				}
				if (text == NULL) {
					text = Text_String(TXT_LOW_POWER);
					text_id = TXT_LOW_POWER;
				}
				if (text != NULL) {
					Session.Messages.Add_Message(NULL, text_id, text, PCOLOR_GREEN, TPF_6PT_GRAD|TPF_USE_GRAD_PAL|TPF_FULLSHADOW, Rule.MessageDelay * TICKS_PER_MINUTE);
				}
			}
		}
	}

	/*
	**	If there is a flag associated with this house, then mark it to be
	**	redrawn.
	*/
	if (Target_Legal(FlagLocation)) {
		UnitClass * unit = As_Unit(FlagLocation);
		if (unit) {
			unit->Mark(MARK_CHANGE);
		} else {
			CELL cell = As_Cell(FlagLocation);
			Map[cell].Flag_Update();
			Map[cell].Redraw_Objects();
		}
	}

	bool is_time = false;

	/*
	**	Triggers are only checked every so often. If the trigger timer has expired,
	**	then set the trigger processing flag.
	*/
	if (TriggerTime == 0 || IsBuiltSomething) {
		is_time = true;
		TriggerTime = TICKS_PER_MINUTE/10;
		IsBuiltSomething = false;
	}

	/*
	**	Process any super weapon logic required.
	*/

	if (Session.Type != GAME_GLYPHX_MULTIPLAYER || !MPSuperWeaponDisable) {
		Super_Weapon_Handler();
	}

#ifdef FIXIT_VERSION_3			//	For endgame auto-sonar pulse.
	if( (Session.Type != GAME_NORMAL || !IsHuman) && Scen.AutoSonarTimer == 0 )
	{
		//	If house has nothing but subs left, do an automatic sonar pulse to reveal them.
		if( VQuantity[ VESSEL_SS ] > 0 )		//	Includes count of VESSEL_MISSILESUBs. ajw
		{
			int iCount = 0;
			int i;
			for( i = 0; i != STRUCT_COUNT-3; ++i )
			{
				iCount += BQuantity[ i ];
			}
			if( !iCount )
			{
				for( i = 0; i != UNIT_RA_COUNT-3; ++i )
				{
					iCount += UQuantity[ i ];
				}
				if( !iCount )
				{
					//	ajw - Found bug - house's civilians are not removed from IQuantity when they die.
					//	Workaround...
					for( i = 0; i <= INFANTRY_DOG; ++i )
					{
						iCount += IQuantity[ i ];
					}
					if( !iCount )
					{
						for( i = 0; i != AIRCRAFT_COUNT; ++i )
						{
							iCount += AQuantity[ i ];
						}
						if( !iCount )
						{
							for( i = 0; i != VESSEL_RA_COUNT; ++i )
							{
								if( i != VESSEL_SS )
									iCount += VQuantity[ i ];
							}
							if( !iCount )
							{
								//	Do the ping.
								for (int index = 0; index < Vessels.Count(); index++) {
									VesselClass * sub = Vessels.Ptr(index);
									if (*sub == VESSEL_SS || *sub == VESSEL_MISSILESUB) {
										sub->PulseCountDown = 15 * TICKS_PER_SECOND;
										sub->Do_Uncloak();
									}
								}
								bAutoSonarPulse = true;
							}
						}
					}
				}
			}
		}
	}
#endif

	if (Session.Type != GAME_NORMAL) {
		Check_Pertinent_Structures();
	}

	/*
	** Special win/lose check for multiplayer games; by-passes the
	** trigger system.  We must wait for non-zero frame, because init
	** may not properly set IScan etc for each house; you have to go
	** through each object's AI before it will be properly set.
	*/
	if (Session.Type != GAME_NORMAL && !IsDefeated &&
		!ActiveBScan && !ActiveAScan && !UScan && !ActiveIScan && !ActiveVScan && Frame > 0) {
		MPlayer_Defeated();
	}

	/*
	**	Try to spring all events attached to this house. The triggers will check
	**	for themselves if they actually need to be sprung or not.
	*/
	for (int index = 0; index < HouseTriggers[Class->House].Count(); index++) {
		if (HouseTriggers[Class->House][index]->Spring() && index > 0) {
			index--;
			continue;
		}
	}

	/*
	**	If a radar facility is not present, but the radar is active, then turn the radar off.
	**	The radar also is turned off when the power gets below 100% capacity.
	*/
	if (PlayerPtr == this) {
		bool jammed = true;

		/*
		** Find if there are any radar facilities, and if they're jammed or not
		*/

		if (IsGPSActive) {
			jammed = false;
		} else {
			for (int index = 0; index < Buildings.Count(); index++) {
				BuildingClass * building = Buildings.Ptr(index);
#ifdef FIXIT_RADAR_JAMMED
				if (building != NULL && !building->IsInLimbo && building->House == PlayerPtr) {
#else
				if (building && building->House == PlayerPtr) {
#endif
					if (*building == STRUCT_RADAR /* || *building == STRUCT_EYE */) {
						if (!building->IsJammed) {
							jammed = false;
							break;
						}
					}
				}
			}
		}

		Map.Set_Jammed(this, jammed);
// Need to add in here where we activate it when only GPS is active.
		if (Map.Is_Radar_Active()) {
			if (ActiveBScan & STRUCTF_RADAR) {
				if (Power_Fraction() < 1 && !IsGPSActive) {
					Map.Radar_Activate(0);
				}
			} else {
				if (!IsGPSActive) {
					Map.Radar_Activate(0);
				}
			}

		} else {
			if (IsGPSActive || (ActiveBScan & STRUCTF_RADAR)) {
				if (Power_Fraction() >= 1 || IsGPSActive) {
					Map.Radar_Activate(1);
				}
			} else {
				if (Map.Is_Radar_Existing()) {
					Map.Radar_Activate(4);
				}
			}
		}
		if (!IsGPSActive && !(ActiveBScan & STRUCTF_RADAR)) {
			Radar = RADAR_NONE;
		} else {
			Radar = (Map.Is_Radar_Active() || Map.Is_Radar_Activating()) ? RADAR_ON : RADAR_OFF;
		}
	}

	VisibleCredits.AI(false, this, true);

	/*
	**	Perform any expert system AI processing.
	*/
	if (IsBaseBuilding && AITimer == 0) {
		AITimer = Expert_AI();
	}

	if (!IsBaseBuilding && State == STATE_ENDGAME) {
		Fire_Sale();
		Do_All_To_Hunt();
	}

	//Let the AI switch primary because he started something new:
	AICurrentNrOfWEAPs = (int)BQuantity[STRUCT_WEAP];
	AICurrentNrOfBarracks = (int)BQuantity[STRUCT_BARRACKS];
	AICurrentNrOfTents = (int)BQuantity[STRUCT_TENT];
	AICurrentNrOfSubPens = (int)BQuantity[STRUCT_SUB_PEN];
	AICurrentNrOfShipYards = (int)BQuantity[STRUCT_SHIP_YARD];
	// Was never refreshed: AICurrentSelectedConstYard could never cycle past 1
	// even with several construction yards (AI_Building primary-yard rotation).
	AICurrentNrOfConstYards = (int)BQuantity[STRUCT_CONST];


	AI_Building();
	AI_Unit();
	AI_Vessel();
	AI_Infantry();
	AI_Aircraft();

	/*
	**	If the production possibilities need to be recalculated, then do so now. This must
	**	occur after the scan bits have been properly updated.
	*/
	if (PlayerPtr == this && IsRecalcNeeded) {
		IsRecalcNeeded = false;
		Map.Recalc();

		/*
		**	This placement might affect any prerequisite requirements for construction
		**	lists. Update the buildable options accordingly.
		*/
		for (int index = 0; index < Buildings.Count(); index++) {
			BuildingClass * building = Buildings.Ptr(index);
			if (building && building->Strength > 0 && building->Owner() == Class->House && building->Mission != MISSION_DECONSTRUCTION && building->MissionQueue != MISSION_DECONSTRUCTION) {

				if (PlayerPtr == building->House) {
					building->Update_Buildables();
				}
			}
		}

		Recalculate_Placement_Distances();
		Check_Pertinent_Structures();
	}

	/*
	** See if it's time to re-set the can-repair flag
	*/
	if (DidRepair && RepairTimer == 0) {
		DidRepair = false;
	}

	if (this == PlayerPtr && IsToLook) {
		IsToLook = false;
		Map.All_To_Look(PlayerPtr);
	}

	// Detect if the game is FFA (Do this check only 1 time), by Bast75
	if (!IsHuman && FFAgame==2) {
		FFAgame = 1; // We assume its an FFA game.
		//Check if there is an Ally, then it's not FFA.
		for (HousesType AllHouses = HOUSE_MULTI1; AllHouses < HOUSE_COUNT; AllHouses++) {
			HouseClass * hptr = HouseClass::As_Pointer(AllHouses);
			if (hptr != NULL && hptr->IsActive && !hptr->IsDefeated) {
				for (HousesType AllHouses2 = HOUSE_MULTI1; AllHouses2 < HOUSE_COUNT; AllHouses2++) {
					HouseClass * hptr2 = HouseClass::As_Pointer(AllHouses2);
					if (hptr2 != NULL && hptr2->IsActive && !hptr2->IsDefeated) {
						//If house is not our own house:
						if (hptr->ID != hptr2->ID) {
							//Check if hptr is an ally of hptr2
							if (hptr->Is_Ally(hptr2)) {
							FFAgame = 0;
							}
						}
					}
				}
			}
		}
	}

	// Check if MCV, but not too often because this loop repeats fast:
	if (!IsHuman && UQuantity[UNIT_MCV] > 0 && Percent_Chance(50)) {
		for (int index = 0; index < Units.Count(); index++) {
			UnitClass * u = Units.Ptr(index);
			if (u != NULL && !u->IsInLimbo && u->House == this && u->Strength > 0) {
				if (*u == UNIT_MCV) {
					// AIBOOST 26.12: BASE RECOVERY - with no con yard the house
					// cannot build ANYTHING (AI_Building / AI_Unit / build order all
					// stall); a surviving MCV must redeploy FIRST (Mission_Unload ->
					// Try_To_Deploy places the new CONST), not hunt. Before this the
					// computer sent its only MCV on MISSION_HUNT and construction
					// stayed dead for the rest of the match.
					if (BQuantity[STRUCT_CONST] == 0) {
						if (u->Mission != MISSION_UNLOAD) {
							u->Assign_Mission(MISSION_UNLOAD);
						}
						continue;
					}
					//Make sure the MCV isn't sleeping
					if (u->Mission != MISSION_HUNT) {
						u->Assign_Mission(MISSION_HUNT);
					}
				}
			}
		}
	}

	//AISpeedRush set by .ini, instant attack
	if (Rule.AISpeedRush == 1) {
		int index;
		for (index = 0; index < Units.Count(); index++) {
			UnitClass * unit = Units.Ptr(index);
			if (unit->House == this && !unit->IsInLimbo) {
				if (unit->Team) unit->Team->Remove(unit);
				unit->Assign_Mission(MISSION_HUNT);
			}
		}
		for (index = 0; index < Infantry.Count(); index++) {
			InfantryClass * infantry = Infantry.Ptr(index);
			if (infantry->House == this && !infantry->IsInLimbo) {
				if (infantry->Team) infantry->Team->Remove(infantry);
				infantry->Assign_Mission(MISSION_HUNT);
			}
		}
		for (index = 0; index < Vessels.Count(); index++) {
			VesselClass * vessel = Vessels.Ptr(index);
			if (vessel->House == this && !vessel->IsInLimbo) {
				if (vessel->Team) vessel->Team->Remove(vessel);
				vessel->Assign_Mission(MISSION_HUNT);
			}
		}
		for (index = 0; index < Aircraft.Count(); index++) {
			AircraftClass * a = Aircraft.Ptr(index);
			if (a != NULL && !a->IsInLimbo && a->House == this && a->Strength > 0) {
				a->Assign_Mission(MISSION_HUNT);
			}
		}
	}

	// AIBOOST 30.12/31.12 (user): INFANTRY RUSH (mode 5) - ALL-IN hammer with
	// COMPOSED waves. The vanilla attack timer is inert in Red Alert
	// (HouseClass::Attack is never decremented anywhere, so Check_Attack's
	// Attack == 0 never fires and AI_Attack never runs), so the wave cannot
	// ride the attack cycle; the hammer uses the same proven mechanism as
	// AISpeedRush=1 above (MISSION_HUNT). Skipped while the LLM directive is
	// DEFEND - the strategist owns the infantry then.
	//
	// USER 31.12 (round 2): "сделай 10 пулеметчиков, 10 гренадеров и кинь в
	// атаку с парой собак, и делай вторые волны" + "три собаки стоят, танк и
	// ракетница никуда не поехали... харвейстер ладно уж оставь возить ресурсы".
	// The wave is now composed by deterministic production quotas in
	// AI_Infantry (mode 5 block): 10x INFANTRY_E1 (minigun riflemen) +
	// 10x INFANTRY_E2 (grenadiers) + 2x INFANTRY_DOG once the kennel stands.
	// It releases when the WAITING (Mission != MISSION_HUNT) quotas are full -
	// EVERYBODY at the base goes together (late rocket soldiers / flamers /
	// dogs included, so nobody stands around), and production starts the next
	// cycle immediately -> second, third waves keep coming. Combat units
	// (tanks etc.) attack every tick; harvesters keep hauling ore and MCVs
	// stay home. Stateless (HouseClass layout frozen, fbe62084): all counts
	// derive from the infantry list each tick.
	if (!IsHuman && AIPersonalStrategyMode == 5 &&
		!(LLMStrategist_DirectiveActive() && LLMStrategist_StrategyCode() == LLM_STRAT_DEFEND)) {
		// Tanks and other combat vehicles go out at once (user: the tank "никуда
		// не поехал"); harvesters keep hauling, the MCV stays home.
		for (int index = 0; index < Units.Count(); index++) {
			UnitClass * u = Units.Ptr(index);
			if (u != NULL && !u->IsInLimbo && u->House == this && u->Strength > 0 &&
				u->Class->Type != UNIT_HARVESTER && u->Class->Type != UNIT_MCV) {
				if (u->Team) u->Team->Remove(u);
				u->Assign_Mission(MISSION_HUNT);
			}
		}
		const int aibWaveE1 = 10;   // minigun riflemen per wave
		const int aibWaveE2 = 10;   // grenadiers per wave
		const int aibWaveDogs = 2;  // dogs riding along
		bool aibCanE1 = Can_Build(&InfantryTypeClass::As_Reference(INFANTRY_E1), ActLike);
		bool aibCanE2 = Can_Build(&InfantryTypeClass::As_Reference(INFANTRY_E2), ActLike);
		bool aibKennelUp = ((int)BQuantity[STRUCT_KENNEL] > 0);
		int aibE1w = 0, aibE2w = 0, aibDogw = 0, aibDogsAlive = 0;
		for (int index = 0; index < Infantry.Count(); index++) {
			InfantryClass * i = Infantry.Ptr(index);
			if (i == NULL || i->IsInLimbo || !(i->House == this) || i->Strength <= 0) continue;
			if (i->Class->Type == INFANTRY_DOG) aibDogsAlive++;
			if (i->Mission == MISSION_HUNT) continue;
			switch (i->Class->Type) {
				case INFANTRY_E1: aibE1w++; break;
				case INFANTRY_E2: aibE2w++; break;
				case INFANTRY_DOG: aibDogw++; break;
				default: break;
			}
		}
		// Wave ready: the E1/E2 quotas full (a type this faction cannot build
		// never blocks the wave) and, once the kennel stands, the two dogs
		// present OR already fighting (aliveDogs >= 4 - production caps there,
		// so waiting for more would deadlock the wave).
		// AIBOOST 31.12: once the tank fallback is armed the quotas are frozen
		// (AI_Infantry stops producing them), so the gate opens unconditionally -
		// every leftover waiting soldier rides out with the tanks instead of
		// standing at the base forever.
		bool aibWaveReady = AIB_TankFallback(this) ||
			((!aibCanE1 || aibE1w >= aibWaveE1) &&
			(!aibCanE2 || aibE2w >= aibWaveE2) &&
			(!aibKennelUp || aibDogw >= aibWaveDogs || aibDogsAlive >= 4));
		if (aibWaveReady) {
			// The wave is assembled - send EVERYBODY waiting together, then the
			// next cycle starts producing for wave two.
			int aibSent = 0;
			for (int index = 0; index < Infantry.Count(); index++) {
				InfantryClass * i = Infantry.Ptr(index);
				if (i != NULL && !i->IsInLimbo && i->House == this && i->Strength > 0 &&
					i->Mission != MISSION_HUNT) {
					if (i->Team) i->Team->Remove(i);
					i->Assign_Mission(MISSION_HUNT);
					aibSent++;
				}
			}
			// AIBOOST 31.12 (user): TANK FALLBACK counter - "если 2-3 волны
			// пехоты не победили надо переходить в танки". A real wave is 10+
			// soldiers sent in one tick; count it. Once AIB_TANK_FALLBACK_WAVES
			// waves have gone out without breaking the enemy, the pivot arms:
			// AI_CalcDynamics unlocks the war factory + tank caps and quiets
			// the barracks (AIB_TankFallback), the AI_Unit tank doctrine opens
			// and the deterministic infantry quota in AI_Infantry stops. The
			// dynamics pass is forced here so the pivot does not wait for the
			// next rare AI_CalcDynamics run.
			if (aibSent >= 10 && ID >= 0 && ID < HOUSE_COUNT) {
				aibRushWavesSent[ID]++;
				if (!aibTankFallbackAnnounced[ID] && AIB_TankFallback(this)) {
					aibTankFallbackAnnounced[ID] = true;
					AI_CalcDynamics();
					if (AILog.IsEnabled()) {
						AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
							"Infantry rush stalled after %d waves - house=%d switching to tanks (war factory + tank caps unlocked, barracks quieted)",
							aibRushWavesSent[ID], (int)ID);
					}
				}
			}
		}

		// AIBOOST 31.12 (user, round 3): "пехота тупо бежит к главному зданию и
		// игнорирует пулеметчиков... у меня 5 пулеметчиков стояли и всю пехоту
		// бота уничтожили пока те мимо бежали". The wave's default target stays
		// the enemy base/buildings (MISSION_HUNT re-acquires via Greatest_Threat
		// once the interceptor dies), but any enemy COMBAT infantry within
		// aibInterceptRange cells of a hunting soldier is an INTERCEPTOR: it gets
		// priority - the soldier is re-targeted onto it and must kill it before
		// continuing on. Nearest interceptor wins; civilians and support types
		// (engineer, spy, thief, medic, general) are never interceptors. This is
		// what stopped the 5 static riflemen from mowing the whole wave down.
		const int aibInterceptRange = 8; // cells
		InfantryClass * aibCand[192];
		int aibCandN = 0;
		// Infantry/Units are GLOBAL lists (EXTERNS.H) - filter by owner house.
		for (int ii = 0; ii < Infantry.Count() && aibCandN < 192; ii++) {
			InfantryClass * e = Infantry.Ptr(ii);
			if (e == NULL || e->IsInLimbo || e->Strength <= 0) continue;
			HouseClass * owner = e->House;
			if (owner == NULL || owner == this || owner->Is_Ally(this) || owner->IsDefeated) continue;
			InfantryType t = e->Class->Type;
			if (t == INFANTRY_RENOVATOR || t == INFANTRY_SPY || t == INFANTRY_THIEF ||
				t == INFANTRY_MEDIC || t == INFANTRY_GENERAL ||
				(t >= INFANTRY_C1 && t <= INFANTRY_CHAN)) {
				continue;
			}
			aibCand[aibCandN++] = e;
		}
		// AIBOOST 31.12 (user, round 5): "ракетчикам - приоритизируй стрельбу
		// по огненным вышкам и дотам". Flame towers burn the whole wave down,
		// so every hunting ROCKET SOLDIER (INFANTRY_E3) aims at the nearest
		// enemy FLAME TURRET / PILLBOX (ДОТ, incl. camo) within
		// aibInterceptRange cells FIRST - it outranks the infantry interceptor
		// below. Once the tower is dead / out of radius, Greatest_Threat
		// re-acquires the wave's building objective as usual. Camo pillboxes
		// that are not legal targets yet are skipped (Target_Legal).
		// AIBOOST 31.12 (user, round 7): "просто сжечь волну нет смысла,
		// не останавливать надо если она может пройти" - round 6's
		// whole-wave-stop-at-tower rule is REVERTED back to E3-only: the
		// pack keeps moving to its objective (it goes out in batches now, so
		// it is not mowed down one by one) and only the rocket soldiers peel
		// off to burn the towers. The E3 production quota in AI_Infantry
		// (round 7) makes sure every wave actually carries rocket soldiers
		// when the enemy fields towers.
		BuildingClass * aibDef[64];
		int aibDefN = 0;
		for (int ii = 0; ii < Buildings.Count() && aibDefN < 64; ii++) {
			BuildingClass * b = Buildings.Ptr(ii);
			if (b == NULL || b->IsInLimbo || b->Strength <= 0) continue;
			HouseClass * owner = b->House;
			if (owner == NULL || owner == this || owner->Is_Ally(this) || owner->IsDefeated) continue;
			StructType bt = b->Class->Type;
			if (bt != STRUCT_FLAME_TURRET && bt != STRUCT_PILLBOX && bt != STRUCT_CAMOPILLBOX) {
				continue;
			}
			aibDef[aibDefN++] = b;
		}
		if (aibCandN > 0 || aibDefN > 0) {
			for (int index = 0; index < Infantry.Count(); index++) {
				InfantryClass * i = Infantry.Ptr(index);
				if (i == NULL || i->IsInLimbo || !(i->House == this) || i->Strength <= 0 ||
					i->Mission != MISSION_HUNT) {
					continue;
				}
				COORDINATE ic = i->Center_Coord();
				// Flame turret / pillbox first - round 7 revert: rocket
				// soldiers only (round 6 stopped the whole wave at the tower;
				// user: "просто сжечь волну нет смысла" - the pack keeps
				// moving, the E3s burn the towers).
				if (i->Class->Type == INFANTRY_E3 && aibDefN > 0) {
					BuildingClass * bestB = NULL;
					int bestBD = aibInterceptRange + 1;
					for (int c = 0; c < aibDefN; c++) {
						int dist = Lepton_To_Cell(::Distance(ic, aibDef[c]->Center_Coord()));
						if (dist < bestBD) {
							bestBD = dist;
							bestB = aibDef[c];
						}
					}
					if (bestB != NULL && Target_Legal(bestB->As_Target())) {
						if (i->TarCom != bestB->As_Target()) {
							i->Assign_Target(bestB->As_Target());
						}
						continue; // priority target locked - no infantry interceptor this tick
					}
				}
				if (aibCandN == 0) continue;
				InfantryClass * best = NULL;
				int bestDist = aibInterceptRange + 1;
				for (int c = 0; c < aibCandN; c++) {
					int dist = Lepton_To_Cell(::Distance(ic, aibCand[c]->Center_Coord()));
					if (dist < bestDist) {
						bestDist = dist;
						best = aibCand[c];
					}
				}
				if (best != NULL && i->TarCom != best->As_Target()) {
					i->Assign_Target(best->As_Target());
				}
			}
		}

		// AIBOOST 31.12 (user, round 7): "волну надо не растягивать, их надо
		// иногда подсобирать в кучу, бегут с разной скоростью" - dogs sprint,
		// riflemen plod, and the intercept / tower detours stretch the wave
		// into a line that dies in detail. Every AIB_RALLY_PERIOD seconds the
		// hammer opens a one-second RALLY WINDOW (stateless timing via the
		// global ::Frame, ticked once per frame in CONQUER.CPP): compute the
		// centroid of all hunting soldiers and re-target every straggler
		// further than aibRallySpread cells from it onto the anchor's (the
		// soldier nearest the centroid) current target - HUNT units walk
		// toward their target, so stragglers converge back into the pack
		// instead of snaking on alone. Needs >= 4 hunting soldiers (a real
		// wave on the field) and a legal anchor target; skipped otherwise.
		const int aibRallySpread = 6; // cells
		if (Frame % ((long)AIB_RALLY_PERIOD * TICKS_PER_SECOND) < TICKS_PER_SECOND) {
			InfantryClass * aibPack[256];
			int aibPackN = 0;
			LEPTON aibSumX = 0, aibSumY = 0;
			for (int index = 0; index < Infantry.Count() && aibPackN < 256; index++) {
				InfantryClass * i = Infantry.Ptr(index);
				if (i == NULL || i->IsInLimbo || !(i->House == this) || i->Strength <= 0 ||
					i->Mission != MISSION_HUNT) {
					continue;
				}
				aibPack[aibPackN++] = i;
				aibSumX += Coord_X(i->Center_Coord());
				aibSumY += Coord_Y(i->Center_Coord());
			}
			if (aibPackN >= 4) {
				COORDINATE aibCentroid = XY_Coord(aibSumX / aibPackN, aibSumY / aibPackN);
				InfantryClass * aibAnchor = NULL;
				int aibAnchorD = 0x7FFFFFFF;
				for (int c = 0; c < aibPackN; c++) {
					int d = Lepton_To_Cell(::Distance(aibCentroid, aibPack[c]->Center_Coord()));
					if (d < aibAnchorD) {
						aibAnchorD = d;
						aibAnchor = aibPack[c];
					}
				}
				if (aibAnchor != NULL && aibAnchor->TarCom != TARGET_NONE &&
					Target_Legal(aibAnchor->TarCom)) {
					for (int c = 0; c < aibPackN; c++) {
						if (aibPack[c] == aibAnchor) continue;
						int d = Lepton_To_Cell(::Distance(aibCentroid, aibPack[c]->Center_Coord()));
						if (d > aibRallySpread && aibPack[c]->TarCom != aibAnchor->TarCom) {
							aibPack[c]->Assign_Target(aibAnchor->TarCom);
						}
					}
				}
			}
		}
	}
}

/***********************************************************************************************
 * HouseClass::Super_Weapon_Handler -- Handles the super weapon charge and discharge logic.    *
 *                                                                                             *
 *    This handles any super weapons assigned to this house. It also performs any necessary    *
 *    maintenance that the super weapons require.                                              *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/17/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Super_Weapon_Handler(void)
{
	/*
	**	Perform all super weapon AI processing. This just checks to see if
	**	the graphic needs changing for the special weapon and updates the
	**	sidebar as necessary.
	*/
	for (SpecialWeaponType special = SPC_FIRST; special < SPC_COUNT; special++) {
		SuperClass * super = &SuperWeapon[special];

		if (super->Is_Present()) {

			/*
			**	Perform any charge-up logic for the super weapon. If the super
			**	weapon is owned by the player and a graphic change is detected, then
			**	flag the sidebar to be redrawn so the player will see the change.
			*/
			if (super->AI(this == PlayerPtr)) {
				if (this == PlayerPtr) Map.Column[1].Flag_To_Redraw();
			}

			/*
			**	Repeating super weapons that require power will be suspended if there
			**	is insufficient power available.
			*/
			if (!super->Is_Ready() && super->Is_Powered() && !super->Is_One_Time()) {
				super->Suspend(Power_Fraction() < 1);
			}
		}
	}

	/*
	** Check to see if they have launched the GPS, but subsequently lost their
	** tech center.  If so, remove the GPS, and shroud the map.
	*/
	if (IsGPSActive && !(ActiveBScan & STRUCTF_ADVANCED_TECH) ) {
		IsGPSActive = false;

		/*
		** Updated for client/server multiplayer. ST  - 8/12/2019 11:32AM
		*/
		if (Session.Type != GAME_GLYPHX_MULTIPLAYER) {
			if (IsPlayerControl) {
				Map.Shroud_The_Map(PlayerPtr);
			}
		
		} else {
			
			if (IsHuman) {
				Map.Shroud_The_Map(this);
			}
		}	
	}

	/*
	**	Check to see if the GPS Satellite should be removed from the sidebar
	**	because of outside circumstances. The advanced technology facility
	**	being destroyed is a good example of this.  Having fired the satellite
	** is another good example, because it's a one-shot item.
	*/
	if (SuperWeapon[SPC_GPS].Is_Present()) {
		if (!(ActiveBScan & STRUCTF_ADVANCED_TECH) || IsGPSActive || IsDefeated) {
			/*
			**	Remove the missile capability when there is no advanced tech facility.
			*/
			if (SuperWeapon[SPC_GPS].Remove()) {
				if (this == PlayerPtr) Map.Column[1].Flag_To_Redraw();
				IsRecalcNeeded = true;
			}
		} else {
			/*
			** Auto-fire the GPS satellite if it's charged up.
			*/
			if (SuperWeapon[SPC_GPS].Is_Ready()) {
				SuperWeapon[SPC_GPS].Discharged(this == PlayerPtr);
				if (SuperWeapon[SPC_GPS].Remove()) {
					if (this == PlayerPtr) Map.Column[1].Flag_To_Redraw();
				}
				IsRecalcNeeded = true;
				for (int index = 0; index < Buildings.Count(); index++) {
					BuildingClass * bldg = Buildings.Ptr(index);
					if (*bldg == STRUCT_ADVANCED_TECH && bldg->House == this) {
						bldg->HasFired = true;
						bldg->Assign_Mission(MISSION_MISSILE);
						break;
					}
				}
			}
		}
	} else {
		/*
		**	If there is no GPS satellite present, but there is a GPS satellite
		**	facility available, then make the GPS satellite available as well.
		*/
		if ((ActiveBScan & STRUCTF_ADVANCED_TECH) != 0 &&
			!IsGPSActive &&
			Control.TechLevel >= Rule.GPSTechLevel &&
			(IsHuman || IQ >= Rule.IQSuperWeapons)) {

			bool canfire = false;
			for (int index = 0; index < Buildings.Count(); index++) {
				BuildingClass * bldg = Buildings.Ptr(index);
				if (*bldg == STRUCT_ADVANCED_TECH && bldg->House == this && !bldg->IsInLimbo) {
					if (!bldg->HasFired) {
						canfire = true;
						break;
					}
				}
			}

			if (canfire) {
				SuperWeapon[SPC_GPS].Enable(false, this == PlayerPtr, Power_Fraction() < 1);

				/*
				**	Flag the sidebar to be redrawn if necessary.
				*/
				// Add to Glyphx multiplayer sidebar. ST - 8/7/2019 10:13AM
				if (Session.Type == GAME_GLYPHX_MULTIPLAYER) {
					if (IsHuman) {
						Sidebar_Glyphx_Add(RTTI_SPECIAL, SPC_GPS, this);
					}
				} else {
					if (this == PlayerPtr) {
						Map.Add(RTTI_SPECIAL, SPC_GPS);
						Map.Column[1].Flag_To_Redraw();
					}
				}
			}
		}
	}

	/*
	**	Check to see if the chronosphere should be removed from the sidebar
	**	because of outside circumstances. The chronosphere facility
	**	being destroyed is a good example of this.
	*/
	if (SuperWeapon[SPC_CHRONOSPHERE].Is_Present()) {
		if ( (!(ActiveBScan & STRUCTF_CHRONOSPHERE) && !SuperWeapon[SPC_CHRONOSPHERE].Is_One_Time()) || IsDefeated) {

			/*
			**	Remove the chronosphere when there is no chronosphere facility.
			**	Note that this will not remove the one time created chronosphere.
			*/
			if (SuperWeapon[SPC_CHRONOSPHERE].Remove()) {
				if (this == PlayerPtr) {
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
					if (Map.IsTargettingMode == SPC_CHRONOSPHERE || Map.IsTargettingMode == SPC_CHRONO2) {
						if (Map.IsTargettingMode == SPC_CHRONO2) {
							TechnoClass * tech = (TechnoClass *)::As_Object(UnitToTeleport);
							if (tech && tech->IsActive && tech->What_Am_I() == RTTI_UNIT && *(UnitClass *)tech == UNIT_CHRONOTANK) {
							} else {
								 Map.IsTargettingMode = SPC_NONE;
							}
						} else {
							Map.IsTargettingMode = SPC_NONE;
						}
					}
#else
					if (Map.IsTargettingMode == SPC_CHRONOSPHERE ||
						 Map.IsTargettingMode == SPC_CHRONO2) {
						 Map.IsTargettingMode = SPC_NONE;
					}
#endif
					Map.Column[1].Flag_To_Redraw();
				}
				IsRecalcNeeded = true;
			}
		}
		else {
			//AI use Chronosphere - Mini Franki
			// AIBoost 30.12: for the houses the LLM ChronoTrap script owns
			// (LLMStrategist_AIChronoTrapOwns: Allied AI under a chrono
			// directive or in the late game) the vanilla use is suppressed.
			// Mini Franki teleports the bot's OWN MCV / cruiser to a
			// semi-random destination and never discharges the charge - the
			// user saw "the bot used the Chronosphere but who knows where"
			// while their MCV / ore truck (the trap's actual targets) stayed
			// untouched. The trap consumer runs in LLMStrategist_HouseTick
			// and spends the charge properly.
			if (SuperWeapon[SPC_CHRONOSPHERE].Is_Ready() && !IsHuman
				&& !LLMStrategist_AIChronoTrapOwns(this)) {
				Special_Weapon_AI(SPC_CHRONOSPHERE);
				Special_Weapon_AI(SPC_CHRONO2);
			}
		}
	} else {
		/*
		**	If there is no chronosphere present, but there is a chronosphere
		**	facility available, then make the chronosphere available as well.
		*/
		if ((ActiveBScan & STRUCTF_CHRONOSPHERE) &&
//			(ActLike == HOUSE_GOOD || Session.Type != GAME_NORMAL) &&
			(unsigned)Control.TechLevel >= BuildingTypeClass::As_Reference(STRUCT_CHRONOSPHERE).Level &&
			Control.TechLevel >= Rule.ChronoTechLevel &&
			(IsHuman || IQ >= Rule.IQSuperWeapons)) {

			SuperWeapon[SPC_CHRONOSPHERE].Enable(false, this == PlayerPtr, Power_Fraction() < 1);

			/*
			**	Flag the sidebar to be redrawn if necessary.
			*/
			// Add to Glyphx multiplayer sidebar. ST - 8/7/2019 10:13AM
			if (Session.Type == GAME_GLYPHX_MULTIPLAYER) {
				if (IsHuman) {
					Sidebar_Glyphx_Add(RTTI_SPECIAL, SPC_CHRONOSPHERE, this);
				}
			} else {
				if (this == PlayerPtr) {
					Map.Add(RTTI_SPECIAL, SPC_CHRONOSPHERE);
					Map.Column[1].Flag_To_Redraw();
				}
			}
		}
	}

	/*
	**	Check to see if the iron curtain should be removed from the sidebar
	**	because of outside circumstances. The iron curtain facility
	**	being destroyed is a good example of this.
	*/
	if (SuperWeapon[SPC_IRON_CURTAIN].Is_Present()) {
		if ( (!(ActiveBScan & STRUCTF_IRON_CURTAIN) && !SuperWeapon[SPC_IRON_CURTAIN].Is_One_Time())  || IsDefeated) {

			/*
			**	Remove the iron curtain when there is no iron curtain facility.
			**	Note that this will not remove the one time created iron curtain.
			*/
			if (SuperWeapon[SPC_IRON_CURTAIN].Remove()) {
				if (this == PlayerPtr) {
					if (Map.IsTargettingMode == SPC_IRON_CURTAIN) {
						 Map.IsTargettingMode = SPC_NONE;
					}
					Map.Column[1].Flag_To_Redraw();
				}
				IsRecalcNeeded = true;
			}
		}
		else {
			//AI use Iron Curtain - Mini Franki
			if (SuperWeapon[SPC_IRON_CURTAIN].Is_Ready() && !IsHuman) {
				Special_Weapon_AI(SPC_IRON_CURTAIN);
			}
		}
	} else {
		/*
		**	If there is no iron curtain present, but there is an iron curtain
		**	facility available, then make the iron curtain available as well.
		*/
		if ((ActiveBScan & STRUCTF_IRON_CURTAIN) &&
			(ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || Session.Type != GAME_NORMAL || HasStolenTech == 1) &&
			(IsHuman || IQ >= Rule.IQSuperWeapons)) {

			SuperWeapon[SPC_IRON_CURTAIN].Enable(false, this == PlayerPtr, Power_Fraction() < 1);

			/*
			**	Flag the sidebar to be redrawn if necessary.
			*/
			// Add to Glyphx multiplayer sidebar. ST - 8/7/2019 10:13AM
			if (Session.Type == GAME_GLYPHX_MULTIPLAYER) {
				if (IsHuman) {
					Sidebar_Glyphx_Add(RTTI_SPECIAL, SPC_IRON_CURTAIN, this);
				}
			} else {
				if (this == PlayerPtr) {
					Map.Add(RTTI_SPECIAL, SPC_IRON_CURTAIN);
					Map.Column[1].Flag_To_Redraw();
				}
			}
		}
	}

	/*
	**	Check to see if the sonar pulse should be removed from the sidebar
	**	because of outside circumstances. The spied-upon enemy sub pen
	**	being destroyed is a good example of this.
	*/
	if (SuperWeapon[SPC_SONAR_PULSE].Is_Present()) {
		int usspy = 1 << (Class->House);
		bool present = false;
		bool powered = false;
		for (int q = 0; q < Buildings.Count() && !powered; q++) {
			BuildingClass * bldg = Buildings.Ptr(q);
			if ((*bldg == STRUCT_SUB_PEN) && (bldg->House->Class->House != Class->House) && (bldg->Spied_By() & usspy) ) {
				present = true;
				powered = !(bldg->House->Power_Fraction() < 1);
			}
		}
		if ( (!present && !SuperWeapon[SPC_SONAR_PULSE].Is_One_Time())  || IsDefeated) {

			/*
			**	Remove the sonar pulse when there is no spied-upon enemy sub pen.
			**	Note that this will not remove the one time created sonar pulse.
			*/
			if (SuperWeapon[SPC_SONAR_PULSE].Remove()) {
				if (this == PlayerPtr) Map.Column[1].Flag_To_Redraw();
				IsRecalcNeeded = true;
			}
		}
	}

	/*
	**	Check to see if the nuclear weapon should be removed from the sidebar
	**	because of outside circumstances. The missile silos
	**	being destroyed is a good example of this.
	*/
	if (SuperWeapon[SPC_NUCLEAR_BOMB].Is_Present()) {
		if ( (!(ActiveBScan & STRUCTF_MSLO) && !SuperWeapon[SPC_NUCLEAR_BOMB].Is_One_Time()) || IsDefeated) {

			/*
			**	Remove the nuke when there is no missile silo.
			**	Note that this will not remove the one time created nuke.
			*/
			if (SuperWeapon[SPC_NUCLEAR_BOMB].Remove()) {
				if (this == PlayerPtr) {
					if (Map.IsTargettingMode == SPC_NUCLEAR_BOMB) {
						 Map.IsTargettingMode = SPC_NONE;
					}
					Map.Column[1].Flag_To_Redraw();
				}
				IsRecalcNeeded = true;
			}
		} else {
			/*
			**	Allow the computer to fire the nuclear weapon when the weapon is
			**	ready and the owner is the computer.
			*/
			if (SuperWeapon[SPC_NUCLEAR_BOMB].Is_Ready() && !IsHuman) {
				Special_Weapon_AI(SPC_NUCLEAR_BOMB);
			}
		}

	} else {
		/*
		**	If there is no nuclear missile present, but there is a missile
		**	silo available, then make the missile available as well.
		*/
		if ((ActiveBScan & STRUCTF_MSLO) &&
			((ActLike != HOUSE_USSR && ActLike != HOUSE_UKRAINE) || Session.Type != GAME_NORMAL) &&
			(IsHuman || IQ >= Rule.IQSuperWeapons)) {

			SuperWeapon[SPC_NUCLEAR_BOMB].Enable(false, this == PlayerPtr, Power_Fraction() < 1);

			/*
			**	Flag the sidebar to be redrawn if necessary.
			*/
			// Add to Glyphx multiplayer sidebar. ST - 8/7/2019 10:13AM
			if (Session.Type == GAME_GLYPHX_MULTIPLAYER) {
				if (IsHuman) {
					Sidebar_Glyphx_Add(RTTI_SPECIAL, SPC_NUCLEAR_BOMB, this);
				}
			} else {
				if (this == PlayerPtr) {
					Map.Add(RTTI_SPECIAL, SPC_NUCLEAR_BOMB);
					Map.Column[1].Flag_To_Redraw();
				}
			}
		}
	}


	if (SuperWeapon[SPC_SPY_MISSION].Is_Present()) {
		if ((ActiveBScan & STRUCTF_AIRSTRIP) == 0) {
			if (SuperWeapon[SPC_SPY_MISSION].Remove()) {
				if (this == PlayerPtr) Map.Column[1].Flag_To_Redraw();
				IsRecalcNeeded = true;
			}
		} else {
			if (this == PlayerPtr && !SuperWeapon[SPC_SPY_MISSION].Is_Ready()) {
				Map.Column[1].Flag_To_Redraw();
			}
			if (SuperWeapon[SPC_SPY_MISSION].Is_Ready() && !IsHuman) {
				Special_Weapon_AI(SPC_SPY_MISSION);
			}
		}
	} else {
		if ((ActiveBScan & STRUCTF_AIRSTRIP) != 0 && !Scen.IsNoSpyPlane && Control.TechLevel >= Rule.SpyPlaneTechLevel) {
			SuperWeapon[SPC_SPY_MISSION].Enable(false, this == PlayerPtr, false);
			// Add to Glyphx multiplayer sidebar. ST - 8/7/2019 10:13AM
			if (Session.Type == GAME_GLYPHX_MULTIPLAYER) {
				if (IsHuman) {
					Sidebar_Glyphx_Add(RTTI_SPECIAL, SPC_SPY_MISSION, this);
				}
			} else {
				if (this == PlayerPtr) {
					Map.Add(RTTI_SPECIAL, SPC_SPY_MISSION);
					Map.Column[1].Flag_To_Redraw();
				}
			}
		}
	}

	if (SuperWeapon[SPC_PARA_BOMB].Is_Present()) {
		if ((ActiveBScan & STRUCTF_AIRSTRIP) == 0) {
			if (SuperWeapon[SPC_PARA_BOMB].Remove()) {
				if (this == PlayerPtr) Map.Column[1].Flag_To_Redraw();
				IsRecalcNeeded = true;
			}
		} else {
			if (SuperWeapon[SPC_PARA_BOMB].Is_Ready() && !IsHuman) {
				Special_Weapon_AI(SPC_PARA_BOMB);
			}
		}
	} else {
		if ((ActiveBScan & STRUCTF_AIRSTRIP) != 0 && Control.TechLevel >= Rule.ParaBombTechLevel && Session.Type == GAME_NORMAL) {
			SuperWeapon[SPC_PARA_BOMB].Enable(false, this == PlayerPtr, false);
			// Add to Glyphx multiplayer sidebar. ST - 8/7/2019 10:13AM
			if (Session.Type == GAME_GLYPHX_MULTIPLAYER) {
				if (IsHuman) {
					Sidebar_Glyphx_Add(RTTI_SPECIAL, SPC_PARA_BOMB, this);
				}
			} else {
				if (this == PlayerPtr) {
					Map.Add(RTTI_SPECIAL, SPC_PARA_BOMB);
					Map.Column[1].Flag_To_Redraw();
				}
			}
		}
	}

	if (SuperWeapon[SPC_PARA_INFANTRY].Is_Present()) {
		if ((ActiveBScan & STRUCTF_AIRSTRIP) == 0) {
			if (SuperWeapon[SPC_PARA_INFANTRY].Remove()) {
				if (this == PlayerPtr) Map.Column[1].Flag_To_Redraw();
				IsRecalcNeeded = true;
			}
		} else {
			if (SuperWeapon[SPC_PARA_INFANTRY].Is_Ready() && !IsHuman) {
				Special_Weapon_AI(SPC_PARA_INFANTRY);
			}
		}
	} else {
		if ((ActiveBScan & STRUCTF_AIRSTRIP) != 0 && Control.TechLevel >= Rule.ParaInfantryTechLevel) {
			SuperWeapon[SPC_PARA_INFANTRY].Enable(false, this == PlayerPtr, false);
			// Add to Glyphx multiplayer sidebar. ST - 8/7/2019 10:13AM
			if (Session.Type == GAME_GLYPHX_MULTIPLAYER) {
				if (IsHuman) {
					Sidebar_Glyphx_Add(RTTI_SPECIAL, SPC_PARA_INFANTRY, this);
				}
			} else {
				if (this == PlayerPtr) {
					Map.Add(RTTI_SPECIAL, SPC_PARA_INFANTRY);
					Map.Column[1].Flag_To_Redraw();
				}
			}
		}
	}
}


/***********************************************************************************************
 * HouseClass::Attacked -- Lets player know if base is under attack.                           *
 *                                                                                             *
 *    Call this function whenever a building is attacked (with malice). This function will     *
 *    then announce to the player that his base is under attack. It checks to make sure that   *
 *    this is referring to the player's house rather than the enemy's.                         *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   12/27/1994 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Attacked(BuildingClass* source)
{
	assert(Houses.ID(this) == ID);

#ifdef FIXIT_BASE_ANNOUNCE
	if (SpeakAttackDelay == 0 && ((Session.Type == GAME_NORMAL && IsPlayerControl) || PlayerPtr->Class->House == Class->House)) {
#else
	if (SpeakAttackDelay == 0 && PlayerPtr->Class->House == Class->House) {
#endif
		if (Session.Type == GAME_NORMAL) {
			Speak(VOX_BASE_UNDER_ATTACK, NULL, source ? source->Center_Coord() : 0);
		} else {
			Speak(VOX_BASE_UNDER_ATTACK, this);
		}

		// MBL 06.13.2020 - Timing change from 2 minute cooldown, per https://jaas.ea.com/browse/TDRA-6784
		// SpeakAttackDelay = Options.Normalize_Delay(TICKS_PER_MINUTE * Rule.SpeakDelay); // 2 minutes
		// SpeakAttackDelay = Options.Normalize_Delay(TICKS_PER_MINUTE/2); // 30 seconds as requested
		SpeakAttackDelay = Options.Normalize_Delay( (TICKS_PER_MINUTE/2)+(TICKS_PER_SECOND*5) ); // Tweaked for accuracy

		/*
		**	If there is a trigger event associated with being attacked, process it
		**	now.
		*/
		for (int index = 0; index < HouseTriggers[Class->House].Count(); index++) {
			HouseTriggers[Class->House][index]->Spring(TEVENT_ATTACKED);
		}
	}
}


/***********************************************************************************************
 * HouseClass::Harvested -- Adds Tiberium to the harvest storage.                              *
 *                                                                                             *
 *    Use this routine whenever Tiberium is harvested. The Tiberium is stored equally between  *
 *    all storage capable buildings for the house. Harvested Tiberium adds to the credit       *
 *    value of the house, but only up to the maximum storage capacity that the house can       *
 *    currently maintain.                                                                      *
 *                                                                                             *
 * INPUT:   tiberium -- The number of Tiberium credits to add to the House's total.            *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   01/25/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Harvested(unsigned tiberium)
{
	assert(Houses.ID(this) == ID);

	long oldtib = Tiberium;

	if (!IsHuman) {
		//Give the AI the boost
		tiberium *= TotalBoost;
	}
	//DoMyDebugStuff();

	Tiberium += tiberium;
	if (Tiberium > Capacity) {
		Tiberium = Capacity;
		IsMaxedOut = true;
	}
	HarvestedCredits += tiberium;
	Silo_Redraw_Check(oldtib, Capacity);
}


/***********************************************************************************************
 * HouseClass::Stole -- Accounts for the value of a captured building.								  *
 *                                                                                             *
 *    Use this routine whenever a building is captured.  It keeps track of the cost of the     *
 *    building for use in the scoring routine, because you get an 'economy' boost for the      *
 *    value of the stolen building (but you don't get the credit value for it.)                *
 *                                                                                             *
 * INPUT:   worth -- The worth of the building we captured (stole).            					  *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/05/1996 BWG : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Stole(unsigned worth)
{
	assert(Houses.ID(this) == ID);

	StolenBuildingsCredits += worth;
}


/***********************************************************************************************
 * HouseClass::Available_Money -- Fetches the total credit worth of the house.                 *
 *                                                                                             *
 *    Use this routine to determine the total credit value of the house. This is the sum of    *
 *    the harvested Tiberium in storage and the initial unspent cash reserves.                 *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Returns with the total credit value of the house.                                  *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   01/25/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
long HouseClass::Available_Money(void) const
{
	assert(Houses.ID(this) == ID);

	return(Tiberium + Credits);
}


/***********************************************************************************************
 * HouseClass::Spend_Money -- Removes money from the house.                                    *
 *                                                                                             *
 *    Use this routine to extract money from the house. Typically, this is a result of         *
 *    production spending. The money is extracted from available cash reserves first. When     *
 *    cash reserves are exhausted, then Tiberium is consumed.                                  *
 *                                                                                             *
 * INPUT:   money -- The amount of money to spend.                                             *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   01/25/1995 JLB : Created.                                                                 *
 *   06/20/1995 JLB : Spends Tiberium before spending cash.                                    *
 *=============================================================================================*/
void HouseClass::Spend_Money(unsigned money)
{
	assert(Houses.ID(this) == ID);

	long oldtib = Tiberium;
	if (money > (unsigned)Tiberium) {
		money -= (unsigned)Tiberium;
		Tiberium = 0;
		Credits -= money;
	} else {
		Tiberium -= money;
	}
	Silo_Redraw_Check(oldtib, Capacity);
	CreditsSpent += money;
}


/***********************************************************************************************
 * HouseClass::Refund_Money -- Refunds money to back to the house.                             *
 *                                                                                             *
 *    Use this routine when money needs to be refunded back to the house. This can occur when  *
 *    construction is aborted. At this point, the exact breakdown of Tiberium or initial       *
 *    credits used for the orignal purchase is lost. Presume as much of the money is in the    *
 *    form of Tiberium as storage capacity will allow.                                         *
 *                                                                                             *
 * INPUT:   money -- The number of credits to refund back to the house.                        *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   01/25/1995 JLB : Created.                                                                 *
 *   06/01/1995 JLB : Refunded money is never lost                                             *
 *=============================================================================================*/
void HouseClass::Refund_Money(unsigned money)
{
	assert(Houses.ID(this) == ID);

	Credits += money;
}


/***********************************************************************************************
 * HouseClass::Adjust_Capacity -- Adjusts the house Tiberium storage capacity.                 *
 *                                                                                             *
 *    Use this routine to adjust the maximum storage capacity for the house. This storage      *
 *    capacity will limit the number of Tiberium credits that can be stored at any one time.   *
 *                                                                                             *
 * INPUT:   adjust   -- The adjustment to the Tiberium storage capacity.                       *
 *                                                                                             *
 *          inanger  -- Is this a forced adjustment to capacity due to some hostile event?     *
 *                                                                                             *
 * OUTPUT:  Returns with the number of Tiberium credits lost.                                  *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   01/25/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
int HouseClass::Adjust_Capacity(int adjust, bool inanger)
{
	assert(Houses.ID(this) == ID);

	long oldcap = Capacity;
	int retval = 0;

	Capacity += adjust;
	Capacity = max(Capacity, 0L);
	if (Tiberium > Capacity) {
		retval = Tiberium - Capacity;
		Tiberium = Capacity;
		if (!inanger) {
			Refund_Money(retval);
			retval = 0;
		} else {
			IsMaxedOut = true;
		}
	}
	Silo_Redraw_Check(Tiberium, oldcap);
	return(retval);
}


/***********************************************************************************************
 * HouseClass::Silo_Redraw_Check -- Flags silos to be redrawn if necessary.                    *
 *                                                                                             *
 *    Call this routine when either the capacity or tiberium levels change for a house. This   *
 *    routine will determine if the aggregate tiberium storage level will result in the        *
 *    silos changing their imagery. If this is detected, then all the silos for this house     *
 *    are flagged to be redrawn.                                                               *
 *                                                                                             *
 * INPUT:   oldtib   -- Pre-change tiberium level.                                             *
 *                                                                                             *
 *          oldcap   -- Pre-change tiberium storage capacity.                                  *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   02/02/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Silo_Redraw_Check(long oldtib, long oldcap)
{
	assert(Houses.ID(this) == ID);

	int oldratio = 0;
	if (oldcap) oldratio = (oldtib * 5) / oldcap;
	int newratio = 0;
	if (Capacity) newratio = (Tiberium * 5) / Capacity;

	if (oldratio != newratio) {
		for (int index = 0; index < Buildings.Count(); index++) {
			BuildingClass * b = Buildings.Ptr(index);
			if (b && !b->IsInLimbo && b->House == this && *b == STRUCT_STORAGE) {
				b->Mark(MARK_CHANGE);
			}
		}
	}
}


/***********************************************************************************************
 * HouseClass::Is_Ally -- Determines if the specified house is an ally.                        *
 *                                                                                             *
 *    This routine will determine if the house number specified is a ally to this house.       *
 *                                                                                             *
 * INPUT:   house -- The house number to check to see if it is an ally.                        *
 *                                                                                             *
 * OUTPUT:  Is the house an ally?                                                              *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/08/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::Is_Ally(HousesType house) const
{
	assert(Houses.ID(this) == ID);

	if (house != HOUSE_NONE) {
		return(((1<<house) & Allies) != 0);
	}
	return(false);
}


/***********************************************************************************************
 * HouseClass::Is_Ally -- Determines if the specified house is an ally.                        *
 *                                                                                             *
 *    This routine will examine the specified house and determine if it is an ally.            *
 *                                                                                             *
 * INPUT:   house -- Pointer to the house object to check for ally relationship.               *
 *                                                                                             *
 * OUTPUT:  Is the specified house an ally?                                                    *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/08/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::Is_Ally(HouseClass const * house) const
{
	assert(Houses.ID(this) == ID);

	if (house) {
		return(Is_Ally(house->Class->House));
	}
	return(false);
}


/***********************************************************************************************
 * HouseClass::Is_Ally -- Checks to see if the object is an ally.                              *
 *                                                                                             *
 *    This routine will examine the specified object and return whether it is an ally or not.  *
 *                                                                                             *
 * INPUT:   object   -- The object to examine to see if it is an ally.                         *
 *                                                                                             *
 * OUTPUT:  Is the specified object an ally?                                                   *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/08/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::Is_Ally(ObjectClass const * object) const
{
	assert(Houses.ID(this) == ID);

	if (object) {
		return(Is_Ally(object->Owner()));
	}
	return(false);
}


/***********************************************************************************************
 * HouseClass::Make_Ally -- Make the specified house an ally.                                  *
 *                                                                                             *
 *    This routine will make the specified house an ally to this house. An allied house will   *
 *    not be considered a threat or potential target.                                          *
 *                                                                                             *
 * INPUT:   house -- The house to make an ally of this house.                                  *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/08/1995 JLB : Created.                                                                 *
 *   08/08/1995 JLB : Breaks off combat when ally commences.                                   *
 *   10/17/1995 JLB : Added reveal base when allied.                                           *
 *=============================================================================================*/
void HouseClass::Make_Ally(HousesType house)
{
	assert(Houses.ID(this) == ID);

	if (Is_Allowed_To_Ally(house)) {

		Allies |= (1L << house);

		/*
		**	Don't consider the newfound ally to be an enemy -- of course.
		*/
		if (Enemy == house) {
			Enemy = HOUSE_NONE;
		}

		if (ScenarioInit) {
			Control.Allies |= (1L << house);
		}

		if (Session.Type != GAME_NORMAL && !ScenarioInit) {
			HouseClass * hptr = HouseClass::As_Pointer(house);

			/*
			**	An alliance with another human player will cause the computer
			**	players (if present) to become paranoid.
			*/
			if (hptr != NULL && IsHuman && Rule.IsComputerParanoid) {
//			if (hptr != NULL && hptr->IsHuman) {
//				if (!hptr->IsHuman) {
//					hptr->Make_Ally(Class->House);
//				}
				Computer_Paranoid();
			}

			char buffer[80];

			/*
			**	Sweep through all techno objects and perform a cheeseball tarcom clear to ensure
			**	that fighting will most likely stop when the cease fire begins.
			*/
			for (int index = 0; index < Logic.Count(); index++) {
				ObjectClass * object = Logic[index];

				if (object != NULL && object->Is_Techno() && !object->IsInLimbo && object->Owner() == Class->House) {
					TARGET target = ((TechnoClass *)object)->TarCom;
					if (Target_Legal(target) && As_Techno(target) != NULL) {
						if (Is_Ally(As_Techno(target))) {
							((TechnoClass *)object)->Assign_Target(TARGET_NONE);
						}
					}
				}
			}

			/*
			**	Cause all structures to be revealed to the house that has been
			**	allied with.
			*/
			if (Rule.IsAllyReveal && house == PlayerPtr->Class->House) {
				for (int index = 0; index < Buildings.Count(); index++) {
					BuildingClass const * b = Buildings.Ptr(index);

					if (b && !b->IsInLimbo && (HouseClass *)b->House == this) {
						Map.Sight_From(Coord_Cell(b->Center_Coord()), b->Class->SightRange, PlayerPtr, false);
					}
				}
			}

			if (IsHuman) {
				sprintf(buffer, Text_String(TXT_HAS_ALLIED), IniName, HouseClass::As_Pointer(house)->IniName);
//				sprintf(buffer, Text_String(TXT_HAS_ALLIED), Session.Players[Class->House - HOUSE_MULTI1]->Name, Session.Players[((HouseClass::As_Pointer(house))->Class->House) - HOUSE_MULTI1]->Name);
				Session.Messages.Add_Message(NULL, 0, buffer, RemapColor, TPF_6PT_GRAD|TPF_USE_GRAD_PAL|TPF_FULLSHADOW, TICKS_PER_MINUTE * Rule.MessageDelay);
			}

#if(TEN)
			//
			// Notify the TEN server of the new alliance
			//
			if (this == PlayerPtr && hptr != NULL && Session.Type == GAME_TEN) {
				Send_TEN_Alliance(hptr->IniName, 1);
			}
#endif	// TEN

#if(MPATH)
			//
			// Notify the MPATH server of the new alliance
			//
			//if (this == PlayerPtr && hptr != NULL && Session.Type == GAME_MPATH) {
				//Send_MPATH_Alliance(hptr->IniName, 1);
			//}
#endif	// MPATH

			Map.Flag_To_Redraw(false);
		}
	}
}


/***********************************************************************************************
 * HouseClass::Make_Enemy -- Make an enemy of the house specified.                             *
 *                                                                                             *
 *    This routine will flag the house specified so that it will be an enemy to this house.    *
 *    Enemy houses are legal targets for attack.                                               *
 *                                                                                             *
 * INPUT:   house -- The house to make an enemy of this house.                                 *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/08/1995 JLB : Created.                                                                 *
 *   07/27/1995 JLB : Making war is a bilateral action.                                        *
 *=============================================================================================*/
void HouseClass::Make_Enemy(HousesType house)
{
	assert(Houses.ID(this) == ID);

	if (house != HOUSE_NONE && Is_Ally(house)) {
		HouseClass * enemy = HouseClass::As_Pointer(house);
		Allies &= ~(1L << house);

		if (ScenarioInit) {
			Control.Allies &= !(1L << house);
		}

		/*
		**	Breaking an alliance is a bilateral event.
		*/
		if (enemy != NULL && enemy->Is_Ally(this)) {
			enemy->Allies &= ~(1L << Class->House);

			if (ScenarioInit) {
				Control.Allies &= ~(1L << Class->House);
			}
		}

		if ((Debug_Flag || Session.Type != GAME_NORMAL) && !ScenarioInit && IsHuman) {
			char buffer[80];

			sprintf(buffer, Text_String(TXT_AT_WAR), IniName, HouseClass::As_Pointer(house)->IniName);
//			sprintf(buffer, Text_String(TXT_AT_WAR), Session.Players[Class->House - HOUSE_MULTI1]->Name, Session.Players[enemy->Class->House - HOUSE_MULTI1]->Name);
			Session.Messages.Add_Message(NULL, 0, buffer, RemapColor, TPF_6PT_GRAD|TPF_USE_GRAD_PAL|TPF_FULLSHADOW, TICKS_PER_MINUTE * Rule.MessageDelay);
			Map.Flag_To_Redraw(false);

#if(TEN)
			//
			// Notify the TEN server of the broken alliance
			//
			if (this == PlayerPtr && enemy != NULL && Session.Type == GAME_TEN) {
				Send_TEN_Alliance(enemy->IniName, 0);
			}
#endif	// TEN

#if(MPATH)
			//
			// Notify the MPATH server of the broken alliance
			//
			//if (this == PlayerPtr && enemy != NULL && Session.Type == GAME_MPATH) {
				//Send_MPATH_Alliance(enemy->IniName, 0);
			//}
#endif	// MPATH

		}
	}
}


/***********************************************************************************************
 * HouseClass::Remap_Table -- Fetches the remap table for this house object.                   *
 *                                                                                             *
 *    This routine will return with the remap table to use when displaying an object owned     *
 *    by this house. If the object is blushing (flashing), then the lightening remap table is  *
 *    always used. The "unit" parameter allows proper remap selection for those houses that    *
 *    have a different remap table for buildings or units.                                     *
 *                                                                                             *
 * INPUT:   blushing -- Is the object blushing (flashing)?                                     *
 *                                                                                             *
 *          remap    -- The remap control value to use.                                        *
 *                      REMAP_NONE     No remap pointer returned at all.                       *
 *                      REMAP_NORMAL   Return the remap pointer for this house.                *
 *                      REMAP_ALTERNATE   (Nod solo play only -- forces red remap).            *
 *                                        Multiplay returns same as REMAP_NORMAL               *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the remap table to use when drawing this object.         *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/08/1995 JLB : Created.                                                                 *
 *   10/25/1995 JLB : Uses remap control value.                                                *
 *=============================================================================================*/
unsigned char const * HouseClass::Remap_Table(bool blushing, RemapType remap) const
{
	assert(Houses.ID(this) == ID);

	if (blushing) return(&Map.FadingLight[0]);

	if (remap == REMAP_NONE) return(0);

	return(ColorRemaps[RemapColor].RemapTable);
}


/***********************************************************************************************
 * HouseClass::Suggested_New_Team -- Determine what team should be created.                    *
 *                                                                                             *
 *    This routine examines the house condition and returns with the team that it thinks       *
 *    should be created. The units that are not currently a member of a team are examined      *
 *    to determine the team needed.                                                            *
 *                                                                                             *
 * INPUT:   alertcheck  -- Select from the auto-create team list.                              *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the team type that should be created. If no team should  *
 *          be created, then NULL is returned.                                                 *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/08/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
TeamTypeClass const * HouseClass::Suggested_New_Team(bool alertcheck)
{
	assert(Houses.ID(this) == ID);

	return(TeamTypeClass::Suggested_New_Team(this, AScan, UScan, IScan, VScan, alertcheck));
}


/***********************************************************************************************
 * HouseClass::Adjust_Threat -- Adjust threat for the region specified.                        *
 *                                                                                             *
 *    This routine is called when the threat rating for a region needs to change. The region   *
 *    and threat adjustment are provided.                                                      *
 *                                                                                             *
 * INPUT:   region   -- The region that adjustment is to occur on.                             *
 *                                                                                             *
 *          threat   -- The threat adjustment to perform.                                      *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/08/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Adjust_Threat(int region, int threat)
{
	assert(Houses.ID(this) == ID);

	static int _val[] = {
		-MAP_REGION_WIDTH - 1,	-MAP_REGION_WIDTH, -MAP_REGION_WIDTH + 1,
		-1,							0,						 1,
		MAP_REGION_WIDTH -1,		MAP_REGION_WIDTH,	 MAP_REGION_WIDTH +1
	};
	static int _thr[] = {
		2, 1, 2,
		1, 0, 1,
		2, 1,	2
	};
	int neg;
	int * val = &_val[0];
	int * thr = &_thr[0];

	if (threat < 0) {
		threat = -threat;
		neg = true;
	} else {
		neg = false;
	}

	for (int lp = 0; lp < 9; lp ++) {
		Regions[region + *val].Adjust_Threat(threat >> *thr, neg);
		val++;
		thr++;
	}
}


/***********************************************************************************************
 * HouseClass::Begin_Production -- Starts production of the specified object type.             *
 *                                                                                             *
 *    This routine is called from the event system. It will start production for the object    *
 *    type specified. This will be reflected in the sidebar as well as the house factory       *
 *    tracking variables.                                                                      *
 *                                                                                             *
 * INPUT:   type  -- The type of object to begin production on.                                *
 *                                                                                             *
 *          id    -- The subtype of object.                                                    *
 *                                                                                             *
 * OUTPUT:  Returns with the reason why, or why not, production was started.                   *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/08/1995 JLB : Created.                                                                 *
 *   10/21/1996 JLB : Handles max object case.                                                 *
 *=============================================================================================*/
ProdFailType HouseClass::Begin_Production(RTTIType type, int id)
{
	assert(Houses.ID(this) == ID);
	int result = true;
	bool initial_start = false;
	FactoryClass * fptr;
	TechnoTypeClass const * tech = Fetch_Techno_Type(type, id);

	fptr = Fetch_Factory(type);

	/*
	**	If the house is already busy producing the requested object, then
	**	return with this failure code, unless we are restarting production.
	*/
	if (fptr != NULL) {
		if (fptr->Is_Building()) {
			return(PROD_CANT);
		}
	} else {
		fptr = new FactoryClass();
		if (!fptr) return(PROD_CANT);
		Set_Factory(type, fptr);
		result = fptr->Set(*tech, *this);
		initial_start = true;

		/*
		** If set failed, we probably reached the production cap. Don't let the factory linger, preventing further production attempts.
		** ST - 3/17/2020 2:03PM
		*/
		if (!result) {
			Set_Factory(type, NULL);
			delete fptr;
			fptr = NULL;
		}
	}

	if (result) {
		fptr->Start();

		/*
		**	Link this factory to the sidebar so that proper graphic feedback
		**	can take place.
		*/
		// Handle Glyphx multiplayer sidebar. ST - 8/14/2019 1:26PM
		if (Session.Type == GAME_GLYPHX_MULTIPLAYER) {
			if (IsHuman) {
				Sidebar_Glyphx_Factory_Link(fptr->ID, type, id, this);
			}
		} else {		 
			if (PlayerPtr == this) {
				Map.Factory_Link(fptr->ID, type, id);
			}
		}
		return(PROD_OK);
	}

	delete fptr;
	return(PROD_CANT);
}


/***********************************************************************************************
 * HouseClass::Suspend_Production -- Temporarily puts production on hold.                      *
 *                                                                                             *
 *    This routine is called from the event system whenever the production of the specified    *
 *    type needs to be suspended. The suspended production will be reflected in the sidebar    *
 *    as well as in the house control structure.                                               *
 *                                                                                             *
 * INPUT:   type  -- The type of object that production is being suspended for.                *
 *                                                                                             *
 * OUTPUT:  Returns why, or why not, production was suspended.                                 *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/08/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
ProdFailType HouseClass::Suspend_Production(RTTIType type)
{
	assert(Houses.ID(this) == ID);

	FactoryClass * fptr = Fetch_Factory(type);

	/*
	**	If the house is already busy producing the requested object, then
	**	return with this failure code.
	*/
	if (fptr == NULL) return(PROD_CANT);

	/*
	**	Actually suspend the production.
	*/
	fptr->Suspend();

	/*
	**	Tell the sidebar that it needs to be redrawn because of this.
	*/
	if (PlayerPtr == this) {
		Map.SidebarClass::IsToRedraw = true;
		if (!RunningAsDLL) {		// Don't force a redraw when running under GlyphX. PlayerPtr==this will always be true in this case, and we don't want to force a redraw even for AI players
			Map.Flag_To_Redraw(false);
		}
	}

	return(PROD_OK);
}


/***********************************************************************************************
 * HouseClass::Abandon_Production -- Abandons production of item type specified.               *
 *                                                                                             *
 *    This routine is called from the event system whenever production must be abandoned for   *
 *    the type specified. This will remove the factory and pending object from the sidebar as  *
 *    well as from the house factory record.                                                   *
 *                                                                                             *
 * INPUT:   type  -- The object type that production is being suspended for.                   *
 *                                                                                             *
 * OUTPUT:  Returns the reason why or why not, production was suspended.                       *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/08/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
ProdFailType HouseClass::Abandon_Production(RTTIType type)
{
	assert(Houses.ID(this) == ID);

	FactoryClass * fptr = Fetch_Factory(type);

	/*
	**	If there is no factory to abandon, then return with a failure code.
	*/
	if (fptr == NULL) return(PROD_CANT);

	/*
	**	Tell the sidebar that it needs to be redrawn because of this.
	*/
	// Handle Glyphx multiplayer sidebar. ST - 8/7/2019 10:18AM
	if (Session.Type == GAME_GLYPHX_MULTIPLAYER) {
		if (IsHuman) {
			Sidebar_Glyphx_Abandon_Production(type, fptr->ID, this);
			
			// Need to clear pending object here if legacy renderer enabled

			if (type == RTTI_BUILDINGTYPE || type == RTTI_BUILDING && Map.PendingObjectPtr) {
				Map.PendingObjectPtr = 0;
				Map.PendingObject = 0;
				Map.PendingHouse = HOUSE_NONE;
				Map.Set_Cursor_Shape(0);
			}
		}
	} else {
		if (PlayerPtr == this) {
			Map.Abandon_Production(type, fptr->ID);

			if (type == RTTI_BUILDINGTYPE || type == RTTI_BUILDING) {
				Map.PendingObjectPtr = 0;
				Map.PendingObject = 0;
				Map.PendingHouse = HOUSE_NONE;
				Map.Set_Cursor_Shape(0);
			}
		}
	}

	/*
	**	Abandon production of the object.
	*/
	fptr->Abandon();
	Set_Factory(type, NULL);
	delete fptr;

	/*
	**	Defensive: clear the house's "in production" flag for this type so a stale
	**	flag can never stall the AI (flags are normally cleared by Production_Begun /
	**	Factory_AI completion / BuildingClass::Detach_All, but belt-and-suspenders).
	*/
	switch (type) {
		case RTTI_VESSEL:
			VesselInProduction = false;
			break;

		case RTTI_UNIT:
			UnitInProduction = false;
			break;

		case RTTI_INFANTRY:
			InfantryInProduction = false;
			break;

		case RTTI_BUILDING:
			BuildingInProduction = false;
			break;

		case RTTI_AIRCRAFT:
			AircraftInProduction = false;
			break;

		default:
			break;
	}

	return(PROD_OK);
}


/*
**	Placement-failure ban for building types (SCMK4EA sub-pen infinite loop fix).
**	After AIBuildFailBanThreshold consecutive Exit_Object placement aborts of the same
**	building type, that type is banned from being queued/built for AIBuildBanMs ms.
*/
#define	AIBuildFailBanThreshold 3			// consecutive placement failures before banning a type
#define	AIBuildBanMs (90u * 1000u)			// ban duration in real-time milliseconds

bool HouseClass::Is_Build_Banned(StructType type) const
{
	if ((unsigned)type >= STRUCT_COUNT) {
		return(false);
	}
	// Signed difference so the comparison survives GetTickCount() wrap-around.
	return((long)(GetTickCount() - AIBuildBanUntilMs[type]) < 0);
}

void HouseClass::Note_Building_Placement_Failed(StructType type)
{
	if ((unsigned)type >= STRUCT_COUNT) {
		return;
	}
	// AIBOOST 01.01: a failed placement is a direct signal that the base ran out
	// of room. Force the base-expansion scan (silo chain toward open ground) for
	// a while. Dock types are excluded - a dock needs water, not open land (the
	// naval expansion owns that problem).
	if (!IsHuman && type != STRUCT_STORAGE && type != STRUCT_SUB_PEN && type != STRUCT_SHIP_YARD) {
		AIBaseExpansionState & bst = BaseExpState((int)ID);
		if (!bst.GiveUp && !bst.Active && !bst.Failed && !bst.MCVDeployMode) {
			bst.ForceStarvedUntilMs = GetTickCount() + 15000;
			bst.SpotCheckTick = 0;
		}
	}
	AIBuildFailCount[type]++;
	if (AIBuildFailCount[type] >= AIBuildFailBanThreshold) {
		AIBuildFailCount[type] = 0;
		AIBuildBanUntilMs[type] = GetTickCount() + AIBuildBanMs;
		char logbuf[256];
		sprintf_s(logbuf, sizeof(logbuf), "house %d: building type %d failed placement %d times in a row - banned for %u ms (unplaceable location?)",
			(int)ID, (int)type, AIBuildFailBanThreshold, (unsigned)AIBuildBanMs);
		LLMStrategy_Log(logbuf);
		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "%s", logbuf);
		}
	}
}

/*
**	Production-failure bans for unit / vessel types (AIBOOST 26.12).
**	Mirror of the building placement-failure ban above, but for the two abort
**	paths units and vessels have: Exit_Object placement aborts (a tank that
**	cannot leave the factory, a boat that cannot reach water) and factory
**	deaths mid-production (BuildingClass::Detach_All). After
**	AIBuildFailBanThresholdU consecutive failures of the same type, the type
**	is banned from being queued for AIBuildBanMs - failed attempts are aborted
**	instead of retried every tick forever (the 26.12 16:10 match logged
**	"Detach_All: lost factory mid-production rtti=30" and re-queued instantly).
**	K=2 (stricter than the building K=3): a second failure within the ban
**	window is already a pattern, not bad luck.
*/
#define	AIBuildFailBanThresholdU 2			// consecutive unit/vessel failures before banning a type

bool HouseClass::Is_Unit_Build_Banned(UnitType type) const
{
	if ((unsigned)type >= UNIT_COUNT) {
		return(false);
	}
	// Signed difference so the comparison survives GetTickCount() wrap-around.
	return((long)(GetTickCount() - AIBuildBanUntilMsU[type]) < 0);
}

bool HouseClass::Is_Vessel_Build_Banned(VesselType type) const
{
	if ((unsigned)type >= VESSEL_COUNT) {
		return(false);
	}
	return((long)(GetTickCount() - AIBuildBanUntilMsV[type]) < 0);
}

void HouseClass::Note_Unit_Production_Failed(UnitType type)
{
	if ((unsigned)type >= UNIT_COUNT) {
		return;
	}
	AIBuildFailCountU[type]++;
	if (AIBuildFailCountU[type] >= AIBuildFailBanThresholdU) {
		AIBuildFailCountU[type] = 0;
		AIBuildBanUntilMsU[type] = GetTickCount() + AIBuildBanMs;
		char logbuf[256];
		const char* uname = UnitTypeClass::As_Reference(type).Name();
		sprintf_s(logbuf, sizeof(logbuf), "house %d: unit type %d (%s) production failed %d times in a row - banned for %u ms (factory lost / placement aborted?)",
			(int)ID, (int)type, uname ? uname : "???", AIBuildFailBanThresholdU, (unsigned)AIBuildBanMs);
		LLMStrategy_Log(logbuf);
		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "%s", logbuf);
		}
	}
}

void HouseClass::Note_Vessel_Production_Failed(VesselType type)
{
	if ((unsigned)type >= VESSEL_COUNT) {
		return;
	}
	AIBuildFailCountV[type]++;
	if (AIBuildFailCountV[type] >= AIBuildFailBanThresholdU) {
		// SPEC 2027-01-01 (match 11:00 fix): escalating ban. The flat 90 s ban
		// just re-armed the retry loop - the SS placement kept failing and the
		// bot burned the whole match on 49 submarine starts (14 ban events).
		// Each further threshold crossing doubles the ban, capped at 4x (6 min).
		unsigned long banMs = AIBuildBanMs;
		int repeats = AIBuildFailCountV[type] / AIBuildFailBanThresholdU;
		if (repeats > 1) {
			if (repeats > 4) repeats = 4;
			banMs = AIBuildBanMs * (unsigned long)repeats;
		}
		AIBuildBanUntilMsV[type] = GetTickCount() + banMs;
		char logbuf[256];
		const char* vname = VesselTypeClass::As_Reference(type).Name();
		sprintf_s(logbuf, sizeof(logbuf), "house %d: vessel type %d (%s) production failed %d times in a row - banned for %u ms (dock lost / placement aborted?)",
			(int)ID, (int)type, vname ? vname : "???", AIBuildFailCountV[type], (unsigned)banMs);
		LLMStrategy_Log(logbuf);
		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "%s", logbuf);
		}
	}
}

/*
**	Economy floor helpers (AIBOOST 26.12, user).
**	The refinery floor scales with the war factories the house has created:
**	min(AIRefineryLimit, 1 + WEAP). No LLM strategy may push the economy below
**	it - the 26.12 16:10 match went bankrupt on ONE refinery: 42 Longbows +
**	40 tanks + 7 helipads vs a single harvester, credits 0 from minute 7 on.
**	The harvester quota (AIBOOST 26.12 rework, user: "вместо оре трака надо
**	ставить ор фактори") mirrors the refinery count: the war factory no longer
**	queues harvesters, so income scales with the refinery line - every completed
**	refinery hands out exactly one free harvester (BuildingClass::Grand_Opening).
**	The quota is the harvesters that line can field, capped by Rule.
**	AIHarvesterMaxLimit; the AI_Aircraft economy gate (aibHarvOk) compares
**	against it so the strike wing is only replenished while no free harvester
**	has been lost.
*/
int HouseClass::AI_Economy_RefineryFloor(void) const
{
	int floor = 1 + (int)BQuantity[STRUCT_WEAP];
	if (floor > AIRefineryLimit) floor = AIRefineryLimit;
	if (floor < 1) floor = 1;
	return(floor);
}

int HouseClass::AI_Economy_HarvesterQuota(void) const
{
	// AIBOOST 26.12 (user): "вместо оре трака надо ставить ор фактори" - the war
	// factory no longer queues harvesters (tank doctrine only). The quota is the
	// created-refinery count - the free harvesters the refinery line can field -
	// capped by the rule. Minimum 1 so a house with no refinery yet reads as
	// "income not covered" instead of "quota met at zero".
	int quota = (int)BQuantity[STRUCT_REFINERY];
	if (quota > (int)Rule.AIHarvesterMaxLimit) quota = (int)Rule.AIHarvesterMaxLimit;
	if (quota < 1) quota = 1;
	return(quota);
}

/*
**	AIBOOST 31.12 (user): match analysis 31.12 18:04-18:09 (bot=house 13 USSR,
**	48x48, LLM directive TANK_RUSH, INI pins AIStrategyMode=1 so mode 6 is
**	unreachable): the bot queued APWR + FIX + MCV + 4x refinery on the
**	`hasincome` promise, drained credits to 9 while the tank doctrine held the
**	war-factory queue (Available_Money < main tank cost) - 3 tanks in 4.5
**	minutes against the player's 12 units. This helper is the cash half of the
**	fix: while a ground rush is active the economy keeps the main tank's price
**	in hand, and everything non-critical (structures above the economy floor,
**	expansion MCV, non-defensive infantry) is queued only from the surplus.
**
**	Returns the reserve in credits, or 0 when no reservation applies:
**	  - human / campaign / infantry rush (mode 5 keeps its own economy);
**	  - no ground rush active (LLMStrategist_GroundRushActive false: air/drop
**	    directive, island map, LLM off - those games keep the old behaviour);
**	  - no main battle tank available at this faction / tech level;
**	  - Rule.AITankRushReservePercent <= 0 (knob off).
**=============================================================================================*/
int HouseClass::AI_TankRushReserve(void) const
{
	if (IsHuman || Session.Type == GAME_NORMAL) return(0);
	if (AIPersonalStrategyMode == 5) return(0);
	if (!LLMStrategist_GroundRushActive()) return(0);
	UnitType mt = AI_MainTankType();
	if (mt == UNIT_NONE) return(0);
	int pct = Rule.AITankRushReservePercent;
	if (pct <= 0) return(0);
	int reserve = (int)(UnitTypeClass::As_Reference(mt).Cost_Of() * CostBias);
	return(reserve * pct / 100);
}

/*
**	AIBOOST 31.12 (user follow-up on the 18:04 bankruptcy fix): FIX->MCV
**	expansion deferral. "не надо [бесплатного восстановления], надо как у
**	игрока, просто это FIX->MCV надо отложить немного после накопления
**	танков, а на слишком маленьких картах можно и не делать". Under an
**	active ground rush:
**	  - small maps NEVER build the chain (bases sit within one march; the
**	    depot + MCV only delay the tank stream);
**	  - otherwise the chain waits until Rule.AITankRushMinTanksBeforeExpansion
**	    combat tanks are fielded - the same unit sum / 3-tank precedent as the
**	    second-war-factory gate in AI_BuildOrderBlocked.
**	Outside the rush system (human / campaign / infantry rush / no ground-rush
**	directive) the answer is always true = old behaviour. The cash half stays
**	in AI_TankRushReserve / the AI_Building surplus filter: even once allowed,
**	FIX and the expansion MCV are paid from the surplus, like the player.
=============================================================================================*/
bool HouseClass::AI_ExpansionChainAllowed(void) const
{
	if (IsHuman || Session.Type == GAME_NORMAL) return(true);
	if (AIPersonalStrategyMode == 5) return(true);
	if (!LLMStrategist_GroundRushActive()) return(true);
	if (LLMStrategist_IsSmallMap()) return(false);
	int tanks = (int)UQuantity[UNIT_LTANK] + (int)UQuantity[UNIT_MTANK]
				+ (int)UQuantity[UNIT_MTANK2] + (int)UQuantity[UNIT_HTANK];
	return(tanks >= Rule.AITankRushMinTanksBeforeExpansion);
}

/*
**	NOTE: BuildingTypeClass::ToBuild uses the *type* RTTI values (RTTI_BUILDINGTYPE,
**	RTTI_UNITTYPE, RTTI_VESSELTYPE, RTTI_INFANTRYTYPE, RTTI_AIRCRAFTTYPE), while
**	TechnoClass::What_Am_I() returns the *instance* values (RTTI_BUILDING, RTTI_UNIT, ...).
**	The helpers below take the type RTTI (what a building produces) and translate where needed.
*/
static RTTIType Instance_RTTI_Of_Type(RTTIType type_rtti)
{
	switch (type_rtti) {
		case RTTI_BUILDINGTYPE:
			return(RTTI_BUILDING);

		case RTTI_UNITTYPE:
			return(RTTI_UNIT);

		case RTTI_VESSELTYPE:
			return(RTTI_VESSEL);

		case RTTI_INFANTRYTYPE:
			return(RTTI_INFANTRY);

		case RTTI_AIRCRAFTTYPE:
			return(RTTI_AIRCRAFT);

		default:
			break;
	}
	return(RTTI_NONE);
}

bool HouseClass::Has_Live_Producer(RTTIType type_rtti)
{
	if (type_rtti == RTTI_NONE) {
		return(false);
	}
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass * b = Buildings.Ptr(index);
		if (b != NULL && !b->IsInLimbo && b->Strength > 0 && b->House == this && b->Class->ToBuild == type_rtti) {
			return(true);
		}
	}
	return(false);
}

bool HouseClass::Has_Active_Factory_Product(RTTIType type_rtti)
{
	RTTIType instance = Instance_RTTI_Of_Type(type_rtti);
	if (instance == RTTI_NONE) {
		return(false);
	}
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass * b = Buildings.Ptr(index);
		if (b != NULL && !b->IsInLimbo && b->Strength > 0 && b->House == this && b->Factory.Is_Valid()) {
			TechnoClass * product = b->Factory->Get_Object();
			if (product != NULL && product->What_Am_I() == instance) {
				return(true);
			}
		}
	}
	return(false);
}


/***********************************************************************************************
 * HouseClass::AI_MainTankType -- The skirmish tank doctrine's main battle tank.                *
 *                                                                                             *
 *    Returns the main battle tank the AI_Unit tank doctrine (25.12) would build right now,     *
 *    or UNIT_NONE when no main battle tank is available at the current faction / tech level.   *
 *    Faction-dependent via Can_Build; AIBOOST 26.12 (user "средний танк"): the Allied doctrine *
 *    prefers the MEDIUM tank (2TNK), the Soviet keeps the heavy tank (3TNK - no Soviet medium   *
 *    exists); the light tank (1TNK) is the fallback. Order is faction-aware because campaign    *
 *    Can_Build skips the ownership check. The Mammoth (4TNK / UNIT_HTANK) is deliberately NOT   *
 *    a main tank - it is a small standing quota on top of the doctrine.                         *
 *=============================================================================================*/
UnitType HouseClass::AI_MainTankType(void) const
{
	static UnitType const alliedOrder[] = { UNIT_MTANK2, UNIT_MTANK, UNIT_LTANK };
	static UnitType const sovietOrder[] = { UNIT_MTANK, UNIT_MTANK2, UNIT_LTANK };
	bool soviet = (ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD);
	UnitType const * order = soviet ? sovietOrder : alliedOrder;
	for (int ci = 0; ci < 3; ci++) {
		UnitTypeClass const * utype = &UnitTypeClass::As_Reference(order[ci]);
		if (Can_Build(utype, ActLike) && utype->Level <= (unsigned)Control.TechLevel) {
			return(order[ci]);
		}
	}
	return(UNIT_NONE);
}


/***********************************************************************************************
 * HouseClass::Special_Weapon_AI -- Fires special weapon.                                      *
 *                                                                                             *
 *    This routine will pick a good target to fire the special weapon specified.               *
 *                                                                                             *
 * INPUT:   id -- The special weapon id to fire.                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   06/24/1995 PWG : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Special_Weapon_AI(SpecialWeaponType id)
{
	assert(Houses.ID(this) == ID);

	//AI processing to be able to use Chronosphere and Iron Curtain - Mini Franki and Bast75
	//Chronosphere
	if (SuperWeapon[SPC_CHRONOSPHERE].Is_Ready() && Percent_Chance(25)) {
		//Select the MCV who want to go to an impossible to move waypoint(I'll add impossible move trigger when I find it)
		//For test, AI teleport MCV to waypoint even if its passable. For final, only teleport when impassable
		if (Rule.AIAllowLastMCVToDoSecondBase && AllowExtraBaseAtWaypoint && UQuantity[UNIT_MCV] > 0) {
			UnitClass * mcvtoteleport = NULL;
			TARGET LocationToJumpTo = NULL;
			for (int UnitIndex = 0; UnitIndex < Units.Count(); UnitIndex++) {
				UnitClass * u = Units.Ptr(UnitIndex);
				if (u != NULL && !u->IsInLimbo && u->Strength > 0 && u->House == this) {
					if (*u == UNIT_MCV) {
						mcvtoteleport = u;
						LocationToJumpTo = u->NavCom; //The MCV has calculated this by himself, lets help him by using Chronosphere to this location.
						
						bool ToClose = u->Distance(As_Coord(u->NavCom)) < 15; //target to drive too is close because whe cant drive there?
						//Sometimes the coordinates are topleft (0,0). If it is we do a waypoint selection, also when to close
						if (ToClose || Coord_X(As_Coord(u->NavCom)) < 1 || Coord_Y(As_Coord(u->NavCom)) < 1) {
							//Loop through free waypoints (no buildings there):
							int RandomWaypoint = 0;
							for (int i = 0; i < 16; i++) { // Select an interesting waypoint, try max 16 times
								RandomWaypoint = Random_Pick(0, WAYPT_COUNT - 1); //random pick a waypoint
								if (this->AI_Interesting_Waypoints[RandomWaypoint] != -1) {
									CELL cell = Scen.Waypoint[AI_Interesting_Waypoints[RandomWaypoint]];
									CELL check_cell = Adjacent_Cell(cell, FACING_NW);
									if (BuildingTypeClass::As_Reference(STRUCT_CONST).Legal_Placement(check_cell)) {
										LocationToJumpTo = (::As_Target(cell)); //Select it
										break; //We can build a construction yard at a scanned location, so stop the for loop
									}
								}
							}
						}
						break; //We've found a MCV, don't scan for other MCV's
					}
				}
			}
			//We found the MCV to teleport and the destination
			if (mcvtoteleport && LocationToJumpTo) {
				CELL CellWithMCV = Coord_Cell(mcvtoteleport->Center_Coord());
				Place_Special_Blast(SPC_CHRONOSPHERE, CellWithMCV);
				Place_Special_Blast(SPC_CHRONO2, ::As_Cell(LocationToJumpTo));

				//fix to make sure the ChronoJump always works:
				mcvtoteleport->Teleport_To(::As_Cell(LocationToJumpTo));
			}
		}
		if (SuperWeapon[SPC_CHRONOSPHERE].Is_Ready() && (VQuantity[VESSEL_CA] > 0 || VQuantity[VESSEL_MISSILESUB] > 0)) {
			//Select a ship to teleport
			VesselClass * CruiserToTeleport = NULL;
			VesselClass * MsubToTeleport = NULL;
			TARGET LocationToJumpTo = NULL;
			for (int VesselIndex = 0; VesselIndex < Vessels.Count(); VesselIndex++) {
				VesselClass * v = Vessels.Ptr(VesselIndex);
				if (v != NULL && !v->IsInLimbo && v->House == this && v->Strength > 0) {
					if (*v == VESSEL_CA) {
						CruiserToTeleport = v;
						break;
					}
					if (*v == VESSEL_MISSILESUB && !CruiserToTeleport) { //For tech stealing //Search only if no Cruiser
						MsubToTeleport = v;
						break;
					}
				}
			}
			//Destination
			//Scan enemy buildings for distance to water
			int DistanceFromWaterToBuilding = -1;
			for (int BuildingIndex = 0; BuildingIndex < Buildings.Count(); BuildingIndex++) {
				BuildingClass * building = Buildings.Ptr(BuildingIndex);
				if (building != NULL && !building->House->Is_Ally(this) && !building->IsInLimbo) {
					for (CELL cell = 0; cell < MAP_CELL_TOTAL; cell++) {
						//Scan map to find water cells
						if (Map[cell].Land_Type() == LAND_WATER) {
							int centdist = ::Distance(building->Center_Coord(), Cell_Coord(Map[cell].Land_Type() == LAND_WATER));
							if (DistanceFromWaterToBuilding == -1 || centdist < DistanceFromWaterToBuilding) {
								DistanceFromWaterToBuilding = centdist;
							}
						}
						DistanceFromWaterToBuilding = (int)(DistanceFromWaterToBuilding / 265);
						if ((DistanceFromWaterToBuilding < 18 && CruiserToTeleport)
							|| (DistanceFromWaterToBuilding < 10 && MsubToTeleport)) {
							//We found water that is close enough to a building for Cruiser range(range:22)
							//If not enough water to shift cruiser, try another destination
							CELL WaterCell = Cell_Coord(Map[cell].Land_Type() == LAND_WATER);
							CELL TargetFreeCell = Map.Nearby_Location(WaterCell, SPEED_FLOAT, -1, MZONE_WATER, false);
							LocationToJumpTo = (::As_Target(TargetFreeCell));
							break; // Stop scanning the map for water, we have found a close enough location
						}
					}
				}
				if (LocationToJumpTo) {
					//we have a enemy building thats close enough to water, we dont scan the other buildings
					break;
				}
			}

			//We found a Cruiser to teleport and the destination
			if (CruiserToTeleport && LocationToJumpTo) {
				Place_Special_Blast(SPC_CHRONOSPHERE, Coord_Cell(CruiserToTeleport->Center_Coord()));
				Place_Special_Blast(SPC_CHRONO2, ::As_Cell(LocationToJumpTo));
				//fix to make sure the ChronoJump always works:
				CruiserToTeleport->Teleport_To(::As_Cell(LocationToJumpTo));
			}
			//We found a Missile Sub to teleport and the destination
			if (MsubToTeleport && LocationToJumpTo) {
				Place_Special_Blast(SPC_CHRONOSPHERE, Coord_Cell(MsubToTeleport->Center_Coord()));
				Place_Special_Blast(SPC_CHRONO2, ::As_Cell(LocationToJumpTo));
				//fix to make sure the ChronoJump always works:
				MsubToTeleport->Teleport_To(::As_Cell(LocationToJumpTo));
			}
		}
	}

	//Iron Curtain
	if (SuperWeapon[SPC_IRON_CURTAIN].Is_Ready() && Percent_Chance(25)) {
		UnitClass * unittoprotect = NULL;

		//Scan for MCV to protect
		if (UQuantity[UNIT_MCV] > 0) {
			for (int UnitIndex = 0; UnitIndex < Units.Count(); UnitIndex++) {
				UnitClass * u = Units.Ptr(UnitIndex);
				if (u != NULL && !u->IsInLimbo && u->Strength > 0 && u->House == this) {
					if (*u == UNIT_MCV && u->Health_Ratio() <= Rule.ConditionYellow && u->IsUnderAttack) {
						unittoprotect = u;
						break; // stop scanning other units, we have select a damaged MCV.
					}
				}
			}
		}
		// No MCV found, scan for MAD Tanks now:
		if (!unittoprotect && UQuantity[UNIT_MAD] > 0) {
			for (int UnitIndex = 0; UnitIndex < Units.Count(); UnitIndex++) {
				UnitClass * u = Units.Ptr(UnitIndex);
				if (u != NULL && !u->IsInLimbo && u->Strength > 0 && u->House == this) {
					if (*u == UNIT_MAD) {
						int ClosestOwnBuilding = -1;
						for (int BuildingIndex = 0; BuildingIndex < Buildings.Count(); BuildingIndex++) {
							BuildingClass * building = Buildings.Ptr(BuildingIndex);
							if (building != NULL && building->House->Is_Ally(this) && !building->IsInLimbo) {
								if (ClosestOwnBuilding == -1 || u->Distance(building) < ClosestOwnBuilding) {
									ClosestOwnBuilding = u->Distance(building);
								}
							}
						}
						int ClosestEnemyBuildingDist = -1;
						for (int BuildingIndex = 0; BuildingIndex < Buildings.Count(); BuildingIndex++) {
							BuildingClass * building = Buildings.Ptr(BuildingIndex);
							if (building != NULL && !building->House->Is_Ally(this) && !building->IsInLimbo) {
								if (ClosestEnemyBuildingDist == -1 || u->Distance(building) < ClosestEnemyBuildingDist) {
									ClosestEnemyBuildingDist = u->Distance(building);
								}
							}
						}
						ClosestOwnBuilding = ClosestOwnBuilding / 265;
						ClosestEnemyBuildingDist = ClosestEnemyBuildingDist / 265;
						//If a MAD tank is close enough of the enemy base, far enough of own base or attacked, worth to protect it
						if (ClosestOwnBuilding > Rule.AIMadTankSafeToDeployDistance && ((u->Health_Ratio() <= Rule.ConditionYellow && u->IsUnderAttack) || ClosestEnemyBuildingDist < Rule.AIMadTankCloseEnoughToEnemyDistance + 2)) {
							u->IsIronCurtainProtected = true;
							unittoprotect = u;
							break; // stop scanning other units, we have select one.
						}
					}
				}
			}
		}

		//We found a unit to protect
		if (unittoprotect) {
			CELL cell = Coord_Cell(unittoprotect->Center_Coord());
			Place_Special_Blast(SPC_IRON_CURTAIN, cell);
		}

		//No units to protect, so we select a building:
		if (!unittoprotect) {
			BuildingClass * buildingtoprotect = NULL;

			//scan damaged construction yards:
			if (BQuantity[STRUCT_CONST] > 0) {
				for (int BuildingIndex = 0; BuildingIndex < Buildings.Count(); BuildingIndex++) {
					BuildingClass * b = Buildings.Ptr(BuildingIndex);
					if (b != NULL && !b->IsInLimbo && b->Strength > 0 && b->House == this) {
						if ((*b == STRUCT_CONST) && b->Health_Ratio() <= Rule.ConditionYellow && b->IsUnderAttack) {
							buildingtoprotect = b;
							break;
						}
					}
				}
			}

			//scan damaged super weapons:
			if (!buildingtoprotect && (BQuantity[STRUCT_CHRONOSPHERE] > 0 || BQuantity[STRUCT_IRON_CURTAIN] > 0)) {
				for (int BuildingIndex = 0; BuildingIndex < Buildings.Count(); BuildingIndex++) {
					BuildingClass * b = Buildings.Ptr(BuildingIndex);
					if (b != NULL && !b->IsInLimbo && b->Strength > 0 && b->House == this) {
						if ((*b == STRUCT_CHRONOSPHERE || *b == STRUCT_IRON_CURTAIN) && b->Health_Ratio() <= Rule.ConditionYellow && b->IsUnderAttack) {
							buildingtoprotect = b;
							break;
						}
					}
				}
			}

			//scan damaged Warfactories:
			if (!buildingtoprotect && BQuantity[STRUCT_WEAP] > 0) {
				for (int BuildingIndex = 0; BuildingIndex < Buildings.Count(); BuildingIndex++) {
					BuildingClass * b = Buildings.Ptr(BuildingIndex);
					if (b != NULL && !b->IsInLimbo && b->Strength > 0 && b->House == this) {
						if ((*b == STRUCT_WEAP) && b->Health_Ratio() <= Rule.ConditionYellow && b->IsUnderAttack) {
							buildingtoprotect = b;
							break;
						}
					}
				}
			}

			//scan damaged PowerPlants or Refineries:
			if (!buildingtoprotect && (BQuantity[STRUCT_REFINERY] > 0 || BQuantity[STRUCT_ADVANCED_POWER] > 0)) {
				for (int BuildingIndex = 0; BuildingIndex < Buildings.Count(); BuildingIndex++) {
					BuildingClass * b = Buildings.Ptr(BuildingIndex);
					if (b != NULL && !b->IsInLimbo && b->Strength > 0 && b->House == this) {
						if ((*b == STRUCT_REFINERY || *b == STRUCT_ADVANCED_POWER) && b->Health_Ratio() <= Rule.ConditionYellow && b->IsUnderAttack) {
							buildingtoprotect = b;
							break;
						}
					}
				}
			}

			//We found a building to protect
			if (buildingtoprotect) {
				CELL cell = Coord_Cell(buildingtoprotect->Center_Coord());
				Place_Special_Blast(SPC_IRON_CURTAIN, cell);
			}
		}
	}

	//Other Super Weapon is ready
	if (!SuperWeapon[SPC_CHRONOSPHERE].Is_Ready() && !SuperWeapon[SPC_IRON_CURTAIN].Is_Ready()) {
		//Human do always, Non Human do if not Chronospehere and not Iron Curtain. (For the other super weapons
		
		/*
		** Loop through all of the building objects on the map
		** and see which ones are available.
		*/
		BuildingClass * bestptr = NULL;
		int best = -1;

		for (int index = 0; index < Buildings.Count(); index++) {
			BuildingClass * b = Buildings.Ptr(index);

			/*
			** If the building is valid, not in limbo, not in the process of
			** being destroyed and not our ally, then we can consider it.
			*/
			if (b != NULL && !b->IsInLimbo && b->Strength && !Is_Ally(b)) {
				if (Percent_Chance(90) && (b->Value() > best || best == -1)) {
					best = b->Value();
					bestptr = b;
				}
			}
		}

		if (bestptr) {
			CELL cell = Coord_Cell(bestptr->Center_Coord());
			Place_Special_Blast(id, cell);
		}
	}
}


/***********************************************************************************************
 * HouseClass::Place_Special_Blast -- Place a special blast effect at location specified.      *
 *                                                                                             *
 *    This routine will create a blast effect at the cell specified. This is the result of     *
 *    the special weapons.                                                                     *
 *                                                                                             *
 * INPUT:   id    -- The special weapon id number.                                             *
 *                                                                                             *
 *          cell  -- The location where the special weapon attack is to occur.                 *
 *                                                                                             *
 * OUTPUT:  Was the special weapon successfully fired at the location specified?               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/18/1995 JLB : commented.                                                               *
 *   07/25/1995 JLB : Added scatter effect for nuclear bomb.                                   *
 *   07/28/1995 JLB : Revamped to use super weapon class controller.                           *
 *=============================================================================================*/
extern void Logic_Switch_Player_Context(ObjectClass *object);
extern void Logic_Switch_Player_Context(HouseClass *object);
extern void On_Special_Weapon_Targetting(const HouseClass* player_ptr, SpecialWeaponType weapon_type);

bool HouseClass::Place_Special_Blast(SpecialWeaponType id, CELL cell)
{
	// Chthon CFE Note: PlayerPtr is NOT set correctly going into this function
    // So we need to do it here or all those PlayerPtr references will be wrong.
    HouseClass* old_player_ptr = PlayerPtr;
    Logic_Switch_Player_Context(this);
    
    assert(Houses.ID(this) == ID);

	// Added. ST - 12/2/2019 11:26AM
	bool fired = false;
	const char *what = NULL;

	BuildingClass * launchsite = 0;
	AnimClass * anim = 0;
	switch (id) {
		case SPC_SONAR_PULSE:
			// Automatically discharge the sonar pulse and uncloak all subs.
			if (SuperWeapon[SPC_SONAR_PULSE].Is_Ready()) {
				SuperWeapon[SPC_SONAR_PULSE].Discharged(this == PlayerPtr);
				if (this == PlayerPtr) {
					Map.Column[1].Flag_To_Redraw();
					Map.Activate_Pulse();
				}
				// Chthon CFE Note: Fix for MP. Should be audible to all players
				// Likely intended as a warning that your subs have been surfaced / hint that other player's subs are exposed
				//Sound_Effect(VOC_SONAR);
				CFE_Patch_Sound_Effect_For_All_Humans(VOC_SONAR);
				IsRecalcNeeded = true;
				fired = true;
				what = "SONAR";
				for (int index = 0; index < Vessels.Count(); index++) {
					VesselClass * sub = Vessels.Ptr(index);
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
					if ((*sub == VESSEL_SS || *sub == VESSEL_MISSILESUB) && (!Rule.EnableSmarterSonar || !Is_Ally(sub))) {
#else
					if (*sub == VESSEL_SS) {
#endif
						sub->PulseCountDown = 15 * TICKS_PER_SECOND;
						sub->Do_Uncloak();
					}
				}
			}
			break;

		case SPC_NUCLEAR_BOMB:
			if (SuperWeapon[SPC_NUCLEAR_BOMB].Is_Ready()) {
				if (SuperWeapon[SPC_NUCLEAR_BOMB].Is_One_Time()) {
					BulletClass * bullet = new BulletClass(BULLET_NUKE_DOWN, ::As_Target(cell), 0, 200, WARHEAD_NUKE, MPH_VERY_FAST);
					if (bullet) {
						int celly = Cell_Y(cell);
						celly -= 15;
						if (celly < 1) celly = 1;
						COORDINATE start = Cell_Coord(XY_Cell(Cell_X(cell), celly));
						if (!bullet->Unlimbo(start, DIR_S)) {
							delete bullet;
						}
						SuperWeapon[SPC_NUCLEAR_BOMB].Discharged(this == PlayerPtr);
						IsRecalcNeeded = true;
						fired = true;
						what = "NUKE";
						if (this == PlayerPtr) {
							Map.Column[1].Flag_To_Redraw();
							Map.IsTargettingMode = SPC_NONE;
						}
					}
				} else {

					/*
					**	Search for a suitable launch site for this missile.
					*/
					launchsite = Find_Building(STRUCT_MSLO);

					/*
					**	If a launch site was found, then proceed with the normal launch
					**	sequence.
					*/
					if (launchsite) {
						launchsite->Assign_Mission(MISSION_MISSILE);
						launchsite->Commence();
						NukeDest = cell;
					}
					if (this == PlayerPtr) {
						Map.IsTargettingMode = SPC_NONE;
					}
					SuperWeapon[SPC_NUCLEAR_BOMB].Discharged(this == PlayerPtr);
					IsRecalcNeeded = true;
					fired = true;
					what = "NUKE";
				}
			}
			break;

		case SPC_PARA_INFANTRY:
			if (SuperWeapon[SPC_PARA_INFANTRY].Is_Ready()) {

				TeamTypeClass * ttype = TeamTypeClass::As_Pointer("@PINF");
				if (ttype == NULL) {
					ttype = new TeamTypeClass;
					if (ttype != NULL) {
						strcpy(ttype->IniName, "@PINF");
						ttype->IsTransient = true;
						ttype->IsPrebuilt = false;
						ttype->IsReinforcable = false;
						ttype->Origin = WAYPT_SPECIAL;
						ttype->MissionCount = 1;
						ttype->MissionList[0].Mission = TMISSION_ATT_WAYPT;
						ttype->MissionList[0].Data.Value = WAYPT_SPECIAL;
						ttype->ClassCount = 2;
						ttype->Members[0].Quantity = AircraftTypeClass::As_Reference(AIRCRAFT_BADGER).Max_Passengers();
						ttype->Members[0].Class = &InfantryTypeClass::As_Reference(INFANTRY_E1);
						ttype->Members[1].Quantity = 1;
						ttype->Members[1].Class = &AircraftTypeClass::As_Reference(AIRCRAFT_BADGER);
					}
				}

				if (ttype != NULL) {
					ttype->House = Class->House;
					Scen.Waypoint[WAYPT_SPECIAL] = Map.Nearby_Location(cell, SPEED_FOOT);
					Do_Reinforcements(ttype);
				}

//				Create_Air_Reinforcement(this, AIRCRAFT_BADGER, 1, MISSION_HUNT, ::As_Target(cell), TARGET_NONE, INFANTRY_E1);
				if (this == PlayerPtr) {
					Map.IsTargettingMode = SPC_NONE;
				}
				SuperWeapon[SPC_PARA_INFANTRY].Discharged(this == PlayerPtr);
				IsRecalcNeeded = true;
				fired = true;
				what = "PARA";
			}
			break;

		case SPC_SPY_MISSION:
			if (SuperWeapon[SPC_SPY_MISSION].Is_Ready()) {
				Create_Air_Reinforcement(this, AIRCRAFT_U2, 1, MISSION_HUNT, ::As_Target(cell), ::As_Target(cell));
				if (this == PlayerPtr) {
					Map.IsTargettingMode = SPC_NONE;
				}
				SuperWeapon[SPC_SPY_MISSION].Discharged(this == PlayerPtr);
				IsRecalcNeeded = true;
				fired = true;
				what = "SPY";
			}
			break;

		case SPC_PARA_BOMB:
			if (SuperWeapon[SPC_PARA_BOMB].Is_Ready()) {
				Create_Air_Reinforcement(this, AIRCRAFT_BADGER, Rule.BadgerBombCount, MISSION_HUNT, ::As_Target(cell), TARGET_NONE);
				if (this == PlayerPtr) {
					Map.IsTargettingMode = SPC_NONE;
				}
				SuperWeapon[SPC_PARA_BOMB].Discharged(this == PlayerPtr);
				IsRecalcNeeded = true;
				fired = true;
				what = "PARABOMB";
			}
			break;

		case SPC_IRON_CURTAIN:
			if (SuperWeapon[SPC_IRON_CURTAIN].Is_Ready()) {
				int x = Keyboard->MouseQX - Map.TacPixelX;
				int y = Keyboard->MouseQY - Map.TacPixelY;
				TechnoClass * tech = Map[cell].Cell_Techno(x, y);
				if (tech) {
					switch (tech->What_Am_I()) {
						case RTTI_UNIT:
						case RTTI_BUILDING:
						case RTTI_VESSEL:
						case RTTI_AIRCRAFT:
                            // Chthon CFE Note: Shorter duration on OpenRA-style supers
                            if(Rule.EnableQuickSupers){
                                tech->IronCurtainCountDown = 20 * TICKS_PER_SECOND;
                            }
                            else {
                                tech->IronCurtainCountDown = Rule.IronCurtainDuration * TICKS_PER_MINUTE;
                            }
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
							if (tech->What_Am_I() == RTTI_UNIT && *(UnitClass *)tech == UNIT_DEMOTRUCK) {
								tech->IronCurtainCountDown = Rule.IronCurtainDuration * TICKS_PER_SECOND;
							}
#endif
							tech->Mark(MARK_CHANGE);
                            // Chthon CFE Note: OpenRA-style supers hit up to 4 adjacent units
                            if(Rule.EnableWideSupers){
                                int extraunits = 0;
                                // first scan the cardinal directions
                                for (FacingType dir : FacingCardinals){ //FACING_N, FACING_E, FACING_S, FACING_W
                                    if (extraunits >= 4){
                                        break;
                                    }
                                    CELL newcell = Adjacent_Cell(cell, dir);
                                    if (!Map.In_Radar(newcell)){
                                        continue;
                                    }
                                    CellClass* cellptr = &Map[newcell];
                                    TechnoClass* someunit = (TechnoClass*)cellptr->Cell_Occupier();
                                    while (someunit != NULL) {
                                        if (extraunits >= 4){
                                            break;
                                        }
                                        if (   someunit &&
                                                someunit->IsActive &&
                                                Is_Ally(someunit) &&
                                                (
                                                    (someunit->What_Am_I() == RTTI_UNIT) ||
                                                    (someunit->What_Am_I() == RTTI_BUILDING) ||
                                                    (someunit->What_Am_I() == RTTI_VESSEL) ||
                                                    (someunit->What_Am_I() == RTTI_AIRCRAFT)
                                                ) &&
                                                !(
                                                    Rule.EnableQuickSupers &&
                                                    (someunit->IronCurtainCountDown == 20 * TICKS_PER_SECOND)
                                                ) &&
                                                ! (
                                                    !Rule.EnableQuickSupers &&
                                                    (someunit->IronCurtainCountDown == Rule.IronCurtainDuration * TICKS_PER_SECOND)
                                                )
                                        ){
                                            if(Rule.EnableQuickSupers){
                                                someunit->IronCurtainCountDown = 20 * TICKS_PER_SECOND;
                                            }
                                            else {
                                                someunit->IronCurtainCountDown = Rule.IronCurtainDuration * TICKS_PER_MINUTE;
                                            }
                                            if (someunit->What_Am_I() == RTTI_UNIT && *(UnitClass *)someunit == UNIT_DEMOTRUCK) {
                                                someunit->IronCurtainCountDown = Rule.IronCurtainDuration * TICKS_PER_SECOND;
                                            }
                                            someunit->Mark(MARK_CHANGE);
                                            extraunits++;
                                        }
                                        someunit =(TechnoClass*)(ObjectClass*)someunit->Next;
                                    }
                                }
                                // now scan the diagonals if we don't have 4 extra units yet
                                if (extraunits < 4){
                                    FacingType  FacingDiagonals[4]{ FACING_NE, FACING_SE, FACING_SW, FACING_NW };
                                    // randomize the search start so it's not biased to NE
                                    const int shufflecount = Random_Pick(0,3);
                                    for (int i=0; i<shufflecount; i++){
                                        FacingType tempface = FacingDiagonals[0];
                                        FacingDiagonals[0] = FacingDiagonals[1];
                                        FacingDiagonals[1] = FacingDiagonals[2];
                                        FacingDiagonals[2] = FacingDiagonals[3];
                                        FacingDiagonals[3] = tempface;
                                    }
                                    for (FacingType dir : FacingDiagonals){
                                        if (extraunits >= 4){
                                            break;
                                        }
                                        CELL newcell = Adjacent_Cell(cell, dir);
                                        if (!Map.In_Radar(newcell)){
                                            continue;
                                        }
                                        CellClass* cellptr = &Map[newcell];
                                        TechnoClass* someunit = (TechnoClass*)cellptr->Cell_Occupier();
                                        while (someunit != NULL) {
                                            if (extraunits >= 4){
                                                break;
                                            }
                                            if (   someunit &&
                                                    someunit->IsActive &&
                                                    Is_Ally(someunit) &&
                                                    (
                                                        (someunit->What_Am_I() == RTTI_UNIT) ||
                                                        (someunit->What_Am_I() == RTTI_BUILDING) ||
                                                        (someunit->What_Am_I() == RTTI_VESSEL) ||
                                                        (someunit->What_Am_I() == RTTI_AIRCRAFT)
                                                    ) &&
                                                    !(
                                                        Rule.EnableQuickSupers &&
                                                        (someunit->IronCurtainCountDown == 20 * TICKS_PER_SECOND)
                                                    ) &&
                                                    ! (
                                                        !Rule.EnableQuickSupers &&
                                                        (someunit->IronCurtainCountDown == Rule.IronCurtainDuration * TICKS_PER_SECOND)
                                                    )
                                            ){
                                                if(Rule.EnableQuickSupers){
                                                    someunit->IronCurtainCountDown = 20 * TICKS_PER_SECOND;
                                                }
                                                else {
                                                    someunit->IronCurtainCountDown = Rule.IronCurtainDuration * TICKS_PER_MINUTE;
                                                }
                                                if (someunit->What_Am_I() == RTTI_UNIT && *(UnitClass *)someunit == UNIT_DEMOTRUCK) {
                                                    someunit->IronCurtainCountDown = Rule.IronCurtainDuration * TICKS_PER_SECOND;
                                                }
                                                someunit->Mark(MARK_CHANGE);
                                                extraunits++;
                                            }
                                            someunit =(TechnoClass*)(ObjectClass*)someunit->Next;
                                        }
                                    }
                                }
                            } //end of OpenRA-style supers
							Sound_Effect(VOC_IRON1, tech->Center_Coord());
							if (this == PlayerPtr) {
								Map.IsTargettingMode = SPC_NONE;
							}
							SuperWeapon[SPC_IRON_CURTAIN].Discharged(this == PlayerPtr);
							break;
						default:
							break;
					}
				}

				IsRecalcNeeded = true;
				fired = true;
				what = "IRON";
			}
			break;

		case SPC_CHRONOSPHERE:
			if (SuperWeapon[SPC_CHRONOSPHERE].Is_Ready()) {
				int x = Keyboard->MouseQX - Map.TacPixelX;
				int y = Keyboard->MouseQY - Map.TacPixelY;
				TechnoClass * tech = Map[cell].Cell_Techno(x, y);
				if (tech && Is_Ally(tech)) {
					if (tech->What_Am_I() == RTTI_UNIT ||
						tech->What_Am_I() == RTTI_INFANTRY ||
#ifdef FIXIT_CARRIER	//	checked - ajw 9/28/98
						(tech->What_Am_I() == RTTI_VESSEL && (*((VesselClass *)tech) != VESSEL_TRANSPORT && *((VesselClass *)tech) != VESSEL_CARRIER) )) {
#else
						(tech->What_Am_I() == RTTI_VESSEL && *((VesselClass *)tech) != VESSEL_TRANSPORT)) {
#endif

						if (tech->What_Am_I() != RTTI_UNIT || !((UnitClass *)tech)->IsDeploying) {
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
	bool porthim = true;
	if(tech->What_Am_I() == RTTI_UNIT && ((UnitClass *)tech)->Class->Type == UNIT_CHRONOTANK) {
		porthim = false;
	}
	if (porthim) {
#endif
							//HouseClass* old_player_ptr = PlayerPtr; // Chthon CFE Note: moved to top of function
							//Logic_Switch_Player_Context(this); // Chthon CFE Note: moved to top of function
							Map.IsTargettingMode = SPC_CHRONO2;
							On_Special_Weapon_Targetting(PlayerPtr, Map.IsTargettingMode);
							//Logic_Switch_Player_Context(old_player_ptr); // Chthon CFE Note: moved to bottom of function
							UnitToTeleport = tech->As_Target();
							fired = true;
							what = "CHRONO";
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
	}
#endif
						}
					}
				}
			}
			break;

		case SPC_CHRONO2:
			{
				TechnoClass * tech = (TechnoClass *)::As_Object(UnitToTeleport);
				CELL oldcell = cell;
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
				if (tech != NULL && tech->IsActive && tech->Is_Foot() && tech->What_Am_I() != RTTI_AIRCRAFT) {
#else
				if (tech != NULL && tech->Is_Foot() && tech->What_Am_I() != RTTI_AIRCRAFT) {
#endif
					/*
					** Destroy any infantryman that gets teleported
					*/
					if (tech->What_Am_I() == RTTI_INFANTRY) {
						InfantryClass * inf = (InfantryClass *)tech;
						inf->Mark(MARK_UP);
						inf->Coord = Cell_Coord(cell);
						inf->Mark(MARK_DOWN);
						int damage = inf->Strength;
						inf->Take_Damage(damage, 0, WARHEAD_FIRE, 0, true);
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
					} else if(tech->What_Am_I() == RTTI_UNIT && *(UnitClass *)tech == UNIT_DEMOTRUCK) {
						tech->Assign_Target(tech->As_Target());
#endif
					} else {
						/*
						**	Warp the unit to the new location.
						*/
						DriveClass * drive = (DriveClass *)tech;
						drive->MoebiusCell = Coord_Cell(drive->Coord);
						oldcell = drive->MoebiusCell;
						drive->Teleport_To(cell);
						drive->IsMoebius = true;
                        if (Rule.EnableSmarterChrono){
                            drive->Unselect_All_Players_Except_Owner();
                            Minimal_Detach_This_From_All(drive->As_Target(), true);
                        }
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
	if(tech->What_Am_I() == RTTI_UNIT && *(UnitClass *)tech == UNIT_CHRONOTANK) {
		drive->IsMoebius = false;
	}
	// Chthon CFE Note: Shorter duration on OpenRA-style supers
	if(Rule.EnableQuickSupers){
        drive->MoebiusCountDown = 20 * TICKS_PER_SECOND;
    }
	else {
        drive->MoebiusCountDown = Rule.ChronoDuration * TICKS_PER_MINUTE;
    }
	if (tech->What_Am_I() == RTTI_UNIT && *(UnitClass *)tech == UNIT_CHRONOTANK) {
		drive->MoebiusCountDown = ChronoTankDuration * TICKS_PER_MINUTE;
	}
#else
						drive->MoebiusCountDown = Rule.ChronoDuration * TICKS_PER_MINUTE;
#endif

                        // Chthon CFE Note: OpenRA-style supers hit up to 4 adjacent units
                        // only do this if NOT a chronotank
                        if(Rule.EnableWideSupers && 
                                tech &&
                                tech->IsActive &&
                                (   (tech->What_Am_I() != RTTI_UNIT) ||
                                    (*(UnitClass *)tech != UNIT_CHRONOTANK)
                                )
                        ){
                            int extraunits = 0;
                            // first scan the cardinal directions
                            for (FacingType dir : FacingCardinals){ //FACING_N, FACING_E, FACING_S, FACING_W
                                if (extraunits >= 4){
                                    break;
                                }
                                CELL newfromcell = Adjacent_Cell(oldcell, dir);
                                if (!Map.In_Radar(newfromcell)){
                                    continue;
                                }
                                CELL newtocell = Adjacent_Cell(cell, dir);
                                if (!Map.In_Radar(newtocell)){
                                    continue;
                                }
                                CellClass* cellptr = &Map[newfromcell];
                                TechnoClass* someunit = (TechnoClass*)cellptr->Cell_Occupier();
                                while (someunit != NULL) {
                                    if (extraunits >= 4){
                                        break;
                                    }
                                    if (   someunit &&
                                            someunit->IsActive &&
                                            Is_Ally(someunit) &&
                                            (
                                                (   (someunit->What_Am_I() == RTTI_UNIT) &&
                                                    (*(UnitClass*)someunit != UNIT_CHRONOTANK) && 
                                                    (*(UnitClass*)someunit != UNIT_DEMOTRUCK)
                                                ) ||
                                                (   (someunit->What_Am_I() == RTTI_VESSEL) &&
                                                    (*(VesselClass*)someunit != VESSEL_TRANSPORT) &&
                                                    (*(VesselClass*)someunit != VESSEL_CARRIER) 
                                                )
                                            ) &&
                                            (someunit->Can_Enter_Cell(newtocell, FACING_NONE) == MOVE_OK)
                                    ){
                                        ((DriveClass *)someunit)->MoebiusCell = newfromcell;
                                        ((DriveClass *)someunit)->Teleport_To(newtocell);
                                        ((DriveClass *)someunit)->IsMoebius = true;
                                        if(Rule.EnableQuickSupers){
                                            ((DriveClass *)someunit)->MoebiusCountDown = 20 * TICKS_PER_SECOND;
                                        }
                                        else {
                                            ((DriveClass *)someunit)->MoebiusCountDown = Rule.ChronoDuration * TICKS_PER_MINUTE;;
                                        }
                                        if (Rule.EnableSmarterChrono){
                                            ((DriveClass *)someunit)->Unselect_All_Players_Except_Owner();
                                            Minimal_Detach_This_From_All(((DriveClass *)someunit)->As_Target(), true);
                                        }
                                        extraunits++;
                                    }
                                    someunit =(TechnoClass*)(ObjectClass*)someunit->Next;
                                }
                            }
                            // now scan the diagonals if we don't have 4 extra units yet
                            if (extraunits < 4){
                                FacingType  FacingDiagonals[4]{ FACING_NE, FACING_SE, FACING_SW, FACING_NW };
                                // randomize the search start so it's not biased to NE
                                const int shufflecount = Random_Pick(0,3);
                                for (int i=0; i<shufflecount; i++){
                                    FacingType tempface = FacingDiagonals[0];
                                    FacingDiagonals[0] = FacingDiagonals[1];
                                    FacingDiagonals[1] = FacingDiagonals[2];
                                    FacingDiagonals[2] = FacingDiagonals[3];
                                    FacingDiagonals[3] = tempface;
                                }
                                for (FacingType dir : FacingDiagonals){
                                    if (extraunits >= 4){
                                        break;
                                    }
                                    CELL newfromcell = Adjacent_Cell(oldcell, dir);
                                    if (!Map.In_Radar(newfromcell)){
                                        continue;
                                    }
                                    CELL newtocell = Adjacent_Cell(cell, dir);
                                    if (!Map.In_Radar(newtocell)){
                                        continue;
                                    }
                                    CellClass* cellptr = &Map[newfromcell];
                                    TechnoClass* someunit = (TechnoClass*)cellptr->Cell_Occupier();
                                    while (someunit != NULL) {
                                        if (extraunits >= 4){
                                            break;
                                        }
                                        if (   someunit &&
                                                someunit->IsActive &&
                                                Is_Ally(someunit) &&
                                                (
                                                    (   (someunit->What_Am_I() == RTTI_UNIT) &&
                                                        (*(UnitClass*)someunit != UNIT_CHRONOTANK) && 
                                                        (*(UnitClass*)someunit != UNIT_DEMOTRUCK)
                                                    ) ||
                                                    (   (someunit->What_Am_I() == RTTI_VESSEL) &&
                                                        (*(VesselClass*)someunit != VESSEL_TRANSPORT) &&
                                                        (*(VesselClass*)someunit != VESSEL_CARRIER) 
                                                    )
                                                ) &&
                                                (someunit->Can_Enter_Cell(newtocell, FACING_NONE) == MOVE_OK)
                                        ){
                                            ((DriveClass *)someunit)->MoebiusCell = newfromcell;
                                            ((DriveClass *)someunit)->Teleport_To(newtocell);
                                            ((DriveClass *)someunit)->IsMoebius = true;
                                            if(Rule.EnableQuickSupers){
                                                ((DriveClass *)someunit)->MoebiusCountDown = 20 * TICKS_PER_SECOND;
                                            }
                                            else {
                                                ((DriveClass *)someunit)->MoebiusCountDown = Rule.ChronoDuration * TICKS_PER_MINUTE;;
                                            }
                                            if (Rule.EnableSmarterChrono){
                                                ((DriveClass *)someunit)->Unselect_All_Players_Except_Owner();
                                                Minimal_Detach_This_From_All(((DriveClass *)someunit)->As_Target(), true);
                                            }
                                            extraunits++;
                                        }
                                        someunit =(TechnoClass*)(ObjectClass*)someunit->Next;
                                    }
                                }
                            }
                        } //end of OpenRA-style supers
    
                        
						Scen.Do_BW_Fade();
						Sound_Effect(VOC_CHRONO, drive->Coord);
                        if (Rule.EnableSmarterChrono){
                            Sound_Effect(VOC_CHRONO, Cell_Coord(oldcell)); // play sound at both ends
                        }

						/*
						**	Set active animation on Chronospheres.
						*/
                        // Chthon CFE Note: Changed so chronosphere doesn't animate if a chronotank shifted itself
						if(!Rule.EnableSmarterChrono || (tech && tech->IsActive && (tech->What_Am_I() != RTTI_UNIT || *(UnitClass *)tech != UNIT_CHRONOTANK))) {
                            for (int index = 0; index < Buildings.Count(); ++index) {
                                BuildingClass* building = Buildings.Ptr(index);
                                if (building != nullptr && building->IsActive && building->Owner() == Class->House && *building == STRUCT_CHRONOSPHERE) {
                                    building->Begin_Mode(BSTATE_ACTIVE);
                                }
                            }
                        }
					}
				}
				UnitToTeleport = TARGET_NONE;
				if (this == PlayerPtr) {
					Map.IsTargettingMode = SPC_NONE;
				}
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
	if(tech && tech->IsActive && (tech->What_Am_I() != RTTI_UNIT || *(UnitClass *)tech != UNIT_CHRONOTANK)) {
#endif
				SuperWeapon[SPC_CHRONOSPHERE].Discharged(this == PlayerPtr);
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
	}
#endif
				IsRecalcNeeded = true;
				fired = true;
				what = "CHRONO2";

                // Chthon CFE Note: Consolidate all the chrono disaster odds stuff here
                bool dovortex = false;
                bool dotimequake = false;
                // multiply by 100k instead of 100 to get more decimal places
                // later we will random pick from 100k
                int vortexbasechance = Rule.VortexChance * 100000;
                int quakebasechance = Rule.QuakeChance * 100000;
                // only 1000 for this one since it's not a fraction to begin with
                int disasterbasechance = Rule.SharedChronoDisasterOdds * 1000;
                // scale down odds if recharges are shorter due to OpenRA-style supers
                if (Rule.EnableQuickSupers){
                    vortexbasechance = (vortexbasechance * 2) / (1 * Rule.ChronoTime);
                    quakebasechance = (quakebasechance * 2 ) / (1 * Rule.ChronoTime);
                    disasterbasechance = (disasterbasechance * 2) / (1 * Rule.ChronoTime);
                }
//                 // scale odds for cumulative timeline damage
                if (Rule.EnableCumulativeTimelineDamage){
                    Map.timelinedamage++;
                    disasterbasechance = (disasterbasechance * (Map.timelinedamage +  Map.permanenttimelinedamage) ) / 10;
                    vortexbasechance = (vortexbasechance * (Map.timelinedamage +  Map.permanenttimelinedamage) ) / 10;  
                    quakebasechance = (quakebasechance * (Map.timelinedamage +  Map.permanenttimelinedamage) ) / 10;  
                }
                if (tech && tech->IsActive && ((tech->What_Am_I() != RTTI_UNIT) || (*(UnitClass *)tech != UNIT_CHRONOTANK))){
                    // shared odds
                    if (Rule.EnableTimeQuakeFix && Rule.EnableSharedChronoDisasterOdds){
                        bool dodisaster = false;
                        if (CFE_Patch_FullRange_Random_Pick(0,99999) < disasterbasechance){
                            dodisaster = true;
                        }
                        // pick a disaster
                        if (dodisaster){
                            if (Random_Pick(1, (100 * Rule.VortexChance) + (100 * Rule.QuakeChance)) <= (100 * Rule.VortexChance)){
                                dovortex = true;
                            }
                            else {
                                dotimequake = true;
                            }
                        }
                    }
                    // not shared odds
                    else{
                        if (CFE_Patch_FullRange_Random_Pick(0,99999) < vortexbasechance){
                            dovortex = true;
                        }
                        if (Rule.EnableTimeQuakeFix && CFE_Patch_FullRange_Random_Pick(0,99999) < quakebasechance){
                            dotimequake = true;
                        }
                    }
                }
                
				/*
				** Now set a percentage chance that a time quake will occur.
				*/
                // Chthon CFE Note: This code got broken when PendingTimeQuake got added for Aftermath
                // since TimeQuake is always set equal to PendingTimeQuake before use
                // and the only place PendingTimeQuake gets set is i nthe code for MAD tanks
				//if (!TimeQuake) {
				//	TimeQuake = Percent_Chance(Rule.QuakeChance * 100);
				//}
				// Don't do a timequake if disaster odds are shared and there's already a visible vortex.
				if (dotimequake){
                    if  (!(ChronalVortex.Is_Active_And_Not_Hidden() && Rule.EnableSharedChronoDisasterOdds)){
                        PendingGlobalTimeQuake = true;
                        if (Rule.EnableCumulativeTimelineDamage){
                            Map.timelinedamage = 0;
                            Map.permanenttimelinedamage++;
                        }
                    }
                }

				/*
				** Now set a percentage chance that a chronal vortex will appear. It
				**	might appear where the object teleported to or it might appear
				**	where it teleported from -- random chance.
				*/
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
// Don't allow a vortex if the teleportation was due to a chrono tank.
// Chthon CFE note: added bracket to fix very confusing/misleading code
	if(tech && tech->IsActive && (tech->What_Am_I() != RTTI_UNIT || *(UnitClass *)tech != UNIT_CHRONOTANK)){
#endif

				//if (!ChronalVortex.Is_Active() && Percent_Chance(Rule.VortexChance * 100)) {
				if (dovortex){
                    if (!ChronalVortex.Is_Active()){
                        int x = Random_Pick(0, Map.MapCellWidth-1);
                        int y = Random_Pick(0, Map.MapCellHeight-1);
                        ChronalVortex.Appear(Cell_Coord(XY_Cell(Map.MapCellX + x, Map.MapCellY + y)));

    //					if (Percent_Chance(50)) {
    //						ChronalVortex.Appear(Cell_Coord(oldcell));
    //					} else {
    //						ChronalVortex.Appear(Cell_Coord(cell));
    //					}
                        if (Rule.EnableCumulativeTimelineDamage){
                            Map.timelinedamage = 0;
                            Map.permanenttimelinedamage++;
                        }
                    }
                    // wake up a hidden vortex if any of our mod stuff that scales odds is active
                    else if (ChronalVortex.Is_Hidden() && (Rule.SharedChronoDisasterOdds || Rule.EnableQuickSupers || Rule.EnableCumulativeTimelineDamage)){
                        ChronalVortex.Show();
                        if (Rule.EnableCumulativeTimelineDamage){
                            Map.timelinedamage = 0;
                            Map.permanenttimelinedamage++;
                        }
                    }
				}
#ifdef FIXIT_CSII	// Chthon CFE note: added bracket to fix very confusing/misleading code	
    }
#endif
				break;
			}
	}

	/*
	** Maybe trigger an achivement. ST - 12/2/2019 11:25AM
	*/
	if (IsHuman && fired && what) {
		On_Achievement_Event(this, "SUPERWEAPON_FIRED", what);
	}

	// Chthon CFE Note: set PlayerPtr back as it was
	Logic_Switch_Player_Context(old_player_ptr);
	
	return(true);
}


/***********************************************************************************************
 * HouseClass::Place_Object -- Places the object (building) at location specified.             *
 *                                                                                             *
 *    This routine is called when a building has been produced and now must be placed on       *
 *    the map. When the player clicks on the map, this routine is ultimately called when the   *
 *    event passes through the event queue system.                                             *
 *                                                                                             *
 * INPUT:   type  -- The object type to place. The actual object is lifted from the sidebar.   *
 *                                                                                             *
 *                                                                                             *
 *          cell  -- The location to place the object on the map.                              *
 *                                                                                             *
 * OUTPUT:  Was the placement successful?                                                      *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/18/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
extern void On_Ping(const HouseClass* player_ptr, COORDINATE coord);

bool HouseClass::Place_Object(RTTIType type, CELL cell)
{
	assert(Houses.ID(this) == ID);

	TechnoClass * tech = 0;
	FactoryClass * factory = Fetch_Factory(type);

	/*
	**	Only if there is a factory active for this type, can it be "placed".
	**	In the case of a missing factory, then this request is completely bogus --
	**	ignore it. This might occur if, between two events to exit the same
	**	object, the mouse was clicked on the sidebar to start building again.
	**	The second placement event should NOT try to place the object that is
	**	just starting construction.
	*/
	if (factory && factory->Has_Completed()) {
		tech = factory->Get_Object();

		if (cell == -1) {
			TechnoClass * pending = factory->Get_Object();
			if (pending != NULL) {

#ifdef FIXIT_HELI_LANDING
				/*
				**	Try to find a place for the object to appear from. For helicopters, it has the
				**	option of finding a nearby helipad if no helipads are free.
				*/
				TechnoClass * builder = pending->Who_Can_Build_Me(false, false);
				if (builder == NULL && pending->What_Am_I() == RTTI_AIRCRAFT && !((AircraftClass *)pending)->Class->IsFixedWing) {
					builder = pending->Who_Can_Build_Me(true, false);

				}
#else
				bool intheory = false;
				if (pending->What_Am_I() == RTTI_AIRCRAFT) {

					/*
					** BG hack - helicopters don't need a specific building to
					** emerge from, in fact, they'll land next to a building if
					** need be.
					*/
					if( !((AircraftClass *)pending)->Class->IsFixedWing) {
						intheory = true;
					}
				}
				TechnoClass * builder = pending->Who_Can_Build_Me(intheory, false);
#endif
				TechnoTypeClass const *object_type = pending->Techno_Type_Class();
				if (builder != NULL && builder->Exit_Object(pending)) {

					/*
					**	Since the object has left the factory under its own power, delete
					**	the production manager tied to this slot in the sidebar. Its job
					**	has been completed.
					*/
					factory->Set_Is_Blocked(false);
					factory->Completed();
					Abandon_Production(type);

					/*
					** Could be tied to an achievement. ST - 11/11/2019 11:56AM
					*/
					if (IsHuman) {
						if (object_type) {
							On_Achievement_Event(this, "UNIT_CONSTRUCTED", object_type->IniName);
						}
						if (pending->IsActive) {
							On_Ping(this, pending->Center_Coord());
						}
					}

					switch (pending->What_Am_I()) {
						case RTTI_UNIT:
							JustBuiltUnit = ((UnitClass*)pending)->Class->Type;
							IsBuiltSomething = true;
							break;

						case RTTI_VESSEL:
							JustBuiltVessel = ((VesselClass*)pending)->Class->Type;
							IsBuiltSomething = true;
							break;

						case RTTI_INFANTRY:
							JustBuiltInfantry = ((InfantryClass*)pending)->Class->Type;
							IsBuiltSomething = true;
							break;

						case RTTI_BUILDING:
							JustBuiltStructure = ((BuildingClass*)pending)->Class->Type;
							IsBuiltSomething = true;
							break;

						case RTTI_AIRCRAFT:
							JustBuiltAircraft = ((AircraftClass*)pending)->Class->Type;
							IsBuiltSomething = true;
							break;
					}
				} else {
					/*
					**	The object could not leave under it's own power. Just wait
					**	until the player tries to place the object again.
					*/
					
					/*
					** Flag that it's blocked so we can re-try the exit later.
					** This would have been a bad idea under the old peer-peer code since it would have pumped events into
					** the queue too often. ST - 2/25/2020 11:56AM
					*/
					factory->Set_Is_Blocked(true);
					return(false);
				}
			}

		} else {
			if (tech) {
				TechnoClass * builder = tech->Who_Can_Build_Me(false, false);
				if (builder) {

					builder->Transmit_Message(RADIO_HELLO, tech);
					if (tech->Unlimbo(Cell_Coord(cell))) {
						factory->Completed();
						Abandon_Production(type);

                        // Chthon CFE Note: OK to use PlayerPtr b/c only ever called in context of DLLExportClass::Place(), which temporarily sets PlayerPtr to local house
						if (PlayerPtr == this) {
							Sound_Effect(VOC_PLACE_BUILDING_DOWN);
							Map.Set_Cursor_Shape(0);
							Map.PendingObjectPtr = 0;
							Map.PendingObject = 0;
							Map.PendingHouse = HOUSE_NONE;
						}
						return(true);
					} else {
                        // Chthon CFE Note: OK to use PlayerPtr b/c only ever called in context of DLLExportClass::Place(), which temporarily sets PlayerPtr to local house
						if (this == PlayerPtr) {
							Speak(VOX_DEPLOY);
						}
					}
					builder->Transmit_Message(RADIO_OVER_OUT);
				}
				return(false);

			} else {

				// Play a bad sound here?
				return(false);
			}
		}
	}

	return(true);
}


/***********************************************************************************************
 * HouseClass::Manual_Place -- Inform display system of building placement mode.               *
 *                                                                                             *
 *    This routine will inform the display system that building placement mode has begun.      *
 *    The cursor will be created that matches the layout of the building shape.                *
 *                                                                                             *
 * INPUT:   builder  -- The factory that is building this object.                              *
 *                                                                                             *
 *          object   -- The building that is going to be placed down on the map.               *
 *                                                                                             *
 * OUTPUT:  Was the building placement mode successfully initiated?                            *
 *                                                                                             *
 * WARNINGS:   This merely adjusts the cursor shape. Nothing that affects networked games      *
 *             is affected.                                                                    *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/04/1995 JLB : Created.                                                                 *
 *   05/30/1995 JLB : Uses the Bib_And_Offset() function to determine bib size.                *
 *=============================================================================================*/
bool HouseClass::Manual_Place(BuildingClass * builder,  BuildingClass * object)
{
	assert(Houses.ID(this) == ID);

	if (this == PlayerPtr && !Map.PendingObject && builder && object) {
		/*
		**	Ensures that object selection doesn't remain when
		**	building placement takes place.
		*/
		Unselect_All();

		Map.Repair_Mode_Control(0);
		Map.Sell_Mode_Control(0);

		Map.PendingObject = object->Class;
		Map.PendingObjectPtr = object;
		Map.PendingHouse = Class->House;

		Map.Set_Cursor_Shape(object->Occupy_List(true));
		Map.Set_Cursor_Pos(Coord_Cell(builder->Coord));
		builder->Mark(MARK_CHANGE);
		return(true);
	}
	return(false);
}


/***************************************************************************
 * HouseClass::Clobber_All -- removes all objects for this house				*
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      This routine removes the house itself, so the multiplayer code		*
 *		  must not rely on there being "empty" houses lying around.				*
 *                                                                         *
 * HISTORY:                                                                *
 *   05/16/1995 BRR : Created.                                             *
 *   06/09/1995 JLB : Handles aircraft.                                    *
 *=========================================================================*/
void HouseClass::Clobber_All(void)
{
	assert(Houses.ID(this) == ID);

	int i;

	for (i = 0; i < ::Aircraft.Count(); i++) {
		if (::Aircraft.Ptr(i)->House == this) {
			delete ::Aircraft.Ptr(i);
			i--;
		}
	}
	for (i = 0; i < ::Units.Count(); i++) {
		if (::Units.Ptr(i)->House == this) {
			delete ::Units.Ptr(i);
			i--;
		}
	}
	for (i = 0; i < ::Vessels.Count(); i++) {
		if (::Vessels.Ptr(i)->House == this) {
			delete ::Vessels.Ptr(i);
			i--;
		}
	}
	for (i = 0; i < Infantry.Count(); i++) {
		if (Infantry.Ptr(i)->House == this) {
			delete Infantry.Ptr(i);
			i--;
		}
	}
	for (i = 0; i < Buildings.Count(); i++) {
		if (Buildings.Ptr(i)->House == this) {
			delete Buildings.Ptr(i);
			i--;
		}
	}
	for (i = 0; i < TeamTypes.Count(); i++) {
		if (TeamTypes.Ptr(i)->House == Class->House) {
			delete TeamTypes.Ptr(i);
			i--;
		}
	}
	for (i = 0; i < Triggers.Count(); i++) {
		if (Triggers.Ptr(i)->Class->House == Class->House) {
			delete Triggers.Ptr(i);
			i--;
		}
	}
	for (i = 0; i < TriggerTypes.Count(); i++) {
		if (TriggerTypes.Ptr(i)->House == Class->House) {
			delete TriggerTypes.Ptr(i);
			i--;
		}
	}

	delete this;
}


/***********************************************************************************************
 * HouseClass::Detach -- Removes specified object from house tracking systems.                 *
 *                                                                                             *
 *    This routine is called when an object is to be removed from the game system. If the      *
 *    specified object is part of the house tracking system, then it will be removed.          *
 *                                                                                             *
 * INPUT:   target   -- The target value of the object that is to be removed from the game.    *
 *                                                                                             *
 *          all      -- Is the target going away for good as opposed to just cloaking/hiding?  *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/18/1995 JLB : commented                                                                *
 *=============================================================================================*/
void HouseClass::Detach(TARGET target, bool )
{
	assert(Houses.ID(this) == ID);

	if (ToCapture == target) {
		ToCapture = TARGET_NONE;
	}

	if (Is_Target_Trigger(target)) {
		HouseTriggers[ID].Delete(As_Trigger(target));
	}
}


/***********************************************************************************************
 * HouseClass::Does_Enemy_Building_Exist -- Checks for enemy building of specified type.       *
 *                                                                                             *
 *    This routine will examine the enemy houses and if there is a building owned by one       *
 *    of those house, true will be returned.                                                   *
 *                                                                                             *
 * INPUT:   btype -- The building type to check for.                                           *
 *                                                                                             *
 * OUTPUT:  Does a building of the specified type exist for one of the enemy houses?           *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/23/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::Does_Enemy_Building_Exist(StructType btype) const
{
	assert(Houses.ID(this) == ID);

	int bflag = 1L << btype;
	for (HousesType index = HOUSE_FIRST; index < HOUSE_COUNT; index++) {
		HouseClass * house = HouseClass::As_Pointer(index);

		if (house && !Is_Ally(house) && (house->ActiveBScan & bflag) != 0) {
			return(true);
		}
	}
	return(false);
}


/***********************************************************************************************
 * HouseClass::Suggest_New_Object -- Determine what would the next buildable object be.        *
 *                                                                                             *
 *    This routine will examine the house status and return with a techno type pointer to      *
 *    the object type that it thinks should be created. The type is restricted to match the    *
 *    type specified. Typical use of this routine is by computer controlled factories.         *
 *                                                                                             *
 * INPUT:   objecttype  -- The type of object to restrict the scan for.                        *
 *                                                                                             *
 *          kennel      -- Is this from a kennel? There are special hacks to ensure that only  *
 *                         dogs can be produced from a kennel.                                 *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to a techno type for the object type that should be         *
 *          created. If no object should be created, then NULL is returned.                    *
 *                                                                                             *
 * WARNINGS:   This is a time consuming routine. Only call when necessary.                     *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/23/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
TechnoTypeClass const * HouseClass::Suggest_New_Object(RTTIType objecttype, bool kennel) const
{
	assert(Houses.ID(this) == ID);

	TechnoTypeClass const * techno = NULL;

	switch (objecttype) {
		case RTTI_AIRCRAFT:
		case RTTI_AIRCRAFTTYPE:
			if (BuildAircraft != AIRCRAFT_NONE) {
				return(&AircraftTypeClass::As_Reference(BuildAircraft));
			}
			return(NULL);

		case RTTI_VESSEL:
		case RTTI_VESSELTYPE:
			if (BuildVessel != VESSEL_NONE) {
				return(&VesselTypeClass::As_Reference(BuildVessel));
			}
			return(NULL);

		/*
		**	Unit construction is based on the rule that up to twice the number required
		**	to fill all teams will be created.
		*/
		case RTTI_UNIT:
		case RTTI_UNITTYPE:
			if (BuildUnit != UNIT_NONE) {
				return(&UnitTypeClass::As_Reference(BuildUnit));
			}
			return(NULL);

		/*
		**	Infantry construction is based on the rule that up to twice the number required
		**	to fill all teams will be created.
		*/
		case RTTI_INFANTRY:
		case RTTI_INFANTRYTYPE:
			if (BuildInfantry != INFANTRY_NONE) {
				if (kennel && BuildInfantry != INFANTRY_DOG) return(NULL);
				if (!kennel && BuildInfantry == INFANTRY_DOG) return(NULL);
				return(&InfantryTypeClass::As_Reference(BuildInfantry));
			}
			return(NULL);

		/*
		**	Building construction is based upon the preconstruction list.
		*/
		case RTTI_BUILDING:
		case RTTI_BUILDINGTYPE:
			if (BuildStructure != STRUCT_NONE) {
				return(&BuildingTypeClass::As_Reference(BuildStructure));
			}
			return(NULL);
	}
	return(techno);
}


/***********************************************************************************************
 * HouseClass::Flag_Remove -- Removes the flag from the specified target.                      *
 *                                                                                             *
 *    This routine will remove the flag attached to the specified target object or cell.       *
 *    Call this routine before placing the object down. This is called inherently by the       *
 *    the Flag_Attach() functions.                                                             *
 *                                                                                             *
 * INPUT:   target   -- The target that the flag was attached to but will be removed from.     *
 *                                                                                             *
 *          set_home -- if true, clears the flag's waypoint designation                        *
 *                                                                                             *
 * OUTPUT:  Was the flag successfully removed from the specified target?                       *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/23/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::Flag_Remove(TARGET target, bool set_home)
{
	assert(Houses.ID(this) == ID);

	bool rc = false;

	if (Target_Legal(target)) {

		/*
		**	Remove the flag from a unit
		*/
		UnitClass * object = As_Unit(target);
		if (object) {
			rc = object->Flag_Remove();
			if (rc && FlagLocation == target) {
				FlagLocation = TARGET_NONE;
			}

		} else {

			/*
			**	Remove the flag from a cell
			*/
			CELL cell = As_Cell(target);
			if (Map.In_Radar(cell)) {
				rc = Map[cell].Flag_Remove();
				if (rc && FlagLocation == target) {
					FlagLocation = TARGET_NONE;
				}
			}
		}

		/*
		**	Handle the flag home cell:
		**	If 'set_home' is set, clear the home value & the cell's overlay
		*/
		if (set_home) {
			if (FlagHome != 0) {
				Map[FlagHome].Overlay = OVERLAY_NONE;
				Map.Flag_Cell(FlagHome);
				FlagHome = 0;
			}
		}
	}
	return(rc);
}


/***********************************************************************************************
 * HouseClass::Flag_Attach -- Attach flag to specified cell (or thereabouts).                  *
 *                                                                                             *
 *    This routine will attach the house flag to the location specified. If the location       *
 *    cannot contain the flag, then a suitable nearby location will be selected.               *
 *                                                                                             *
 * INPUT:   cell  -- The desired cell location to place the flag.                              *
 *                                                                                             *
 *          set_home -- if true, resets the flag's waypoint designation                        *
 *                                                                                             *
 * OUTPUT:  Was the flag successfully placed?                                                  *
 *                                                                                             *
 * WARNINGS:   The cell picked for the flag might very likely not be the cell requested.       *
 *             Check the FlagLocation value to determine the final cell resting spot.          *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/23/1995 JLB : Created.                                                                 *
 *   10/08/1996 JLB : Uses map nearby cell scanning handler.                                   *
 *=============================================================================================*/
bool HouseClass::Flag_Attach(CELL cell, bool set_home)
{
	assert(Houses.ID(this) == ID);

	bool rc;
	bool clockwise;

	/*
	**	Randomly decide if we're going to search cells clockwise or counter-
	**	clockwise
	*/
	clockwise = Percent_Chance(50);

	/*
	**	Only continue if this cell is a legal placement cell.
	*/
	if (Map.In_Radar(cell)) {

		/*
		**	If the flag already exists, then it must be removed from the object
		**	it is attached to.
		*/
		Flag_Remove(FlagLocation, set_home);

		/*
		**	Attach the flag to the cell specified. If it can't be placed, then pick
		**	a nearby cell where it can be placed.
		*/
		CELL newcell = cell;
		rc = Map[newcell].Flag_Place(Class->House);
		if (!rc) {
			newcell = Map.Nearby_Location(cell, SPEED_TRACK, -1, MZONE_NORMAL, true);
			if (newcell != 0) {
				rc = Map[newcell].Flag_Place(Class->House);
			}

#ifdef OBSOLETE
			/*
			**	Loop for increasing distance from the desired cell.
			**	For each distance, randomly pick a starting direction.  Between
			**	this and the clockwise/counterclockwise random value, the flag
			**	should appear to be placed fairly randomly.
			*/
			for (int dist = 1; dist < 32; dist++) {
				FacingType fcounter;
				FacingType rot;

				/*
				**	Clockwise search.
				*/
				if (clockwise) {
					rot = Random_Pick(FACING_N, FACING_NW);
					for (fcounter = FACING_N; fcounter <= FACING_NW; fcounter++) {
						newcell = Coord_Cell(Coord_Move(Cell_Coord(cell), Facing_Dir(rot), dist*256));
						if (Map.In_Radar(newcell) && Map[newcell].Flag_Place(Class->House)) {
							dist = 32;
							rc = true;
							break;
						}
						rot++;
						if (rot > FACING_NW) rot = FACING_N;
					}
				} else {

					/*
					**	Counter-clockwise search
					*/
					rot = Random_Pick(FACING_N, FACING_NW);
					for (fcounter = FACING_NW; fcounter >= FACING_N; fcounter--) {
						newcell = Coord_Cell(Coord_Move(Cell_Coord(cell), Facing_Dir(rot), dist*256));
						if (Map.In_Radar(newcell) && Map[newcell].Flag_Place(Class->House)) {
							dist = 32;
							rc = true;
							break;
						}
						rot--;
						if (rot < FACING_N)
							rot = FACING_NW;
					}
				}
			}
#endif
		}

		/*
		**	If we've found a spot for the flag, place the flag at the new cell.
		**	if 'set_home' is set, OR this house has no current flag home cell,
		**	mark that cell as this house's flag home cell. Otherwise fall back
		**	on returning the flag to its home.
		*/
		if (rc) {
			FlagLocation = As_Target(newcell);

			if (set_home || FlagHome == 0) {
				Map[newcell].Overlay = OVERLAY_FLAG_SPOT;
				Map[newcell].OverlayData = 0;
				Map[newcell].Recalc_Attributes();
				FlagHome = newcell;
			}
		}
		else if (FlagHome != 0) {
			rc = Map[FlagHome].Flag_Place(Class->House);
		}

		return(rc);
	}
	return(false);
}


/***********************************************************************************************
 * HouseClass::Flag_Attach -- Attaches the house flag the specified unit.                      *
 *                                                                                             *
 *    This routine will attach the house flag to the specified unit. This routine is called    *
 *    when a unit drives over a cell containing a flag.                                        *
 *                                                                                             *
 * INPUT:   object   -- Pointer to the object that the house flag is to be attached to.        *
 *                                                                                             *
 *          set_home -- if true, clears the flag's waypoint designation                        *
 *                                                                                             *
 * OUTPUT:  Was the flag attached successfully?                                                *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/23/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::Flag_Attach(UnitClass * object, bool set_home)
{
	assert(Houses.ID(this) == ID);

	if (object && !object->IsInLimbo) {
		Flag_Remove(FlagLocation, set_home);

		/*
		**	Attach the flag to the object.
		*/
		object->Flag_Attach(Class->House);
		FlagLocation = object->As_Target();
		return(true);
	}
	return(false);
}

extern void On_Defeated_Message(const char* message, float timeout_seconds);

/***************************************************************************
 * HouseClass::MPlayer_Defeated -- multiplayer; house is defeated          *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/25/1995 BRR : Created.                                             *
 *=========================================================================*/
void HouseClass::MPlayer_Defeated(void)
{
	assert(Houses.ID(this) == ID);

	char txt[80];
	int i,j;
	unsigned char id;
	HouseClass * hptr;
	HouseClass * hptr2;
	int num_alive;
	int num_humans;
	int all_allies;

	/*
	**	Set the defeat flag for this house
	*/
	IsDefeated = true;

	/*
	**	If this is a computer controlled house, then all computer controlled
	**	houses become paranoid.
	*/
	if (IQ == Rule.MaxIQ && !IsHuman && Rule.IsComputerParanoid) {
		Computer_Paranoid();
	}

	/*
	**	Remove this house's flag & flag home cell
	*/
	if (Special.IsCaptureTheFlag) {
		if (FlagLocation) {
			Flag_Remove(FlagLocation, true);
		} else {
			if (FlagHome != 0) {
				Flag_Remove(FlagHome, true);
			}
		}
	}

	/*
	**	Remove any one-time superweapons the player might have.
	*/
	for (i = SPC_FIRST; i < SPC_COUNT; i++) {
		SuperWeapon[i].Remove(true);
	}

	/*
	**	If this is me:
	**	- Set MPlayerObiWan, so I can only send messages to all players, and
	**	  not just one (so I can't be obnoxiously omnipotent)
	**	- Reveal the map
	**	- Add my defeat message
	*/
	if (PlayerPtr == this) {
		Session.ObiWan = 1;
		HidPage.Clear();
		Map.Flag_To_Redraw(true);

		/*
		**	Pop up a message showing that I was defeated
		*/
		sprintf(txt, Text_String(TXT_PLAYER_DEFEATED), IniName);
		if (Session.Type == GAME_NORMAL) {
			Session.Messages.Add_Message(NULL, 0, txt, Session.ColorIdx,
				TPF_6PT_GRAD|TPF_USE_GRAD_PAL|TPF_FULLSHADOW, Rule.MessageDelay * TICKS_PER_MINUTE);
		}
		Map.Flag_To_Redraw(false);
		if (Session.Type == GAME_GLYPHX_MULTIPLAYER) {
			int timeout = Rule.MessageDelay * TICKS_PER_MINUTE;
			On_Defeated_Message(txt, timeout * 60.0f / TICKS_PER_MINUTE);
			Sound_Effect(VOC_INCOMING_MESSAGE);
		}

	} else {

		/*
		**	If it wasn't me, find out who was defeated
		*/
		if (IsHuman) {
			sprintf (txt, Text_String(TXT_PLAYER_DEFEATED), IniName);

			//Session.Messages.Add_Message(NULL, 0, txt, RemapColor,
			//	TPF_6PT_GRAD | TPF_USE_GRAD_PAL | TPF_FULLSHADOW, Rule.MessageDelay * TICKS_PER_MINUTE);
			Map.Flag_To_Redraw(false);
			RedrawOptionsMenu = true;

			int timeout = Rule.MessageDelay * TICKS_PER_MINUTE;
			On_Defeated_Message(txt, timeout * 60.0f / TICKS_PER_MINUTE);
			Sound_Effect(VOC_INCOMING_MESSAGE);
		}
	}

	/*
	**	Find out how many players are left alive.
	*/
	num_alive = 0;
	num_humans = 0;
	for (i = 0; i < Session.MaxPlayers; i++) {
		hptr = HouseClass::As_Pointer((HousesType)(HOUSE_MULTI1 + i));
		if (hptr && !hptr->IsDefeated) {
			if (hptr->IsHuman) {
				num_humans++;
			}
			num_alive++;
		}
	}

	/*
	**	If all the houses left alive are allied with each other, then in reality
	**	there's only one player left:
	*/
	all_allies = 1;
	for (i = 0; i < Session.MaxPlayers; i++) {

		/*
		**	Get a pointer to this house
		*/
		hptr = HouseClass::As_Pointer((HousesType)(HOUSE_MULTI1 + i));
		if (!hptr || hptr->IsDefeated)
			continue;

		/*
		**	Loop through all houses; if there's one left alive that this house
		**	isn't allied with, then all_allies will be false
		*/
		for (j = 0; j < Session.MaxPlayers; j++) {
			hptr2 = HouseClass::As_Pointer((HousesType)(HOUSE_MULTI1 + j));
			if (!hptr2) {
				continue;
			}

			if (!hptr2->IsDefeated && !hptr->Is_Ally(hptr2)) {
				all_allies = 0;
				break;
			}
		}
		if (!all_allies) {
			break;
		}
	}

	/*
	**	If all houses left are allies, set 'num_alive' to 1; game over.
	*/
	if (all_allies) {
		num_alive = 1;
	}

	/*
	**	If there's only one human player left or no humans left, the game is over:
	**	- Determine whether this player wins or loses, based on the state of the
	**	  player's IsDefeated flag
	**	- Find all players' indices in the Session.Score array
	**	- Tally up scores for this game
	*/
	if (num_alive == 1 || num_humans == 0) {
		if (PlayerPtr->IsDefeated) {
			PlayerLoses = true;
		} else {
			PlayerWins = true;
		}

		/*
		** Add up the scores
		*/
		Tally_Score();

		/*
		**	Destroy all the IPX connections, since we have to go through the rest
		**	of the Main_Loop() before we detect that the game is over, and we'll
		**	end up waiting for frame sync packets from the other machines.
		*/
		if (Session.Type==GAME_IPX || Session.Type == GAME_INTERNET) {
			i = 0;
			while (Ipx.Num_Connections() && (i++ < 1000) ) {
				id = Ipx.Connection_ID(0);
				Ipx.Delete_Connection(id);
			}
			Session.NumPlayers = 0;
		}

#if(TEN)
		//
		// Tell the TEN server who won
		//
		if (Session.Type == GAME_TEN) {
			Send_TEN_Win_Packet();
		}
#endif	// TEN

#if(MPATH)
		//
		// Tell the MPATH server who won
		//
		if (Session.Type == GAME_MPATH) {
			FILE *fp;

			fp = fopen("winner.txt","wt");
			if (fp) {
				for (i = 0; i < Session.Players.Count(); i++) {
					hptr = HouseClass::As_Pointer(Session.Players[i]->Player.ID);
					if (!hptr->IsDefeated) {
						fprintf(fp,"%s\n",hptr->IniName);
					}
				}
				fclose(fp);
			}
		}
#endif	// MPATH

	}
}


/***************************************************************************
 * HouseClass::Tally_Score -- Fills in the score system for this round     *
 *                                                                         *
 * INPUT:                                                                  *
 *		none.																						*
 *                                                                         *
 * OUTPUT:                                                                 *
 *		none.																						*
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.																						*
 *                                                                         *
 * HISTORY:                                                                *
 *   11/29/1995 BRR : Created.                                             *
 *=========================================================================*/
void HouseClass::Tally_Score(void)
{
	HousesType house;
	HousesType house2;
	HouseClass * hptr;
	int score_index;
	int i,j,k;
	int max_index;
	int max_count;
	int count;

	/*
	** Loop through all houses, tallying up each player's score
	*/
	for (house = HOUSE_FIRST; house < HOUSE_COUNT; house++) {
		hptr = HouseClass::As_Pointer(house);
		/*
		** Skip this house if it's not human.
		*/
		if (!hptr || !hptr->IsHuman) {
			continue;
		}
		/*
		** Now find out where this player is in the score array
		*/
		score_index = -1;
		for (i = 0; i < Session.NumScores; i++) {
			if (!stricmp(hptr->IniName, Session.Score[i].Name)) {
				score_index = i;
				break;
			}
		}

		/*
		**	If the index is still -1, the name wasn't found; add a new entry.
		*/
		if (score_index == -1) {
			/*
			** Just add this player to the end of the array, if there's room
			*/
			if (Session.NumScores < MAX_MULTI_NAMES) {
				score_index = Session.NumScores;
				Session.NumScores++;
			}
			/*
			** If there's not room, we have to remove somebody.
			**	For each player in the scores array, count the # of '-1' entries
			**	from this game backwards; the one with the most is the one that
			**	hasn't played the longest; replace him with this new guy.
			*/
			else {
				max_index = 0;
				max_count = 0;
				for (j = 0; j < Session.NumScores; j++) {
					count = 0;
					for (k = Session.NumScores - 1; k >= 0; k--) {
						if (Session.Score[j].Kills[k]==-1) {
							count++;
						}
						else {
							break;
						}
					}
					if (count > max_count) {
						max_count = count;
						max_index = j;
					}
				}
				score_index = max_index;
			}

			/*
			**	Initialize this new score entry
			*/
			Session.Score[score_index].Wins = 0;
			strcpy (Session.Score[score_index].Name, hptr->IniName);
			for (j = 0; j < MAX_MULTI_GAMES; j++)
				Session.Score[score_index].Kills[j] = -1;
		}

		/*
		**	Init this player's Kills to 0 (-1 means he didn't play this round;
		**	0 means he played but got no kills).
		*/
		Session.Score[score_index].Kills[Session.CurGame] = 0;

		/*
		**	Init this player's color to his last-used color index
		*/
		Session.Score[score_index].Color = hptr->RemapColor;

		/*
		**	If this house was undefeated, it must have been the winner.
		** (If no human houses are undefeated, the computer won.)
		*/
		if (!hptr->IsDefeated) {
			Session.Score[score_index].Wins++;
			Session.Winner = score_index;
		}

		/*
		**	Tally up all kills for this player
		*/
		for (house2 = HOUSE_FIRST; house2 < HOUSE_COUNT; house2++) {
			Session.Score[score_index].Kills[Session.CurGame] += hptr->UnitsKilled[house2];
			Session.Score[score_index].Kills[Session.CurGame] += hptr->BuildingsKilled[house2];
		}
	}
}


/***************************************************************************
 * HouseClass::Blowup_All -- blows up everything                           *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/16/1995 BRR : Created.                                             *
 *   06/09/1995 JLB : Handles aircraft.                                    *
 *   05/07/1996 JLB : Handles ships.                                       *
 *=========================================================================*/
void HouseClass::Blowup_All(void)
{
	assert(Houses.ID(this) == ID);

	int i;
	int damage;
	UnitClass * uptr;
	InfantryClass * iptr;
	BuildingClass * bptr;
	int count;
	WarheadType warhead;

	/*
	**	Find everything owned by this house & blast it with a huge amount of damage
	**	at zero range.  Do units before infantry, so the units' drivers are killed
	**	too.  Using Explosion_Damage is like dropping a big bomb right on the
	**	object; it will also damage anything around it.
	*/
	for (i = 0; i < ::Units.Count(); i++) {
		if (::Units.Ptr(i)->House == this && !::Units.Ptr(i)->IsInLimbo) {
			uptr = ::Units.Ptr(i);

			/*
			**	Some units can't be killed with one shot, so keep damaging them until
			**	they're gone.  The unit will destroy itself, and put an infantry in
			**	its place.  When the unit destroys itself, decrement 'i' since
			**	its pointer will be removed from the active pointer list.
			*/
			count = 0;
			while (::Units.Ptr(i)==uptr && uptr->Strength) {

				// MBL 06.22.2020 RA: Not all aircraft die in this case; See https://jaas.ea.com/browse/TDRA-6840
				// Likely due to damage biasing based on RA factions and/or difficulty settings
				// Applying this to units (vehicles), ships, buildings, and infantry, too
				//
				// damage = uptr->Strength; // Original
				damage = 0x7fff; // Copied from TD

				uptr->Take_Damage(damage, 0, WARHEAD_HE, NULL, true);
				count++;
				if (count > 5 && uptr->IsActive) {
					delete uptr;
					break;
				}
			}
			i--;
		}
	}

	/*
	**	Destroy all aircraft owned by this house.
	*/
	for (i = 0; i < ::Aircraft.Count(); i++) {
		if (::Aircraft.Ptr(i)->House == this && !::Aircraft.Ptr(i)->IsInLimbo) {
			AircraftClass * aptr = ::Aircraft.Ptr(i);

			// MBL 06.22.2020 RA: Not all aircraft die in this case; See https://jaas.ea.com/browse/TDRA-6840
			// Likely due to damage biasing based on RA factions and/or difficulty settings
			// Applying this to units (vehicles), ships, buildings, and infantry, too
			//
			// damage = aptr->Strength; // Original
			damage = 0x7fff; // Copied from TD

			aptr->Take_Damage(damage, 0, WARHEAD_HE, NULL, true);
			if (!aptr->IsActive) {
				i--;
			}
		}
	}

	/*
	**	Destroy all vessels owned by this house.
	*/
	for (i = 0; i < ::Vessels.Count(); i++) {
		if (::Vessels.Ptr(i)->House == this && !::Vessels.Ptr(i)->IsInLimbo) {
			VesselClass * vptr = ::Vessels.Ptr(i);

			// MBL 06.22.2020 RA: Not all aircraft die in this case; See https://jaas.ea.com/browse/TDRA-6840
			// Likely due to damage biasing based on RA factions and/or difficulty settings
			// Applying this to units (vehicles), ships, buildings, and infantry, too
			//
			// damage = vptr->Strength; // Original
			damage = 0x7fff; // Copied from TD 

			vptr->Take_Damage(damage, 0, WARHEAD_HE, NULL, true);
			if (!vptr->IsActive) {
				i--;
			}
		}
	}

	/*
	**	Buildings don't delete themselves when they die; they shake the screen
	**	and begin a countdown, so don't decrement 'i' when it's destroyed.
	*/
	for (i = 0; i < Buildings.Count(); i++) {
		if (Buildings.Ptr(i)->House == this && !Buildings.Ptr(i)->IsInLimbo) {
			bptr = Buildings.Ptr(i);

			count = 0;
			while (Buildings.Ptr(i)==bptr && bptr->Strength) {

				// MBL 06.22.2020 RA: Not all aircraft die in this case; See https://jaas.ea.com/browse/TDRA-6840
				// Likely due to damage biasing based on RA factions and/or difficulty settings
				// Applying this to units (vehicles), ships, buildings, and infantry, too
				//
				// damage = bptr->Strength; // Original
				damage = 0x7fff; // Copied from TD 

				bptr->Take_Damage(damage, 0, WARHEAD_HE, NULL, true);
				count++;
				if (count > 5) {
					delete bptr;
					break;
				}
			}
		}
	}

	/*
	**	Infantry don't delete themselves when they die; they go into a death-
	**	animation sequence, so there's no need to decrement 'i' when they die.
	**	Infantry should die by different types of warheads, so their death
	**	anims aren't all synchronized.
	*/
	for (i = 0; i < Infantry.Count(); i++) {
		if (Infantry.Ptr(i)->House == this && !Infantry.Ptr(i)->IsInLimbo) {
			iptr = Infantry.Ptr(i);

			count = 0;
			while (Infantry.Ptr(i)==iptr && iptr->Strength) {

				// MBL 06.22.2020 RA: Not all aircraft die in this case; See https://jaas.ea.com/browse/TDRA-6840
				// Likely due to damage biasing based on RA factions and/or difficulty settings
				// Applying this to units (vehicles), ships, buildings, and infantry, too
				//
				// damage = iptr->Strength; // Original
				damage = 0x7fff; // Copied from TD 

				warhead = Random_Pick(WARHEAD_SA, WARHEAD_FIRE);
				iptr->Take_Damage(damage, 0, warhead, NULL, true);

				count++;
				if (count > 5) {
					delete iptr;
					break;
				}
			}
		}
	}
}


/***********************************************************************************************
 * HouseClass::Flag_To_Die -- Flags the house to blow up soon.                                 *
 *                                                                                             *
 *    When this routine is called, the house will blow up after a period of time. Typically    *
 *    this is called when the flag is captured or the HQ destroyed.                            *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Was the house flagged to blow up?                                                  *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   06/20/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::Flag_To_Die(void)
{
	assert(Houses.ID(this) == ID);

	if (!IsToWin && !IsToDie && !IsToLose) {
		IsToDie = true;
		BorrowedTime = TICKS_PER_MINUTE * Rule.SavourDelay;
	}
	return(IsToDie);
}


/***********************************************************************************************
 * HouseClass::Flag_To_Win -- Flags the house to win soon.                                     *
 *                                                                                             *
 *    When this routine is called, the house will be declared the winner after a period of     *
 *    time.                                                                                    *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Was the house flagged to win?                                                      *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   06/20/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::Flag_To_Win(void)
{
	assert(Houses.ID(this) == ID);

	if (!IsToWin && !IsToDie && !IsToLose) {
		IsToWin = true;
		BorrowedTime = TICKS_PER_MINUTE * Rule.SavourDelay;
	}
	return(IsToWin);
}


/***********************************************************************************************
 * HouseClass::Flag_To_Lose -- Flags the house to die soon.                                    *
 *                                                                                             *
 *    When this routine is called, it will spell the doom of this house. In a short while      *
 *    all of the object owned by this house will explode. Typical use of this routine is when  *
 *    the flag has been captured or the command vehicle has been destroyed.                    *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Has the doom been initiated?                                                       *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   06/12/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::Flag_To_Lose(void)
{
	assert(Houses.ID(this) == ID);

	IsToWin = false;
	if (!IsToDie && !IsToLose) {
		IsToLose = true;
		BorrowedTime = TICKS_PER_MINUTE * Rule.SavourDelay;
	}
	return(IsToLose);
}


/***********************************************************************************************
 * HouseClass::Init_Data -- Initializes the multiplayer color data.                            *
 *                                                                                             *
 *    This routine is called when initializing the color and remap data for this house. The    *
 *    primary user of this routine is the multiplayer version of the game, especially for		  *
 *    saving & loading multiplayer games.																		  *
 *                                                                                             *
 * INPUT:   color    -- The color of this house.                                               *
 *                                                                                             *
 *          house    -- The house that this should act like.                                   *
 *                                                                                             *
 *          credits  -- The initial credits to assign to this house.                           *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/29/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
extern bool NowSavingGame; // TEMP MBL: Need to discuss better solution with Steve
void HouseClass::Init_Data(PlayerColorType color, HousesType house, int credits)
{
	assert(Houses.ID(this) == ID);

	Credits = Control.InitialCredits = credits;
	VisibleCredits.Current = Credits;
	RemapColor = color;
	ActLike = house;

	// MBL 03.20.2020 
	// Attempt to fix Red Alert credit tick-up bug after saving a game that has had harvesting underway
	// Note that this code gets called with both game loads and saves
	// When this function is called, sometimes credits value has Tiberium (or HarvestedCredits?) variables applied, and sometimes now
	//
	if (NowSavingGame == true) 
	{
		// At this point VisibleCredits.Current (set above) does not have harvested ore/tiberium applied, but VisibleCredits.Credits does
		VisibleCredits.Current = VisibleCredits.Credits;
	}
}


/***********************************************************************************************
 * HouseClass::Power_Fraction -- Fetches the current power output rating.                      *
 *                                                                                             *
 *    Use this routine to fetch the current power output as a fixed point fraction. The        *
 *    value 0x0100 is 100% power.                                                              *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Returns with power rating as a fixed pointer number.                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/22/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
fixed HouseClass::Power_Fraction(void) const
{
	assert(Houses.ID(this) == ID);

	if (Power >= Drain || Drain == 0) return(1);

	if (Power) {
		return(fixed(Power, Drain));
	}
	return(0);
}


/***********************************************************************************************
 * HouseClass::Sell_Wall -- Tries to sell the wall at the specified location.                  *
 *                                                                                             *
 *    This routine will try to sell the wall at the specified location. If there is a wall     *
 *    present and it is owned by this house, then it can be sold.                              *
 *                                                                                             *
 * INPUT:   cell  -- The cell that wall selling is desired.                                    *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   08/05/1995 JLB : Created.                                                                 *
 *   11/02/1996 JLB : Checks unsellable bit for wall type.                                     *
 *=============================================================================================*/
void HouseClass::Sell_Wall(CELL cell)
{
	assert(Houses.ID(this) == ID);

	if ((unsigned)cell > 0) {
		OverlayType overlay = Map[cell].Overlay;

		if (overlay != OVERLAY_NONE && Map[cell].Owner == Class->House) {
			OverlayTypeClass const & optr = OverlayTypeClass::As_Reference(overlay);

			if (optr.IsWall) {
				BuildingTypeClass const * btype = NULL;
				switch (overlay) {
					case OVERLAY_SANDBAG_WALL:
						btype = &BuildingTypeClass::As_Reference(STRUCT_SANDBAG_WALL);
						break;

					case OVERLAY_CYCLONE_WALL:
						btype = &BuildingTypeClass::As_Reference(STRUCT_CYCLONE_WALL);
						break;

					case OVERLAY_BRICK_WALL:
						btype = &BuildingTypeClass::As_Reference(STRUCT_BRICK_WALL);
						break;

					case OVERLAY_BARBWIRE_WALL:
						btype = &BuildingTypeClass::As_Reference(STRUCT_BARBWIRE_WALL);
						break;

					case OVERLAY_WOOD_WALL:
						btype = &BuildingTypeClass::As_Reference(STRUCT_WOOD_WALL);
						break;

					case OVERLAY_FENCE:
						btype = &BuildingTypeClass::As_Reference(STRUCT_FENCE);
						break;

					default:
						break;
				}
				if (btype != NULL && !btype->IsUnsellable) {

                    // Chthon CFE Note: port and fix from Petroglyph's change in BuildingClass::Mission_Deconstruction()  -- playing positionally for everyone who can see is an improvement
					/*
                    if (PlayerPtr == this) {
						Sound_Effect(VOC_CASHTURN);
					}
					*/
					//Sound_Effect(VOC_CASHTURN,  Cell_Coord(cell));
                    CFE_Patch_Sound_Effect_For_Seers(VOC_CASHTURN_CLONE, cell);

					// Disable wall refunds if the player has a wall build length > 1
					//FluffyQuack 14/06/2020: Always allow refunds if walls have full cost 
					if (!IsHuman || Rule.WallBuildLength <= 1 || Rule.WallsAlwaysHaveFullCost)
						Refund_Money(btype->Cost_Of() / 2);
                    // Chthon CFE Note -- it makes more sense for walls to refund at the minimum value that assumes you bought a full-length piece
                    else{
                        Refund_Money(btype->Cost_Of() / (2 * Rule.WallBuildLength));
                    }

					Map[cell].Overlay = OVERLAY_NONE;
					Map[cell].OverlayData = 0;
					Map[cell].Owner = HOUSE_NONE;
					Map[cell].Wall_Update();
					CellClass * ncell = Map[cell].Adjacent_Cell(FACING_N);
					if (ncell) ncell->Wall_Update();
					CellClass * wcell = Map[cell].Adjacent_Cell(FACING_W);
					if (wcell) wcell->Wall_Update();
					CellClass * scell = Map[cell].Adjacent_Cell(FACING_S);
					if (scell) scell->Wall_Update();
					CellClass * ecell = Map[cell].Adjacent_Cell(FACING_E);
					if (ecell) ecell->Wall_Update();
					Map[cell].Recalc_Attributes();
					Map[cell].Redraw_Objects();
					Map.Radar_Pixel(cell);
					Detach_This_From_All(::As_Target(cell), true);

					if (optr.IsCrushable) {
						Map.Zone_Reset(MZONEF_NORMAL);
					} else {
						Map.Zone_Reset(MZONEF_CRUSHER|MZONEF_NORMAL);
					}
				}
			}
		}
	}
}


/***********************************************************************************************
 * HouseClass::Suggest_New_Building -- Examines the situation and suggests a building.         *
 *                                                                                             *
 *    This routine is called when a construction yard needs to know what to build next. It     *
 *    will either examine the prebuilt base list or try to figure out what to build next       *
 *    based on the current game situation.                                                     *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the building type class to build.                        *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/27/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
BuildingTypeClass const * HouseClass::Suggest_New_Building(void) const
{
	assert(Houses.ID(this) == ID);

	if (BuildStructure != STRUCT_NONE) {
		return(&BuildingTypeClass::As_Reference(BuildStructure));
	}
	return(NULL);
}


/***********************************************************************************************
 * HouseClass::Find_Building -- Finds a building of specified type.                            *
 *                                                                                             *
 *    This routine is used to find a building of the specified type. This is particularly      *
 *    useful for when some event requires a specific building instance. The nuclear missile    *
 *    launch is a good example.                                                                *
 *                                                                                             *
 * INPUT:   type  -- The building type to scan for.                                            *
 *                                                                                             *
 *          zone  -- The zone that the building must be located in. If no zone specific search *
 *                   is desired, then pass ZONE_NONE.                                          *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the building type requested. If there is no building     *
 *          of the type requested, then NULL is returned.                                      *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/27/1995 JLB : Created.                                                                 *
 *   10/02/1995 JLB : Allows for zone specifics.                                               *
 *=============================================================================================*/
BuildingClass * HouseClass::Find_Building(StructType type, ZoneType zone) const
{
	assert(Houses.ID(this) == ID);

	/*
	**	Only scan if we KNOW there is at least one building of the type
	**	requested.
	*/
	if (BQuantity[type] > 0) {

		/*
		**	Search for a suitable launch site for this missile.
		*/
		for (int index = 0; index < Buildings.Count(); index++) {
			BuildingClass * b = Buildings.Ptr(index);
			if (b && !b->IsInLimbo && b->House == this && *b == type) {
				if (zone == ZONE_NONE || Which_Zone(b) == zone) {
					return(b);
				}
			}
		}
	}
	return(NULL);
}


/***********************************************************************************************
 * HouseClass::Find_Build_Location -- Finds a suitable building location.                      *
 *                                                                                             *
 *    This routine is used to find a suitable building location for the building specified.    *
 *    The auto base building logic uses this when building the base for the computer.          *
 *                                                                                             *
 * INPUT:   building -- Pointer to the building that needs to be placed down.                  *
 *                                                                                             *
 * OUTPUT:  Returns with the coordinate to place the building at. If there are no suitable     *
 *          locations, then NULL is returned.                                                  *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/27/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
COORDINATE HouseClass::Find_Build_Location(BuildingClass * building) const
{
	assert(Houses.ID(this) == ID);

	// AIBoost naval chain: while extending the base toward water with ore silos,
	// place them at the in-zone cell closest to the water goal so the chain walks
	// outward (each silo shifts Center/Radius via Recalc_Center, extending the zones).
	// Silos (cheap, power-free) replaced the power-plant chain: the APWR chain drained
	// the credits the dock itself needs and its placement oscillated back and forth.
	if (AINavalChainActive && AINavalChainGoal != 0 && building != NULL) {
		StructType btype = building->Class->Type;
		if (btype == STRUCT_STORAGE) {
			CELL chainCell = Find_Naval_Chain_Cell(btype);
			if (chainCell) {
				return(Cell_Coord(chainCell));
			}
		}
	}

	// AIBOOST 01.01 (user): base-expansion chain - while walking ore silos toward
	// the nearest open buildable area, place them at the in-zone cell closest to
	// the base-expansion goal so the chain steps through narrow gaps / cleared ore
	// strips (mirror of the naval water chain above).
	if (!AINavalChainActive && building != NULL) {
		StructType btype = building->Class->Type;
		if (btype == STRUCT_STORAGE) {
			AIBaseExpansionState const & bst = BaseExpState((int)ID);
			// AIBOOST 01.02 (user fix 3): while the expansion episode is live a silo
			// NEVER falls through to the generic scan - the 02.01 game stuffed silos
			// into the base's own gaps during the starved wait phase ("внутри базы
			// натыкал silo"). A silo exists to walk the narrow pass outward as a path
			// ("их смысл ставить чтобы узкой проход дорожкой пройти"), so during an
			// episode it is either an outward chain step or not placed at all.
			// Find_Base_Chain_Cell enforces outward + legal + route-kept and returns
			// 0 while Failed (chain abandoned; the MCV fallback owns that phase).
			if (!bst.GiveUp && bst.Goal != 0) {
				CELL chainCell = Find_Base_Chain_Cell(btype);
				return(chainCell ? Cell_Coord(chainCell) : NULL);
			}
		}
	}

	// AIBoost naval dock placement: a dock (sub pen / shipyard) must sit on the shore.
	// Place it at the legal water-adjacent cell closest to the water goal so it slides
	// along the coast to the best beach head instead of failing on one occupied cell.
	// Only while a water goal is known (the LLM demands a dock and expansion is on).
	if (building != NULL && AINavalChainGoal != 0) {
		StructType btype = building->Class->Type;
		if (btype == STRUCT_SUB_PEN || btype == STRUCT_SHIP_YARD) {
			CELL dockCell = Find_Naval_Dock_Spot(btype);
			if (dockCell) {
				return(Cell_Coord(dockCell));
			}
		}
	}

	int zonerating[ZONE_COUNT];
	struct {
		int AntiAir;			// Average air defense for the base.
		int AntiArmor;			// Average armor defense for the base.
		int AntiInfantry;		// Average infantry defense for the base.
	} zoneinfo = {0,0,0};
	int antiair = building->Anti_Air();
	int antiarmor = building->Anti_Armor();
	int antiinfantry = building->Anti_Infantry();
	bool adj = true;

	/*
	**	Never place combat buildings adjacent to each other. This is partly
	**	because combat buildings don't have a bib and jamming will occur as well
	**	as because spacing defensive buildings out will yield a better
	**	defense.
	*/
	if (antiair || antiarmor || antiinfantry) {
		adj = false;
	}

	/*
	**	Determine the average zone strengths for the base. This value is
	**	used to determine what zones are considered under or over strength.
	*/
	ZoneType z;
	for (z = ZONE_NORTH; z < ZONE_COUNT; z++) {
		zoneinfo.AntiAir += ZoneInfo[z].AirDefense;
		zoneinfo.AntiArmor += ZoneInfo[z].ArmorDefense;
		zoneinfo.AntiInfantry += ZoneInfo[z].InfantryDefense;
	}
	zoneinfo.AntiAir /= ZONE_COUNT-ZONE_NORTH;
	zoneinfo.AntiArmor /= ZONE_COUNT-ZONE_NORTH;
	zoneinfo.AntiInfantry /= ZONE_COUNT-ZONE_NORTH;

	/*
	**	Give each zone a rating for value. The higher the value the more desirable
	**	to place the specified building in that zone. Factor the average value of
	**	zone defense such that more weight is given to zones that are very under
	**	defended.
	*/
	memset(&zonerating[0], '\0', sizeof(zonerating));
	for (z = ZONE_FIRST; z < ZONE_COUNT; z++) {
		int diff;

		diff = zoneinfo.AntiAir-ZoneInfo[z].AirDefense;
		if (z == ZONE_CORE) diff /= 2;
		if (diff > 0) {
			zonerating[z] += min(antiair, diff);
		}

		diff = zoneinfo.AntiArmor-ZoneInfo[z].ArmorDefense;
		if (z == ZONE_CORE) diff /= 2;
		if (diff > 0) {
			zonerating[z] += min(antiarmor, diff);
		}

		diff = zoneinfo.AntiInfantry-ZoneInfo[z].InfantryDefense;
		if (z == ZONE_CORE) diff /= 2;
		if (diff > 0) {
			zonerating[z] += min(antiinfantry, diff);
		}
	}

	/*
	**	Now that each zone has been given a desirability rating, find the zone
	**	with the greatest value and try to place the building in that zone.
	*/
	ZoneType zone = Random_Pick(ZONE_FIRST, ZONE_WEST);
	int largest = 0;
	for (z = ZONE_FIRST; z < ZONE_COUNT; z++) {
		if (zonerating[z] > largest) {
			zone = z;
			largest = zonerating[z];
		}
	}
	
	// AIBOOST 01.02 (user fix 3): while the base-expansion relief is active the bot
	// is trying to get OUT of a cramped base - an ordinary building placed across the
	// only ground pass seals it ("бот зданиями проход застроил"). Refuse any cell
	// whose placement would cut the goal side off from the base; the building waits
	// for a non-sealing cell (harvesters clearing more land / the silo chain opening
	// a route). Outside relief mode placement is untouched.
	bool relief = false;
	{
		AIBaseExpansionState const & bst = BaseExpState((int)ID);
		// AIBOOST 01.02 (user fix 3): Starved counts too - the 45 s/90 s harvester
		// wait phase is part of the episode, and an ordinary building placed across
		// the pass while waiting seals it just the same.
		relief = (!bst.GiveUp && (bst.Active || bst.Starved || bst.Failed
			|| bst.MCVDeployMode || bst.BuildMCV || bst.MCVPending));
	}

	// AIBOOST 02.02 (user fix 5): ALWAYS keep the base's own ground exit to open
	// land open (computer houses) - the relief route-keeps check only guards the
	// goal connectivity, and the 02.02 16:22-16:27 session plugged the exit on two
	// bases with ordinary buildings.
	CELL zcell = Find_Cell_In_Zone(building, zone);
	if (zcell && (!relief || Base_Expansion_Route_Kept(zcell)) && (IsHuman || Base_Exit_Kept(zcell))) {
		return(Cell_Coord(zcell));
	}

	/*
	**	Could not build in preferred zone, so try building in any zone.
	*/
	static ZoneType _zones[] = {ZONE_CORE, ZONE_NORTH, ZONE_SOUTH, ZONE_EAST, ZONE_WEST};
	int start = Random_Pick(0, ARRAY_SIZE(_zones)-1);
	for (int zz = 0; zz < ARRAY_SIZE(_zones); zz++) {
		ZoneType tryzone = _zones[(zz + start) % ARRAY_SIZE(_zones)];
		zcell = Find_Cell_In_Zone(building, tryzone);
		if (zcell && (!relief || Base_Expansion_Route_Kept(zcell)) && (IsHuman || Base_Exit_Kept(zcell))) return(zcell);
	}

	return(NULL);
}


/***********************************************************************************************
 * HouseClass::Recalc_Center -- Recalculates the center point of the base.                     *
 *                                                                                             *
 *    This routine will average the location of the base and record the center point. The      *
 *    recorded center point is used to determine such things as how far the base is spread     *
 *    out and where to protect the most. This routine should be called whenever a building     *
 *    is created or destroyed.                                                                 *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/28/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Recalc_Center(void)
{
	assert(Houses.ID(this) == ID);

	/*
	**	First presume that there is no base. If there is a base, then these values will be
	**	properly filled in below.
	*/
	Center = 0;
	Radius = 0;
	for (ZoneType zone = ZONE_FIRST; zone < ZONE_COUNT; zone++) {
		ZoneInfo[zone].AirDefense = 0;
		ZoneInfo[zone].ArmorDefense = 0;
		ZoneInfo[zone].InfantryDefense = 0;
	}

	/*
	**	Only process the center base size/position calculation if there are buildings to
	**	consider. When no buildings for this house are present, then no processing need
	**	occur.
	*/
	if (CurBuildings > 0) {
		int x = 0;
		int y = 0;
		int count = 0;
		int index;

		// Overwrite Center if we have a building close to last stolen location (have building in enemy base):
		bool BuildAtEnemy = false;
		if (LastStolenLocationX > 0 && LastStolenLocationY > 0) {
			for (int index2 = 0; index2 < Buildings.Count(); index2++) {
				BuildingClass const * OwnBuilding = Buildings.Ptr(index2);
				if (OwnBuilding != NULL && !OwnBuilding->IsInLimbo && (HouseClass *)OwnBuilding->House == this && OwnBuilding->Strength > 0) {
					int dist = Distance(LastStolenLocationX, LastStolenLocationY, Coord_X(OwnBuilding->Center_Coord()), Coord_Y(OwnBuilding->Center_Coord()));
					if ((dist / 256) < 20) {
						// We have a close building, make this our Center for base production.
						x += Coord_X(OwnBuilding->Center_Coord());
						y += Coord_Y(OwnBuilding->Center_Coord());
						count++;
						BuildAtEnemy = true;
					}
				}
			}
		}

		if (!BuildAtEnemy) { // no building in enemy base, check for multi base or normal Center method:

			for (index = 0; index < Buildings.Count(); index++) {
				BuildingClass const * b = Buildings.Ptr(index);
				if (b != NULL && !b->IsInLimbo && (HouseClass *)b->House == this && b->Strength > 0) {
					//Added by Bast75
					if (BQuantity[STRUCT_CONST] >= 1 && BQuantity[STRUCT_CONST] >= AIMaxConYardsAndMCVs) {
						//We have multiple MCV's deployed, we only use the Construction Yards to calculate... 
						//(but if we have all or more, we do normal center calculation)
						if (*b == STRUCT_CONST) {
							int weight = (b->Class->Cost_Of() / 1000) + 1;
							for (int i = 0; i < weight; i++) {
								x += Coord_X(b->Center_Coord());
								y += Coord_Y(b->Center_Coord());
								count++;
							}
						}
					}
					else { // not all MCV's, normal Center method:
						/*
						**	Give more "weight" to buildings that cost more. The presumption is that cheap
						**	buildings don't affect the base disposition as much as the more expensive
						**	buildings do.
						*/
						int weight = (b->Class->Cost_Of() / 1000) + 1;
						for (int i = 0; i < weight; i++) {
							x += Coord_X(b->Center_Coord());
							y += Coord_Y(b->Center_Coord());
							count++;
						}
					}
				}
			}
		}

		/*
		**	This second check for quantity of buildings is necessary because the first
		**	check against CurBuildings doesn't take into account if the building is in
		**	limbo, but for base calculation, the limbo state disqualifies a building
		**	from being processed. Thus, CurBuildings may indicate a base, but count may
		**	not match.
		*/
		if (count > 0) {
			x /= count;
			y /= count;

#ifdef NEVER
			/*
			**	Bias the center of the base away from the edges of the map.
			*/
			LEPTON left = Cell_To_Lepton(Map.MapCellX + 10);
			LEPTON top = Cell_To_Lepton(Map.MapCellY + 10);
			LEPTON right = Cell_To_Lepton(Map.MapCellX + Map.MapCellWidth - 10);
			LEPTON bottom = Cell_To_Lepton(Map.MapCellY + Map.MapCellHeight - 10);
			if (x < left) x = left;
			if (x > right) x = right;
			if (y < top) y = top;
			if (y > bottom) y = bottom;
#endif

			Center = XY_Coord(x, y);
		}

		/*
		**	If there were any buildings discovered as legal to consider as part of the base,
		**	then figure out the general average radius of the building disposition as it
		**	relates to the center of the base.
		*/
		if (count > 1) {
			int radius = 0;
	
			for (index = 0; index < Buildings.Count(); index++) {
				BuildingClass const * b = Buildings.Ptr(index);

				if (b != NULL && !b->IsInLimbo && (HouseClass *)b->House == this && b->Strength > 0) {
					radius += Distance(Center, b->Center_Coord());
				}
			}
			Radius = max(radius / count, 2 * CELL_LEPTON_W);

			/*
			**	Determine the relative strength of each base defense zone.
			*/
			for (index = 0; index < Buildings.Count(); index++) {
				BuildingClass const * b = Buildings.Ptr(index);

				if (b != NULL && !b->IsInLimbo && (HouseClass *)b->House == this && b->Strength > 0) {
					ZoneType z = Which_Zone(b);

					if (z != ZONE_NONE) {
						ZoneInfo[z].ArmorDefense += b->Anti_Armor();
						ZoneInfo[z].AirDefense += b->Anti_Air();
						ZoneInfo[z].InfantryDefense += b->Anti_Infantry();
					}
				}
			}

		} else {
			Radius = 0x0200;
		}
	}
}


/***********************************************************************************************
 * HouseClass::Expert_AI -- Handles expert AI processing.                                      *
 *                                                                                             *
 *    This routine is called when the computer should perform expert AI processing. This       *
 *    method of AI is categorized as an "Expert System" process.                               *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Returns the number of game frames to delay before calling this routine again.      *
 *                                                                                             *
 * WARNINGS:   This is relatively time consuming -- call periodically.                         *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/29/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
int HouseClass::Expert_AI(void)
{
	assert(Houses.ID(this) == ID);

	BuildingClass * b = 0;
	bool stop = false;
	int time = TICKS_PER_SECOND * 10;

	/*
	**	If the current enemy no longer has a base or is defeated, then don't consider
	**	that house a threat anymore. Clear out the enemy record and then try
	**	to find a new enemy.
	*/
	if (Enemy != HOUSE_NONE) {
		HouseClass * h = HouseClass::As_Pointer(Enemy);

		if (h == NULL || !h->IsActive || h->IsDefeated || Is_Ally(h) || h->BScan == 0) {
			Enemy = HOUSE_NONE;
		}
	}

	/*
	**	If there is no enemy assigned to this house, then assign one now. The
	**	enemy that is closest is picked. However, don't pick an enemy if the
	**	base has not been established yet.
	*/
	if (ActiveBScan && Center && Attack == 0) {
		int close = 0;
		HousesType enemy = HOUSE_NONE;
		int maxunit = 0;
		int maxinfantry = 0;
		int maxvessel = 0;
		int maxaircraft = 0;
		int maxbuilding = 0;
		int enemycount = 0;

		for (HousesType house = HOUSE_FIRST; house < HOUSE_COUNT; house++) {
			HouseClass * h = HouseClass::As_Pointer(house);
			if (h != NULL && h->IsActive && !h->IsDefeated && !Is_Ally(h)) {

				/*
				**	Perform a special restriction check to ensure that no enemy is chosen if
				**	there is even one enemy that has not established a base yet. This will
				**	ensure an accurate first pick for enemy since the distance to base
				**	value can be determined.
				*/
				if (!h->IsStarted) {
					enemy = HOUSE_NONE;
					break;
				}

				/*
				**	Keep track of the number of buildings and units owned by the
				**	enemy. This is used to bring up the maximum allowed to match.
				*/
				maxunit += h->CurUnits;
				maxbuilding += h->CurBuildings;
				maxinfantry += h->CurInfantry;
				maxvessel += h->CurVessels;
				maxaircraft += h->CurAircraft;
				enemycount++;

				/*
				**	Determine a priority value based on distance to the center of the
				**	candidate base. The higher the value, the better the candidate house
				**	is to becoming the preferred enemy for this house.
				*/
				int value = ((MAP_CELL_W*2)-Distance(Center, h->Center));
				value *= 2;

				/*
				**	In addition to distance, record the number of kills directed
				**	against this house. The enemy that does more damage might be
				**	considered a greater threat.
				*/
				value += h->BuildingsKilled[Class->House]*5;
				value += h->UnitsKilled[Class->House];

				/*
				**	Factor in the relative sizes of the bases. An enemy that has a
				**	larger base will be considered a bigger threat. Conversely, a
				**	smaller base is considered a lesser threat.
				*/
				value += h->CurUnits - CurUnits;
				value += h->CurBuildings - CurBuildings;
				value += (h->CurInfantry - CurInfantry)/4;

				/*
				**	Whoever last attacked is given a little more priority as
				**	a potential designated enemy.
				*/
				if (house == LAEnemy) {
					value += 100;
				}

#ifdef OBSOLETE
				/*
				**	Human players are a given preference as the target.
				*/
				if (h->IsHuman) {
					value *= 2;
				}
#endif

				/*
				**	Compare the calculated value for this candidate house and if it is
				**	greater than the previously recorded maximum, record this house as
				**	the prime candidate for enemy.
				*/
				if (value > close) {
					enemy = house;
					close = value;
				}
			}
		}

		/*
		**	Record this closest enemy base as the first enemy to attack.
		*/
		Enemy = enemy;

		/*
		**	Up the maximum allowed units and buildings to match a rough average
		**	of what the enemies are allowed.
		*/
		if (enemycount) {
			maxunit /= enemycount;
			maxbuilding /= enemycount;
			maxinfantry /= enemycount;
			maxvessel /= enemycount;
			maxaircraft /= enemycount;
		}

		if (Control.MaxBuilding < (unsigned)maxbuilding + 10) {
			Control.MaxBuilding = maxbuilding + 10;
		}
		if (Control.MaxUnit < (unsigned)maxunit + 10) {
			Control.MaxUnit = maxunit + 10;
		}
		if (Control.MaxInfantry < (unsigned)maxinfantry + 10) {
			Control.MaxInfantry = maxinfantry + 10;
		}
		if (Control.MaxVessel < (unsigned)maxvessel + 10) {
			Control.MaxVessel = maxvessel + 10;
		}
		if (Control.MaxAircraft < (unsigned)maxaircraft + 10) {
			Control.MaxAircraft = maxaircraft + 10;
		}
	}

	/*
	**	House state transition check occurs here. Transitions that occur here are ones
	**	that relate to general base condition rather than specific combat events.
	**	Typically, this is limited to transitions between normal buildup mode and
	**	broke mode.
	*/
	if (State == STATE_ENDGAME) {
		Fire_Sale();
		Do_All_To_Hunt();
	} else {
		if (State == STATE_BUILDUP) {
			if (Available_Money() < 25) {
				State = STATE_BROKE;
			}
		}
		if (State == STATE_BROKE) {
			if (Available_Money() >= 25) {
				State = STATE_BUILDUP;
			}
		}
		if (State == STATE_ATTACKED && LATime + TICKS_PER_MINUTE < Frame) {
			State = STATE_BUILDUP;
		}
		if (State != STATE_ATTACKED && LATime + TICKS_PER_MINUTE > Frame) {
			State = STATE_ATTACKED;
		}
	}

	/*
	**	Records the urgency of all actions possible.
	*/
	UrgencyType urgency[STRATEGY_COUNT];
	StrategyType strat;
	for (strat = STRATEGY_FIRST; strat < STRATEGY_COUNT; strat++) {
		urgency[strat] = URGENCY_NONE;

		switch (strat) {
			case STRATEGY_BUILD_POWER:
				urgency[strat] = Check_Build_Power();
				break;

			case STRATEGY_BUILD_DEFENSE:
				urgency[strat] = Check_Build_Defense();
				break;

			case STRATEGY_BUILD_INCOME:
				urgency[strat] = Check_Build_Income();
				break;

			case STRATEGY_FIRE_SALE:
				urgency[strat] = Check_Fire_Sale();
				break;

			case STRATEGY_BUILD_ENGINEER:
				urgency[strat] = Check_Build_Engineer();
				break;

			case STRATEGY_BUILD_OFFENSE:
				urgency[strat] = Check_Build_Offense();
				break;

			case STRATEGY_RAISE_MONEY:
				urgency[strat] = Check_Raise_Money();
				break;

			case STRATEGY_RAISE_POWER:
				urgency[strat] = Check_Raise_Power();
				break;

			case STRATEGY_LOWER_POWER:
				urgency[strat] = Check_Lower_Power();
				break;

			case STRATEGY_ATTACK:
				urgency[strat] = Check_Attack();
				break;

			default:
				urgency[strat] = URGENCY_NONE;
				break;
		}
	}

	/*
	**	Performs the action required for each of the strategies that share
	**	the most urgent category. Stop processing if any strategy at the
	**	highest urgency performed any action. This is because higher urgency
	**	actions tend to greatly affect the lower urgency actions.
	*/
	for (UrgencyType u = URGENCY_CRITICAL; u >= URGENCY_LOW; u--) {
		bool acted = false;

		for (strat = STRATEGY_FIRST; strat < STRATEGY_COUNT; strat++) {
			if (urgency[strat] == u) {
				switch (strat) {
					case STRATEGY_BUILD_POWER:
						acted |= AI_Build_Power(u);
						break;

					case STRATEGY_BUILD_DEFENSE:
						acted |= AI_Build_Defense(u);
						break;

					case STRATEGY_BUILD_INCOME:
						acted |= AI_Build_Income(u);
						break;

					case STRATEGY_FIRE_SALE:
						acted |= AI_Fire_Sale(u);
						break;

					case STRATEGY_BUILD_ENGINEER:
						acted |= AI_Build_Engineer(u);
						break;

					case STRATEGY_BUILD_OFFENSE:
						acted |= AI_Build_Offense(u);
						break;

					case STRATEGY_RAISE_MONEY:
						acted |= AI_Raise_Money(u);
						break;

					case STRATEGY_RAISE_POWER:
						acted |= AI_Raise_Power(u);
						break;

					case STRATEGY_LOWER_POWER:
						acted |= AI_Lower_Power(u);
						break;

					case STRATEGY_ATTACK:
						acted |= AI_Attack(u);
						break;

					default:
						break;
				}
			}
		}
	}

	return(TICKS_PER_SECOND*5 + Random_Pick(1, TICKS_PER_SECOND/2));
}


UrgencyType HouseClass::Check_Build_Power(void) const
{
	assert(Houses.ID(this) == ID);

	fixed frac = Power_Fraction();
	UrgencyType urgency = URGENCY_NONE;

	if (frac < 1 && Can_Make_Money()) {
		urgency = URGENCY_LOW;

		/*
		**	Very low power condition is considered a higher priority.
		*/
		if (frac < fixed::_3_4) urgency = URGENCY_MEDIUM;

		/*
		**	When under attack and there is a need for power in defense,
		**	then consider power building a higher priority.
		*/
		if (State == STATE_THREATENED || State == STATE_ATTACKED) {
			if (BScan | (STRUCTF_CHRONOSPHERE)) {
				urgency = URGENCY_HIGH;
			}
		}

	}
	return(urgency);
}


UrgencyType HouseClass::Check_Build_Defense(void) const
{
	assert(Houses.ID(this) == ID);

	/*
	**	This routine determines what urgency level that base defense
	**	should be given. The more vulnerable the base is, the higher
	**	the urgency this routine should return.
	*/
	return(URGENCY_NONE);
}


UrgencyType HouseClass::Check_Build_Offense(void) const
{
	assert(Houses.ID(this) == ID);

	/*
	**	This routine determines what urgency level that offensive
	**	weaponry should be given. Surplus money or a very strong
	**	defense will cause the offensive urgency to increase.
	*/
	return(URGENCY_NONE);
}

/*
**	Determines what the attack state of the base is. The higher the state,
**	the greater the immediate threat to base defense is.
*/
UrgencyType HouseClass::Check_Attack(void) const
{
	assert(Houses.ID(this) == ID);

	if (Frame > TICKS_PER_MINUTE && Attack == 0) {
		if (State == STATE_ATTACKED) {
			return(URGENCY_LOW);
		}
		return(URGENCY_CRITICAL);
	}
	return(URGENCY_NONE);
}


UrgencyType HouseClass::Check_Build_Income(void) const
{
	assert(Houses.ID(this) == ID);

	/*
	**	This routine should determine if income processing buildings
	**	should be constructed and at what urgency. The lower the money,
	**	the lower the refineries, or recent harvester losses should
	**	cause a greater urgency to be returned.
	*/
	return(URGENCY_NONE);
}


UrgencyType HouseClass::Check_Fire_Sale(void) const
{
	assert(Houses.ID(this) == ID);

	/*
	**	If there are no more factories at all, then sell everything off because the game
	**	is basically over at this point.
	*/
	if (State != STATE_ATTACKED && CurBuildings && !(ActiveBScan & (STRUCTF_TENT|STRUCTF_BARRACKS|STRUCTF_CONST|STRUCTF_AIRSTRIP|STRUCTF_WEAP|STRUCTF_HELIPAD))) {
		return(URGENCY_CRITICAL);
	}
	return(URGENCY_NONE);
}


UrgencyType HouseClass::Check_Build_Engineer(void) const
{
	assert(Houses.ID(this) == ID);

	/*
	**	This routine should check to see what urgency that the production of
	**	engineers should be. If a friendly building has been captured or the
	**	enemy has weak defenses, then building an engineer would be a priority.
	*/
	return(URGENCY_NONE);
}


/*
**	Checks to see if money is critically low and something must be done
**	to immediately raise cash.
*/
UrgencyType HouseClass::Check_Raise_Money(void) const
{
	assert(Houses.ID(this) == ID);

	UrgencyType urgency = URGENCY_NONE;
	//Fix for selling loop because low cash. Sell only when low tiberium on the map or no harvester(no cash to buy one), cash drop drastically and stay low - Mini Franki
	if (Available_Money() < 2000 && IsTiberiumShort || Available_Money() < 1400 && UQuantity[UNIT_HARVESTER] == 0) {
	//if (Available_Money() < 100) {
		urgency = URGENCY_LOW;
	}
	if (Available_Money() < 100 && IsTiberiumShort || Available_Money() < 100 && UQuantity[UNIT_HARVESTER] == 0) {
	//if (Available_Money() < 2000 && !Can_Make_Money()) {
		urgency++;
	}

	return(urgency);
}

/*
**	Checks to see if power is very low and if so, a greater urgency to
**	build more power is returned.
*/
UrgencyType HouseClass::Check_Lower_Power(void) const
{
	assert(Houses.ID(this) == ID);

	//Bast75
	//	if (Power > Drain+300) {
	if (Power > Drain + AIPowerPlus + Rule.AIPowerPlusSellValue) {
		return(URGENCY_LOW);
	}
	return(URGENCY_NONE);
}

/*
**	This routine determines if there is a power emergency. Such an
**	emergency might require selling of structures in order to free
**	up power. This might occur if the base is being attacked and there
**	are defenses that require power, but are just short of having
**	enough.
*/
UrgencyType HouseClass::Check_Raise_Power(void) const
{
	assert(Houses.ID(this) == ID);

	UrgencyType urgency = URGENCY_NONE;

	if (Power_Fraction() < Rule.PowerEmergencyFraction && Power < Drain - 400) {
//	if (Power_Fraction() < Rule.PowerEmergencyFraction && (BQuantity[STRUCT_CONST] == 0 || Available_Money() < 200 || Power < Drain-400)) {
		urgency = URGENCY_MEDIUM;
		if (State == STATE_ATTACKED) {
			urgency++;
		}
	}
	return(urgency);
}


bool HouseClass::AI_Attack(UrgencyType)
{
	assert(Houses.ID(this) == ID);
	int index;

	AI_CalcDynamics();
	DoMyDebugStuff();

	// Possibility of 5% that we set harvesters a high prio level, otherwise we set it to normal.
	DoAntiHarvesterRun = (Percent_Chance(Rule.AIHarvesterHuntMadness));

	//bool shuffle = false; // No shuffle,  send all to attack       !((Frame > TICKS_PER_MINUTE && !CurBuildings) || Percent_Chance(33));
	bool forced = (CurBuildings == 0); // Why only force on no buildings? If we have enough base defense, we can send all units.
	int CurrentdefenseBuildings = (int)BQuantity[STRUCT_TESLA] + (int)BQuantity[STRUCT_FLAME_TURRET] + (int)BQuantity[STRUCT_TURRET] + (int)BQuantity[STRUCT_PILLBOX] + (int)BQuantity[STRUCT_CAMOPILLBOX];
	int PercentageToSend;
	if (CurrentdefenseBuildings > Rule.AIAttackMinimaldefenseSendUnitsSwitchHigh2All) {
		PercentageToSend = 100; 
		forced = true; // Enough defense, send all units.
	}
	else if (CurrentdefenseBuildings > Rule.AIAttackMinimaldefenseSendUnitsSwitchLow2High) {
		PercentageToSend = Rule.AIAttackMinimaldefenseSendUnitsPrecentageHigh; // Medium defense, send high percentage of units.
	}
	else {
		PercentageToSend = Rule.AIAttackMinimaldefenseSendUnitsPrecentageLow; // Low defense, send lowest percentage of units.
	}
	// AIBOOST 30.12 (user): the infantry rush (mode 5) is ALL-IN - every soldier
	// attacks, no defensive-percentage trickle.
	if (AIPersonalStrategyMode == 5) {
		PercentageToSend = 100;
		forced = true;
	}

	// LLM macro-strategist ownership -------------------------------------------
	// AI_Attack runs every few seconds and used to overwrite the strategist's
	// priority targets with the vanilla "closest object" hunt. It also forced
	// the Chinook to GUARD_AREA and scattered Tanya before she could board.
	bool llmActive = LLMStrategist_DirectiveActive();
	int llmCode = llmActive ? LLMStrategist_StrategyCode() : LLM_STRAT_NONE;
	bool llmDefend = llmActive && llmCode == LLM_STRAT_DEFEND;
	bool llmTanyaOp = llmActive && (llmCode == LLM_STRAT_TANYA_DROP || llmCode == LLM_STRAT_PHASE_INFILTRATION);
	// AIBoost 24.12 (user): TANYA_GROUND - Tanya walks to the fight on foot with
	// the tank wave; the strategist owns her mission, vanilla must not scatter her.
	bool llmGroundTanya = llmActive && llmCode == LLM_STRAT_TANYA_GROUND;
	bool llmOwnsVehicles = llmDefend ||
		(llmActive && (llmCode == LLM_STRAT_TANK_RUSH || llmCode == LLM_STRAT_HUNT_HARVESTERS ||
			llmCode == LLM_STRAT_TANYA_GROUND));
	bool llmOwnsInfantry = llmDefend ||
		(llmActive && llmCode == LLM_STRAT_HUNT_HARVESTERS);
	// AIBoost 26.12 (user): ground-rush doctrines own the tanks only - vanilla
	// used to trickle the infantry into the enemy as soon as it was built (26.12:
	// squads dumped one by one). Hold them as a garrison under every rush state
	// (incl. the default before the first LLM directive - GroundRushActive).
	// AIBOOST 30.12 (user): EXCEPT the infantry rush (mode 5) - there the
	// infantry IS the wave, "ва-банк вся пехота": everyone attacks (the tank
	// rush 6 keeps the garrison hold - the infantry shields the base while the
	// tanks push). The per-tick MISSION_HUNT hammer in HouseClass::AI() is the
	// primary driver (the vanilla attack timer is inert in RA); this guard keeps
	// AI_Attack consistent should it ever run for a mode-5 house.
	bool aibHoldInfantry = LLMStrategist_GroundRushActive() && AIPersonalStrategyMode != 5;
	bool llmChrono = llmActive && llmCode == LLM_STRAT_CHRONO_FLANK;
	bool llmSpyOp = llmActive && llmCode == LLM_STRAT_SPY_SABOTAGE;
	long llmPrio = TARGET_NONE;
	bool llmHavePrio = llmActive && !llmDefend &&
		LLMStrategist_GetPriorityTargetForHouse(this, llmPrio) && Target_Legal(llmPrio);

	// Air units
	// With an active directive StratApplyDirective owns the aircraft: combat
	// planes go to / attack the directive's priority target and the Chinook runs
	// the Tanya drop or phase infiltration. Only DEFEND parks them on guard.
	if (llmActive) {
		if (llmDefend) {
			for (index = 0; index < Aircraft.Count(); index++) {
				AircraftClass * a = Aircraft.Ptr(index);
				if (a != NULL && !a->IsInLimbo && a->House == this && a->Strength > 0) {
					// A loaded Chinook mid-drop must not be parked on guard: the
					// Tanya drop runs to completion under every directive (see
					// StratApplyDirective), so guard would cancel the flight to
					// the LZ and strand the passenger.
					if (a->Class->Type == AIRCRAFT_TRANSPORT &&
						(a->Is_Something_Attached() || a->How_Many() > 0)) {
						continue;
					}
					if (a->Mission != MISSION_GUARD_AREA) {
						a->Assign_Mission(MISSION_GUARD_AREA);
					}
				}
			}
		}
	}
	else {
		for (index = 0; index < Aircraft.Count(); index++) {
			AircraftClass * a = Aircraft.Ptr(index);
			if (a != NULL && !a->IsInLimbo && a->House == this && a->Strength > 0) {
				if (a->Is_Weapon_Equipped() && (forced || Percent_Chance(PercentageToSend))) {
					if (Percent_Chance(80)) {
						a->Assign_Mission(MISSION_HUNT);
					}
					else {
						a->Assign_Mission(MISSION_ATTACK);
					}
				}
				else {
					a->Assign_Mission(MISSION_GUARD_AREA);
				}
			}
		}
	}

	// Naval units
	for (index = 0; index < Vessels.Count(); index++) {
		VesselClass * v = Vessels.Ptr(index);
		if (v != NULL && !v->IsInLimbo && v->House == this && v->Strength > 0) {
			// AIBoost 28.12.2026 (user: "ПОСТОЯННО ЗАГРУЖАЮТСЯ И РАЗГРУЖАЮТСЯ"):
			// the amphib op owns its LSTs. Vanilla scattered every craft every
			// AI_Attack cycle (Scatter -> Assign_Destination(random cell) ->
			// legal NavCom) and re-parked it on GUARD_AREA; a craft with a legal
			// NavCom or under way answers RADIO_NEGATIVE to every docking poll
			// (VESSEL.CPP:1535), so boarding tanks dropped out of MISSION_ENTER
			// (FOOT.CPP:1827) and the wave flapped load / unload forever instead
			// of filling. Leave op craft alone entirely - the strategist sets
			// their mission, NavCom and mooring.
			if (LLMStrategist_IsAmphibWaveVessel(v)) continue;
			if (Rule.AISpeedRush == 0 || Percent_Chance(10)) {
				v->Scatter(false, true, true);
			}
			if (v->Is_Weapon_Equipped()) {
				v->Assign_Mission(MISSION_HUNT); // Set to attack the closest object.
			}
			//if (*v == VESSEL_PT) {
			//	v->Assign_Mission(MISSION_HUNT); // Set to attack the closest object.
			//}
			//else if (*v == VESSEL_CA) {
			//	v->Assign_Mission(MISSION_ATTACK); // Set to attack something with high points and easy to attack.
			//}
			//else if (*v == VESSEL_DD) {
			//	v->Assign_Mission(MISSION_HUNT); // Set to attack the closest object.
			//}
			//else if (*v == VESSEL_SS) {
			//	v->Assign_Mission(MISSION_HUNT); // Set to attack the closest object.
			//}
			//else if (*v == VESSEL_MISSILESUB) {
			//	v->Assign_Mission(MISSION_ATTACK); // Set to attack something with high points and easy to attack.
			//}
			else {
				v->Assign_Mission(MISSION_GUARD_AREA);
			}
		}
	}

	// Tank units
	int FarthestEnemyBuildingDist = -1;
	if (Rule.AIAllowChronotanksGroupShifting) {
		//Calculate chronoshift target for all Chronotanks (group jump):
		for (int index = 0; index < Buildings.Count(); index++) {
			BuildingClass * Ownbuilding = Buildings.Ptr(index);
			if (Ownbuilding != NULL && Ownbuilding->House->Is_Ally(this) && !Ownbuilding->IsInLimbo) {
				for (int index = 0; index < Buildings.Count(); index++) {
					BuildingClass * building = Buildings.Ptr(index);
					if (building != NULL && !building->House->Is_Ally(this) && !building->IsInLimbo) {
						if (FarthestEnemyBuildingDist == -1 || (Ownbuilding->Distance(building) > FarthestEnemyBuildingDist && Percent_Chance(50))) {
							//Note: We added the 50 change option, otherwise it always takes the furtherest building. Now it's random.
							FarthestEnemyBuildingDist = index;
						}
					}
				}
				break; // we have a own building, so don't do a new calculation again.
			}
		}
	}

	//Do the tanks
	// TANK_RUSH / HUNT_HARVESTERS / DEFEND are driven by the strategist.
	if (!llmOwnsVehicles)
	for (index = 0; index < Units.Count(); index++) {
		UnitClass * u = Units.Ptr(index);
		if (u != NULL && !u->IsInLimbo && u->House == this && u->Strength > 0) {
			if (*u == UNIT_HARVESTER) { // Harvesters
				if (Percent_Chance(50)) {
					u->Scatter(false, true, true);
				}
			}
			else {
				// Do not touch transport vehicles carrying passengers or the
				// strategist's special units (phase APC, chronotanks, spies).
				if (llmActive && (u->Is_Something_Attached() || u->How_Many() > 0)) continue;
				// AIBoost 28.12.2026 (user: "ПОСТОЯННО ЗАГРУЖАЮТСЯ И
				// РАЗГРУЖАЮТСЯ"): a tank walking to board its LST (amphib op)
				// keeps that mission. This loop runs under every directive that
				// does not own vehicles, and its Scatter + HUNT/ATTACK/
				// GUARD_AREA re-orders yanked boarders out of MISSION_ENTER -
				// the same flap the naval-loop fix removed from the craft side.
				if (LLMStrategist_IsAmphibBoarder(u)) continue;
				if (llmTanyaOp && *u == UNIT_APC) continue;
#ifdef FIXIT_PHASETRANSPORT
				if (llmTanyaOp && *u == UNIT_PHASE) continue;
#endif
				if (llmChrono && *u == UNIT_CHRONOTANK) continue;
				u->Scatter(false, true, true);
				if ((*u == UNIT_MAD || *u == UNIT_CHRONOTANK) && Rule.AISpeedRush == 0) {
					if (*u == UNIT_CHRONOTANK) {
						// Weird enough this must been set before the jump, otherways they run home after jumping.
						if (Rule.AIAllowChronotanksGroupShifting && UQuantity[UNIT_CHRONOTANK] >= Rule.AIMaxChronotanks) {
							//We are allowed to jump in groups, so do all to the same calculated building. (FarthestEnemyBuildingDist)
							u->Assign_Mission(MISSION_HUNT); // Set to attack the closest object.
							COORDINATE TargetCoord = Buildings.Ptr(FarthestEnemyBuildingDist)->Coord;
							CELL TargetCell = Coord_Cell(TargetCoord);
							CELL TargetFreeCell = Map.Nearby_Location(TargetCell, SPEED_WHEEL, -1, MZONE_NORMAL, false );
							u->Teleport_To(TargetFreeCell);
							Sound_Effect(VOC_CHRONO, u->Coord);
						}
						else {
							//No grouping, calculate for each chronotank a random location:
							FarthestEnemyBuildingDist = -1;
							for (int index = 0; index < Buildings.Count(); index++) {
								BuildingClass * Ownbuilding = Buildings.Ptr(index);
								if (Ownbuilding != NULL && Ownbuilding->House->Is_Ally(this) && !Ownbuilding->IsInLimbo) {
									for (int index = 0; index < Buildings.Count(); index++) {
										BuildingClass * building = Buildings.Ptr(index);
										if (building != NULL && !building->House->Is_Ally(this) && !building->IsInLimbo) {
											if (FarthestEnemyBuildingDist == -1 && (Ownbuilding->Distance(building) > FarthestEnemyBuildingDist && Percent_Chance(25))) {
												//Note: We added the 25 change option, otherwise it always takes the furtherest building. Now it's more random.
												FarthestEnemyBuildingDist = index;
												break; // we have selected a building, so don't do a new calculation again.
											}
										}
									}
								}
								if (FarthestEnemyBuildingDist > -1) {
									break; // we have selected a building, so don't do a new calculation again.
								}
							}
							u->Assign_Mission(MISSION_HUNT); // Set to attack the closest object.
							COORDINATE TargetCoord = Buildings.Ptr(FarthestEnemyBuildingDist)->Coord;
							CELL TargetCell = Coord_Cell(TargetCoord);
							CELL TargetFreeCell = Map.Nearby_Location(TargetCell, SPEED_WHEEL, -1, MZONE_NORMAL, false);
							u->Teleport_To(TargetFreeCell);
							Sound_Effect(VOC_CHRONO, u->Coord);
						}
					}
					if (*u == UNIT_MAD) {
						u->Assign_Mission(MISSION_HUNT); // drive to enemy base, unit.cpp checks distance etc to check if deploy/unload is required.
					}
				}
				//if (!shuffle && u->Is_Weapon_Equipped() && (forced || Percent_Chance(75))) {
				else if (forced || Percent_Chance(PercentageToSend)) {
					if (llmHavePrio) {
						u->Assign_Target(llmPrio); // strategist priority target
						u->Assign_Mission(MISSION_ATTACK);
					}
					else if (Percent_Chance(95)) {
						u->Assign_Mission(MISSION_HUNT); // Set to attack the closest object.
					}
					else {
						u->Assign_Mission(MISSION_ATTACK); // Set to attack something with high points and easy to attack.
					}
				}
				else {
					// If this unit is guarding the base, then cause it to shuffle location instead.
					if (Percent_Chance(40) && u->Mission == MISSION_GUARD_AREA && Which_Zone(u) != ZONE_NONE) {
						u->ArchiveTarget = ::As_Target(Where_To_Go(u));
					}
					else {
						u->Assign_Mission(MISSION_GUARD_AREA);
					}
				}
			}
		}
	}

	// Infantry Units
	for (index = 0; index < Infantry.Count(); index++) {
		InfantryClass * i = Infantry.Ptr(index);
		if (i != NULL && !i->IsInLimbo && i->House == this && i->Strength > 0) {
			if (llmOwnsInfantry) continue;
			// Strategist-controlled Tanya/passengers must not be scattered or
			// redirected while boarding the Chinook/APC or after a drop.
			if (llmTanyaOp && (*i == INFANTRY_TANYA || *i == INFANTRY_RENOVATOR || *i == INFANTRY_SPY || *i == INFANTRY_THIEF)) continue;
			// AIBoost 24.12 (user): under TANYA_GROUND the strategist walks Tanya
			// onto the enemy on foot (StratOrderTanyaGround) - do not scatter her.
			if (llmGroundTanya && *i == INFANTRY_TANYA) continue;
			if (llmSpyOp && (*i == INFANTRY_SPY || *i == INFANTRY_THIEF)) continue;
			// A Tanya walking to board her Chinook keeps that mission instead of being
			// yanked into a ground attack; she resumes fighting after the drop or when
			// no transport is ready (dual-role: ground attack AND Chinook drop).
			if (*i == INFANTRY_TANYA && i->Mission == MISSION_ENTER) continue;
			// AIBoost 26.12 (user): garrison hold - do not send the infantry on a
			// suicide trickle under the ground rush; guard where they stand and
			// shoot back. The push is tanks only (StratOrderTankRush masses it).
			if (aibHoldInfantry) {
				if (i->Mission != MISSION_GUARD_AREA) {
					i->Assign_Mission(MISSION_GUARD_AREA);
				}
				continue;
			}
			i->Scatter(false, true, true);
			if (*i == INFANTRY_MEDIC || *i == INFANTRY_MECHANIC) {
				i->Assign_Mission(MISSION_GUARD_AREA);
				//i->Assign_Mission(MISSION_HUNT);
			}
			else if (*i == INFANTRY_RENOVATOR) {
				i->Assign_Mission(MISSION_HUNT);
			}
			else {
				//if (!shuffle && (i->Is_Weapon_Equipped() || *i == INFANTRY_RENOVATOR || *i == INFANTRY_SPY || *i == INFANTRY_THIEF) && (forced || Percent_Chance(90))) {
				if (forced || Percent_Chance(PercentageToSend) || *i == INFANTRY_SPY || *i == INFANTRY_THIEF) {
					//if (i->Team) i->Team->Remove(i); //make it not a member of a team
					if (llmHavePrio) {
						i->Assign_Target(llmPrio); // strategist priority target
						i->Assign_Mission(MISSION_ATTACK);
					}
					else if (Percent_Chance(65) || *i == INFANTRY_SPY || *i == INFANTRY_THIEF) {
						i->Assign_Mission(MISSION_HUNT);
					}
					else {
						i->Assign_Mission(MISSION_ATTACK); // Closest objects
					}
				}
				else {
					// If this soldier is guarding the base, then cause it to shuffle location instead.
					if (Percent_Chance(20) && i->Mission == MISSION_GUARD_AREA && Which_Zone(i) != ZONE_NONE) {
						i->ArchiveTarget = ::As_Target(Where_To_Go(i));
					}
					else {
						i->Assign_Mission(MISSION_GUARD_AREA);
					}
				}
			}
		}
	}

	// Set new Attack moment
	if (Rule.AIAttackInterval == 0 || Rule.AISpeedRush == 1) {
		Attack = TICKS_PER_SECOND * 2;
	}
	else {
		//Do not do always the exact time for next attack: Random between 1 and 30 seconds extra
		Attack = (TICKS_PER_MINUTE * Rule.AIAttackInterval) + Random_Pick(1, TICKS_PER_SECOND * 30);
	}

	return(true);
}


/*
**	Given the specified urgency, build a power structure to meet
**	this need.
*/
bool HouseClass::AI_Build_Power(UrgencyType ) const
{
	assert(Houses.ID(this) == ID);

	return(false);
}


/*
**	Given the specified urgency, build base defensive structures
**	according to need and according to existing base disposition.
*/
bool HouseClass::AI_Build_Defense(UrgencyType ) const
{
	assert(Houses.ID(this) == ID);

	return(false);
}

/*
**	Given the specified urgency, build offensive units according
**	to need and according to the opponents base defenses.
*/
bool HouseClass::AI_Build_Offense(UrgencyType ) const
{
	assert(Houses.ID(this) == ID);

	return(false);
}

/*
**	Given the specified urgency, build income producing
**	structures according to need.
*/
bool HouseClass::AI_Build_Income(UrgencyType ) const
{
	assert(Houses.ID(this) == ID);

	return(false);
}


bool HouseClass::AI_Fire_Sale(UrgencyType urgency)
{
	assert(Houses.ID(this) == ID);

	if (CurBuildings && urgency == URGENCY_CRITICAL) {
		Fire_Sale();
		Do_All_To_Hunt();
		return(true);
	}
	return(false);
}

/*
**	Given the specified urgency, build an engineer.
*/
bool HouseClass::AI_Build_Engineer(UrgencyType ) const
{
	assert(Houses.ID(this) == ID);

	return(false);
}

/*
**	Given the specified urgency, sell of some power since
**	there appears to be excess.
*/
bool HouseClass::AI_Lower_Power(UrgencyType ) const
{
	assert(Houses.ID(this) == ID);

	BuildingClass * b = Find_Building(STRUCT_POWER);
	if (b != NULL) {
		b->Sell_Back(1);
		return(true);
	}

	b = Find_Building(STRUCT_ADVANCED_POWER);
	if (b != NULL) {
		b->Sell_Back(1);
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * HouseClass::AI_Raise_Power -- Try to raise power levels by selling off buildings.           *
 *                                                                                             *
 *    This routine is called when the computer needs to raise power by selling off buildings.  *
 *    Usually this occurs because of some catastrophe that has lowered power levels to         *
 *    the danger zone.                                                                         *
 *                                                                                             *
 * INPUT:   urgency  -- The urgency that the power needs to be raised. This controls what      *
 *                      buildings will be sold.                                                *
 *                                                                                             *
 * OUTPUT:  bool; Was a building sold to raise power?                                          *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   11/02/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::AI_Raise_Power(UrgencyType urgency) const
{
	assert(Houses.ID(this) == ID);

	/*
	**	Sell off structures in this order.
	*/
	static struct {
		StructType Structure;
		UrgencyType Urgency;
	} _types[] = {
		{STRUCT_KENNEL, URGENCY_LOW}, //If selling loop happen, use this - Mini Franki
		{STRUCT_GAP, URGENCY_LOW},
		{STRUCT_CHRONOSPHERE, URGENCY_MEDIUM},
		{STRUCT_IRON_CURTAIN, URGENCY_MEDIUM},
		{STRUCT_PILLBOX, URGENCY_MEDIUM},
		{STRUCT_CAMOPILLBOX, URGENCY_MEDIUM},
		{STRUCT_TURRET, URGENCY_MEDIUM},
		{STRUCT_FLAME_TURRET, URGENCY_MEDIUM},
		{STRUCT_TESLA, URGENCY_MEDIUM},
		{STRUCT_ADVANCED_TECH, URGENCY_MEDIUM},
		{STRUCT_SOVIET_TECH, URGENCY_MEDIUM},
		{STRUCT_RADAR, URGENCY_MEDIUM},
		{STRUCT_SAM, URGENCY_CRITICAL},
		{STRUCT_AAGUN, URGENCY_CRITICAL},
		{STRUCT_AIRSTRIP, URGENCY_CRITICAL},
		{STRUCT_HELIPAD, URGENCY_CRITICAL},
		{STRUCT_SHIP_YARD, URGENCY_CRITICAL},
		{STRUCT_SUB_PEN, URGENCY_CRITICAL},
		{STRUCT_REPAIR, URGENCY_CRITICAL},
		{STRUCT_ADVANCED_POWER, URGENCY_CRITICAL},
		{STRUCT_WEAP, URGENCY_CRITICAL},
		{STRUCT_BARRACKS, URGENCY_CRITICAL},
		{STRUCT_TENT, URGENCY_CRITICAL},
		{STRUCT_STORAGE,URGENCY_CRITICAL},
		{STRUCT_CONST, URGENCY_CRITICAL}
	};

	/*
	**	Find a structure to sell and then sell it. Bail from further scanning until
	**	the next time.
	*/
	for (int i = 0; i < ARRAY_SIZE(_types); i++) {
		if (urgency >= _types[i].Urgency) {
			BuildingClass * b = Find_Building(_types[i].Structure);
			if (b != NULL) {
				// AIBoost 25.12 (user): log every AI sale (see AI_Raise_Money).
				if (AILog.IsEnabled()) {
					AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
						"AI_Raise_Power: house=%d selling STRUCT=%d (urgency=%d) for power",
						(int)ID, (int)_types[i].Structure, (int)urgency);
				}
				b->Sell_Back(1);
				return(true);
			}
		}
	}
	return(false);
}


/***********************************************************************************************
 * HouseClass::AI_Raise_Money -- Raise emergency cash by selling buildings.                    *
 *                                                                                             *
 *    This routine handles the situation where the computer desperately needs cash but cannot  *
 *    wait for normal harvesting to raise it. Buildings must be sold.                          *
 *                                                                                             *
 * INPUT:   urgency  -- The urgency level that cash must be raised. The greater the urgency,   *
 *                      the more important the buildings that can be sold become.              *
 *                                                                                             *
 * OUTPUT:  bool; Was a building sold to raise cash?                                           *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   11/02/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::AI_Raise_Money(UrgencyType urgency) const
{
	assert(Houses.ID(this) == ID);

	/*
	**	Sell off structures in this order.
	*/
	static struct {
		StructType	Structure;
		UrgencyType	Urgency;
	} _types[] = {
		{STRUCT_KENNEL, URGENCY_LOW}, //If selling loop happen, use this - Mini Franki
		{STRUCT_GAP, URGENCY_LOW},
		{STRUCT_CHRONOSPHERE, URGENCY_MEDIUM},
		{STRUCT_IRON_CURTAIN, URGENCY_MEDIUM},
		{STRUCT_PILLBOX, URGENCY_MEDIUM},
		{STRUCT_CAMOPILLBOX, URGENCY_MEDIUM},
		{STRUCT_FLAME_TURRET, URGENCY_MEDIUM},
		{STRUCT_TURRET, URGENCY_MEDIUM},
		{STRUCT_TESLA, URGENCY_MEDIUM},
		{STRUCT_ADVANCED_TECH, URGENCY_MEDIUM},
		{STRUCT_SOVIET_TECH, URGENCY_MEDIUM},
		{STRUCT_RADAR, URGENCY_MEDIUM},
		{STRUCT_AIRSTRIP, URGENCY_MEDIUM},
		{STRUCT_HELIPAD, URGENCY_MEDIUM},
		{STRUCT_SHIP_YARD, URGENCY_MEDIUM},
		{STRUCT_SUB_PEN, URGENCY_MEDIUM},
		{STRUCT_REPAIR, URGENCY_MEDIUM},
		{STRUCT_POWER, URGENCY_HIGH},
		{STRUCT_ADVANCED_POWER, URGENCY_CRITICAL},
		{STRUCT_WEAP, URGENCY_CRITICAL},
		{STRUCT_BARRACKS, URGENCY_CRITICAL},
		{STRUCT_TENT, URGENCY_CRITICAL},
		{STRUCT_STORAGE,URGENCY_CRITICAL},
		{STRUCT_CONST, URGENCY_CRITICAL}
	};
	BuildingClass * b = 0;

	/*
	**	Find a structure to sell and then sell it. Bail from further scanning until
	**	the next time.
	*/
	for (int i = 0; i < ARRAY_SIZE(_types); i++) {
		if (urgency >= _types[i].Urgency) {
			b = Find_Building(_types[i].Structure);
			if (b != NULL) {
				// AIBoost 25.12 (user): log every AI sale - the 25.12 kennel
				// build->sell->rebuild churn was invisible in the action log.
				if (AILog.IsEnabled()) {
					AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
						"AI_Raise_Money: house=%d selling STRUCT=%d (urgency=%d) for cash",
						(int)ID, (int)_types[i].Structure, (int)urgency);
				}
				b->Sell_Back(1);
				return(true);
			}
		}
	}
	return(false);
}


#ifdef NEVER

/***********************************************************************************************
 * HouseClass::AI_Base_Defense -- Handles maintaining a strong base defense.                   *
 *                                                                                             *
 *    This logic is used to maintain a base defense.                                           *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Returns with the number of game frames to delay before calling this routine again. *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/29/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
int HouseClass::AI_Base_Defense(void)
{
	assert(Houses.ID(this) == ID);

	/*
	**	Check to find if any zone of the base is over defended. Such zones should have
	**	some of their defenses sold off to make better use of the money.
	*/

	/*
	**	Make sure that the core defense is only about 1/2 of the perimeter defense average.
	*/
	int average = 0;
	for (ZoneType z = ZONE_NORTH; z < ZONE_COUNT; z++) {
		average += ZoneInfo[z].AirDefense;
		average += ZoneInfo[z].ArmorDefense;
		average += ZoneInfo[z].InfantryDefense;
	}
	average /= (ZONE_COUNT-ZONE_NORTH);

	/*
	**	If the core value is greater than the average, then sell off some of the
	**	inner defensive structures.
	*/
	int core = ZoneInfo[ZONE_CORE].AirDefense + ZoneInfo[ZONE_CORE].ArmorDefense + ZoneInfo[ZONE_CORE].InfantryDefense;
	if (core >= average) {
		static StructType _stype[] = {
			STRUCT_GTOWER,
			STRUCT_TURRET,
			STRUCT_ATOWER,
			STRUCT_OBELISK,
			STRUCT_TESLA,
			STRUCT_SAM
		};
		BuildingClass * b;

		for (int index = 0; index < sizeof(_stype)/sizeof(_stype[0]); index++) {
			b = Find_Building(_stype[index], ZONE_CORE);
			if (b) {
				b->Sell_Back(1);
				break;
			}
		}
	}

	/*
	**	If the enemy doesn't have any offensive air capability, then sell off any
	**	SAM sites. Only do this when money is moderately low.
	*/
	if (Available_Money() < 1000 && (ActiveBScan & STRUCTF_SAM)) {

		/*
		**	Scan to find if ANY human opponents have aircraft or a helipad. If one
		** is found then consider that opponent to have a valid air threat potential.
		**	Don't sell off SAM sites in that case.
		*/
		bool nothreat = true;
		for (HousesType h = HOUSE_FIRST; h < HOUSE_COUNT; h++) {
			HouseClass * house = HouseClass::As_Pointer(h);

			if (house && house->IsActive && house->IsHuman && !Is_Ally(house)) {
				if ((house->ActiveAScan & (AIRCRAFTF_ORCA|AIRCRAFTF_TRANSPORT|AIRCRAFTF_HELICOPTER)) || (house->ActiveBScan & STRUCTF_HELIPAD)) {
					nothreat = false;
					break;
				}
			}
		}
	}

	return(TICKS_PER_SECOND*5);
}
#endif


// AIBOOST 01.01 (user): is `st` the structure the rigid build order is currently
// waiting for? The ordered phase building is the progress gate of the whole
// construction queue; the tank reserve must never be able to deadlock the order
// at one phase forever (the 01.01 game sat at phase 7 / third refinery with 106
// "tank-reserve hold (HIGH) pick=12" ticks and never built another structure).
bool HouseClass::AI_Is_Ordered_Phase_Structure(StructType st) const
{
	int phase = AI_Build_Order_Phase();
	switch (phase) {
		case 1:
			return(st == STRUCT_POWER);
		case 2:
			return(st == STRUCT_BARRACKS || st == STRUCT_TENT);
		case 3:
		case 6:
		case 7:
		case 9:
			return(st == STRUCT_REFINERY);
		case 4:
		case 10:
			return(st == STRUCT_WEAP);
		case 5:
			return(st == STRUCT_SUB_PEN || st == STRUCT_SHIP_YARD);
		case 8:
			return(st == STRUCT_REPAIR);
		default:
			return(false);
	}
}

// AIBOOST 31.12 (SPEC 2026-12-31-rush-tank-queue-economy): can the ConYard spend
// `cost` on `st` without eating into the ground-rush tank cash reserve? The war
// factory is exempt - a factory IS tank throughput, not dead weight. reserve <= 0
// disables the check entirely (no rush active / knob off - old behaviour).
// AIBOOST 01.01: the current ordered build-order phase structure is exempt too
// (otherwise the rigid order deadlocks under the reserve), and so are the
// base-expansion chain silos while the space-relief chain is walking.
bool HouseClass::AI_RushCashEligible(int money, int reserve, StructType st) const
{
	if (reserve <= 0) return(true);
	if (st == STRUCT_WEAP) return(true);
	if (AI_Is_Ordered_Phase_Structure(st)) return(true);
	AIBaseExpansionState const & bst = BaseExpState((int)ID);
	if (bst.Active && !bst.Failed && !bst.GiveUp && st == STRUCT_STORAGE) return(true);
	return(money - (int)BuildingTypeClass::As_Reference(st).Cost_Of() >= reserve);
}

/***********************************************************************************************
 * HouseClass::AI_Building -- Determines what building to build.                               *
 *                                                                                             *
 *    This routine handles the general case of determining what building to build next.        *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Returns with the number of game frames to delay before calling this routine again. *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/29/1995 JLB : Created.                                                                 *
 *   11/03/1996 JLB : Tries to match aircraft of enemy                                         *
 *=============================================================================================*/
int HouseClass::AI_Building(void)
{
	assert(Houses.ID(this) == ID);

	//Run dynamic calculations code one time at the start of the game
	if (!firstrundone && BQuantity[STRUCT_CONST] > 0) {
		firstrundone = true;
		
		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
				"AI_Building FIRST RUN: house=%d, buildings=%d, units=%d, credits=%ld",
				(int)ID, CurBuildings, CurUnits, Credits);
		}
		
		AI_StrategySwitcher();
		AI_CalcDynamics();
		DoMyDebugStuff();
	}

	// --- Production stall watchdog + no-producer guard (computer houses only) -------
	// BuildStructure / BuildingInProduction can only progress while a living producer
	// building exists. If the last one died (destroyed/captured/sold), clear the stale
	// state so the AI doesn't wait forever, and stop queueing new decisions until a
	// producer exists again - otherwise decision -> set -> watchdog-clear would loop
	// every tick. Mirrors the BQuantity[STRUCT_WEAP] guard in AI_Unit.
	if (!IsHuman) {
		bool hasproducer = Has_Live_Producer(RTTI_BUILDINGTYPE);
		if (BuildStructure != STRUCT_NONE && !hasproducer) {
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "AI_Building watchdog: cleared stale BuildStructure=%d (no live producer building)", (int)BuildStructure);
			}
			BuildStructure = STRUCT_NONE;
		}
		if (BuildingInProduction && !Has_Active_Factory_Product(RTTI_BUILDINGTYPE)) {
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "AI_Building watchdog: cleared stale BuildingInProduction (producing factory gone)");
			}
			BuildingInProduction = false;
		}
		// AIBOOST 02.02 (user fix 4): time-based stall cap. House 15 (02.01
		// 13:05-13:18) sat 13 min with BuildingInProduction=1 (barracks + infantry
		// queue dead, credits=4, no decisions) because Has_Active_Factory_Product
		// still saw a factory product, so the flag watchdog above never fired.
		// 4 min of in-production without completion is never legitimate - force
		// clear and unstick the building queue.
		static unsigned long bprod_since[HOUSE_COUNT] = { 0 };
		if (BuildingInProduction) {
			if (bprod_since[(int)ID] == 0) {
				bprod_since[(int)ID] = GetTickCount();
			} else if ((long)(GetTickCount() - bprod_since[(int)ID]) > 240000) {
				if (AILog.IsEnabled()) {
					AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
						"AI_Building watchdog: cleared stale BuildingInProduction (stuck > 240 s), house=%d", (int)ID);
				}
				BuildingInProduction = false;
				bprod_since[(int)ID] = 0;
			}
		} else {
			bprod_since[(int)ID] = 0;
		}
		if (!hasproducer) return(TICKS_PER_SECOND);

		// Throttled trace (every 5 s) so a stalled building AI can be diagnosed from
		// the action log instead of guessing which early return fired.
		// AIBOOST 02.02 (user fix 4): PER-HOUSE timestamp - the shared static let
		// only one house (whichever won the 5 s window) reach the log at all (the
		// 02.01 13:04-13:19 session: houses 14/15/16 had zero trace lines).
		static unsigned long last_build_trace[HOUSE_COUNT] = { 0 };
		unsigned long now_tick = GetTickCount();
		if ((unsigned long)(now_tick - last_build_trace[(int)ID]) >= 5000u) {
			last_build_trace[(int)ID] = now_tick;
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
					"AI_Building trace: house=%d cur_buildings=%d credits=%ld producer=%d build_structure=%d building_in_prod=%d unit_in_prod=%d base_building=%d",
					(int)ID, CurBuildings, Credits, (int)hasproducer, (int)BuildStructure, (int)BuildingInProduction, (int)UnitInProduction, (int)IsBaseBuilding);
			}
		}
	}

	if (BuildStructure != STRUCT_NONE) return(TICKS_PER_SECOND);

	//If building is in production, skip - Mini Franki
	if (BuildingInProduction) return(TICKS_PER_SECOND);

	//Primary stuff
	if (!UnitInProduction) {
		AICurrentSelectedConstYard++;
		if (AICurrentSelectedConstYard > AICurrentNrOfConstYards || AICurrentSelectedConstYard < 1) {
			AICurrentSelectedConstYard = 1;
		}
	}

	//We have placed a building, recheck counter:
	ConstrYardCount = (int)BQuantity[STRUCT_CONST];

	// Also re-calc Dynamics and strategy, but not always
	if (Percent_Chance(10)) {
		AI_StrategySwitcher();
		AI_CalcDynamics();
	}

	if (Session.Type == GAME_NORMAL && Base.House == Class->House) {
		BaseNodeClass * node = Base.Next_Buildable();
		if (node) {
			BuildStructure = node->Type;
		}
	}

	//Check if the last yard is built to increase limit by x2(only one time)
	// AIBOOST 30.12: guard against premature fire. AIMaxConYardsAndMCVs defaults to 1
	// (HOUSE.H) until AI_CalcDynamics recomputes it; a house's single starting ConYard
	// (CONST==1) then matched the unset cap and doubled every limit on the very first
	// AI_Building tick (30.12 game: house=12 doubled at 15:33:18 with buildings=1).
	// Require a real doctrine cap (>1) before honouring the trigger.
	if (!IncreaseLimitDone && AIMaxConYardsAndMCVs > 1 && BQuantity[STRUCT_CONST] == AIMaxConYardsAndMCVs) {
		IncreaseLimitDone = true;
		
		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
				"AI_Building: Last construction yard built, limits increased x2, house=%d",
				(int)ID);
		}
		
		AI_StrategySwitcher();
		AI_CalcDynamics();
	}

	if (IsBaseBuilding) {
		if (!IsHuman && (int)HumanBuildingCount > 0) {
			// AI goes over minimal allowed, now check if not too much:
			if ((int)CurBuildings > (int)AIMaxBuildings || (int)CurBuildings > (int)(HumanBuildingCount * Rule.AIBuildingsMultiplier)) {
				return(TICKS_PER_SECOND);
			}
		}

		BuildChoice.Free_All();
		BuildChoiceClass * choiceptr;
		StructType stype = STRUCT_NONE;
		int money = Available_Money();
		int level = Control.TechLevel;
		bool hasincome = (BQuantity[STRUCT_REFINERY] > 0 && !IsTiberiumShort && UQuantity[UNIT_HARVESTER] > 0);
		// Air-wing expansion (airstrips / combat wing pads) is gated: strong
		// economy, several war factories, many tanks, and no likely enemy tank
		// rush (base not attacked, tank/vehicle parity). Parity repair for
		// already-built planes is still allowed below so planes never crash.
		bool airWingExpand = LLMStrategist_AirWingExpansionAllowed(this);
		// AIBOOST 31.12 (SPEC 2026-12-31-rush-tank-queue-economy): the ground-rush
		// tank cash reserve. Non-critical structures may only be selected from the
		// surplus above it (see AI_RushCashEligible + the pick blocks below), so the
		// APWR/FIX/MCV/refinery-spam chain of the 31.12 18:04 match can never drain
		// the cash the tank doctrine is saving for. 0 = no rush / knob off.
		int aibReserve = AI_TankRushReserve();
		BuildingTypeClass const * b = NULL;
		if (Enemy != HOUSE_NONE) {
			enemy = HouseClass::As_Pointer(Enemy);
		}

		level = Control.TechLevel;

		// AIBOOST 01.01 (user): space-relief base expansion. When the ordered
		// building no longer fits inside the base zones (cramped seed island,
		// ore-cleared land, narrow gaps), walk a chain of ore silos toward the
		// nearest open buildable area (mirror of the naval dock chain), with an
		// MCV redeploy fallback. Runs before the choice scan so the chain silo is
		// queued and the placement bias is live this tick. The chain silo is
		// exempt from the silo deferral pause (it is the expansion mechanism, not
		// storage demand).
		if (!IsHuman) {
			AI_Base_Expansion();
			AIBaseExpansionState const & bst = BaseExpState((int)ID);
			// AIBOOST 01.01 (user fix 2): only queue the chain silo while an OUTWARD
			// step exists (ChainCellReady, cached from Find_Base_Chain_Cell's
			// dist > Radius scan). Without this gate a queued silo would fall through
			// Find_Build_Location into the base's own interior gaps and pack the base
			// full (the 01.01 23:55 bug). While no outward cell is cleared yet the
			// chain simply waits for the harvesters.
			if (bst.Active && !bst.Failed && !bst.GiveUp && bst.ChainCellReady) {
				b = &BuildingTypeClass::As_Reference(STRUCT_STORAGE);
				if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
					choiceptr = BuildChoice.Alloc();
					if (choiceptr != NULL) {
						*choiceptr = BuildChoiceClass(URGENCY_HIGH, b->Type);
					}
				}
			}
		}

		// AIBoost 30.12 (user): air threat from ANY house, not just the designated
		// Enemy. Vanilla only looked at `Enemy` here (AI_CalcDynamics scans allies
		// separately), so in FFA / multi-enemy games the bot sat under planes because
		// the "real" enemy had none. Any other house owning aircraft now triggers the
		// air-defense response (SAM sites / AA guns + rocket soldiers). AScan bits are
		// rebuilt from live aircraft objects every scan pass, so this is as fresh as
		// the vanilla detection.
		{
			int anyair = 0;
			int anypad = 0;	// helipads / airstrips of OTHER houses = air CAPABILITY
			for (HousesType h = HOUSE_FIRST; h < HOUSE_COUNT; h++) {
				HouseClass const * hptr = HouseClass::As_Pointer(h);
				if (hptr == NULL || h == ID) continue;
				if (hptr->AScan != 0) {
					airthreat = true;
					anyair += hptr->CurAircraft;
				}
				// AIBoost 30.12 (user): a helipad / airstrip means the owner CAN spawn
				// planes/helis at any moment - treat it as an EARLY air threat so at
				// least one AA structure (SAM / AA gun) + rocket soldiers go up BEFORE
				// the first aircraft appears. The user's test placed a helipad for the
				// ally and the bot ignored it (AScan only sees actual aircraft). BScan
				// carries the building-type bits (< 32) and is rebuilt every
				// Recalc_Attributes pass, exactly like AScan. Real aircraft still scale
				// the response through airthreat_quantity; a pad alone only forces
				// prio >= 1 (see the air-defense block below).
				if (hptr->BScan & (STRUCTF_HELIPAD | STRUCTF_AIRSTRIP)) {
					airthreat = true;
					anypad++;
				}
			}
			airthreat_quantity = anyair;
			// AIBoost 30.12 rev.3 (user test 11:11): the OLD rising-edge log
			// (airthreat && !prev_airthreat) NEVER fired in the real test even though
			// the bot DID react (4x SAM Site DECISION/Production_Begun at 11:14-11:15,
			// right after the global Aircraft counter started climbing): vanilla
			// AI_CalcDynamics (~line 12753, "!Is_Ally(h) && hptr->AScan != 0") sets
			// the SAME airthreat member BEFORE this scan runs, so prev_airthreat was
			// already true and the announcement stayed silent - the test looked like a
			// non-trigger. Fix: one-shot sticky announcement that survives vanilla
			// having set the flag first, plus a per-house breakdown showing WHICH
			// house owns aircraft / pads (and whether the bot's OWN aircraft count,
			// via Is_Ally(self), which the 11:11 log could not answer).
			// AIBoost 30.12 rev.3.1: function-local static (NOT a HouseClass member)
			// so sizeof(HouseClass) stays identical to older builds - see the note in
			// HOUSE.H; a layout change AV-crashes save / battle-load files written
			// by an older DLL (raw per-object copy in TFixedIHeapClass::Load).
			static bool g_airthreat_announced[HOUSE_COUNT] = {};
			if (airthreat && !g_airthreat_announced[(int)ID]) {
				g_airthreat_announced[(int)ID] = true;
				if (AILog.IsEnabled()) {
					AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
						"AI_Building: AIR THREAT ACTIVE (one-shot): aircraft=%d pads=%d qty=%d house=%d",
						anyair, anypad, airthreat_quantity, (int)ID);
					for (HousesType h = HOUSE_FIRST; h < HOUSE_COUNT; h++) {
						HouseClass const * hp = HouseClass::As_Pointer(h);
						if (hp == NULL) continue;
						AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
							"AI_Building:   house=%d%s AScan=%08lX pad=%d CurAircraft=%d ally=%d",
							(int)h, (h == ID) ? " (SELF)" : "", hp->AScan,
							((hp->BScan & (STRUCTF_HELIPAD | STRUCTF_AIRSTRIP)) != 0) ? 1 : 0,
							(int)hp->CurAircraft, Is_Ally(h) ? 1 : 0);
					}
				}
			}
			// AIBoost 30.12 rev.3: throttled ground-truth snapshot (every 15 s) whenever
			// ANY house (self included) has aircraft or air pads. The 11:11 test ended
			// with the global Aircraft counter climbing 3->12 while no house logged
			// aircraft production and no AIR THREAT line appeared - this snapshot says
			// whose aircraft / pads those are on the next test (SELF line is always
			// logged as the baseline).
			static unsigned long last_air_snapshot = 0;
			unsigned long air_now = GetTickCount();
			if ((unsigned long)(air_now - last_air_snapshot) >= 15000u) {
				last_air_snapshot = air_now;
				bool air_relevant = airthreat;
				for (HousesType h = HOUSE_FIRST; h < HOUSE_COUNT && !air_relevant; h++) {
					HouseClass const * hp = HouseClass::As_Pointer(h);
					if (hp != NULL && (hp->AScan != 0 || (hp->BScan & (STRUCTF_HELIPAD | STRUCTF_AIRSTRIP)) != 0)) {
						air_relevant = true;
					}
				}
				if (air_relevant && AILog.IsEnabled()) {
					for (HousesType h = HOUSE_FIRST; h < HOUSE_COUNT; h++) {
						HouseClass const * hp = HouseClass::As_Pointer(h);
						if (hp == NULL) continue;
						bool hasair = (hp->AScan != 0 || (hp->BScan & (STRUCTF_HELIPAD | STRUCTF_AIRSTRIP)) != 0);
						if (h != ID && !hasair) continue;
						AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
							"AI_AirScan snapshot: house=%d%s AScan=%08lX pad=%d CurAircraft=%d ally=%d airthreat=%d",
							(int)h, (h == ID) ? " (SELF)" : "", hp->AScan,
							((hp->BScan & (STRUCTF_HELIPAD | STRUCTF_AIRSTRIP)) != 0) ? 1 : 0,
							(int)hp->CurAircraft, Is_Ally(h) ? 1 : 0, airthreat ? 1 : 0);
					}
				}
			}
		}

		//Lets do the build stuff:
		//Power
		// AIBoost 25.12 (user): stop the power-plant spam. BQuantity counts every power
		// plant this house has CREATED (mature + rising + still in production), so their
		// combined full output (POWR=+100, APWR=+200 per rules.ini) is the power the grid
		// will have once they are all up. A brownout persists for the seconds a plant takes
		// to rise, and the old condition re-queued a plant every tick during that window -
		// the 25.12 game stacked 4xAPWR (2000cr) while bankrupt when ONE would have covered
		// the deficit. Build another plant ONLY if a brownout AND even all created plants
		// together cannot cover the drain.
		int AIPotentialPower = (int)BQuantity[STRUCT_POWER] * 100
			+ (int)BQuantity[STRUCT_ADVANCED_POWER] * 200;
		if (Power <= Drain + AIPowerPlus && AIPotentialPower < Drain + AIPowerPlus) {
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
					"AI_Building power: house=%d power=%d drain=%d potential=%d powr=%d apwr=%d money=%ld",
					(int)ID, Power, Drain, AIPotentialPower, (int)BQuantity[STRUCT_POWER], (int)BQuantity[STRUCT_ADVANCED_POWER], (long)money);
			}
			// AIBoost 24.12 (user): the SIMPLE power plant is the early-game
			// backbone (cheap 2x2, 300 -> +100 power). But APWR must not turn
			// into dead code again (the 24.12 strict-order pass made it a
			// last-resort-only queue, and the 48MB action log showed ZERO
			// BUILDING=APWR vs 5 BUILDING=POWR): once the FIRST war factory is
			// up ("после первого завода"), the base draw grows and the bot takes
			// the advanced plant "по необходимости" - whenever the grid browns
			// out and it can pay (APWR: 500 -> +200 power, better
			// credits-per-power than the simple plant). Before the first
			// factory the old strict order stands (simple plant first), and the
			// old last resort (no power plant exists at all and the simple one
			// cannot be built / afforded) is kept.
			b = &BuildingTypeClass::As_Reference(STRUCT_POWER);
			bool canPower = Can_Build(b, ActLike) && b->Cost_Of() < money && (!(BQuantity[STRUCT_POWER] == 1 && Drain == 0)); //only second allowed if drain not 0

			BuildingTypeClass const * apwr = &BuildingTypeClass::As_Reference(STRUCT_ADVANCED_POWER);
			bool canAdvanced = Can_Build(apwr, ActLike) && apwr->Cost_Of() < money;
			bool factoryUp = (int)BQuantity[STRUCT_WEAP] >= 1;
			// AIBOOST 26.12: a REAL brownout (grid output below drain) must not
			// wait behind the CRITICAL pad / strategic chain - the 26.12 17:24
			// match ran 100 power vs 470 drain for minutes (zero APWR built) and
			// the brownout slowed every factory ("строит заметно медленнее").
			// True brownout -> CRITICAL; the mild "at the limit" case stays HIGH
			// so the anti-spam design of the potential-power test is preserved.
			UrgencyType powerUrgency = (Power < Drain) ? URGENCY_CRITICAL : URGENCY_HIGH;

			// AIBOOST 31.12 (user): match 18:04-18:09 - the bot took the APWR right
			// after the first war factory while a 300-credit POWR would have covered
			// the gap, draining the cash the tank queue needed. One simple plant adds
			// +100 power, so a gap of <= 100 (Drain - created-plant potential) takes
			// the cheap POWR; the APWR keeps its 26.12 slot (after the first factory,
			// real gap) for deficits a simple plant cannot close, and stays the
			// choice whenever the POWR itself cannot be built / afforded.
			bool powrCoversGap = canPower && ((Drain - AIPotentialPower) <= 100);

			if (canAdvanced && factoryUp && Drain != 0 && !powrCoversGap) {
				// After the first war factory + brownout + affordable + the simple
				// plant cannot close the gap -> APWR.
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					*choiceptr = BuildChoiceClass(powerUrgency, apwr->Type);
				}
			}
			else if (canPower) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					*choiceptr = BuildChoiceClass(powerUrgency, b->Type);
				}
			}
			else if (canAdvanced && ((int)BQuantity[STRUCT_POWER] + (int)BQuantity[STRUCT_ADVANCED_POWER] == 0)) {
				// Last resort (kept): no power plant exists yet and the simple
				// one cannot be built / afforded.
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					*choiceptr = BuildChoiceClass(URGENCY_HIGH, apwr->Type);
				}
			}
		}

		//dog house
		// AIBoost rigid build order: the kennel is an "everything else" (DONE-phase)
		// structure. Ungated it competed with power/barracks/refinery for money in
		// the early phases and, once cash ran dry, became the perpetual
		// build->sell->rebuild loop (AI_Raise_Money sells the kennel first) -
		// the "back and forth" kennel spam of the 24.12 13:44 game (one KENN
		// every ~3s). Gate re-enabled: the kennel is queued only after the whole
		// ordered buildout (power / barracks / refinery / factory / dock / ...).
		if (BQuantity[STRUCT_KENNEL] < AIDogKennelLimit && !AI_BuildOrderBlocked(STRUCT_KENNEL)) {
			b = &BuildingTypeClass::As_Reference(STRUCT_KENNEL);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					*choiceptr = BuildChoiceClass(BQuantity[STRUCT_KENNEL] < 1 ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
				}
			}
		}

		//Soviet barracks
		// AIBoost rigid build order: only the FIRST barracks belongs to phase 2;
		// further barracks wait for the whole ordered buildout (DONE) so they can
		// never starve the refinery / factory / dock phases ("4 barracks, no ore").
		if (BQuantity[STRUCT_BARRACKS] < AIBarracksLimit && !AI_BuildOrderBlocked(STRUCT_BARRACKS)) {
			b = &BuildingTypeClass::As_Reference(STRUCT_BARRACKS);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					prio = 1;
					if (AIPersonalStrategyMode == 5 && BQuantity[STRUCT_REFINERY] > 0) { //infantry rush
						prio = AIBarracksLimit;
					}
					*choiceptr = BuildChoiceClass(BQuantity[STRUCT_BARRACKS] < prio ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
				}
			}
		}

		//Allied tent
		// AIBoost rigid build order: same gate as the barracks above - only the
		// first tent in phase 2, the rest wait for the ordered buildout to finish.
		if (BQuantity[STRUCT_TENT] < AIBarracksLimit && !AI_BuildOrderBlocked(STRUCT_TENT)) {
			b = &BuildingTypeClass::As_Reference(STRUCT_TENT);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					prio = 1;
					if (AIPersonalStrategyMode == 5 && BQuantity[STRUCT_REFINERY] > 0) { //infantry rush
						prio = AIBarracksLimit;
					}
					*choiceptr = BuildChoiceClass(BQuantity[STRUCT_TENT] < prio ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
				}
			}
		}

		// AIBoost: stale-flag recovery. IsTiberiumShort means "no ore in reach";
		// if the house has a refinery but zero harvesters it can neither mine nor
		// re-scan, so the flag would deadlock income forever (extra harvesters are
		// only produced while the flag is clear). Clear it and let production resume.
		// if (IsTiberiumShort && BQuantity[STRUCT_REFINERY] > 0 && UQuantity[UNIT_HARVESTER] == 0) {
			// IsTiberiumShort = false;
		// }
		// AIBoost 25.12 (user): the two IsTiberiumShort fixes above were committed
		// commented-out (e3994b39), so the flag latched on the first failed harvester
		// scan and NEVER cleared. Latched + credits < 2000 => Check_Raise_Money fires
		// URGENCY_LOW every tick => AI_Raise_Money sells the KENN (first on the sell
		// list) => AI_Building sees BQuantity[KENN]==0 and rebuilds it: the 25.12
		// 20:47 game ran 55x build->sell->rebuild (~2s per cycle) and burned the bot
		// bankrupt - 2 tanks in 7 minutes. Both resets are re-enabled below / in
		// UnitClass::AI; the sell paths now log so the churn is verifiable.
		if (IsTiberiumShort && BQuantity[STRUCT_REFINERY] > 0 && UQuantity[UNIT_HARVESTER] == 0) {
			IsTiberiumShort = false;
		}

		//refinery
		// AIBoost 26.12 (user): ECONOMY FLOOR - the refinery count scales with the
		// war factories (AI_Economy_RefineryFloor = min(AIRefineryLimit, 1 + WEAP))
		// and is strategy-independent: BELOW the floor the economy always wins (no
		// TANK_RUSH cap, no harvester-match stop), ABOVE the floor never queue
		// another while harvesters already match the refinery count. The old rules
		// (26.12: TANK_RUSH hard cap REFINERY>=2, else stop at >1 when harvesters
		// match) let the 26.12 16:10 match run ONE refinery for the whole game:
		// 42 Longbows + 40 tanks + 7 helipads vs a single harvester, credits 0
		// from minute 7 on - the bot "built nothing" because nothing was affordable.
		bool aibRefineryOk = BQuantity[STRUCT_REFINERY] < AIRefineryLimit
			&& !AI_BuildOrderBlocked(STRUCT_REFINERY);
		// AIBOOST 26.12 (user): "вместо оре трака надо ставить ор фактори" - the old
		// "harvesters cover the quota (2 per refinery)" stop is gone. Harvesters are
		// no longer queued at the war factory; each completed refinery hands out one
		// free harvester (Grand_Opening), so the refinery line IS the income. Above
		// the economy floor refineries keep queueing until AIRefineryLimit (the rule
		// cap) or !IsTiberiumShort (no ore in reach) stops them - the 2*PROC parity
		// test can never be met under the free-harvester doctrine and would only
		// confuse the queue.
		if (aibRefineryOk) {
			b = &BuildingTypeClass::As_Reference(STRUCT_REFINERY);
			if (Can_Build(b, ActLike) && (money > b->Cost_Of() || hasincome) && !IsTiberiumShort) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					prio = ConstrYardCount; //On deploy increase so new base has this too
					if ((int)BQuantity[STRUCT_TENT] + BQuantity[STRUCT_BARRACKS] > 0) {
						prio = prio + 1;
					}
					if ((int)BQuantity[STRUCT_WEAP] > 0) {
						prio = prio + 1;
					}
					if ((int)BQuantity[STRUCT_WEAP] > 2) {
						prio = prio + 1;
					}
					if ((int)BQuantity[STRUCT_RADAR] > 0) {
						prio = prio + 1;
						if (airthreat) {
							prio = prio + 1;
						}
						if (AIDetectedNavalWar) {
							prio = prio + 1;
						}
					}
					if ((BQuantity[STRUCT_ADVANCED_TECH] + BQuantity[STRUCT_SOVIET_TECH]) > 0) {
						prio = prio + 1;
					}
					if (AIPersonalStrategyMode > 2 && BQuantity[STRUCT_REPAIR] == 0) {
						prio = 2; //We rush till we have all factores to rush with (after this the AI builds a Repair Depot)
					}
					// AIBOOST 26.12: below the economy floor the refinery is CRITICAL -
					// it wins the CRITICAL tie-break before silo / war factory / any
					// strategic target (see the selection block), so income recovers
					// first no matter what the LLM strategy demands.
					*choiceptr = BuildChoiceClass(
						(int)BQuantity[STRUCT_REFINERY] < AI_Economy_RefineryFloor() ? URGENCY_CRITICAL
						: (BQuantity[STRUCT_REFINERY] < prio ? URGENCY_HIGH : URGENCY_MEDIUM), b->Type);
				}
			}
		}

		//pillbox
		// AIBoost rigid build order: pillboxes are "everything else" - queued only
		// after the whole ordered buildout (DONE phase). Ungated they ate the
		// opening cash and fed the build->sell->rebuild loop.
		if (BQuantity[STRUCT_PILLBOX] < AIPillBoxLimit && !AI_BuildOrderBlocked(STRUCT_PILLBOX)) {
			b = &BuildingTypeClass::As_Reference(STRUCT_PILLBOX);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
			// if (Can_Build(b, ActLike) && (b->Cost_Of() < money)) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					prio = 1 + ConstrYardCount; //On deploy increase so new base has this too
					if ((int)BQuantity[STRUCT_REFINERY] > 1) {
						prio += 2;
					}
					if ((BQuantity[STRUCT_ADVANCED_TECH] + BQuantity[STRUCT_SOVIET_TECH]) > 0) {
						prio += 2;
					}
					if (BQuantity[STRUCT_MSLO] > 0) {
						prio += 2;
					}
					if (AIPersonalStrategyMode > 2 && AIPersonalStrategyMode < 7) {
						//We have a rush tactic, no defense at high prio
						prio = 1;
					}
					*choiceptr = BuildChoiceClass(BQuantity[STRUCT_PILLBOX] < prio ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
				}
			}
		}

		//camo pillbox
		// AIBoost rigid build order: same gate as the pillbox above - DONE phase only.
		if (BQuantity[STRUCT_CAMOPILLBOX] < AICamoPillBoxLimit && !AI_BuildOrderBlocked(STRUCT_CAMOPILLBOX)) {
			b = &BuildingTypeClass::As_Reference(STRUCT_CAMOPILLBOX);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
			// if (Can_Build(b, ActLike) && (b->Cost_Of() < money)) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					prio = ConstrYardCount; //On deploy increase so new base has this too
					if ((int)BQuantity[STRUCT_REFINERY] > 1) {
						prio += 1;
					}
					if ((BQuantity[STRUCT_ADVANCED_TECH] + BQuantity[STRUCT_SOVIET_TECH]) > 0) {
						prio += 1;
					}
					if (BQuantity[STRUCT_MSLO] > 0) {
						prio += 1;
					}
					if (AIPersonalStrategyMode > 2 && AIPersonalStrategyMode < 7) {
						//We have a rush tactic, no defense at high prio
						prio = 1;
					}
					*choiceptr = BuildChoiceClass(BQuantity[STRUCT_CAMOPILLBOX] < prio ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
				}
			}
		}

		//flame turret
		// AIBoost rigid build order: flame turrets are "everything else" - DONE phase
		// only, then capped at 3 until the second refinery proves the economy
		// ("2-3 max at the start, the rest later"). This kills both the early
		// flame-turret spam and the build->sell->rebuild loop (AI_Raise_Money
		// sold them, the chain re-queued).
		int flameCap = AIFlameTurretLimit;
		if ((int)BQuantity[STRUCT_REFINERY] < 2 && flameCap > 3) flameCap = 3;
		if ((int)BQuantity[STRUCT_FLAME_TURRET] < flameCap && !AI_BuildOrderBlocked(STRUCT_FLAME_TURRET)) {
			b = &BuildingTypeClass::As_Reference(STRUCT_FLAME_TURRET);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
			// if (Can_Build(b, ActLike) && (b->Cost_Of() < money)) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					prio = 2 + ConstrYardCount; //On deploy increase so new base has this too
					if ((int)BQuantity[STRUCT_REFINERY] > 1) {
						prio += 3;
					}
					if ((BQuantity[STRUCT_ADVANCED_TECH] + BQuantity[STRUCT_SOVIET_TECH]) > 0) {
						prio += 3;
					}
					if (BQuantity[STRUCT_MSLO] > 0) {
						prio += 3;
					}
					if (AIPersonalStrategyMode > 2 && AIPersonalStrategyMode < 7) {
						//We have a rush tactic, no defense at high prio
						prio = 1;
					}
					*choiceptr = BuildChoiceClass(BQuantity[STRUCT_FLAME_TURRET] < prio ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
				}
			}
		}

		//Superweapons test, need to change rules.ini techlevel and prerequisite to work
		//Put timer to minimum to test faster
		//Iron curtain
		if (1 == 0) {
			if (BQuantity[STRUCT_IRON_CURTAIN] < AIIronCurtainLimit) {
				b = &BuildingTypeClass::As_Reference(STRUCT_IRON_CURTAIN);
				if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome) && Power_Fraction() >= 1) {
					choiceptr = BuildChoice.Alloc();
					if (choiceptr != NULL) {
						*choiceptr = BuildChoiceClass(URGENCY_HIGH, b->Type);
					}
				}
			}

			//Chronosphere
			if (BQuantity[STRUCT_CHRONOSPHERE] < AIChronosphereLimit) {
				b = &BuildingTypeClass::As_Reference(STRUCT_CHRONOSPHERE);
				if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome) && Power_Fraction() >= 1) {
					choiceptr = BuildChoice.Alloc();
					if (choiceptr != NULL) {
						*choiceptr = BuildChoiceClass(URGENCY_HIGH, b->Type);
					}
				}
			}
		}

		//warfactory
		// AIBoost rigid build order: a second factory waits for phase 8 (after the dock,
		// the second refinery and the repair bay); the first one (or a rebuild after loss)
		// is never gated.
		if (BQuantity[STRUCT_WEAP] < AIWarFactoryLimit && !AI_BuildOrderBlocked(STRUCT_WEAP)) {
			b = &BuildingTypeClass::As_Reference(STRUCT_WEAP);
			// SPEC 2027-01-01 (match 11:00 fix): the 2nd+ war factory needs REAL
			// credits with a buffer, not just running income. The naval branch
			// doubled the limit (2 x IncreaseLimit = 4) while the SS spam drained
			// the wallet; the bot queued 4 factories into a starving economy and
			// ended up selling its own buildings for cash (AI_Raise_Money).
			bool factoryAffordable = (BQuantity[STRUCT_WEAP] < 1)
				? (money > b->Cost_Of() || hasincome)
				: (money >= (long)b->Cost_Of() + 2000);
			if (Can_Build(b, ActLike) && factoryAffordable) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					prio = ConstrYardCount; //On deploy increase so new base has this too
					if (BQuantity[STRUCT_RADAR] > 0) {
						prio += 1;
					}
					if ((BQuantity[STRUCT_ADVANCED_TECH] + BQuantity[STRUCT_SOVIET_TECH]) > 0) {
						prio += 1;
					}
					if (AIPersonalStrategyMode == 6) { //tank rush
						if (BQuantity[STRUCT_REFINERY] == 1) {
							prio = 2;
						}
						if (BQuantity[STRUCT_REFINERY] > 1) {
							prio = AIWarFactoryLimit;
						}
					}
					if (Rule.AIStrategyMode == 3) { //Naval War by .ini file
						prio = 1;
					}
					// A missing war factory is CRITICAL (right after the silo): tanks and
					// harvesters need it. Deferred while the grid browns out so power wins.
					if (BQuantity[STRUCT_WEAP] == 0 && Power > Drain + AIPowerPlus) {
					// AIBoost tank spam (24.12): the SECOND factory is CRITICAL too - it
					// must outrank the flame turrets / tesla coils / repair bay (HIGH) and
					// take the construction yard the moment the first factory lands, so the
					// bot starts spamming tanks instead of stalling on defenses. Same
					// brownout guard as the first factory. Rush doctrines with a factory
					// limit of 0 (modes 3/4/5) never reach this block; mode 6 (tank rush,
					// limit 5) wants exactly this.
					// if ((BQuantity[STRUCT_WEAP] == 0
						// || (BQuantity[STRUCT_WEAP] == 1 && AIWarFactoryLimit > 1))
						// && Power > Drain + AIPowerPlus) {
						*choiceptr = BuildChoiceClass(URGENCY_CRITICAL, b->Type);
					} else {
						*choiceptr = BuildChoiceClass(BQuantity[STRUCT_WEAP] < prio ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
					}
				}
			}
		}

		//Naval stuff
		// REMOVED (vanilla triggers): strategy modes 2/3 no longer queue docks on
		// their own. A dock is queued only when AIDetectedNavalWar is true - which
		// now comes from the LLM useNavy decision (or the explicit AISpeedRush=1
		// INI mode) - or directly from the LLM demand below.
		bool LetsDoNaval = false;
		LetsDoNaval = (AIDetectedNavalWar && Percent_Chance(50));
		// LLM useNavy decision (use_navy / only_navy): a dock MUST be built - no
		// coin flip involved, and the first shipyard/sub pen gets top priority.
		bool LLMDemandsDock = (AILLMNavyDecision == LLM_NAVY_USE || AILLMNavyDecision == LLM_NAVY_ONLY);
		// Radar tactic plan (one-shot, USSR): a rank-1 NAVAL_PUSH demands the dock
		// (sub pen) even when the one-time useNavy analysis said "ground_only" -
		// otherwise the sub pen could never go up after the radar (SPEC R5).
		// Soviet houses only: the plan is a Soviet tactic.
		// if (!LLMDemandsDock && LLMStrategist_RadarPlanActive() &&
			// LLMStrategist_RadarPlanRank(RADAR_TACTIC_NAVAL_PUSH) == 1 &&
			// (ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD)) {
			// LLMDemandsDock = true;
		// }
		if (!LetsDoNaval && LLMDemandsDock) {
			LetsDoNaval = true;
		}
		// --- AIBoost: naval dock access (ore-silo chain + MCV fallback) ------------------
		// The LLM may demand a dock, but a dock needs a water-adjacent cell inside the base
		// zones. When water is too far, run the expansion state machine: walk a chain of
		// ore silos toward the nearest water (AI_Building queues them below and
		// Find_Build_Location biases their placement); if that fails, route the MCV to
		// deploy at the water (or queue building one). AINavalDockAccessible gates the
		// dock queue + decision priority.
		bool naval_soviet = (ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD);
		StructType naval_dock_type = naval_soviet ? STRUCT_SUB_PEN : STRUCT_SHIP_YARD;
		if (LLMDemandsDock) {
			AI_Naval_Expansion(naval_dock_type);
			// Keep the chain walking: queue an ore silo so one actually gets built.
			// Only while the rigid build order has reached the dock phase (5): before
			// that the economy buildings (refinery / barracks / factory) must win the
			// queue, otherwise the chain starves the refinery and income dies.
			// AIBOOST 26.12: these chain silos are EXEMPT from the silo deferral pause
			// (AISiloPauseBuildings) - they are the dock water-path mechanism, not
			// storage demand (user: "если это не механизм дорожки к воде для дока").
			if (AINavalChainActive && !AINavalChainFailed && !AINavalGiveUp && AI_Build_Order_Phase() == 5) {
				// Chain building = ore silo: cheap (no credit drain), power-free and
				// always placeable. The old APWR/POWER chain drained the credits the
				// dock itself needs and its placement oscillated back and forth.
				BuildingTypeClass const * silo = &BuildingTypeClass::As_Reference(STRUCT_STORAGE);
				if (Can_Build(silo, ActLike) && (silo->Cost_Of() <= money || hasincome)) {
					choiceptr = BuildChoice.Alloc();
					if (choiceptr != NULL) {
						*choiceptr = BuildChoiceClass(URGENCY_HIGH, silo->Type);
					}
				}
			}
		} else if (AINavalChainActive || AINavalChainFailed || AINavalMCVDeployMode || AINavalBuildMCV || AINavalMCVPending || AINavalDockQueued || AINavalChainCount > 0 || AINavalChainAttempts > 0 || AINavalChainGoal != 0) {
			// LLM no longer demands a dock: stop the expansion.
			Naval_Chain_Reset("llm no longer demands dock");
		}
		// One-time per house: shows in the log whether the naval decision actually
		// leads to a dock (shipyard / sub pen) being queued for construction.
		static bool navy_queued_logged[HOUSE_COUNT] = { 0 };
		if (LetsDoNaval) {
			prio = 2;
			if (AIPersonalStrategyMode == 3 && BQuantity[STRUCT_REFINERY] > 1) { //Naval rush!!!
				prio = AINavalLimit;
			}
			if (AIPersonalStrategyMode > 1) { //Other rush, no high prio for this type
				prio = 1;
			}
			// Each faction only queues its own dock: the shipyard is Allied-only and
			// the sub pen Soviet-only. Can_Build() skips the ownership check for
			// computer houses, so gate it here explicitly - otherwise a Soviet house
			// would queue an Allied shipyard it can never use (and could stall its
			// whole construction AI on failed placement).
			bool soviet_faction = (ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD);
			// AIBOOST 26.12: hard cap - at most 2 docks regardless of the doctrine
			// limit (the 26.12 15:04 match rebuilt the shipyard 11 times; every
			// extra dock is credits the economy floor needs).
			int aibDockCap = (AINavalLimit < 2) ? AINavalLimit : 2;
			//naval allies (skip while the type is banned after repeated placement failures)
			// AIBoost rigid build order: while the LLM demands the dock, it is only queued
			// once phases 1-4 (power / barracks / refinery / factory) are complete.
			if (!soviet_faction && BQuantity[STRUCT_SHIP_YARD] < aibDockCap && !Is_Build_Banned(STRUCT_SHIP_YARD) && (!LLMDemandsDock || (AINavalDockAccessible && !AI_BuildOrderBlocked(naval_dock_type)))) {
				b = &BuildingTypeClass::As_Reference(STRUCT_SHIP_YARD);
				if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
					choiceptr = BuildChoice.Alloc();
					if (choiceptr != NULL) {
						*choiceptr = BuildChoiceClass((LLMDemandsDock || BQuantity[STRUCT_SHIP_YARD] < prio) ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
						// AIBoost: remember the dock is queued so the naval chain waits
						// for it instead of restarting behind it (see AI_Naval_Expansion).
						// The tick is set ONLY on the false->true transition: re-arming
						// it on every re-queue of a phantom dock (queued, never placed)
						// kept the 240s stale timer from ever firing and froze the naval
						// chain / dock build-order phase for the whole match (24.12 15:24).
						if (!AINavalDockQueued) {
							AINavalDockQueued = true;
							AINavalDockQueuedTick = GetTickCount();
						}
						if ((int)ID >= 0 && (int)ID < HOUSE_COUNT && !navy_queued_logged[(int)ID]) {
							navy_queued_logged[(int)ID] = true;
							char logbuf[256];
							sprintf_s(logbuf, sizeof(logbuf), "house %d: naval factory QUEUED for build (shipyard) - useNavy=%d AIDetectedNavalWar=%d strategy_mode=%d AINavalLimit=%d",
								(int)ID, AILLMNavyDecision, AIDetectedNavalWar ? 1 : 0, AIPersonalStrategyMode, AINavalLimit);
							LLMStrategy_Log(logbuf);
							if (AILog.IsEnabled()) {
								AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY, "%s", logbuf);
							}
						}
					}
				}
			}
			//naval soviet (skip while the type is banned after repeated placement failures)
			// AIBoost rigid build order: while the LLM demands the dock, it is only queued
			// once phases 1-4 (power / barracks / refinery / factory) are complete.
			if (soviet_faction && BQuantity[STRUCT_SUB_PEN] < aibDockCap && !Is_Build_Banned(STRUCT_SUB_PEN) && (!LLMDemandsDock || (AINavalDockAccessible && !AI_BuildOrderBlocked(naval_dock_type)))) {
				b = &BuildingTypeClass::As_Reference(STRUCT_SUB_PEN);
				if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
					choiceptr = BuildChoice.Alloc();
					if (choiceptr != NULL) {
						*choiceptr = BuildChoiceClass((LLMDemandsDock || BQuantity[STRUCT_SUB_PEN] < prio) ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
						// AIBoost: remember the dock is queued so the naval chain waits
						// for it instead of restarting behind it (see AI_Naval_Expansion).
						// The tick is set ONLY on the false->true transition: re-arming
						// it on every re-queue of a phantom dock (queued, never placed)
						// kept the 240s stale timer from ever firing and froze the naval
						// chain / dock build-order phase for the whole match (24.12 15:24).
						if (!AINavalDockQueued) {
							AINavalDockQueued = true;
							AINavalDockQueuedTick = GetTickCount();
						}
						if ((int)ID >= 0 && (int)ID < HOUSE_COUNT && !navy_queued_logged[(int)ID]) {
							navy_queued_logged[(int)ID] = true;
							char logbuf[256];
							sprintf_s(logbuf, sizeof(logbuf), "house %d: naval factory QUEUED for build (sub_pen) - useNavy=%d AIDetectedNavalWar=%d strategy_mode=%d AINavalLimit=%d",
								(int)ID, AILLMNavyDecision, AIDetectedNavalWar ? 1 : 0, AIPersonalStrategyMode, AINavalLimit);
							LLMStrategy_Log(logbuf);
							if (AILog.IsEnabled()) {
								AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY, "%s", logbuf);
							}
						}
					}
				}
			}
		}

		//gun turret
		// AIBoost rigid build order: DONE phase only (same gate as the pillbox).
		if (BQuantity[STRUCT_TURRET] < AITurretGunLimit && !AI_BuildOrderBlocked(STRUCT_TURRET)) {
			b = &BuildingTypeClass::As_Reference(STRUCT_TURRET);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
			// if (Can_Build(b, ActLike) && (b->Cost_Of() < money)) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					prio = 3 + ConstrYardCount; //On deploy increase so new base has this too
					if ((int)BQuantity[STRUCT_REFINERY] > 1) {
						prio += 4;
					}
					if ((BQuantity[STRUCT_ADVANCED_TECH] + BQuantity[STRUCT_SOVIET_TECH]) > 0) {
						prio += 4;
					}
					if (BQuantity[STRUCT_MSLO] > 0) {
						prio += 4;
					}
					if (AIPersonalStrategyMode > 2 && AIPersonalStrategyMode < 7) {
						//We have a rush tactic, defense at lower prio
						prio = 1;
					}
					*choiceptr = BuildChoiceClass(BQuantity[STRUCT_TURRET] < prio ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
				}
			}
		}

		//tesla
		// AIBoost rigid build order: DONE phase only (same gate as the pillbox).
		if (BQuantity[STRUCT_TESLA] < AITeslaGunLimit && !AI_BuildOrderBlocked(STRUCT_TESLA)) {
			b = &BuildingTypeClass::As_Reference(STRUCT_TESLA);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome) && Power_Fraction() >= 1) {
			// if (Can_Build(b, ActLike) && (b->Cost_Of() < money) && Power_Fraction() >= 1) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					prio = 2 + ConstrYardCount; //On deploy increase so new base has this too
					if ((int)BQuantity[STRUCT_REFINERY] > 1) {
						prio += 3;
					}
					if ((BQuantity[STRUCT_ADVANCED_TECH] + BQuantity[STRUCT_SOVIET_TECH]) > 0) {
						prio += 3;
					}
					if (BQuantity[STRUCT_MSLO] > 0) {
						prio += 3;
					}
					if (AIPersonalStrategyMode > 2 && AIPersonalStrategyMode < 7) {
						//We have a rush tactic, defense at lower prio
						prio = 1;
					}
					*choiceptr = BuildChoiceClass(BQuantity[STRUCT_TESLA] < prio ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
				}
			}
		}

		//repair bay
		// AIBoost rigid build order: the repair bay (phase 7, Service Depot / MCV prereq)
		// waits for the dock and the second refinery.
		// AIBOOST 31.12 (user follow-up): under a ground rush the depot waits for
		// the tank accumulation and never appears on small maps
		// (AI_ExpansionChainAllowed); phase 8 of the build order defers with it,
		// so PROC#4 / WEAP#2 are not held hostage by the deferred chain.
		if (BQuantity[STRUCT_REPAIR] < AIRepairBayLimit && !AI_BuildOrderBlocked(STRUCT_REPAIR)
			&& AI_ExpansionChainAllowed()) {
			b = &BuildingTypeClass::As_Reference(STRUCT_REPAIR);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					*choiceptr = BuildChoiceClass(BQuantity[STRUCT_REPAIR] < 1 ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
				}
			}
		}

		//radar
		// AIBoost rigid build order: radar (and everything air/tech) waits for the dock
		// phase and the rest of the ordered buildout (phase 9 = last).
		// AIBoost 25.12 (user): under the ground-rush default / pure tank rush the
		// radar starts the tech-centre/helipad/Chinook chain that starved the tank
		// spam in the 25.12 22:33 match. Radar waits for an air/tech directive.
		if (BQuantity[STRUCT_RADAR] < 1 && !AI_BuildOrderBlocked(STRUCT_RADAR)
			&& !LLMStrategist_GroundRushActive()) {
			b = &BuildingTypeClass::As_Reference(STRUCT_RADAR);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome) && Power_Fraction() >= 1) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					*choiceptr = BuildChoiceClass(URGENCY_HIGH, b->Type);
				}
			}
		}

		//airstrip
		// Only expand airstrips when the air-wing gate is open. If MiGs already
		// exist without a strip (e.g. one was destroyed), parity still builds one.
		// AIBoost rigid build order: airstrip expansion waits for the dock phase and
		// the rest of the ordered buildout; parity repair (planes without a landing
		// spot would crash) bypasses the gate.
		bool stripParityShort = ((int)AQuantity[AIRCRAFT_MIG] > (int)BQuantity[STRUCT_AIRSTRIP]);
		// AIBoost test flag (DisableSovietPlanes=true): no airstrip expansion - the
		// strip only exists for the MiG wing; parity repair (pre-placed MiGs needing
		// a landing spot) still works.
		if (BQuantity[STRUCT_AIRSTRIP] < AIAirstripLimit && ((airWingExpand && !Rule.AITestDisableSovietPlanes) || stripParityShort)
			&& (!AI_BuildOrderBlocked(STRUCT_AIRSTRIP) || stripParityShort)) {
			b = &BuildingTypeClass::As_Reference(STRUCT_AIRSTRIP);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					prio = 1;
					if (airWingExpand && (BQuantity[STRUCT_STORAGE] > 0 || BQuantity[STRUCT_MSLO] > 0 || AIPersonalStrategyMode == 4 || stripParityShort)) {
						prio = AIAirstripLimit; // economy/army gate open: build the wing infrastructure promptly
					} else if (stripParityShort) {
						prio = (int)AQuantity[AIRCRAFT_MIG];
					}
					*choiceptr = BuildChoiceClass(BQuantity[STRUCT_AIRSTRIP] < prio ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
				}
			}
		}

		//helipad allied
		// AIBoost rigid build order: helipad expansion waits for the dock phase and the
		// rest of the ordered buildout; parity repair (planes without a landing spot
		// would crash) bypasses the gate.
		bool helipadParityShort = ((int)AQuantity[AIRCRAFT_LONGBOW] + (int)AQuantity[AIRCRAFT_TRANSPORT] > (int)BQuantity[STRUCT_HELIPAD]);
		// AIBoost 25.12 (user): no helipad under the ground-rush doctrine - this
		// gate (a lone pillbox was enough) built the 25.12 22:33 helipad BEFORE
		// the first LLM directive and started the pointless Chinook chain.
		// AIBoost 26.12 (user): island maps are the exception - bases separated by
		// water need the Chinook capability even while the directive reads
		// TANK_RUSH (the ground wave cannot cross, so the drop is the win path).
		// AIBoost test flags: the air-combat term only feeds the Allied Longbow wing
		// (DisableAlliedHelicopters), the Chinook/Tanya terms and the water-separated
		// drop route only feed the drop tactic (DisableTanyaDrop).
		// SPEC 2027-01-01 (user, match 01.01 01:39): Soviet houses NEVER use this
		// allied pad gate - the 01:39 match (USSR house 13) built 4 helipads
		// through it (WantsAirCombat + WantsTanyaDrop + water-separated, cap
		// AIHelipadAlliedLimit >= 3) while the agreed doctrine is ONE Soviet
		// support pad (the cap-1 gate below). User: "для ссср только одна нужна".
		bool aibAlliedPadGate = !(ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD);
		if (aibAlliedPadGate &&
			((BQuantity[STRUCT_CAMOPILLBOX] + BQuantity[STRUCT_PILLBOX]) > 0 ||
			(!Rule.AITestDisableAlliedHelicopters && LLMStrategist_WantsAirCombat()) ||
			(!Rule.AITestDisableTanyaDrop && (LLMStrategist_WantsChinookTanya() || LLMStrategist_WantsTanyaDrop())) ||
			(!Rule.AITestDisableTanyaDrop && LLMStrategist_BasesWaterSeparated(this)))
			&& !LLMStrategist_GroundRushActive()
			&& BQuantity[STRUCT_HELIPAD] < AIHelipadAlliedLimit
			&& (!AI_BuildOrderBlocked(STRUCT_HELIPAD) || helipadParityShort)) {

			b = &BuildingTypeClass::As_Reference(STRUCT_HELIPAD);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
				prio = 2;
				if (BQuantity[STRUCT_STORAGE] > 0 || BQuantity[STRUCT_MSLO] > 0 || (AIPersonalStrategyMode == 4 && BQuantity[STRUCT_REFINERY] > 1)
					|| LLMStrategist_WantsAirCombat() || LLMStrategist_WantsChinookTanya() || LLMStrategist_WantsTanyaDrop()) { // 4 = air rush
					prio = AIHelipadAlliedLimit; // we have all type of buldings and/or a lot of cash, so lets build the rest as soon as possible
				}
				*choiceptr = BuildChoiceClass(BQuantity[STRUCT_HELIPAD] < prio ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
				}
			}
		}

		//helipad soviet
		// Soviet air combat uses the airstrip MiG wing; the helipad is only a single
		// support pad for the Chinook/Hind (Tanya drop). Cap it at 1 regardless of
		// IncreaseLimit or LLM air-combat flags.
		// AIBoost rigid build order: waits for the dock phase; parity repair bypasses.
		// AIBoost 24.12 (user): while the LLM runs a pure ground rush (TANK_RUSH /
		// TANYA_GROUND / HUNT_HARVESTERS) the helipad must NOT queue - the
		// WEAP>0 trigger below spent the opening cash on HPAD+Chinook while the
		// enemy out-spammed the bot with tanks (24.12 21:28 match). The pad chain
		// resumes when the strategist picks TANYA_DROP (large / water-separated
		// map or bypassing a tank wall) or any air strategy.
		// AIBoost test flag (DisableTanyaDrop=true): this single Soviet support pad
		// exists only for the Chinook/Hind drop - no pad without the tactic.
		if (!Rule.AITestDisableTanyaDrop
			&& !LLMStrategist_GroundRushActive()
			&& (BQuantity[STRUCT_FLAME_TURRET] > 0 || BQuantity[STRUCT_WEAP] > 0 ||
			LLMStrategist_WantsChinookTanya() || LLMStrategist_WantsTanyaDrop())
			&& BQuantity[STRUCT_HELIPAD] < 1
			&& (!AI_BuildOrderBlocked(STRUCT_HELIPAD) || helipadParityShort)) {

			b = &BuildingTypeClass::As_Reference(STRUCT_HELIPAD);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					*choiceptr = BuildChoiceClass(URGENCY_HIGH, b->Type);
				}
			}
		}

		//air defense
		if (airthreat || airthreat_quantity > 0) {
			//Enemy has air, build air defense: minimal 1/6th of normal limit, and if more enemy air units, make this amount at high priority.
			prio = (int)(AIAirdefenseLimit / 6);
			if (BQuantity[STRUCT_STORAGE] > 0 || BQuantity[STRUCT_MSLO] > 0) {
				prio = AIAirdefenseLimit; // we have all type of buldings and/or a lot of cash, so lets build the rest as soon as possible
			}
			if (airthreat_quantity > AIAirdefenseLimit && Rule.AIAllowDynamicBaseGrow) {
				prio = airthreat_quantity; // enemy has more than limit and we are allowed to use dynamic, so grow more
			}
			// AIBoost 30.12 (user): an active air threat must always produce at least
			// ONE AA structure - the dynamic limit can collapse to 0 in some strategy
			// modes (AIAirdefenseLimit=0) and then `BQuantity < prio` was never true,
			// so the bot never answered the planes at all.
			if (airthreat && prio < 1) {
				prio = 1;
			}

			// AIBoost 30.12 rev.3: throttled AA-state line (every 15 s while the threat
			// is active). The 11:11 test queued 4x SAM Site but the log could not tell
			// whether any of them COMPLETED - BQuantity[SAM]/[AAGUN] count every
			// created building of this type (mature + rising + in production, see
			// HouseClass::Production_Begun / Set_Building), so this line shows both the
			// completion progress and the exact gating values (prio vs BQuantity,
			// money, Can_Build) whenever the bot is / is not queueing AA.
			static unsigned long last_aa_state = 0;
			unsigned long aa_now = GetTickCount();
			if ((unsigned long)(aa_now - last_aa_state) >= 15000u && AILog.IsEnabled()) {
				last_aa_state = aa_now;
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
					"AI_AirDefense state: house=%d SAM=%d AAGUN=%d prio=%d limit=%d qty=%d money=%d canSAM=%d canAAGUN=%d",
					(int)ID, (int)BQuantity[STRUCT_SAM], (int)BQuantity[STRUCT_AAGUN], prio,
					(int)AIAirdefenseLimit, airthreat_quantity, money,
					(int)Can_Build(&BuildingTypeClass::As_Reference(STRUCT_SAM), ActLike),
					(int)Can_Build(&BuildingTypeClass::As_Reference(STRUCT_AAGUN), ActLike));
			}

			// AIBoost 30.12 (user): with an active air threat AA must NOT wait for the
			// rigid build order (DONE phase) - planes overhead are an emergency.
			if (BQuantity[STRUCT_SAM] < prio && (airthreat || !AI_BuildOrderBlocked(STRUCT_SAM))) {
				b = &BuildingTypeClass::As_Reference(STRUCT_SAM);
				if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
				// if (Can_Build(b, ActLike) && (b->Cost_Of() < money)) {
					choiceptr = BuildChoice.Alloc();
					if (choiceptr != NULL) {
						*choiceptr = BuildChoiceClass(BQuantity[STRUCT_SAM] < prio ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
					}
				}
			}
			// AIBoost 30.12 (user): same air-threat bypass for the AA gun.
			if (BQuantity[STRUCT_AAGUN] < prio && (airthreat || !AI_BuildOrderBlocked(STRUCT_AAGUN))) {
				b = &BuildingTypeClass::As_Reference(STRUCT_AAGUN);
				if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
				// if (Can_Build(b, ActLike) && (b->Cost_Of() < money)) {
					choiceptr = BuildChoice.Alloc();
					if (choiceptr != NULL) {
						*choiceptr = BuildChoiceClass(BQuantity[STRUCT_AAGUN] < prio ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
					}
				}
			}
		}

		//Allied tech center
		// AIBoost rigid build order: tech centre waits for the dock phase and the rest
		// of the ordered buildout (it is a "radar and air" class building).
		// AIBoost 24.12 (user): no tech centre under a pure ground rush - it is
		// only needed by CHRONO_FLANK / PHASE_INFILTRATION / air strategies, and
		// queueing it during TANK_RUSH/TANYA_GROUND starves tank production.
		if (!LLMStrategist_GroundRushActive()
			&& BQuantity[STRUCT_ADVANCED_TECH] < (1 * IncreaseLimit) && !AI_BuildOrderBlocked(STRUCT_ADVANCED_TECH)) {
			b = &BuildingTypeClass::As_Reference(STRUCT_ADVANCED_TECH);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome) && Power_Fraction() >= 1) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					*choiceptr = BuildChoiceClass(URGENCY_HIGH, b->Type);
				}
			}
		}

		//Soviet tech center
		// AIBoost rigid build order: tech centre waits for the dock phase and the rest
		// of the ordered buildout (it is a "radar and air" class building).
		// AIBoost 24.12 (user): no tech centre under a pure ground rush (see Allied
		// tech center above) - STEK during the tank rush was pure waste.
		if (!LLMStrategist_GroundRushActive()
			&& BQuantity[STRUCT_SOVIET_TECH] < (1 * IncreaseLimit) && !AI_BuildOrderBlocked(STRUCT_SOVIET_TECH)) {
			b = &BuildingTypeClass::As_Reference(STRUCT_SOVIET_TECH);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome) && Power_Fraction() >= 1) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					*choiceptr = BuildChoiceClass(URGENCY_HIGH, b->Type);
				}
			}
		}

		//Iron curtain
		if (BQuantity[STRUCT_IRON_CURTAIN] < AIIronCurtainLimit) {
			b = &BuildingTypeClass::As_Reference(STRUCT_IRON_CURTAIN);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome) && Power_Fraction() >= 1) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					*choiceptr = BuildChoiceClass(URGENCY_HIGH, b->Type);
				}
			}
		}

		//Chronosphere
		// AIBoost 30.12: throttled state line (every 15 s per house while the
		// Chronosphere is still owed) so the next test shows exactly why it is / is
		// not queued. The generic block allocates it at URGENCY_HIGH, but it used to
		// lose every HIGH tie to the war factory / SAM / tech-centre entries and was
		// never built; the chrono-strategy tie rule in the pick section below now lets
		// it win when a chrono directive (CHRONOSPHERE / CHRONO_FLANK) is active.
		if ((int)BQuantity[STRUCT_CHRONOSPHERE] < AIChronosphereLimit) {
			static unsigned long last_chrono_state[HOUSE_COUNT] = { 0 };
			unsigned long chrono_now = GetTickCount();
			int chrono_hid = ID;
			if (chrono_hid >= 0 && chrono_hid < (int)HOUSE_COUNT
				&& (unsigned long)(chrono_now - last_chrono_state[chrono_hid]) >= 15000u && AILog.IsEnabled()) {
				last_chrono_state[chrono_hid] = chrono_now;
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
					"AI_Chrono state: house=%d qty=%d limit=%d money=%d hasincome=%d power=%d drain=%d canBuild=%d chronoStrat=%d",
					(int)ID, (int)BQuantity[STRUCT_CHRONOSPHERE], (int)AIChronosphereLimit, money,
					(int)hasincome, (int)Power, (int)Drain,
					(int)Can_Build(&BuildingTypeClass::As_Reference(STRUCT_CHRONOSPHERE), ActLike),
					(LLMStrategist_StrategyIs(LLM_STRAT_CHRONOSPHERE) || LLMStrategist_StrategyIs(LLM_STRAT_CHRONO_FLANK)) ? 1 : 0);
			}
			b = &BuildingTypeClass::As_Reference(STRUCT_CHRONOSPHERE);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome) && Power_Fraction() >= 1) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					*choiceptr = BuildChoiceClass(URGENCY_HIGH, b->Type);
				}
			}
		}

		//nuke
		if (BQuantity[STRUCT_MSLO] < AINukeLimit) {
			b = &BuildingTypeClass::As_Reference(STRUCT_MSLO);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome) && Power_Fraction() >= 1) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					*choiceptr = BuildChoiceClass(BQuantity[STRUCT_MSLO] < 1 ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
				}
			}
		}

		//gap
		if (BQuantity[STRUCT_GAP] < AIGapLimit) {
			b = &BuildingTypeClass::As_Reference(STRUCT_GAP);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome) && Power_Fraction() >= 1) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					*choiceptr = BuildChoiceClass(URGENCY_HIGH, b->Type);
					//*choiceptr = BuildChoiceClass(BQuantity[STRUCT_GAP] < (int)(AIGapLimit/3) ? URGENCY_HIGH : URGENCY_MEDIUM, b->Type);
				}
			}
		}

		//Build Silo if storage above x %
		// AIBOOST 26.12 (user): "вечно строит ore silo и забивает очередь строительства,
		// пусть на пару ходов его откладывает, ставит несколько штук, потом пауза на 3
		// здания" - the storage-full silo demand is DEFERRED: once g_AISiloBatchSize
		// silos have begun production (counted in Production_Begun), another silo may
		// not be queued until g_AISiloPauseBuildings OTHER buildings have begun
		// production. The naval dock-path chain silos (naval block above) are exempt -
		// they are the dock access mechanism, not storage demand.
		if (Tiberium > (long)(Capacity * 0.99) && AISiloPauseBuildings <= 0) {
			b = &BuildingTypeClass::As_Reference(STRUCT_STORAGE);
			if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome)) {
				choiceptr = BuildChoice.Alloc();
				if (choiceptr != NULL) {
					// CRITICAL: a full silo is picked before the war factory (see CRITICAL selection).
					*choiceptr = BuildChoiceClass(URGENCY_CRITICAL, b->Type);
				}
			}
		}

		// LLM macro-strategist preferences (LLMStrategist): queue structures
		// demanded by the active directive as urgent choices when the base AI
		// did not already queue them.
		if (LLMStrategist_DirectiveActive()) {
			static const StructType LLMPreferredStructures[] = {
				STRUCT_HELIPAD, STRUCT_AIRSTRIP, STRUCT_SHIP_YARD, STRUCT_SUB_PEN,
				STRUCT_CHRONOSPHERE, STRUCT_ADVANCED_TECH, STRUCT_SOVIET_TECH,
				STRUCT_WEAP, STRUCT_BARRACKS, STRUCT_TENT, STRUCT_TESLA,
				STRUCT_TURRET, STRUCT_FLAME_TURRET, STRUCT_PILLBOX, STRUCT_SAM, STRUCT_AAGUN
			};
			for (int pi = 0; pi < (int)(sizeof(LLMPreferredStructures) / sizeof(LLMPreferredStructures[0])); pi++) {
				StructType st = LLMPreferredStructures[pi];
				if (!LLMStrategist_PrefersStructure((int)st)) continue;
				// AIBoost (25.12): the CHRONOSPHERE trap strategy queues its
				// Chronosphere only while the tank line can hold the enemy and
				// the economy is not starving the tank spam
				// (LLMStrategist_WantsChronosphere). CHRONO_FLANK keeps the
				// old ungated behaviour.
				if (st == STRUCT_CHRONOSPHERE && LLMStrategist_StrategyIs(LLM_STRAT_CHRONOSPHERE)
					&& !LLMStrategist_WantsChronosphere(this)) continue;
				// AIBoost rigid build order: directive-preferred structures must not
				// jump the ordered phases (this block used to queue a 2nd barracks /
				// tech / pads / flame turrets at URGENCY_HIGH while refinery / factory
				// were missing - an LLM "preferred flame turret" directive became
				// early-game spam). Gate re-enabled 24.12.
				if (AI_BuildOrderBlocked(st)) continue;
				bool already = false;
				for (int ci = 0; ci < BuildChoice.Count(); ci++) {
					if (BuildChoice.Ptr(ci)->Structure == st) { already = true; break; }
				}
				if (already) continue;
				int limit = 1;
				if (st == STRUCT_WEAP || st == STRUCT_BARRACKS || st == STRUCT_TENT) limit = 2;
				else if (st == STRUCT_TESLA || st == STRUCT_TURRET || st == STRUCT_FLAME_TURRET || st == STRUCT_PILLBOX || st == STRUCT_SAM || st == STRUCT_AAGUN) limit = 4;
				// AIBOOST 31.12 (user): the house's OWN caps win over the hard
				// limits above. The 31.12 00:12 game: house 13 was in INFANTRY
				// RUSH (mode 5, AIWarFactoryLimit=0), yet the LLM TANK_RUSH
				// directive "preferred" STRUCT_WEAP and this loop's hard limit
				// of 2 queued a war factory at URGENCY_HIGH - and the tank
				// doctrine then bought a 3TNK plus a repair bay, draining the
				// rush budget ("бот пошёл в танки и тд... не спускать деньги").
				// limit=0 makes the BQuantity check below skip the structure.
				if (st == STRUCT_WEAP && limit > AIWarFactoryLimit) limit = AIWarFactoryLimit;
				if ((st == STRUCT_BARRACKS || st == STRUCT_TENT) && limit > AIBarracksLimit) limit = AIBarracksLimit;
				if ((st == STRUCT_SHIP_YARD || st == STRUCT_SUB_PEN) && limit > AINavalLimit) limit = AINavalLimit;
				if (st == STRUCT_HELIPAD) {
					bool aibSoviet = (ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD);
					int hlim = aibSoviet ? AIHelipadSovietLimit : AIHelipadAlliedLimit;
					if (limit > hlim) limit = hlim;
				}
				if ((int)BQuantity[st] >= limit) continue;
				b = &BuildingTypeClass::As_Reference(st);
				bool needsPower = (st == STRUCT_TESLA || st == STRUCT_SAM || st == STRUCT_AAGUN || st == STRUCT_CHRONOSPHERE || st == STRUCT_ADVANCED_TECH || st == STRUCT_SOVIET_TECH);
				if (Can_Build(b, ActLike) && (b->Cost_Of() < money || hasincome) && (!needsPower || Power_Fraction() >= 1)) {
					choiceptr = BuildChoice.Alloc();
					if (choiceptr != NULL) {
						*choiceptr = BuildChoiceClass(URGENCY_HIGH, st);
					}
				}
			}
		}


		// ---------------------------------------------------------------------------
		// Strategic tech-up (LLM directive + steady base development).
		// The generic queue below is dominated by cheap power/defence entries, so the
		// LLM's requested capability (air units / tech centre) never wins the "most
		// urgent" pick and the AI stays a power-plant + turret bot. Here the next
		// missing unlock is queued at URGENCY_CRITICAL so it is chosen regardless of
		// the other entries. Chain: radar (dome) -> tech centre -> helipad (air).
		// AIBoost rigid build order: this CRITICAL queue-jumper only runs once the
		// whole ordered buildout (power / barracks / refinery / factory / dock /
		// second refinery / repair bay / second factory) is complete - otherwise it
		// starves the dock build (SCMK4EA 23.12: 5x AFLD at CRITICAL, dock never).
		// ---------------------------------------------------------------------------
		if (!IsHuman && AI_Build_Order_Phase() >= AI_BUILD_ORDER_DONE) {
			bool strat_soviet = (ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD);
			bool want_air_combat = false;
			bool want_transport = false;
			bool want_tech = false;
			if (LLMStrategist_DirectiveActive()) {
				want_air_combat = LLMStrategist_WantsAirCombat();
				want_transport = LLMStrategist_WantsChinookTanya() || LLMStrategist_WantsTanyaDrop();
				if (LLMStrategist_PrefersStructure((int)STRUCT_SOVIET_TECH) || LLMStrategist_PrefersStructure((int)STRUCT_ADVANCED_TECH)) {
					want_tech = true;
				}
			}
			// Standing capability for every computer house (not only while an LLM
			// directive asks): the Chinook+Tanya drop and a strike-ready air wing are
			// wanted, so radar -> helipad -> airstrip completes on its own.
			// The airstrip itself is gated below on airWingExpand (strong economy,
			// several war factories, many tanks, no likely enemy tank rush).
			// Skipped for the naval/infantry/tank rush doctrines (modes 3/5/6) which
			// deliberately build no air infrastructure.
			// AIBoost 24.12 (user): ALSO skipped while the LLM runs a pure ground
			// rush (TANK_RUSH / TANYA_GROUND / HUNT_HARVESTERS) - the standing
			// chain queued radar/tech/helipad/Chinook straight after the war
			// factory and starved the tank spam that wins ground rushes. The
			// chain resumes as soon as the strategist picks an air/drop strategy.
			// SPEC 2027-01-01 (match 11:00 fix): the ground-rush block starved
			// the WHOLE tech chain for the entire match - the TANK_RUSH directive
			// never lifted, so radar/tech/helipad/airstrip were never queued and
			// neither the Tanya drop (trigger = 2nd WF + radar) nor the late-game
			// air wing (lateGameTrigger needs the radar) could ever fire: no MiGs,
			// no Tanya, 17 minutes of pure tank spam on a dead economy. Once the
			// army has expanded to a 2nd war factory the rush is no longer a
			// one-factory all-in, so the capability chain opens in parallel.
			bool groundRushBlocking = LLMStrategist_GroundRushActive()
				&& (int)BQuantity[STRUCT_WEAP] < 2;
			if (!groundRushBlocking
				&& AIPersonalStrategyMode != 3 && AIPersonalStrategyMode != 5 && AIPersonalStrategyMode != 6) {
				want_transport = true;
				want_air_combat = true;
			}
			bool want_air = want_air_combat || want_transport;
			// Default dynamic strategy (modes 1/2): tech up once the economy is running,
			// otherwise the AI never builds radar/tech centre/air on its own.
			// Same 2nd-factory release as the standing gate above (SPEC 2027-01-01).
			if (!groundRushBlocking
				&& (AIPersonalStrategyMode == 1 || AIPersonalStrategyMode == 2)
				&& BQuantity[STRUCT_REFINERY] > 0 && BQuantity[STRUCT_WEAP] > 0 && CurBuildings >= 8) {
				want_tech = true;
				want_air_combat = true;
				want_air = true;
			}
			// Radar tactic plan (one-shot, USSR): the ranked plan owns the
			// tech-up ORDER for the rest of the match and wins over the periodic
			// directive / default strategy on conflicts (plan = build priorities).
			// Soviet houses only - the plan is a Soviet tactic.
			// if (strat_soviet && LLMStrategist_RadarPlanActive()) {
				// if (LLMStrategist_RadarPlanRank(RADAR_TACTIC_TANYA_DROP) == 1) {
					// want_tech = true;			// tech centre ...
					// want_transport = true;		// ... + helipad first (Chinook + Tanya)
				// } else if (LLMStrategist_RadarPlanRank(RADAR_TACTIC_MIG_SQUAD) == 1) {
					// want_air_combat = true;		// airstrip + MiG wing ...
					// want_tech = false;			// ... WITHOUT the tech centre: fast 6 MiGs
				// } else if (LLMStrategist_RadarPlanRank(RADAR_TACTIC_NAVAL_PUSH) == 1) {
					// want_tech = true;			// tech centre for the missile subs
				// }
				// The plan may have changed any of the three flags: recompute the
				// combined gate (MIG_SQUAD sets want_tech=false, so want_air alone
				// must carry the chain below).
				// want_air = want_air_combat || want_transport;
			// }
			if (want_tech || want_air) {
				StructType tech_type = strat_soviet ? STRUCT_SOVIET_TECH : STRUCT_ADVANCED_TECH;
				bool has_dome = (BQuantity[STRUCT_RADAR] > 0);
				bool has_tech = (BQuantity[tech_type] > 0);
				StructType strat = STRUCT_NONE;
				if (!has_dome) {
					strat = STRUCT_RADAR;			// prerequisite of tech centre and air
				}
				else if (want_tech && !has_tech) {
					strat = tech_type;
				}
				else if (want_transport && !Rule.AITestDisableTanyaDrop && BQuantity[STRUCT_HELIPAD] == 0) {
					// Both factions need a HELIPAD for the Chinook (and Hind/Longbow).
					// The Soviet generic queue also gated the helipad behind a flame
					// turret, so the Soviet AI never built one and never got a Chinook.
					// AIBoost test flag (DisableTanyaDrop=true): the transport pad is
					// part of the drop tactic - skip it.
					strat = STRUCT_HELIPAD;
				}
				else if (want_air_combat && strat_soviet && !Rule.AITestDisableSovietPlanes && BQuantity[STRUCT_AIRSTRIP] == 0 &&
					(airWingExpand || (int)AQuantity[AIRCRAFT_MIG] > (int)BQuantity[STRUCT_AIRSTRIP])) {
					// Airstrip for the Soviet MiG strike wing, but only after the air-wing
					// gate opens (strong economy, several war factories, many tanks, low
					// tank-rush risk). Allied houses fly Longbows from helipads instead,
					// so they never build airstrips (Yak is not used).
					strat = STRUCT_AIRSTRIP;
				}
				else if (want_air_combat && BQuantity[STRUCT_HELIPAD] == 0 &&
					(strat_soviet ? !Rule.AITestDisableTanyaDrop : !Rule.AITestDisableAlliedHelicopters)) {
					// Soviet helipad (Hind) / allied helipad (Longbow).
					// AIBoost test flags: Soviet pad feeds the Hind (drop tactic),
					// Allied pad feeds the Longbow wing - each dies with its flag.
					strat = STRUCT_HELIPAD;
				}
				if (strat != STRUCT_NONE && !Is_Build_Banned(strat)) {
					b = &BuildingTypeClass::As_Reference(strat);
					bool can_build = Can_Build(b, ActLike);
					bool affordable = (b->Cost_Of() < money || hasincome);
					if (can_build && affordable) {
						choiceptr = BuildChoice.Alloc();
						if (choiceptr != NULL) {
							*choiceptr = BuildChoiceClass(URGENCY_CRITICAL, strat);
							if (AILog.IsEnabled()) {
								AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
									"AI_Building strategic target: house=%d type=%d llm_air=%d want_tech=%d want_air=%d mode=%d power=%d drain=%d",
									(int)ID, (int)strat, (int)LLMStrategist_WantsAirCombat(), (int)want_tech, (int)want_air,
									AIPersonalStrategyMode, Power, Drain);
							}
						}
					} else if (AILog.IsEnabled()) {
						static unsigned long last_strat_block_log = 0;
						unsigned long nowt = GetTickCount();
						if ((unsigned long)(nowt - last_strat_block_log) >= 5000u) {
							last_strat_block_log = nowt;
							AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
								"AI_Building strategic target blocked: house=%d type=%d can_build=%d cost=%d money=%d hasincome=%d power=%d drain=%d",
								(int)ID, (int)strat, (int)can_build, b->Cost_Of(), money, (int)hasincome, Power, Drain);
						}
					}
				}
			}
		}

		// ---------------------------------------------------------------------------
		// Air wing pad doctrine. Aircraft lose their landing spot when planes outnumber
		// pads and fixed-wing planes crash when no strip is free, so:
		//   * Parity (always): never fewer pads than the planes that need them.
		//   * Wing size (gated by airWingExpand: strong economy, several war factories,
		//     many tanks, low enemy tank-rush risk): the faction wing's landing
		//     infrastructure expands to StrikeWaveSize() (default 6):
		//       Soviet  -> airstrips for the MiG wing (6+)
		//       Allied  -> helipads for the Longbow wing ("allies get 6 Longbows")
		//     Queued at URGENCY_CRITICAL once the gate opens.
		//   * Soviet helipad is capped at 1 (Chinook/Hind support only, never waveSize).
		// Hind is not counted: single-pad support element under TANYA_DROP only.
		// AIBoost rigid build order: the whole doctrine (CRITICAL pads) only runs once
		// the ordered buildout is complete; plane-without-pad parity is still covered
		// by the stripParityShort / helipadParityShort bypasses in the generic queue.
		// ---------------------------------------------------------------------------
		StructType airPadParityShort = STRUCT_NONE; // parity-short pad wins HIGH ties below
		if (!IsHuman && AI_Build_Order_Phase() >= AI_BUILD_ORDER_DONE) {
			bool wing_soviet = (ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD);
			int waveSize = LLMStrategist_StrikeWaveSize(this);

			// Landing-spot demand: never fewer pads than the planes that need them.
			int stripDemand = (int)AQuantity[AIRCRAFT_MIG];
			int padDemand = (int)AQuantity[AIRCRAFT_LONGBOW] + (int)AQuantity[AIRCRAFT_TRANSPORT];

			// Wing expansion target: pads = StrikeWaveSize() for the faction's combat
			// wing (Soviet airstrips, Allied helipads), only while the air-wing gate
			// is open AND the economy floor is met. AIBOOST 26.12: wing INFRASTRUCTURE
			// expansion waits for the refinery floor - the 26.12 16:10 match expanded
			// to 7 helipads (b14 CRITICAL every 30 s) while running ONE harvester and
			// zero credits. Parity repair (planes already in the air need landing
			// spots) stays ungated: that is loss recovery, not growth.
			bool aibEconFloorMet = ((int)BQuantity[STRUCT_REFINERY] >= AI_Economy_RefineryFloor());
			// AIBoost test flags: wing expansion infrastructure follows the wing it
			// serves - no Soviet MiG wing (DisableSovietPlanes) => no strip expansion,
			// no Allied Longbow wing (DisableAlliedHelicopters) => no pad expansion.
			// Parity repair below still covers pre-placed planes that need landing spots.
			int wingStripTarget = (airWingExpand && aibEconFloorMet && wing_soviet && !Rule.AITestDisableSovietPlanes) ? waveSize : 0;
			int wingPadTarget = (airWingExpand && aibEconFloorMet && !wing_soviet && !Rule.AITestDisableAlliedHelicopters) ? waveSize : 0;
			int stripWant = (stripDemand > wingStripTarget) ? stripDemand : wingStripTarget;
			int padWant = (padDemand > wingPadTarget) ? padDemand : wingPadTarget;
			if (wing_soviet && padWant > 1) padWant = 1; // single support helipad only
			// AIBOOST 26.12: hard cap - pads never exceed the wing size. The parity
			// demand used to chase the fleet (every dying Longbow re-queued a pad),
			// the wing is waveSize by rule, so pads cap at waveSize.
			if (stripWant > waveSize) stripWant = waveSize;
			if (padWant > waveSize) padWant = waveSize;

			StructType wantPad = STRUCT_NONE;
			bool parityShort = false;
			if (stripWant > (int)BQuantity[STRUCT_AIRSTRIP]) {
				wantPad = STRUCT_AIRSTRIP;
				parityShort = (stripDemand > (int)BQuantity[STRUCT_AIRSTRIP]);
			} else if (padWant > (int)BQuantity[STRUCT_HELIPAD]) {
				wantPad = STRUCT_HELIPAD;
				parityShort = (padDemand > (int)BQuantity[STRUCT_HELIPAD]);
			}

			if (wantPad != STRUCT_NONE && !Is_Build_Banned(wantPad)) {
				b = &BuildingTypeClass::As_Reference(wantPad);
				bool can_build_pad = Can_Build(b, ActLike);
				bool affordable_pad = (b->Cost_Of() < money || hasincome);
				if (can_build_pad && affordable_pad) {
					choiceptr = BuildChoice.Alloc();
					if (choiceptr != NULL) {
						// Both wing infrastructure and parity repair are CRITICAL: the wing
						// reaches waveSize pads with no landing overflows.
						*choiceptr = BuildChoiceClass(URGENCY_CRITICAL, wantPad);
						if (parityShort) airPadParityShort = wantPad;

						static unsigned long last_wingpad_log[HOUSE_COUNT] = { 0 };
						unsigned long nowt2 = GetTickCount();
						int hid = ID;
						if ((hid >= 0 && hid < (int)HOUSE_COUNT) && (unsigned long)(nowt2 - last_wingpad_log[hid]) >= 10000u) {
							last_wingpad_log[hid] = nowt2;
							int padHave = (wantPad == STRUCT_AIRSTRIP) ? (int)BQuantity[STRUCT_AIRSTRIP] : (int)BQuantity[STRUCT_HELIPAD];
							int padTarget = (wantPad == STRUCT_AIRSTRIP) ? stripWant : padWant;
							AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
								"AI_Building air wing pads: house=%d type=%d have=%d want=%d parity_short=%d expand=%d soviet=%d wave=%d gate_econ=%d weap=%d tanks=%d state=%d",
								(int)ID, (int)wantPad, padHave, padTarget, parityShort ? 1 : 0,
								airWingExpand ? 1 : 0, wing_soviet ? 1 : 0, waveSize,
								LLMStrategist_EconomyHealthy(this) ? 1 : 0, (int)BQuantity[STRUCT_WEAP],
								(int)(UQuantity[UNIT_HTANK] + UQuantity[UNIT_MTANK] + UQuantity[UNIT_MTANK2] + UQuantity[UNIT_LTANK]),
								(int)State);
						}
					}
				}
			}
		}

		//All done. Lets pick one to build:
		/*
		**	Pick the choice that is the most urgent.
		*/
		UrgencyType best = URGENCY_NONE;
		int bestindex;
		for (int index = 0; index < BuildChoice.Count(); index++) {
			// Skip types banned after repeated placement failures (unplaceable dock etc.)
			if (Is_Build_Banned(BuildChoice.Ptr(index)->Structure)) continue;
			if (BuildChoice.Ptr(index)->Urgency > best) {
				bestindex = index;
				best = BuildChoice.Ptr(index)->Urgency;
			}
		}
		if (best != URGENCY_NONE) {
			if (best == URGENCY_CRITICAL) {
				// Priority among CRITICAL choices:
				//   0. Refinery below the economy floor (AIBOOST 26.12: income first -
				//      it outranks silo / war factory / every strategic target)
				//   1. Power plant during a true brownout (AIBOOST 26.12: a grid
				//      below drain slows every factory)
				//   2. Silo when tiberium storage is full (right before war factory)
				//   3. War factory (missing war factory comes right after silo)
				//   4. Any other critical strategic target (tech-up, pads, ...)
				int pick = -1;
				if ((int)BQuantity[STRUCT_REFINERY] < AI_Economy_RefineryFloor()) {
					for (int index = 0; index < BuildChoice.Count(); index++) {
						if (BuildChoice.Ptr(index)->Urgency == URGENCY_CRITICAL &&
							BuildChoice.Ptr(index)->Structure == STRUCT_REFINERY &&
							!Is_Build_Banned(STRUCT_REFINERY)) {
							pick = index;
							break;
						}
					}
				}
				// AIBOOST 26.12: true brownout power plant right after the refinery
				// floor - a grid below drain slows EVERY factory, so fixing the grid
				// outranks silo / war factory / pads (26.12 17:24 match: 100/470).
				if (pick < 0 && Power < Drain) {
					for (int index = 0; index < BuildChoice.Count(); index++) {
						StructType cst = BuildChoice.Ptr(index)->Structure;
						if (BuildChoice.Ptr(index)->Urgency == URGENCY_CRITICAL &&
							(cst == STRUCT_POWER || cst == STRUCT_ADVANCED_POWER) &&
							!Is_Build_Banned(cst)) {
							pick = index;
							break;
						}
					}
				}
				if (pick < 0 && Tiberium > (long)(Capacity * 0.99)) {
					for (int index = 0; index < BuildChoice.Count(); index++) {
						if (BuildChoice.Ptr(index)->Urgency == URGENCY_CRITICAL &&
							BuildChoice.Ptr(index)->Structure == STRUCT_STORAGE &&
							!Is_Build_Banned(STRUCT_STORAGE)) {
							pick = index;
							break;
						}
					}
				}
				if (pick < 0) {
					for (int index = 0; index < BuildChoice.Count(); index++) {
						if (BuildChoice.Ptr(index)->Urgency == URGENCY_CRITICAL &&
							BuildChoice.Ptr(index)->Structure == STRUCT_WEAP &&
							!Is_Build_Banned(STRUCT_WEAP)) {
							pick = index;
							break;
						}
					}
				}
				if (pick < 0) {
					for (int index = 0; index < BuildChoice.Count(); index++) {
						if (BuildChoice.Ptr(index)->Urgency == URGENCY_CRITICAL && !Is_Build_Banned(BuildChoice.Ptr(index)->Structure)) {
							pick = index;
							break;
						}
					}
					// AIBOOST 31.12 (SPEC 2026-12-31-rush-tank-queue-economy): the
					// GENERIC critical picker (strategic targets / pads) obeys the
					// tank cash reserve - a strategic building must not eat the cash
					// the tank queue is saving for. The NAMED critical pickers above
					// (economy floor / brownout power / silo / war factory) are
					// exempt: they are the income and throughput investments, and
					// blocking a below-floor recovery refinery could freeze income
					// for good (harvesters lost -> no cash -> reserve blocks the
					// refinery -> deadlock).
					if (pick >= 0 && aibReserve > 0
						&& !AI_RushCashEligible(money, aibReserve, BuildChoice.Ptr(pick)->Structure)) {
						int alt = -1;
						for (int index = 0; index < BuildChoice.Count(); index++) {
							if (BuildChoice.Ptr(index)->Urgency == URGENCY_CRITICAL
								&& !Is_Build_Banned(BuildChoice.Ptr(index)->Structure)
								&& AI_RushCashEligible(money, aibReserve, BuildChoice.Ptr(index)->Structure)) {
								alt = index;
								break;
							}
						}
						if (alt < 0) {
							// Nothing critical fits the reserve - hold the ConYard
							// this tick instead of draining the tank savings
							// (throttled log).
							static unsigned long last_reserve_hold_log = 0;
							unsigned long nowt = GetTickCount();
							if ((unsigned long)(nowt - last_reserve_hold_log) >= 5000u) {
								last_reserve_hold_log = nowt;
								if (AILog.IsEnabled()) {
									AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
										"AI_Building tank-reserve hold (CRITICAL): house=%d money=%d reserve=%d",
										(int)ID, money, aibReserve);
								}
							}
							return(TICKS_PER_SECOND);
						}
						pick = alt;
					}
				}
				if (pick < 0) pick = 0;
				bestindex = pick;
				BuildStructure = BuildChoice.Ptr(bestindex)->Structure;
				if (AILog.IsEnabled()) {
					AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
						"AI_Building DECISION: house=%d, building=%d, urgency=CRITICAL, cur_buildings=%d, max=%d",
						(int)ID, BuildStructure, CurBuildings, AIMaxBuildings);
				}
			}
			else if (best == URGENCY_HIGH) {
				bool llmPick = false;
				// AIBoost 30.12: the CHRONOSPHERE / CHRONO_FLANK strategies live and die
				// by the Chronosphere. The generic queue allocates it at URGENCY_HIGH (the
				// Chronosphere block above), but it sits behind the war factory / SAM / tech
				// centre entries in the pick order and lost every tie - so it was never built
				// and both chrono strategies were dead weight (user: the AI never builds the
				// Chronosphere, the strategies do not work). The Chronosphere wins the HIGH
				// tie outright when:
				//   - the house is Allied (the Chronosphere is an Allied superweapon -
				//     mirrors the WantsChronosphere / StratFireChronoTrap gates), AND
				//   - either a chrono directive is active (CHRONOSPHERE / CHRONO_FLANK), OR
				//     it is a late-game moment (build order DONE + healthy economy) - the
				//     signature Allied superweapon the generic queue already owes, so it is
				//     built even without an explicit directive ("never builds it in the late
				//     game with a good economy"), AND
				//   - the Chronosphere is queued and unbanned.
				// This sits ahead of the air-threat AA rule below; the AA queue stays capped
				// by `BQuantity < prio` and resumes the moment the one-off Chronosphere
				// lands. CRITICAL needs (factory loss, brownout, economy floor) still win
				// because this rule only runs in the URGENCY_HIGH branch.
				bool chronoAllied = !(ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD);
				bool chronoDirective = LLMStrategist_StrategyIs(LLM_STRAT_CHRONOSPHERE)
					|| LLMStrategist_StrategyIs(LLM_STRAT_CHRONO_FLANK);
				bool chronoLateGame = AI_Build_Order_Phase() >= AI_BUILD_ORDER_DONE
					&& LLMStrategist_EconomyHealthy(this);
				if (chronoAllied && (chronoDirective || chronoLateGame)) {
					for (int index = 0; index < BuildChoice.Count(); index++) {
						if (BuildChoice.Ptr(index)->Structure == STRUCT_CHRONOSPHERE &&
							!Is_Build_Banned(STRUCT_CHRONOSPHERE) && BuildChoice.Ptr(index)->Urgency == best) {
							bestindex = index;
							llmPick = true;
							break;
						}
					}
				}
				// AIBoost 30.12 rev.3.2: ACTIVE AIR THREAT outranks every other HIGH
				// tie. The SAM / AA-gun choices are allocated URGENCY_HIGH by the
				// air-defense block, but the default scan above keeps the FIRST
				// max-urgency entry, and earlier blocks (power plant, Tesla coil)
				// win every tie - the 14:32 test built TSLA/APWR for 5 minutes
				// while enemy planes circled (SAM=0 the whole time, canSAM=1).
				// Picking AA here implements the user requirement: planes up =>
				// AA goes up. The queue stays capped by `BQuantity < prio` in the
				// air-defense block, so this cannot starve the build order forever.
				if (airthreat) {
					for (int index = 0; index < BuildChoice.Count(); index++) {
						StructType st = BuildChoice.Ptr(index)->Structure;
						if ((st == STRUCT_SAM || st == STRUCT_AAGUN) &&
							!Is_Build_Banned(st) && BuildChoice.Ptr(index)->Urgency == best) {
							bestindex = index;
							llmPick = true;
							break;
						}
					}
				}
				// Tanya-drop capability first: a house that fields Tanya but no
				// helipad must get its Chinook pad before the dock / factory / LLM
				// ties below - the standing Tanya drop (recall + drop loop) is dead
				// weight without the pad, and those ties would otherwise starve it
				// for the whole match (24.12 15:24 game).
				if (!llmPick && BQuantity[STRUCT_HELIPAD] < 1 && (int)QuantityI(INFANTRY_TANYA) > 0) {
					for (int index = 0; index < BuildChoice.Count(); index++) {
						if (BuildChoice.Ptr(index)->Structure == STRUCT_HELIPAD &&
							!Is_Build_Banned(STRUCT_HELIPAD) && BuildChoice.Ptr(index)->Urgency == best) {
							bestindex = index;
							llmPick = true;
							break;
						}
					}
				}
				// When the LLM demands a dock (use_navy / only_navy) AND a legal
				// water-adjacent dock spot exists in the base zones, the dock wins the tie
				// over everything else - including the LLM macro-strategist's preferred
				// structure. Previously llmPick (TANK_RUSH->WEAP, DEFEND->FLAME_TURRET)
				// always won the tie and the dock never got built (SCMK4EA 23.12 game).
				if (!llmPick && LLMDemandsDock && AINavalDockAccessible) {
					for (int index = 0; index < BuildChoice.Count(); index++) {
						StructType st = BuildChoice.Ptr(index)->Structure;
						if ((st == STRUCT_SHIP_YARD || st == STRUCT_SUB_PEN) && !Is_Build_Banned(st) && BuildChoice.Ptr(index)->Urgency == best) {
							bestindex = index;
							llmPick = true;
							break;
						}
					}
				}
				// AIBoost naval chain: while walking ore silos toward the water for
				// the LLM-demanded dock, a chain silo wins the HIGH tie too - otherwise
				// it systematically loses to llmPick (TANK_RUSH->WEAP) / the war-factory
				// priority and the chain never gets built (straight to the MCV fallback).
				// Only while the dock phase (5) is current: before that the economy
				// buildings must win the tie (see the chain-queue gate above).
				if (!llmPick && LLMDemandsDock && AINavalChainActive && !AINavalChainFailed && AI_Build_Order_Phase() == 5) {
					for (int index = 0; index < BuildChoice.Count(); index++) {
						StructType st = BuildChoice.Ptr(index)->Structure;
						if (st == STRUCT_STORAGE && !Is_Build_Banned(st) && BuildChoice.Ptr(index)->Urgency == best) {
							bestindex = index;
							llmPick = true;
							break;
						}
					}
				}
				// AIBOOST 01.01 (user): while the base-expansion silo chain is walking
				// toward the open area, the chain silo wins the HIGH tie too - otherwise
				// the ordered structure (which has no legal placement yet) wins and the
				// chain never gets built (mirror of the naval chain tie-break above).
				if (!llmPick) {
					AIBaseExpansionState const & bst = BaseExpState((int)ID);
					if (bst.Active && !bst.Failed && !bst.GiveUp) {
						for (int index = 0; index < BuildChoice.Count(); index++) {
							StructType st = BuildChoice.Ptr(index)->Structure;
							if (st == STRUCT_STORAGE && !Is_Build_Banned(st) && BuildChoice.Ptr(index)->Urgency == best) {
								bestindex = index;
								llmPick = true;
								break;
							}
						}
					}
				}
				// LLM macro-strategist preferred structure wins ties between equally
				// urgent choices (unless the dock above already claimed this tick).
				if (!llmPick && LLMStrategist_DirectiveActive()) {
					for (int index = 0; index < BuildChoice.Count(); index++) {
						if (BuildChoice.Ptr(index)->Urgency == best && !Is_Build_Banned(BuildChoice.Ptr(index)->Structure) &&
							LLMStrategist_PrefersStructure((int)BuildChoice.Ptr(index)->Structure)) {
							bestindex = index;
							llmPick = true;
							break;
						}
					}
				}
				// Air wing pad doctrine: planes without a landing spot circle uselessly and
				// lose their rearm/repair cycle, so a parity-short strip/pad wins ties among
				// equally urgent HIGH choices.
				if (!llmPick && airPadParityShort != STRUCT_NONE) {
					for (int index = 0; index < BuildChoice.Count(); index++) {
						if (BuildChoice.Ptr(index)->Structure == airPadParityShort && !Is_Build_Banned(airPadParityShort)) {
							bestindex = index;
							break;
						}
					}
				}
				// Standing war-factory priority: tank spam starts early - among equally urgent
				// HIGH choices the first factories win. Deferred while the power grid browns out
				// (Power <= Drain + AIPowerPlus) so power plants take those ties instead, and it
				// never overrides a parity-short pad above.
				if (!llmPick && airPadParityShort == STRUCT_NONE && BQuantity[STRUCT_WEAP] < AIWarFactoryLimit
					&& Power > Drain + AIPowerPlus) {
					for (int index = 0; index < BuildChoice.Count(); index++) {
						if (BuildChoice.Ptr(index)->Structure == STRUCT_WEAP && !Is_Build_Banned(STRUCT_WEAP)) {
							bestindex = index;
							break;
						}
					}
				}
				// AIBOOST 31.12 (SPEC 2026-12-31-rush-tank-queue-economy): the
				// ground-rush tank cash reserve. The tie-break winner may only be
				// built from the surplus above it; if it is not affordable without
				// eating the tank savings, the first eligible HIGH choice wins, and
				// if none exists the ConYard holds this tick (the tank doctrine is
				// saving, the buildings wait - "очередь танков без остановки").
				// STRUCT_WEAP is exempt inside AI_RushCashEligible (throughput).
				if (aibReserve > 0
					&& !AI_RushCashEligible(money, aibReserve, BuildChoice.Ptr(bestindex)->Structure)) {
					int alt = -1;
					for (int index = 0; index < BuildChoice.Count(); index++) {
						if (BuildChoice.Ptr(index)->Urgency == best
							&& !Is_Build_Banned(BuildChoice.Ptr(index)->Structure)
							&& AI_RushCashEligible(money, aibReserve, BuildChoice.Ptr(index)->Structure)) {
							alt = index;
							break;
						}
					}
					if (alt < 0) {
						static unsigned long last_reserve_hold_log2 = 0;
						unsigned long nowt = GetTickCount();
						if ((unsigned long)(nowt - last_reserve_hold_log2) >= 5000u) {
							last_reserve_hold_log2 = nowt;
							if (AILog.IsEnabled()) {
								AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
									"AI_Building tank-reserve hold (HIGH): house=%d money=%d reserve=%d pick=%d",
									(int)ID, money, aibReserve, (int)BuildChoice.Ptr(bestindex)->Structure);
							}
						}
						return(TICKS_PER_SECOND);
					}
					bestindex = alt;
				}
				BuildStructure = BuildChoice.Ptr(bestindex)->Structure;

				if (AILog.IsEnabled()) {
					AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
						"AI_Building DECISION: house=%d, building=%d, urgency=HIGH, cur_buildings=%d, max=%d",
						(int)ID, BuildStructure, CurBuildings, AIMaxBuildings);
				}
			}
			else {
				// It's URGENCY_MEDIUM or URGENCY_LOW, we pick a random one
				// (reservoir sampling over non-banned entries; if all are banned, skip).
				// AIBOOST 31.12 (SPEC 2026-12-31-rush-tank-queue-economy): entries
				// that would eat the ground-rush tank cash reserve are skipped too.
				int count = 0;
				int picked = -1;
				for (int index = 0; index < BuildChoice.Count(); index++) {
					if (Is_Build_Banned(BuildChoice.Ptr(index)->Structure)) continue;
					if (aibReserve > 0 && !AI_RushCashEligible(money, aibReserve, BuildChoice.Ptr(index)->Structure)) continue;
					count++;
					if (Random_Pick(0, count - 1) == 0) {
						picked = index;
					}
				}
				if (picked >= 0) {
					BuildStructure = BuildChoice.Ptr(picked)->Structure;
				}
			}
		}
	}
	return(TICKS_PER_SECOND);
}


/***********************************************************************************************
 * HouseClass::AI_Unit -- Determines what unit to build next.                                  *
 *                                                                                             *
 *    This routine handles the general case of determining what units to build next.           *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Returns with the number of games frames to delay before calling this routine again.*
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/29/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
int HouseClass::AI_Unit(void)
{
	assert(Houses.ID(this) == ID);

	// --- Production stall watchdog (computer houses only) ---------------------------
	// BuildUnit / UnitInProduction can only progress while a living producer building
	// exists; if the last war factory died, clear the stale state so the AI doesn't wait forever.
	if (!IsHuman) {
		if (BuildUnit != UNIT_NONE && !Has_Live_Producer(RTTI_UNITTYPE)) {
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "AI_Unit watchdog: cleared stale BuildUnit=%d (no live producer building)", (int)BuildUnit);
			}
			BuildUnit = UNIT_NONE;
		}
		if (UnitInProduction && !Has_Active_Factory_Product(RTTI_UNITTYPE)) {
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "AI_Unit watchdog: cleared stale UnitInProduction (producing factory gone)");
			}
			UnitInProduction = false;
		}
	}

	// AIBoost: reserve credits for the LLM-demanded dock. While the dock is demanded
	// but not yet built, don't let unit production drain credits below the dock's cost,
	// so the construction yard can actually pay for it (TANK_RUSH spam used to drive
	// credits to 0 and starve the dock build - SCMK4EA 23.12 game). Guarded on having
	// harvesters so blocking units can never stall income entirely, and on the naval
	// expansion not having given up - once the dock is unreachable the reserve would
	// otherwise block unit production for the rest of the game with nothing to save for.
	if (!IsHuman && (AILLMNavyDecision == LLM_NAVY_USE || AILLMNavyDecision == LLM_NAVY_ONLY) && !AINavalGiveUp) {
		bool reserve_soviet = (ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD);
		StructType reserve_dock = reserve_soviet ? STRUCT_SUB_PEN : STRUCT_SHIP_YARD;
		if (BQuantity[reserve_dock] == 0 && UQuantity[UNIT_HARVESTER] > 0) {
			int reserve_cost = BuildingTypeClass::As_Reference(reserve_dock).Cost_Of();
			if (Available_Money() < reserve_cost) {
				return(TICKS_PER_SECOND);
			}
		}
	}

	// AIBoost economy reserve (24.12): same cash floor as AI_Infantry - unit
	// production (tanks, MCVs, extra harvesters) must not eat the cash the ordered
	// refinery / war factory still need. Mostly a safety net: units require a war
	// factory, which is ordered after the refinery (the refinery hands out a free
	// harvester, lifting the reserve). But when the refinery / factory is destroyed
	// early, this keeps the credits for rebuilding the economy instead of flooding
	// tanks with the leftovers.
	// if (!IsHuman && Available_Money() <= AI_EconomyReserve()) {
		// return(TICKS_PER_SECOND);
	// }

	if (BuildUnit != UNIT_NONE) return(TICKS_PER_SECOND);

	//If unit is in production, skip - Mini Franki
	if (UnitInProduction) return(TICKS_PER_SECOND);

	if ((int)(BQuantity[STRUCT_WEAP]) == 0) return(TICKS_PER_SECOND);
	if (CurUnits >= Control.MaxUnit && !IsHuman) return(TICKS_PER_SECOND);

	//AI Max units
	// AIBOOST 26.12: MCV / economy exempt from the tank cap - when the con yard is
	// gone with an MCV in hand the cap must not freeze base recovery (26.12 16:10
	// match: credits 0, CurUnits > AIMaxTanksNr blocked the queue forever).
	// AIBOOST 26.12 (user): harvesters are no longer queued at the war factory
	// ("только танки"), so the old "harvesters below quota" exemption would stay
	// true for the whole match and disable the cap. Economy recovery now means the
	// refinery line: exempt the cap only while the refinery count is below the
	// economy floor (income still owed).
	if (!IsHuman && (int)CurUnits > AIMaxTanksNr) {
		bool econNeeded = ((int)BQuantity[STRUCT_REFINERY] < AI_Economy_RefineryFloor());
		bool baseNeeded = (BQuantity[STRUCT_CONST] == 0 && UQuantity[UNIT_MCV] > 0);
		// AIBOOST 02.02 (user fix 6): a space-starved base may keep producing
		// harvesters even above the tank cap ("если нет земли пусть руду собирает
		// и ставит туда. на этой карте конкретно так можно") - the trucks are the
		// land-clearing workforce of the cramped-base episode.
		AIBaseExpansionState const & capbst = BaseExpState((int)ID);
		bool cramped = (!capbst.GiveUp && (capbst.Active || capbst.Starved || capbst.Failed
			|| capbst.MCVDeployMode || capbst.BuildMCV || capbst.MCVPending));
		if (!econNeeded && !baseNeeded && !cramped) {
			return(TICKS_PER_SECOND);
		}
	}
	// Log unit production decision
	if (AILog.IsEnabled()) {
		AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
			"AI_Unit check: house=%d, cur_units=%d, max=%d, max_tanks=%d, has_warfactory=%d",
			(int)ID, CurUnits, Control.MaxUnit, AIMaxTanksNr, BQuantity[STRUCT_WEAP]);
	}

	//Primary stuff
	if (!UnitInProduction) {
		AICurrentSelectedWeap++;
		if (AICurrentSelectedWeap > AICurrentNrOfWEAPs || AICurrentSelectedWeap < 1) {
			AICurrentSelectedWeap = 1;
		}
	}

	//Check if AI is allowed to make a new base
	if (!IsHuman && UQuantity[UNIT_MCV] > 0 && Rule.AIAllowLastMCVToDoSecondBase && AIMaxConYardsAndMCVs > 1) {
		AllowExtraBaseAtWaypoint = false;
		//Check if its the last MCV to expand to a 2nd base
		if (((UQuantity[UNIT_MCV] + BQuantity[STRUCT_CONST]) == AIMaxConYardsAndMCVs) && IncreaseLimitDone == false) {
			AllowExtraBaseAtWaypoint = true; //Ok, this is the last MCV, do extra base
			AI_Calc2ndBaseLocations();
			
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
					"AI_Unit: MCV expanding to 2nd base, house=%d", (int)ID);
			}
		}
		//Check if AI is allowed to make more bases
		if (Rule.AIAllowMoreMCVsToExtraBase) {
			if (BQuantity[STRUCT_CONST] >= Rule.AIMaxMCVOrConYardsInMainBase) {
				AllowExtraBaseAtWaypoint = true; // we have enough contruction yards in main base and AIAllowMoreMCVsToExraBase is enabled.
				AI_Calc2ndBaseLocations();
			}
		}
	}

	//Make MCV TEST, put speed 20 for faster test
	if (1 == 0) {
		if (!IsHuman && (UQuantity[UNIT_MCV] + BQuantity[STRUCT_CONST]) < AIMaxConYardsAndMCVs && Percent_Chance(33)) {
			if ((UnitTypeClass::As_Reference(UNIT_MCV).Level <= (unsigned)Control.TechLevel)) {
				BuildUnit = UNIT_MCV;
				return(TICKS_PER_SECOND);
			}
		}
	}

	// AIBOOST 26.12 (user): "в варфактори строит ore track, очередь не надо им
	// забивать, только танки" + "вместо оре трака надо ставить ор фактори".
	// The war factory NO LONGER queues harvesters - its queue belongs to the tank
	// doctrine (medium tank for the Allies, AI_MainTankType). Income scales with
	// the refinery line instead: every completed refinery hands out exactly one
	// free harvester (BuildingClass::Grand_Opening) and AI_Building keeps the
	// refinery count at the economy floor (AI_Economy_RefineryFloor), so the
	// "ore factory" replaces the "ore truck" in the build plan. The old harvester
	// deficit repair (sell a refinery when HARV < PROC) and the harvester quota
	// gate below are both REMOVED - the 26.12 22:17 game had the war factory
	// spending its whole queue on HARV while the tank line starved.
	// Make extra harvesters
	// if (!IsHuman) {
	// 	if (IQ >= Rule.IQHarvester && !IsTiberiumShort && BQuantity[STRUCT_REFINERY] > 0) {
	// 		if (Has_Live_Producer(RTTI_UNITTYPE)) {
	// 			if ((int)UQuantity[UNIT_HARVESTER] < AI_Economy_HarvesterQuota()
	// 				&& (Session.Type == GAME_NORMAL || (int)UQuantity[UNIT_HARVESTER] < (int)Rule.AIHarvesterMaxLimit)) {
	// 				if (UnitTypeClass::As_Reference(UNIT_HARVESTER).Level <= (unsigned)Control.TechLevel) {
	// 					BuildUnit = UNIT_HARVESTER;
	// 					return(TICKS_PER_SECOND);
	// 				}
	// 			}
	// 		}
	// 	}
	// }

	// AIBOOST 02.02 (user fix 6): "если нет земли пусть руду собирает и ставит туда.
	// на этой карте конкретно так можно" - while the base is space-starved the war
	// factory MAY queue harvesters (the 26.12 "only tanks" rule is relaxed for the
	// cramped-base episode): the trucks mine the ore overlay under/around the base,
	// the depleted cells become buildable land and the normal build path places the
	// ordered building on them ("и ставит туда"). Capped at quota+2 so the tank line
	// still gets most of the queue once land appears.
	if (!IsHuman && BQuantity[STRUCT_REFINERY] > 0 && Has_Live_Producer(RTTI_UNITTYPE)) {
		AIBaseExpansionState const & bst = BaseExpState((int)ID);
		bool cramped = (!bst.GiveUp && (bst.Active || bst.Starved || bst.Failed
			|| bst.MCVDeployMode || bst.BuildMCV || bst.MCVPending));
		if (cramped
			&& (int)UQuantity[UNIT_HARVESTER] < AI_Economy_HarvesterQuota() + 2
			&& UnitTypeClass::As_Reference(UNIT_HARVESTER).Level <= (unsigned)Control.TechLevel) {
			BuildUnit = UNIT_HARVESTER;
			return(TICKS_PER_SECOND);
		}
	}

	//Make MCV by Bast75, if no conyard directly, otherwise 33% change of expanding
	if (!IsHuman) {
		bool MCVProductionIsPossible = (IsBaseBuilding && !IsTiberiumShort && BQuantity[STRUCT_REPAIR] > 0 && (UnitTypeClass::As_Reference(UNIT_MCV).Level <= (unsigned)Control.TechLevel));
		bool HaveNoConYardAndNoMCV = ((UQuantity[UNIT_MCV] + BQuantity[STRUCT_CONST]) == 0);
		bool NotAtConYardLimit = ((UQuantity[UNIT_MCV] + BQuantity[STRUCT_CONST]) < AIMaxConYardsAndMCVs);
		// AIBoost naval fallback: the dock chain failed and no free MCV exists -
		// queue an MCV without the 33% coin flip so it can be redeployed at the
		// water goal (AINavalBuildMCV is set by AI_Naval_Expansion and cleared
		// once the MCV appears or expansion gives up). The MCV+CONST doctrine
		// limit is deliberately bypassed: this is a one-shot naval expansion
		// MCV, not general base expansion.
		bool NavalMCVRequested = (AINavalBuildMCV && UQuantity[UNIT_MCV] == 0 && MCVProductionIsPossible);
		// AIBOOST 01.01 (user): base-expansion MCV fallback (silo chain could not
		// reach the open area). Same one-shot deterministic queue as the naval
		// fallback: no 33% coin flip, no doctrine cap, no reserve gate.
		AIBaseExpansionState const & bstMcv = BaseExpState((int)ID);
		bool BaseMCVRequested = (bstMcv.BuildMCV && !bstMcv.GiveUp && UQuantity[UNIT_MCV] == 0 && MCVProductionIsPossible);
		// AIBOOST 26.12 (user): "потом ремонтный завод, еще mcv" - once the Service
		// Depot exists and the house still fields exactly ONE base asset (the
		// starting ConYard), the MCV is queued deterministically (no 33% coin
		// flip) in skirmish. The 26.12 17:24 match never built an MCV because the
		// repair bay itself was never queued (phase 7 was rush-mode only) and MCV
		// production requires it. The ==1 test (instead of the doctrine limit)
		// guarantees exactly ONE extra MCV: no runaway base expansion, and a lost
		// MCV is rebuilt.
		// AIBOOST 31.12 (SPEC 2026-12-31-rush-tank-queue-economy + user
		// follow-up): under a ground rush the MCV is never free. The expansion
		// MCV (deterministic chain + 33% branch) additionally waits for
		// AI_ExpansionChainAllowed() - the FIX->MCV chain is deferred until the
		// tanks accumulate and never happens on small maps. The base-recovery
		// MCV (no ConYard and no MCV in hand) is NO LONGER exempt from the cash
		// reserve either ("как у игрока" - the player pays for the rebuild
		// too); it only skips the tank-count / small-map gate. The naval
		// expansion MCV stays exempt (separate doctrine).
		int aibMcvReserve = AI_TankRushReserve();
		bool aibMcvCashOk = (aibMcvReserve <= 0)
			|| (Available_Money() >= (int)(UnitTypeClass::As_Reference(UNIT_MCV).Cost_Of() * CostBias) + aibMcvReserve);
		bool aibExpansionOk = AI_ExpansionChainAllowed();
		bool aibChainMCV = (Session.Type != GAME_NORMAL) && (int)BQuantity[STRUCT_REPAIR] > 0
			&& ((UQuantity[UNIT_MCV] + BQuantity[STRUCT_CONST]) == 1)
			&& NotAtConYardLimit && MCVProductionIsPossible && aibMcvCashOk && aibExpansionOk;
		if (NavalMCVRequested || BaseMCVRequested || aibChainMCV
			|| (MCVProductionIsPossible && NotAtConYardLimit && aibMcvCashOk
				&& (HaveNoConYardAndNoMCV || (aibExpansionOk && Percent_Chance(33))))) {
			BuildUnit = UNIT_MCV;
			return(TICKS_PER_SECOND);
		}
	}

	//Naval war and no ground war? Don't make too much of this, focus more on naval.
	if (AIDetectedNavalWar && !AIDetectHumanGroundWar && !IsHuman) {
		if (BQuantity[STRUCT_ADVANCED_TECH] > 0 && Percent_Chance(33) && (int)UQuantity[UNIT_CHRONOTANK] < Rule.AIMaxChronotanks) {
			BuildUnit = UNIT_CHRONOTANK; // These can chronoshift to enemy, other units are useless in non-groundwar.
			return(TICKS_PER_SECOND);
		}
		if (Percent_Chance(Rule.AIGroundUnitSlowDown)) {
			return(TICKS_PER_SECOND);
		}
	}

	if (Session.Type == GAME_NORMAL) {

		int counter[UNIT_COUNT];
		memset(counter, 0x00, sizeof(counter));

		/*
		**	Build a list of the maximum of each type we wish to produce. This will be
		**	twice the number required to fill all teams.
		*/
		int index;
		for (index = 0; index < Teams.Count(); index++) {
			TeamClass * tptr = Teams.Ptr(index);
			if (tptr != NULL) {
				TeamTypeClass const * team = tptr->Class;
				if (((team->IsReinforcable && !tptr->IsFullStrength) || (!tptr->IsForcedActive && !tptr->IsHasBeen && !tptr->JustAltered)) && team->House == Class->House) {
					for (int subindex = 0; subindex < team->ClassCount; subindex++) {
						TechnoTypeClass const * memtype = team->Members[subindex].Class;
						if (memtype->What_Am_I() == RTTI_UNITTYPE) {
							counter[((UnitTypeClass const *)memtype)->Type] = 1;
						}
					}
				}
			}
		}

		/*
		**	Team types that are flagged as prebuilt, will always try to produce enough
		**	to fill one team of this type regardless of whether there is a team active
		**	of that type.
		*/
		for (index = 0; index < TeamTypes.Count(); index++) {
			TeamTypeClass const * team = TeamTypes.Ptr(index);
			if (team != NULL && team->House == Class->House && team->IsPrebuilt && (!team->IsAutocreate || IsAlerted)) {
				for (int subindex = 0; subindex < team->ClassCount; subindex++) {
					TechnoTypeClass const * memtype = team->Members[subindex].Class;

					if (memtype->What_Am_I() == RTTI_UNITTYPE) {
						int subtype = ((UnitTypeClass const *)memtype)->Type;
						counter[subtype] = max(counter[subtype], team->Members[subindex].Quantity);
					}
				}
			}
		}

		/*
		**	Reduce the theoretical maximum by the actual number of objects currently
		**	in play.
		*/
		for (int uindex = 0; uindex < Units.Count(); uindex++) {
			UnitClass * unit = Units.Ptr(uindex);
			if (unit != NULL && unit->Is_Recruitable(this) && counter[unit->Class->Type] > 0) {
				counter[unit->Class->Type]--;
			}
		}

		/*
		**	Pick to build the most needed object but don't consider those objects that
		**	can't be built because of scenario restrictions or insufficient cash.
		*/
		int bestval = -1;
		int bestcount = 0;
		UnitType bestlist[UNIT_COUNT];
		for (UnitType utype = UNIT_FIRST; utype < UNIT_COUNT; utype++) {
			if (counter[utype] > 0 && Can_Build(&UnitTypeClass::As_Reference(utype), Class->House) && UnitTypeClass::As_Reference(utype).Cost_Of() <= Available_Money()) {
				if (bestval == -1 || bestval < counter[utype]) {
					bestval = counter[utype];
					bestcount = 0;
				}
				bestlist[bestcount++] = utype;
			}
		}

		/*
		**	The unit type to build is now known. Fetch a pointer to the techno type class.
		*/
		if (bestcount) {
			BuildUnit = bestlist[Random_Pick(0, bestcount - 1)];
		}
	}

	if (IsBaseBuilding) {

		// AIBOOST (25.12): Deterministic main-battle-tank doctrine for computer
		// houses in skirmish / online (campaign keeps the weighted pick below).
		// The 24.12 match showed why: the weighted random pick let support
		// units and expensive heavy tanks dilute the war-factory queue - 102
		// infantry starts vs 7 tanks in one game. Now, whenever a living war
		// factory exists and a main battle tank is available, the queue
		// deterministically gets that tank. Heavy tanks (Mammoth) are a small
		// standing quota (max 4) that may only be bought out of a surplus
		// which still covers the next main tank. While the main tank is not
		// affordable, the AI holds the queue and saves for it instead of
		// draining credits on anything else.
		// AIBOOST 31.12 (user): the infantry rush (mode 5) never buys tanks
		// WHILE THE RUSH IS THE PLAN - "бот пошёл в танки и тд, надо продавить
		// пехотой и не спускать деньги". The building side blocks WEAP
		// (AIWarFactoryLimit=0 + the preferred-structures clamp), so this gate
		// is defence in depth for a pre-placed / captured factory.
		// AIBOOST 31.12 (user, round 4): "если 2-3 волны пехоты не победили
		// надо переходить в танки" - once the tank fallback arms
		// (AIB_TANK_FALLBACK_WAVES waves sent without breaking the enemy) the
		// mode-5 house buys main battle tanks like any other skirmish house;
		// the HouseClass::AI hammer sends them out with the infantry.
		if (!IsHuman && Session.Type != GAME_NORMAL && AILLMNavyDecision != LLM_NAVY_ONLY
			&& (AIPersonalStrategyMode != 5 || AIB_TankFallback(this))
			&& Has_Live_Producer(RTTI_UNITTYPE)) {
			UnitType mainTank = AI_MainTankType();
			// AIBOOST 26.12: if the main tank type is banned after repeated
			// production failures (factory lost / placement aborted), abort the
			// attempt instead of retrying forever - fall through to the weighted
			// pick, which now also skips banned types.
			if (mainTank != UNIT_NONE && Is_Unit_Build_Banned(mainTank)) {
				mainTank = UNIT_NONE;
			}
			if (mainTank != UNIT_NONE) {
				int mainCost = (int)(UnitTypeClass::As_Reference(mainTank).Cost_Of() * CostBias);
				UnitType pick = mainTank;

				// Heavy-tank quota: a few Mammoths as punch, never the spam unit.
				if ((int)UQuantity[UNIT_HTANK] < 4
					&& Can_Build(&UnitTypeClass::As_Reference(UNIT_HTANK), ActLike)
					&& UnitTypeClass::As_Reference(UNIT_HTANK).Level <= (unsigned)Control.TechLevel) {
					int heavyCost = (int)(UnitTypeClass::As_Reference(UNIT_HTANK).Cost_Of() * CostBias);
					if (Available_Money() >= mainCost + heavyCost) {
						pick = UNIT_HTANK;
					}
				}

				if (Available_Money() < mainCost) {
					// Not enough credits yet: hold the queue and save for the
					// tank instead of spending on anything else (the existing
					// harvesters keep the income flowing).
					return(TICKS_PER_SECOND);
				}

				BuildUnit = pick;

				if (AILog.IsEnabled()) {
					const char* tname = UnitTypeClass::As_Reference(BuildUnit).Name();
					AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
						"AI_Unit tank doctrine: house=%d, building unit=%d (%s), cur_units=%d, money=%d",
						(int)ID, (int)BuildUnit, tname ? tname : "???", CurUnits, Available_Money());
				}
				return(TICKS_PER_SECOND);
			}
			// No main battle tank at this faction / tech level - fall through
			// to the weighted pick below (support units etc.).
		}

		int counter[UNIT_COUNT];
		int total = 0;
		UnitType index;
		for (index = UNIT_FIRST; index < UNIT_COUNT; index++) {
			UnitTypeClass const * utype = &UnitTypeClass::As_Reference(index);
			// AIBOOST 26.12: skip unit types banned after repeated production
			// failures (factory lost / placement aborted) - abort instead of retry.
			if (Can_Build(utype, ActLike) 
				&& !Is_Unit_Build_Banned(index)
				&& utype->Type != UNIT_HARVESTER 
				&& utype->Type != UNIT_MINELAYER 
				&& utype->Type != UNIT_MCV 
				&& (utype->Type != UNIT_CHRONOTANK || (utype->Type == UNIT_CHRONOTANK && UQuantity[UNIT_CHRONOTANK] < Rule.AIMaxChronotanks +1))
				) { // && utype->Type != UNIT_MAD
				if (utype->PrimaryWeapon != NULL) {
					counter[index] = 20; // default prio level for a unit with a PrimaryWeapon
				}
				else {
					counter[index] = 1; // default prio level for a unit with no guns.
				}
				if (utype->Type == UNIT_DEMOTRUCK) { // Give the DemoTruck a own prio level
					counter[index] = 12;
				}
				if (utype->Type == UNIT_CHRONOTANK) { // Give the Chrono Tank a own prio level
					counter[index] = 5;
				}
				if (utype->Type == UNIT_MAD) { // Give the Mad Tank a own prio level
					counter[index] = 5;
				}
				// Standing tank-spam doctrine: every computer house mass-produces its main
				// battle tanks even without an LLM directive - they outweigh other armed units
				// in the weighted pick (the rush-strategy bonus below stacks on top).
				if (utype->Type == UNIT_MTANK || utype->Type == UNIT_MTANK2 || utype->Type == UNIT_LTANK) {
					counter[index] += 30;
				} else if (utype->Type == UNIT_HTANK) {
					// Mammoth (HTANK) is powerful but expensive; keep its weight well below
					// the main battle tanks so the AI does not spam Mammoths.
					counter[index] += 8;
				}
				// LLM macro-strategist production priorities (LLMStrategist).
				if (LLMStrategist_DirectiveActive()) {
					if (utype->Type == UNIT_MTANK || utype->Type == UNIT_MTANK2 || utype->Type == UNIT_LTANK) {
						// TANYA_GROUND is a tank push too - Tanya only walks with the
						// wave once the economy gate opens (AIBoost 24.12 user).
						if (LLMStrategist_StrategyIs(LLM_STRAT_TANK_RUSH) || LLMStrategist_StrategyIs(LLM_STRAT_CHRONO_FLANK) || LLMStrategist_StrategyIs(LLM_STRAT_HUNT_HARVESTERS) || LLMStrategist_StrategyIs(LLM_STRAT_TANYA_GROUND)) {
							counter[index] += 60;
						}
					}
					if (utype->Type == UNIT_HTANK) {
						// Mammoth stays a limited heavy punch, never the spam unit.
						if ((LLMStrategist_StrategyIs(LLM_STRAT_TANK_RUSH) || LLMStrategist_StrategyIs(LLM_STRAT_CHRONO_FLANK) || LLMStrategist_StrategyIs(LLM_STRAT_HUNT_HARVESTERS) || LLMStrategist_StrategyIs(LLM_STRAT_TANYA_GROUND))
							&& UQuantity[UNIT_HTANK] < 4) {
							counter[index] += 20;
						}
					}
					if (utype->Type == UNIT_CHRONOTANK) {
						if (LLMStrategist_StrategyIs(LLM_STRAT_TANK_RUSH) || LLMStrategist_StrategyIs(LLM_STRAT_CHRONO_FLANK)) {
							counter[index] += 25;
						}
					}
					if (utype->Type == UNIT_ARTY || utype->Type == UNIT_V2_LAUNCHER) {
						if (LLMStrategist_StrategyIs(LLM_STRAT_CRUISER_SIEGE)) counter[index] += 25;
						else if (LLMStrategist_StrategyIs(LLM_STRAT_DEFEND)) counter[index] += 10;
					}
					if (utype->Type == UNIT_APC && LLMStrategist_WantsChinookTanya()) {
						counter[index] += 20;
					}
				}
			}
			else {
				counter[index] = 0;
			}
			total += counter[index];
		}
		
		if (total > 0) {
			int choice = Random_Pick(0, total - 1);
			for (index = UNIT_FIRST; index < UNIT_COUNT; index++) {
				if (choice < counter[index]) {
					BuildUnit = index;
					
					if (AILog.IsEnabled()) {
						AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
							"AI_Unit DECISION: house=%d, building unit=%d, cur_units=%d, max=%d",
							(int)ID, BuildUnit, CurUnits, Control.MaxUnit);
					}
					
					break;
				}
				choice -= counter[index];
			}
		}
	}
	return(TICKS_PER_SECOND);
}


int HouseClass::AI_Vessel(void)
{
	assert(Houses.ID(this) == ID);
	
	// --- Production stall watchdog (computer houses only) ---------------------------
	// BuildVessel / VesselInProduction can only progress while a living dock exists;
	// if the last shipyard/sub pen died, clear the stale state so the AI doesn't wait forever.
	if (!IsHuman) {
		if (BuildVessel != VESSEL_NONE && !Has_Live_Producer(RTTI_VESSELTYPE)) {
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "AI_Vessel watchdog: cleared stale BuildVessel=%d (no live producer building)", (int)BuildVessel);
			}
			BuildVessel = VESSEL_NONE;
		}
		if (VesselInProduction && !Has_Active_Factory_Product(RTTI_VESSELTYPE)) {
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "AI_Vessel watchdog: cleared stale VesselInProduction (producing factory gone)");
			}
			VesselInProduction = false;
		}
	}

	// AIBoost 29.12.2026 (round 8): amphib-op LST production diagnostics.
	// The 21:21 test force-built its 3rd LST at 21:15:30 and then NEVER built
	// another one while 70+ combat vehicles stranded on the home island
	// (user: "транспорт не добавляется") - every blocking path (dock busy with
	// another build, stuck VesselInProduction, money, Can_Build, MaxVessel,
	// production ban) returns silently, so the blocker stayed unknown.
	// Throttled 30 s per house: dump the FULL production state whenever the op
	// wants more LSTs than are alive, so the next test shows exactly which
	// condition starves the fleet. Placed BEFORE the BuildVessel early-out on
	// purpose - a dock stuck on another build is a prime suspect.
	if (!IsHuman && Rule.AIUseLLM && LLMStrategist_BasesWaterSeparated(this)) {
		static DWORD lastLstDiagMs[HOUSE_COUNT];
		int liveT = LLMStrategist_CountLiveTransports(this);
		int wantT = LLMStrategist_DesiredTransports(this);
		if (liveT < wantT) {
			// AIBoost 30.12.2026 (round 10): dock-selector clamp BEFORE the
			// BuildVessel early-out further down. The 23:38 test proved the
			// round-9 clamp inside the force-build block never re-runs once an
			// order is armed: buildVessel=3 (VESSEL_TRANSPORT) sat armed with
			// selSub=0/1 for the WHOLE session and zero Production_Begun: VESSEL
			// - the early-out skips the entire function, the in-block clamp only
			// executes while BuildVessel == VESSEL_NONE, and BUILDING.CPP:6463-
			// 6471 marks a dock primary only when its 1-based live index equals
			// the selector, so selSub=0 meant NO dock was ever primary and the
			// armed order starved with money to burn (canBuild=1, cost=700,
			// money up to 2442). Clamp on every tick the op wants more LSTs so
			// an armed order always has a primary dock, whichever code path
			// armed it.
			if (LLMStrategist_AmphibOpArmed(this)) {
				int liveSubs10 = (int)BQuantity[STRUCT_SUB_PEN];
				int liveYards10 = (int)BQuantity[STRUCT_SHIP_YARD];
				if (AICurrentSelectedSubPen < 1 || AICurrentSelectedSubPen > liveSubs10) {
					AICurrentSelectedSubPen = 1;
				}
				if (AICurrentSelectedShipYard < 1 || AICurrentSelectedShipYard > liveYards10) {
					AICurrentSelectedShipYard = 1;
				}
			}
			DWORD nowT = GetTickCount();
			if (lastLstDiagMs[ID] == 0 || (LONG)(nowT - lastLstDiagMs[ID]) >= 30000) {
				lastLstDiagMs[ID] = nowT;
				AILog.Log(AI_LOG_INFO, AI_MOD_LLM,
					"AmphibOp: house=%d LST prod state (live=%d want=%d armed=%d banned=%d buildVessel=%d inProd=%d ships=%d subs=%d vessels=%d/%d canBuild=%d money=%d cost=%d selSub=%d/%d selYard=%d/%d)",
					(int)ID, liveT, wantT,
					LLMStrategist_AmphibOpArmed(this) ? 1 : 0,
					Is_Vessel_Build_Banned(VESSEL_TRANSPORT) ? 1 : 0,
					(int)BuildVessel, VesselInProduction ? 1 : 0,
					(int)BQuantity[STRUCT_SHIP_YARD], (int)BQuantity[STRUCT_SUB_PEN],
					(int)CurVessels, (int)Control.MaxVessel,
					Can_Build(&VesselTypeClass::As_Reference(VESSEL_TRANSPORT), ActLike) ? 1 : 0,
					(int)Available_Money(),
					(int)VesselTypeClass::As_Reference(VESSEL_TRANSPORT).Cost_Of(),
					// AIBoost 29.12.2026 (round 9): dock selectors - the primary-
					// factory gate (BUILDING.CPP:6502) matches these against the
					// live dock indices; selSub=0/N with buildVessel armed was the
					// 22:45 starvation signature.
					(int)AICurrentSelectedSubPen, (int)AICurrentNrOfSubPens,
					(int)AICurrentSelectedShipYard, (int)AICurrentNrOfShipYards);
			}
		}
	}

	// SPEC 2027-01-01 (user, match 01.01 01:39): drop-cargo priority. Under the
	// algorithmic AIR drop advice with the Chinook already up but the Tanya
	// payload still missing (< 2), the dock must NOT spend the economy on a fleet
	// - the 01:39 match burned everything on 7 LST + 10 subs + 10 POWER while the
	// Chinook stood payload-less and Tanya (1500) stayed unaffordable. Naval
	// production resumes as soon as the cargo is assembled or the advice flips.
	// The barracks requirement prevents a deadlock when no barracks survives.
	if (!IsHuman && LLMStrategist_DropAdviceAir(this)
		&& (int)AQuantity[AIRCRAFT_TRANSPORT] > 0
		&& (int)IQuantity[INFANTRY_TANYA] < 2
		&& (BQuantity[STRUCT_BARRACKS] > 0 || BQuantity[STRUCT_TENT] > 0)) {
		return(TICKS_PER_SECOND);
	}

	if (BuildVessel != VESSEL_NONE) return(TICKS_PER_SECOND);

	//If vessel is in production, skip - Mini Franki
	if (VesselInProduction) return(TICKS_PER_SECOND);

	if ((int)(BQuantity[STRUCT_SHIP_YARD] + BQuantity[STRUCT_SUB_PEN]) == 0) return(TICKS_PER_SECOND);

	// AIBoost 26.12 (SPEC 2026-12-26-water-transport-landing): forced LST
	// production for the amphibious op. On water-separated (island) maps the
	// ground wave can NEVER reach the enemy, so the transport must be built
	// regardless of naval-war detection, the AIMaxNavalNr ini cap or the 90%
	// skip below. Live-LST target: LLMStrategist_DesiredTransports (ceil of
	// the stranded home-island tank count / 5, clamped to [3, 8]); the engine
	// MaxVessel cap and the production-ban watchdog (Is_Vessel_Build_Banned,
	// checked inside LLMStrategist_AmphibOpArmed) still apply.
	if (!IsHuman && LLMStrategist_AmphibOpArmed(this)) {
		// 27.12.2026: count what the op actually waves over (alive, own house,
		// not in limbo) instead of Is_Recruitable - a wave LST holding in
		// MISSION_GUARD is not recruitable under some rules.ini mission tables
		// and the old count made the gate see live LSTs=0 next to living
		// transports, force-building duplicates (27.12 game: 4 LSTs, 1 used).
		int lstCount = LLMStrategist_CountLiveTransports(this);
		// AIBoost 28.12.2026: fleet target scales with the stranded home-island
		// tank count (ceil(stranded / 5), clamped to [3, 8]) instead of the
		// fixed cap of 3 - two 3-LST waves left most of a big tank army idle
		// on the island (user: "транспорта ... мало так").
		int lstTarget = LLMStrategist_DesiredTransports(this);
		if (lstCount < lstTarget && (int)CurVessels < Control.MaxVessel &&
			Can_Build(&VesselTypeClass::As_Reference(VESSEL_TRANSPORT), ActLike) &&
			VesselTypeClass::As_Reference(VESSEL_TRANSPORT).Cost_Of() <= Available_Money()) {
			// AIBoost 29.12.2026 (round 9): DOCK-SELECTOR INIT. A dock only
			// starts production when AIThisIsPrimaryFactory (BUILDING.CPP:
			// 6502), which the "Primary stuff" loop sets ONLY for the dock
			// whose index == AICurrentSelectedSubPen / AICurrentSelectedShipYard
			// - and both selectors START AT 0 and advance ONLY in AI_Vessel's
			// non-forced tail (the "Primary stuff" increment below), which the
			// BuildVessel early-out at the top of this function skips forever
			// once the force-build order is armed. On island maps the tail is
			// starved anyway (the 90 % naval-war skip and the AIMaxNavalNr /
			// AverageEnemyVessels gates return before it), so NO dock was ever
			// primary and the armed order starved with money to burn (22:45
			// test: buildVessel=3, money=3014, cost=700, canBuild=1, subs=1,
			// ZERO Production_Begun: VESSEL for the whole session - the user's
			// "транспорт не добавляется"). Clamp the selectors into
			// [1, live count] the moment the order is armed so the first dock
			// is primary immediately; the tail's rotation still cycles them
			// normally once the order clears.
			int liveSubs = (int)BQuantity[STRUCT_SUB_PEN];
			int liveYards = (int)BQuantity[STRUCT_SHIP_YARD];
			if (AICurrentSelectedSubPen < 1 || AICurrentSelectedSubPen > liveSubs) {
				AICurrentSelectedSubPen = 1;
			}
			if (AICurrentSelectedShipYard < 1 || AICurrentSelectedShipYard > liveYards) {
				AICurrentSelectedShipYard = 1;
			}
			BuildVessel = VESSEL_TRANSPORT;
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_LLM,
					"AmphibOp: house=%d force-building LST (live LSTs=%d, target=%d)", (int)ID, lstCount, lstTarget);
			}
			return(TICKS_PER_SECOND);
		}
	}

	// Check if nr of Vessels isn't above game limit
	if (CurVessels >= Control.MaxVessel && !IsHuman) {
		return(TICKS_PER_SECOND);
	}

	//AI max vessels set by ini file
	if (!IsHuman && (int)CurVessels > AIMaxNavalNr) {
		return(TICKS_PER_SECOND);
	}

	if (!IsHuman && (int)CurVessels > AverageEnemyVessels) {
		return(TICKS_PER_SECOND);
	}

	//It's not an Nava war, don't build too much of it (90% change of skipping it)
	if (!AIDetectedNavalWar && !LLMStrategist_StrategyIs(LLM_STRAT_CRUISER_SIEGE) && !IsHuman) {
		if (Percent_Chance(90)) {
			return(TICKS_PER_SECOND);
		}
	}

	//Primary stuff:
	if (!VesselInProduction) {
		AICurrentSelectedSubPen++;
		if (AICurrentSelectedSubPen > AICurrentNrOfSubPens || AICurrentSelectedSubPen < 1) {
			AICurrentSelectedSubPen = 1;
		}
		AICurrentSelectedShipYard++;
		if (AICurrentSelectedShipYard > AICurrentNrOfShipYards || AICurrentSelectedShipYard < 1) {
			AICurrentSelectedShipYard = 1;
		}
	}

	if (Session.Type == GAME_NORMAL) {

		int counter[VESSEL_COUNT];
		if (Session.Type == GAME_NORMAL) {
			memset(counter, 0x00, sizeof(counter));
		}
		else {
			for (VesselType index = VESSEL_FIRST; index < VESSEL_COUNT; index++) {
				if (Can_Build(&VesselTypeClass::As_Reference(index), Class->House) && VesselTypeClass::As_Reference(index).Level <= (unsigned)Control.TechLevel) {
					counter[index] = 16;
				}
				else {
					counter[index] = 0;
				}
			}
		}

		/*
		**	Build a list of the maximum of each type we wish to produce. This will be
		**	twice the number required to fill all teams.
		*/
		int index;
		for (index = 0; index < Teams.Count(); index++) {
			TeamClass * tptr = Teams.Ptr(index);
			if (tptr) {
				TeamTypeClass const * team = tptr->Class;

				if (((team->IsReinforcable && !tptr->IsFullStrength) || (!tptr->IsForcedActive && !tptr->IsHasBeen && !tptr->JustAltered)) && team->House == Class->House) {
					for (int subindex = 0; subindex < team->ClassCount; subindex++) {
						if (team->Members[subindex].Class->What_Am_I() == RTTI_VESSELTYPE) {
							counter[((VesselTypeClass const *)(team->Members[subindex].Class))->Type] = 1;
						}
					}
				}
			}
		}

		/*
		**	Team types that are flagged as prebuilt, will always try to produce enough
		**	to fill one team of this type regardless of whether there is a team active
		**	of that type.
		*/
		for (index = 0; index < TeamTypes.Count(); index++) {
			TeamTypeClass const * team = TeamTypes.Ptr(index);
			if (team) {
				if (team->House == Class->House && team->IsPrebuilt && (!team->IsAutocreate || IsAlerted)) {
					for (int subindex = 0; subindex < team->ClassCount; subindex++) {
						if (team->Members[subindex].Class->What_Am_I() == RTTI_VESSELTYPE) {
							int subtype = ((VesselTypeClass const *)(team->Members[subindex].Class))->Type;
							counter[subtype] = max(counter[subtype], team->Members[subindex].Quantity);
						}
					}
				}
			}
		}

		/*
		**	Reduce the theoretical maximum by the actual number of objects currently
		**	in play.
		*/
		for (int vindex = 0; vindex < Vessels.Count(); vindex++) {
			VesselClass * unit = Vessels.Ptr(vindex);
			if (unit != NULL && unit->Is_Recruitable(this) && counter[unit->Class->Type] > 0) {
				counter[unit->Class->Type]--;
			}
		}

		/*
		**	Pick to build the most needed object but don't consider those object that
		**	can't be built because of scenario restrictions or insufficient cash.
		*/
		int bestval = -1;
		int bestcount = 0;
		VesselType bestlist[VESSEL_COUNT];
		for (VesselType utype = VESSEL_FIRST; utype < VESSEL_COUNT; utype++) {
			if (counter[utype] > 0 && Can_Build(&VesselTypeClass::As_Reference(utype), Class->House) && VesselTypeClass::As_Reference(utype).Cost_Of() <= Available_Money()) {
				if (bestval == -1 || bestval < counter[utype]) {
					bestval = counter[utype];
					bestcount = 0;
				}
				bestlist[bestcount++] = utype;
			}
		}

		/*
		**	The unit type to build is now known. Fetch a pointer to the techno type class.
		*/
		if (bestcount) {
			BuildVessel = bestlist[Random_Pick(0, bestcount - 1)];
		}
	}

	if (IsBaseBuilding) {
		//Added by Bast75, this was empy, result no naval units in skirmish. We want them!!!

		// Radar tactic plan (one-shot, USSR): rank-1 NAVAL_PUSH prioritizes the
		// missile submarine. The plan parser already rejects NAVAL_PUSH when the
		// missile sub is not buildable (no Aftermath content), so the VESSEL_CA
		// fallback below only matters for houses where both exist.
		// if ((ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD) &&
			// LLMStrategist_RadarPlanActive() && LLMStrategist_RadarPlanRank(RADAR_TACTIC_NAVAL_PUSH) == 1) {
			// if (Can_Build(&VesselTypeClass::As_Reference(VESSEL_MISSILESUB), ActLike)) {
				// BuildVessel = VESSEL_MISSILESUB;
				// return(TICKS_PER_SECOND);
			// }
			// if (Can_Build(&VesselTypeClass::As_Reference(VESSEL_CA), ActLike)) {
				// BuildVessel = VESSEL_CA;
				// return(TICKS_PER_SECOND);
			// }
		// }

		// LLM macro-strategist: CRUISER_SIEGE prioritizes the heavy siege ship.
		// AIBOOST 26.12: skip vessel types banned after repeated production
		// failures (dock lost / placement aborted) - abort instead of retry.
		if (LLMStrategist_StrategyIs(LLM_STRAT_CRUISER_SIEGE)) {
			if (Can_Build(&VesselTypeClass::As_Reference(VESSEL_CA), ActLike) && !Is_Vessel_Build_Banned(VESSEL_CA)) {
				BuildVessel = VESSEL_CA;
				return(TICKS_PER_SECOND);
			}
			if (Can_Build(&VesselTypeClass::As_Reference(VESSEL_MISSILESUB), ActLike) && !Is_Vessel_Build_Banned(VESSEL_MISSILESUB)) {
				BuildVessel = VESSEL_MISSILESUB;
				return(TICKS_PER_SECOND);
			}
		}

		//allies, x change of first unit, otherwise x change of second unit, else make the 3rth one.
		if (Can_Build(&VesselTypeClass::As_Reference(VESSEL_PT), ActLike) && !Is_Vessel_Build_Banned(VESSEL_PT) && Percent_Chance(Rule.AIAlliesVesselPTPercentage))
		{
			BuildVessel = VESSEL_PT;
			return(TICKS_PER_SECOND);
		}
		if (Can_Build(&VesselTypeClass::As_Reference(VESSEL_DD), ActLike) && !Is_Vessel_Build_Banned(VESSEL_DD) && Percent_Chance(Rule.AIAlliesVesselDDPercentage))
		{
			BuildVessel = VESSEL_DD;
			return(TICKS_PER_SECOND);
		}
		if (Can_Build(&VesselTypeClass::As_Reference(VESSEL_CA), ActLike) && !Is_Vessel_Build_Banned(VESSEL_CA))
		{
			BuildVessel = VESSEL_CA;
			return(TICKS_PER_SECOND);
		}

		//soviet, x change of first unit, otherwise make the other one.
		if (Can_Build(&VesselTypeClass::As_Reference(VESSEL_SS), ActLike) && Percent_Chance(Rule.AISovietVesselSubPercentage))
		{
			BuildVessel = VESSEL_SS;
			return(TICKS_PER_SECOND);
		}
		if (Can_Build(&VesselTypeClass::As_Reference(VESSEL_MISSILESUB), ActLike))
		{
			BuildVessel = VESSEL_MISSILESUB;
			return(TICKS_PER_SECOND);
		}

	}
	return(TICKS_PER_SECOND);
}



/***********************************************************************************************
 * HouseClass::AI_Infantry -- Determines the infantry unit to build.                           *
 *                                                                                             *
 *    This routine handles the general case of determining what infantry unit to build         *
 *    next.                                                                                    *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Returns with the number of game frames to delay before being called again.         *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/29/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
int HouseClass::AI_Infantry(void)
{
	assert(Houses.ID(this) == ID);

	// --- Production stall watchdog (computer houses only) ---------------------------
	// BuildInfantry / InfantryInProduction can only progress while a living barracks/tent exists;
	// if the last one died, clear the stale state so the AI doesn't wait forever.
	if (!IsHuman) {
		if (BuildInfantry != INFANTRY_NONE && !Has_Live_Producer(RTTI_INFANTRYTYPE)) {
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "AI_Infantry watchdog: cleared stale BuildInfantry=%d (no live producer building)", (int)BuildInfantry);
			}
			BuildInfantry = INFANTRY_NONE;
		}
		if (InfantryInProduction && !Has_Active_Factory_Product(RTTI_INFANTRYTYPE)) {
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "AI_Infantry watchdog: cleared stale InfantryInProduction (producing factory gone)");
			}
			InfantryInProduction = false;
		}
	}

	if (BuildInfantry != INFANTRY_NONE) return(TICKS_PER_SECOND);

	//If infantry is in production, skip - Mini Franki
	if (InfantryInProduction) return(TICKS_PER_SECOND);

	if ((int)(BQuantity[STRUCT_BARRACKS] + BQuantity[STRUCT_TENT]) == 0) return(TICKS_PER_SECOND);
	if (CurInfantry >= Control.MaxInfantry && !IsHuman) return(TICKS_PER_SECOND);

	//AI Max infantry
	if (!IsHuman && (int)CurInfantry > AIMaxInfantryNr) {
		return(TICKS_PER_SECOND);
	}

	// AIBoost economy gate (rigid build order): while the ordered buildout has
	// no income yet (zero harvesters), barracks infantry must NOT drain the cash
	// the refinery / war factory need. The vanilla team-reinforcement flood kept
	// credits below the refinery cost forever - "infantry spam, then frozen, no
	// ore" (SCMK4EA 24.12 game: credits=4, 0 buildings, refinery never queued).
	// The gate lifts as soon as one harvester exists (income flowing) or the
	// whole order is done; rush doctrines (3/4/5) report phase DONE and are
	// unaffected (R0.4); houses that cannot build harvesters at all (IQ too low)
	// keep the vanilla flood rather than freezing completely.
	// if (!IsHuman && !IsTiberiumShort && UQuantity[UNIT_HARVESTER] == 0
		// && IQ >= Rule.IQHarvester
		// && AI_Build_Order_Phase() < AI_BUILD_ORDER_DONE) {
		// return(TICKS_PER_SECOND);
	// }

	// AIBoost economy reserve (user request 24.12): while the rigid order still owes
	// the first refinery / war factory and no harvester exists, keep that much cash in
	// hand - infantry is produced only while the balance stays ABOVE the reserve, so
	// the bot never drains everything into infantry and can always afford the refinery
	// and the factory afterwards. The freeze above already stops the flood for normal
	// houses; this floor additionally covers its escapes (houses below
	// Rule.IQHarvester) and any future production path that drains credits early.
	// if (!IsHuman && Available_Money() <= AI_EconomyReserve()) {
		// return(TICKS_PER_SECOND);
	// }

	// AIBOOST (25.12): skirmish tank reserve (economy-parity change). The war
	// factory queue belongs to the tank doctrine (AI_Unit); infantry may only
	// spend what is left AFTER the next main battle tank is covered, so a
	// barracks flood can never starve the tank stream again (24.12 match:
	// 102 infantry starts vs 7 tanks). While a tank is already queued or in
	// production, infantry needs a clear surplus (2x tank price). Houses
	// without a war factory yet keep the original behaviour (early defensive
	// garrison). Campaign (GAME_NORMAL) is untouched.
	if (!IsHuman && Session.Type != GAME_NORMAL && (int)BQuantity[STRUCT_WEAP] > 0) {
		UnitType mainTank = AI_MainTankType();
		if (mainTank != UNIT_NONE) {
			int tankCost = (int)(UnitTypeClass::As_Reference(mainTank).Cost_Of() * CostBias);
			int money = Available_Money();
			if (money <= tankCost) {
				// Cannot cover the next tank - save for it instead of infantry.
				return(TICKS_PER_SECOND);
			}
			if ((BuildUnit != UNIT_NONE || UnitInProduction) && money <= tankCost * 2) {
				// A tank is already ordered / building: infantry only out of a
				// healthy surplus, never on top of the tank order.
				return(TICKS_PER_SECOND);
			}
		}
	}

	//Primary stuff:
	if (!InfantryInProduction) {
		AICurrentSelectedBarrack++;
		if (AICurrentSelectedBarrack > AICurrentNrOfBarracks || AICurrentSelectedBarrack < 1) {
			AICurrentSelectedBarrack = 1;
		}
		AICurrentSelectedTent++;
		if (AICurrentSelectedTent > AICurrentNrOfTents || AICurrentSelectedTent < 1) {
			AICurrentSelectedTent = 1;
		}
	}

	//Naval war and no ground war? Don't make too much of this, focus more on naval.
	if (AIDetectedNavalWar && !AIDetectHumanGroundWar && !IsHuman) {
		if (Percent_Chance(Rule.AIGroundUnitSlowDown)) {
			return(TICKS_PER_SECOND);
		}
	}

	if (Session.Type == GAME_NORMAL) {
		TechnoTypeClass const * techno = 0;
		int counter[INFANTRY_COUNT];
		memset(counter, 0x00, sizeof(counter));

		/*
		**	Build a list of the maximum of each type we wish to produce. This will be
		**	twice the number required to fill all teams.
		*/
		int index;
		for (index = 0; index < Teams.Count(); index++) {
			TeamClass * tptr = Teams.Ptr(index);
			if (tptr != NULL) {
				TeamTypeClass const * team = tptr->Class;

				if (((team->IsReinforcable && !tptr->IsFullStrength) || (!tptr->IsForcedActive && !tptr->IsHasBeen && !tptr->JustAltered)) && team->House == Class->House) {
					for (int subindex = 0; subindex < team->ClassCount; subindex++) {
						if (team->Members[subindex].Class->What_Am_I() == RTTI_INFANTRYTYPE) {
							counter[((InfantryTypeClass const *)(team->Members[subindex].Class))->Type] += team->Members[subindex].Quantity + (team->IsReinforcable ? 1 : 0);
						}
					}
				}
			}
		}

		/*
		**	Team types that are flagged as prebuilt, will always try to produce enough
		**	to fill one team of this type regardless of whether there is a team active
		**	of that type.
		*/
		for (index = 0; index < TeamTypes.Count(); index++) {
			TeamTypeClass const * team = TeamTypes.Ptr(index);
			if (team != NULL) {
				if (team->House == Class->House && team->IsPrebuilt && (!team->IsAutocreate || IsAlerted)) {
					for (int subindex = 0; subindex < team->ClassCount; subindex++) {
						if (team->Members[subindex].Class->What_Am_I() == RTTI_INFANTRYTYPE) {
							int subtype = ((InfantryTypeClass const *)(team->Members[subindex].Class))->Type;
							//counter[subtype] = 1;
							counter[subtype] = max(counter[subtype], team->Members[subindex].Quantity);
							counter[subtype] = min(counter[subtype], 5);
						}
					}
				}
			}
		}

		/*
		**	Reduce the theoretical maximum by the actual number of objects currently
		**	in play.
		*/
		for (int uindex = 0; uindex < Infantry.Count(); uindex++) {
			InfantryClass * infantry = Infantry.Ptr(uindex);
			if (infantry != NULL && infantry->Is_Recruitable(this) && counter[infantry->Class->Type] > 0) {
				counter[infantry->Class->Type]--;
			}
		}

		/*
		**	Pick to build the most needed object but don't consider those object that
		**	can't be built because of scenario restrictions or insufficient cash.
		*/
		int bestval = -1;
		int bestcount = 0;
		InfantryType bestlist[INFANTRY_COUNT];
		for (InfantryType utype = INFANTRY_FIRST; utype < INFANTRY_COUNT; utype++) {

			if (utype != INFANTRY_DOG || !(IScan & INFANTRYF_DOG)) {
				if (counter[utype] > 0 && Can_Build(&InfantryTypeClass::As_Reference(utype), Class->House) && InfantryTypeClass::As_Reference(utype).Cost_Of() <= Available_Money()) {
					if (bestval == -1 || bestval < counter[utype]) {
						bestval = counter[utype];
						bestcount = 0;
					}
					bestlist[bestcount++] = utype;
				}
			}
		}

		/*
		**	The infantry type to build is now known. Fetch a pointer to the techno type class.
		*/
		if (bestcount) {
			int pick = Random_Pick(0, bestcount - 1);
			BuildInfantry = bestlist[pick];
		}

	}

	// AIBOOST 31.12 (user): INFANTRY RUSH (mode 5) - composed wave production.
	// "сделай 10 пулеметчиков, 10 гренадеров и кинь в атаку с парой собак, и
	// делай вторые волны" - the weighted random mix gave too few grenadiers and
	// left late-born units (dogs, rocket soldiers) standing alone at the base.
	// Deterministic quotas replace it: first keep TWO attack dogs waiting (they
	// ride along with the wave; replenish losses, cap 4 alive so they cannot
	// pile up), then INFANTRY_E1 (minigun riflemen) until 10 are WAITING at the
	// base, then INFANTRY_E2 (grenadiers) until 10. The wave hammer in
	// HouseClass::AI() releases everybody at once when the quotas are full and
	// production starts the next cycle immediately -> second / third waves keep
	// coming. WAITING = Mission != MISSION_HUNT, so soldiers already fighting
	// never block the quotas (stateless, HouseClass layout frozen).
	// AIBOOST 31.12: the deterministic wave quota runs only WHILE the rush is
	// still the plan - once the tank fallback arms (AIB_TANK_FALLBACK_WAVES
	// waves sent without breaking the enemy) the quota stops and AI_CalcDynamics
	// quiets the barracks (reserve/mult), so every credit flows into the tank
	// stream. Existing waiting infantry is still sent by the hammer.
	// AIBOOST 31.12 (user, round 7): "да, но ... надо пачками" + "ждать
	// ракетчиков" - when the enemy fields flame turrets / ДОТs, a 4-unit
	// INFANTRY_E3 quota joins the mix (between E1 and E2): rocket soldiers
	// are the wave's structure-killers and the sweep gives them tower
	// priority (round 5/7). No towers -> classic 10+10+dogs wave, no delay.
	if (!IsHuman && Session.Type != GAME_NORMAL && AIPersonalStrategyMode == 5 && IsBaseBuilding
		&& !AIB_TankFallback(this)) {
		const int aibWaveE1 = 10;
		const int aibWaveE2 = 10;
		const int aibWaveDogs = 2;
		const int aibWaveE3 = 4;
		int aibE1w = 0, aibE2w = 0, aibE3w = 0, aibDogw = 0, aibDogsAlive = 0;
		for (int index = 0; index < Infantry.Count(); index++) {
			InfantryClass * i = Infantry.Ptr(index);
			if (i == NULL || i->IsInLimbo || !(i->House == this) || i->Strength <= 0) continue;
			if (i->Class->Type == INFANTRY_DOG) aibDogsAlive++;
			if (i->Mission == MISSION_HUNT) continue;
			switch (i->Class->Type) {
				case INFANTRY_E1: aibE1w++; break;
				case INFANTRY_E2: aibE2w++; break;
				case INFANTRY_E3: aibE3w++; break;
				case INFANTRY_DOG: aibDogw++; break;
				default: break;
			}
		}
		// Round 7: does the enemy field flame turrets / ДОТs? One hit is
		// enough - scan bails out early. Drives the E3 quota below.
		bool aibEnemyTowers = false;
		for (int index = 0; index < Buildings.Count(); index++) {
			BuildingClass * b = Buildings.Ptr(index);
			if (b == NULL || b->IsInLimbo || b->Strength <= 0) continue;
			HouseClass * owner = b->House;
			if (owner == NULL || owner == this || owner->Is_Ally(this) || owner->IsDefeated) continue;
			StructType bt = b->Class->Type;
			if (bt == STRUCT_FLAME_TURRET || bt == STRUCT_PILLBOX || bt == STRUCT_CAMOPILLBOX) {
				aibEnemyTowers = true;
				break;
			}
		}
		InfantryType aibPick = INFANTRY_NONE;
		// 1) two dogs waiting so they ride along with the wave (kennel must
		//    stand; alive cap 4 - the wave gate escapes at >= 4, no deadlock).
		if (aibDogsAlive < 4 && (int)BQuantity[STRUCT_KENNEL] > 0 && aibDogw < aibWaveDogs &&
			Can_Build(&InfantryTypeClass::As_Reference(INFANTRY_DOG), ActLike) &&
			InfantryTypeClass::As_Reference(INFANTRY_DOG).Level <= (unsigned)Control.TechLevel &&
			InfantryTypeClass::As_Reference(INFANTRY_DOG).Cost_Of() <= Available_Money()) {
			aibPick = INFANTRY_DOG;
		}
		// 2) fill the rifleman quota, then the grenadier quota.
		if (aibPick == INFANTRY_NONE && aibE1w < aibWaveE1 &&
			Can_Build(&InfantryTypeClass::As_Reference(INFANTRY_E1), ActLike) &&
			InfantryTypeClass::As_Reference(INFANTRY_E1).Level <= (unsigned)Control.TechLevel &&
			InfantryTypeClass::As_Reference(INFANTRY_E1).Cost_Of() <= Available_Money()) {
			aibPick = INFANTRY_E1;
		}
		// 2b) rocket soldiers when the enemy fields towers (round 7) - they
		//     are the wave's only structure-killers and the sweep gives them
		//     tower priority. Quota 4 waiting, between E1 and E2 so the wave
		//     gate (E1/E2/dogs) is delayed by at most these four units.
		if (aibPick == INFANTRY_NONE && aibEnemyTowers && aibE3w < aibWaveE3 &&
			Can_Build(&InfantryTypeClass::As_Reference(INFANTRY_E3), ActLike) &&
			InfantryTypeClass::As_Reference(INFANTRY_E3).Level <= (unsigned)Control.TechLevel &&
			InfantryTypeClass::As_Reference(INFANTRY_E3).Cost_Of() <= Available_Money()) {
			aibPick = INFANTRY_E3;
		}
		if (aibPick == INFANTRY_NONE && aibE2w < aibWaveE2 &&
			Can_Build(&InfantryTypeClass::As_Reference(INFANTRY_E2), ActLike) &&
			InfantryTypeClass::As_Reference(INFANTRY_E2).Level <= (unsigned)Control.TechLevel &&
			InfantryTypeClass::As_Reference(INFANTRY_E2).Cost_Of() <= Available_Money()) {
			aibPick = INFANTRY_E2;
		}
		if (aibPick != INFANTRY_NONE) {
			BuildInfantry = aibPick;
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
					"AI_Infantry wave quota: house=%d, pick=%d, waiting E1=%d E2=%d E3=%d dogs=%d (dogs alive=%d, enemy towers=%d)",
					(int)ID, (int)aibPick, aibE1w, aibE2w, aibE3w, aibDogw, aibDogsAlive, (int)aibEnemyTowers);
			}
			return(TICKS_PER_SECOND);
		}
		// Quotas full / nothing affordable yet - fall through to the vanilla
		// weighted pick (the wave releases this very tick, or we are saving).
	}

	if (IsBaseBuilding) {
		HouseClass const * enemy = NULL;
		if (Enemy != HOUSE_NONE) {
			enemy = HouseClass::As_Pointer(Enemy);
		}

		// AIBOOST 31.12 (SPEC 2026-12-31-rush-tank-queue-economy): the ground-rush
		// tank cash reserve - barracks infantry beyond the defensive triggers (enemy
		// parity / air threat) is produced only from the surplus above the main tank
		// reserve, so the infantry trickle of the 31.12 18:04 match (~20 men on the
		// same credits the tanks needed) cannot eat the tank savings. Mode 5 /
		// campaign / non-rush games get reserve 0 = old behaviour.
		int aibInfReserve = AI_TankRushReserve();

		/*
		**	This structure is used to keep track of the list of infantry types that should be
		**	built. The infantry type and the value assigned to it is recorded.
		*/
		struct {
			InfantryType	Type;		// Infantry type.
			int				Value;	// Relative value assigned.
		} typetrack[INFANTRY_COUNT];
		int count = 0;
		int total = 0;
		for (InfantryType index = INFANTRY_FIRST; index < INFANTRY_COUNT; index++) {
			if (Can_Build(&InfantryTypeClass::As_Reference(index), ActLike) && InfantryTypeClass::As_Reference(index).Level <= (unsigned)Control.TechLevel) {
				typetrack[count].Value = 0;
				// AIBOOST 31.12 (SPEC 2026-12-31-rush-tank-queue-economy): the
				// defensive triggers (enemy infantry parity / air-threat rocket
				// soldiers) stay free; the cash-driven branches (money over the
				// infantry reserve / the building quota) additionally require the
				// surplus above the ground-rush tank cash reserve. reserve <= 0
				// (no rush / knob off) keeps the exact old condition.
				bool aibInfCashGate = (aibInfReserve <= 0
					|| Available_Money() >= InfantryTypeClass::As_Reference(index).Cost_Of() + aibInfReserve)
					&& (Available_Money() > Rule.InfantryReserve || CurInfantry < CurBuildings * Rule.InfantryBaseMult);
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98 This looks like a potential bug. It is prob. for save game format compatibility.
				int clipindex = index;
				if (clipindex >= INFANTRY_RA_COUNT) clipindex -= INFANTRY_RA_COUNT;
				if ((enemy != NULL && enemy->IQuantity[clipindex] > IQuantity[clipindex])
					// AIBoost 30.12 (user): rocket soldiers answer ANY air threat even
					// when the economic gate below would otherwise silence the barracks.
					|| (airthreat && index == INFANTRY_E3)
					|| aibInfCashGate) {
#else
				if ((enemy != NULL && enemy->IQuantity[index] > IQuantity[index])
					// AIBoost 30.12 (user): rocket soldiers answer ANY air threat even
					// when the economic gate below would otherwise silence the barracks.
					|| (airthreat && index == INFANTRY_E3)
					|| aibInfCashGate) {
#endif

					// AIBoost 26.12 (user): AIInfantryRush flag (STRATEGY_SETTINGS.INI [StrategySettings], default OFF; moved out of AIBOOST.INI AIBOOST 31.12).
					// OFF = garrison maintenance - the barracks keeps only a minimal defensive squad
					// (up to 5 riflemen + 4 rocket soldiers, replenished from the LIVE counts when
					// defenders die; at cap the weight is 0, so there is no infinite re-order) and
					// everything else - grenadiers, flamers, shock troopers, dogs, engineers, medic,
					// mechanic, thief and the standing spy - is switched off so every credit goes to
					// the tank stream (26.12 07:36: 19 infantry + 4 refineries bankrupted 3 idle war
					// factories). Doctrine keeps its payload: TANYA_DROP / PHASE_INFILTRATION
					// engineers, SPY_SABOTAGE spies, TANYA_GROUND Tanya. ON = full infantry rush -
					// the original heavy weights. Campaign (GAME_NORMAL) keeps its team path.
					// SPEC 2026-12-30: houses with an APPLIED infantry-rush doctrine (LLM
					// decision or ForceInfantryRush test flag, latched via
					// LLMStrategy_MarkRushApplied) always get the full infantry weights -
					// otherwise garrison mode would cap the rush at 5 riflemen + 4 rocket
					// soldiers and mode 5 would build an army of five men.
					const bool aibGarrison = !Rule.AIInfantryRush
						&& !LLMStrategy_RushApplied((int)ID)
						&& Session.Type != GAME_NORMAL;
					switch (index) {
					case INFANTRY_E1: //rifle soldier
						// Garrison: maintain up to 5 riflemen (live-count check = loss replenishment,
						// stops dead at the cap - no infinite re-order).
						if (aibGarrison) {
							if ((int)IQuantity[INFANTRY_E1] < 5) {
								typetrack[count].Value = 2;
							}
						} else {
							typetrack[count].Value = 3;
						}
						break;

					case INFANTRY_E2:// grenadier
						// AIBoost 26.12 (user, nuance 1): grenadiers off in garrison mode.
						typetrack[count].Value = aibGarrison ? 0 : 2;
						break;

					case INFANTRY_E3:// rocket soldier
						// Garrison: maintain up to 4 rocket soldiers (user: 3-5).
						// AIBoost 30.12 (user): with an air threat (any house has planes)
						// rocket soldiers are the cheap mobile AA - raise the garrison cap
						// to 8 and the weight so the barracks actually answers the planes.
						if (aibGarrison) {
							int e3cap = airthreat ? 8 : 4;
							int e3weight = airthreat ? 4 : 1;
							if ((int)IQuantity[INFANTRY_E3] < e3cap) {
								typetrack[count].Value = e3weight;
							}
						} else {
							typetrack[count].Value = airthreat ? 5 : 3;
						}
						break;

					case INFANTRY_E4:// Flamethrower
						typetrack[count].Value = aibGarrison ? 0 : 2;
						break;

					case INFANTRY_SHOCK: // added the Shocktrooper by Bast75.
						typetrack[count].Value = aibGarrison ? 0 : 2;
						break;

					case INFANTRY_RENOVATOR: //engineer
						// AIBoost 26.12 (user, nuance 1): engineers LOCKED (0) in garrison mode - the
						// 26.12 07:36 match queued 5 of them (2500) while the tanks starved.
						// TANYA_DROP / PHASE_INFILTRATION unlocks them with the original support weight.
						// SPEC 2027-01-01: the algorithmic AIR drop advice unlocks them too.
						if (aibGarrison && !LLMStrategist_WantsTanyaDrop() && !LLMStrategist_DropAdviceAir(this)) {
							break;
						}
						if ((int)IQuantity[INFANTRY_RENOVATOR] < Rule.AIMaxEngineers) {
							typetrack[count].Value = LLMStrategist_WantsTanyaDrop() ? 8 : 1;
						}
						break;

					case INFANTRY_TANYA:
						// AIBoost 25.12 (user): no standing Tanya under the ground-rush
						// default / TANK_RUSH - the 25.12 22:33 match queued Tanya right
						// after the TANK_RUSH directive arrived, and she costs a tank.
						// TANYA_GROUND keeps her (she walks with the wave); TANYA_DROP
						// (GroundRushActive false) keeps the drop payload.
						// SPEC 2027-01-01 (strategy pipeline): the deterministic drop
						// advice (2nd WF + radar trigger) unlocks Tanya production under
						// a ground-rush directive too: AIR -> she is the Chinook payload,
						// GROUND -> she walks with the wave (StratOrderTanyaWalk runs
						// under every directive).
						if (LLMStrategist_GroundRushActive()
							&& !LLMStrategist_StrategyIs(LLM_STRAT_TANYA_GROUND)
							&& LLMStrategist_DropAdvice(this) < 0) {
							break;
						}
						// Tanya is dual-role: she fights on the ground like normal infantry
						// AND serves as the Chinook drop payload, so every computer house
						// keeps a standing supply (not only while an LLM directive asks).
						// AIBoost 24.12 (user): TANYA_GROUND with a reliable economy -
						// she is the on-foot assault package that walks with the tank
						// wave, so keep a slightly larger group than the drop doctrine.
						if (LLMStrategist_WantsTanyaGround(this) && (int)IQuantity[INFANTRY_TANYA] < 6) {
							typetrack[count].Value = 20;
						} else if (!IsHuman && (int)IQuantity[INFANTRY_TANYA] < 4) {
							// SPEC 2027-01-01 (user, match 01.01 01:39): under the
							// algorithmic AIR drop advice with the Chinook already up,
							// Tanya IS the win condition - weight 30 so she outranks
							// engineers (8) / support infantry and the barracks never
							// starves her. The 01:39 match queued 10 engineers and ONE
							// Tanya, 16 s before the match ended; the Chinook stood
							// payload-less the whole time.
							typetrack[count].Value =
								(LLMStrategist_DropAdviceAir(this) && (int)AQuantity[AIRCRAFT_TRANSPORT] > 0 && (int)IQuantity[INFANTRY_TANYA] < 2) ? 30 :
								((LLMStrategist_WantsTanyaDrop() || LLMStrategist_WantsChinookTanya() || LLMStrategist_DropAdviceAir(this)) ? 18 : 6);
						} else if ((int)IQuantity[INFANTRY_TANYA] < 2) {
							typetrack[count].Value = 2;
						}
						break;

					case INFANTRY_DOG: // added the Dog by Bast75
						// AIBoost 26.12 (user, nuance 1): dogs off in garrison mode.
						if (!aibGarrison && (int)IQuantity[INFANTRY_DOG] < 6) {
							typetrack[count].Value = 3;
						}
						break;

					case INFANTRY_MEDIC: // added the Medic by Bast75.
						if (!aibGarrison && (int)IQuantity[INFANTRY_MEDIC] < 6) {
							typetrack[count].Value = 1;
						}
						break;

					case INFANTRY_MECHANIC: // added the Mechanic by Bast75.
						if (!aibGarrison && (int)IQuantity[INFANTRY_MECHANIC] < 6) {
							typetrack[count].Value = 1;
						}
						break;

					case INFANTRY_THIEF: // added the Thief by Bast75.
						if (!aibGarrison && (int)IQuantity[INFANTRY_THIEF] < 1) {
							typetrack[count].Value = 1;
						}
						break;

					case INFANTRY_SPY: // added the Spy by Bast75. Disabled again, The AI always sees everything, so no spy needed.
						// AIBoost 26.12 (user): garrison mode drops the standing one-spy trickle;
						// SPY_SABOTAGE / PHASE_INFILTRATION keeps the real sabotage payload.
						if (LLMStrategist_WantsSpySabotage() || LLMStrategist_StrategyIs(LLM_STRAT_PHASE_INFILTRATION)) {
							if ((int)IQuantity[INFANTRY_SPY] < 2) {
								typetrack[count].Value = 15;
							}
						} else if (!aibGarrison && (int)IQuantity[INFANTRY_SPY] < 1) {
							typetrack[count].Value = 1;
						}
						break;

					default:
						typetrack[count].Value = 0;
						break;
					}
				}

				if (typetrack[count].Value > 0) {
					typetrack[count].Type = index;
					total += typetrack[count].Value;
					count++;
				}
			}
		}

		/*
		**	If there is at least one choice, then pick it. The object picked
		**	is influenced by the weight (value) assigned to it. This is accomplished
		**	by picking a number between 0 and the total weight value. The appropriate
		**	infantry object that matches the number picked is then selected to be built.
		*/
		if (count > 0) {
			int pick = Random_Pick(0, total - 1);
			for (int index = 0; index < count; index++) {
				if (pick < typetrack[index].Value) {
					BuildInfantry = typetrack[index].Type;
					break;
				}
				pick -= typetrack[index].Value;
			}
		}
	}
	return(TICKS_PER_SECOND);
}

/***********************************************************************************************
 * HouseClass::AI_Aircraft -- Determines what aircraft to build next.                          *
 *                                                                                             *
 *    This routine is used to determine the general case of what aircraft to build next.       *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  Returns with the number of frame to delay before calling this routine again.       *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/29/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
int HouseClass::AI_Aircraft(void)
{
	assert(Houses.ID(this) == ID);

	bool llmWantAir = LLMStrategist_WantsAirCombat();
	bool llmWantTransport = LLMStrategist_WantsChinookTanya() || LLMStrategist_WantsTanyaDrop();

	// Standing strike-wing doctrine, faction-split per the air wing pad rules:
	// Soviet houses fly the MiG airstrip wing, Allied houses fly the Longbow helipad
	// wing ("allies get 6 Longbows in both air cases"). Yak is never built - it is a
	// cheap interceptor and part of no wing. Hind exists only under the Chinook+Tanya
	// drop tactic and is capped at the number of pads it has (one plane per pad, "one
	// pad only"), so it can neither strand nor drive pad expansion. Wings are kept >=
	// StrikeWaveSize() planes (>= 6 by rule default: MiGs always six or more); matching
	// landing spots are built in AI_Building's air wing pad doctrine.
	int waveSize = LLMStrategist_StrikeWaveSize(this);
	bool wing_soviet = (ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD);
	// Safety cap: never produce more planes of a wing type than there are landing
	// spots for them (and never more than the wave size). A plane without a free
	// strip/pad cannot land, and a fixed-wing forced to land with no bay crashes.
	int migPadCap = (int)BQuantity[STRUCT_AIRSTRIP];
	if (migPadCap > waveSize) migPadCap = waveSize;
	int lbPadCap = (int)BQuantity[STRUCT_HELIPAD];
	if (lbPadCap > waveSize) lbPadCap = waveSize;
	// AIBOOST 26.12: without a Service Depot planes can never be repaired -
	// keep the wing limited (2) until the depot exists.
	int wingRepairCap = (BQuantity[STRUCT_REPAIR] > 0) ? waveSize : 2;
	if (migPadCap > wingRepairCap) migPadCap = wingRepairCap;
	if (lbPadCap > wingRepairCap) lbPadCap = wingRepairCap;
	bool needMig = wing_soviet && BQuantity[STRUCT_AIRSTRIP] > 0 && (int)AQuantity[AIRCRAFT_MIG] < migPadCap;
	bool needLb = !wing_soviet && BQuantity[STRUCT_HELIPAD] > 0 && (int)AQuantity[AIRCRAFT_LONGBOW] < lbPadCap;
	bool needHind = LLMStrategist_StrategyIs(LLM_STRAT_TANYA_DROP) && BQuantity[STRUCT_HELIPAD] > 0 && (int)AQuantity[AIRCRAFT_HIND] < 1;
	bool needWing = needMig || needLb || needHind;
	// AIBOOST 26.12: economy gate for wing replenishment - the 26.12 16:10 match
	// rebuilt a Longbow wing with zero credits and ONE harvester (42 Longbows
	// produced, credits 0 from minute 7 on). A replenishment plane may only be
	// queued while the house can afford it AND the harvesters meet the quota.
	bool aibHarvOk = ((int)UQuantity[UNIT_HARVESTER] >= AI_Economy_HarvesterQuota());

	if (!IsHuman && (IQ >= Rule.IQAircraft || llmWantAir || llmWantTransport || needWing)) {
		// --- Production stall watchdog + no-producer guard --------------------------
		// BuildAircraft / AircraftInProduction can only progress while a living producer
		// building (airstrip/helipad) exists; if the last one died, clear the stale state
		// and stop queueing until a producer exists again.
		if (BuildAircraft != AIRCRAFT_NONE && !Has_Live_Producer(RTTI_AIRCRAFTTYPE)) {
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "AI_Aircraft watchdog: cleared stale BuildAircraft=%d (no live producer building)", (int)BuildAircraft);
			}
			BuildAircraft = AIRCRAFT_NONE;
		}
		if (AircraftInProduction && !Has_Active_Factory_Product(RTTI_AIRCRAFTTYPE)) {
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "AI_Aircraft watchdog: cleared stale AircraftInProduction (producing factory gone)");
			}
			AircraftInProduction = false;
		}
		if (!Has_Live_Producer(RTTI_AIRCRAFTTYPE)) return(TICKS_PER_SECOND);

		if (BuildAircraft != AIRCRAFT_NONE) return(TICKS_PER_SECOND);

		//If aircraft is in production, skip - Mini Franki
		if (AircraftInProduction) return(TICKS_PER_SECOND);

		if ((int)CurAircraft >= Control.MaxAircraft) return(TICKS_PER_SECOND);
		if ((int)CurAircraft > AIMaxAirNr && !llmWantAir && !llmWantTransport && !needWing) return(TICKS_PER_SECOND);

		// Chinook transport for Tanya drops: standing capability of every computer
		// house, not only while an LLM directive asks for it (the macro layer picks
		// TANK_RUSH/DEFEND far more often than TANYA_DROP). Rebuilt if lost.
		// AIBoost 24.12 (user): NOT rebuilt while the LLM runs a pure ground rush -
		// the two idle Chinooks of the 24.12 21:28 match were dead weight; the drop
		// capability resumes with TANYA_DROP / any chinook-flagged directive.
		// AIBoost test flag (STRATEGY_SETTINGS.INI [AITestFlags] DisableTanyaDrop=true): the
		// Chinook IS the Tanya-drop transport - no Chinook, no drop. Flag off (default)
		// keeps the standing Chinook capability.
		if (!Rule.AITestDisableTanyaDrop &&
			// SPEC 2027-01-01 (strategy pipeline): the deterministic drop advice
			// (2nd WF + radar; distance + enemy defenses -> AIR) unlocks the standing
			// Chinook even under a ground-rush directive - the algorithm owns the
			// drop decision, the LLM does not.
			(!LLMStrategist_GroundRushActive() || llmWantTransport || LLMStrategist_DropAdviceAir(this)) &&
			BQuantity[STRUCT_HELIPAD] > 0 &&
			// SPEC 2027-01-01 (user, match 01.01 01:39): the drop chain is
			// radar -> tech centre -> helipad -> Chinook + Tanya. The 01:39 match
			// queued the Chinook 4 minutes BEFORE the tech centre even started
			// (the strategic-target chain waits for the full ordered buildout and
			// the navy overbuild), and the transport stood payload-less for the
			// rest of the match. Under the drop doctrine the Chinook now waits for
			// the faction tech centre (unless the tech centre is build-banned).
			(BQuantity[(ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD) ? STRUCT_SOVIET_TECH : STRUCT_ADVANCED_TECH] > 0
				|| Is_Build_Banned((ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD) ? STRUCT_SOVIET_TECH : STRUCT_ADVANCED_TECH)) &&
			(int)AQuantity[AIRCRAFT_TRANSPORT] < 1 &&
			aibHarvOk &&
			Available_Money() >= (int)AircraftTypeClass::As_Reference(AIRCRAFT_TRANSPORT).Cost_Of() &&
			Can_Build(&AircraftTypeClass::As_Reference(AIRCRAFT_TRANSPORT), ActLike) &&
			AircraftTypeClass::As_Reference(AIRCRAFT_TRANSPORT).Level <= (unsigned)Control.TechLevel) {
			BuildAircraft = AIRCRAFT_TRANSPORT;
			return(TICKS_PER_SECOND);
		}

		// Helipad combat aircraft. Allied houses keep the Longbow wing topped up to
		// waveSize (>= 6 by rule default). The old helipad-count overflow gate is gone:
		// wings are exactly wave-size and AI_Building builds pads to match, so planes
		// never outnumber their landing spots.
		// AIBoost test flag (DisableAlliedHelicopters=true): the Allied Longbow wing
		// (the only Allied helicopter the AI builds) stays grounded.
		if (!Rule.AITestDisableAlliedHelicopters &&
			Can_Build(&AircraftTypeClass::As_Reference(AIRCRAFT_LONGBOW), ActLike) &&
			AircraftTypeClass::As_Reference(AIRCRAFT_LONGBOW).Level <= (unsigned)Control.TechLevel &&
			BQuantity[STRUCT_HELIPAD] > 0 && needLb &&
			aibHarvOk &&
			Available_Money() >= (int)AircraftTypeClass::As_Reference(AIRCRAFT_LONGBOW).Cost_Of()) {
			BuildAircraft = AIRCRAFT_LONGBOW;
			return(TICKS_PER_SECOND);
		}
		// Hind: single-pad support element under the Chinook+Tanya drop tactic only,
		// capped at the pad count (needHind) - never a fleet, never extra pads.
		// AIBoost test flag (DisableTanyaDrop=true): the Hind is only the single-pad
		// support element of the Chinook+Tanya drop tactic - it dies with the tactic.
		if (!Rule.AITestDisableTanyaDrop &&
			Can_Build(&AircraftTypeClass::As_Reference(AIRCRAFT_HIND), ActLike) &&
			AircraftTypeClass::As_Reference(AIRCRAFT_HIND).Level <= (unsigned)Control.TechLevel &&
			BQuantity[STRUCT_HELIPAD] > 0 && needHind) {
			BuildAircraft = AIRCRAFT_HIND;
			return(TICKS_PER_SECOND);
		}

		// Airstrip combat aircraft: MiG only - Yak is not used at all. The Soviet wing
		// is kept >= waveSize (>= 6 by rule default, "MiGs always six or more").
		// AIBoost test flag (DisableSovietPlanes=true): the Soviet MiG airstrip wing
		// (the only airplane the AI builds - Yak is never used) stays grounded.
		if (!Rule.AITestDisableSovietPlanes &&
			Can_Build(&AircraftTypeClass::As_Reference(AIRCRAFT_MIG), ActLike) &&
			AircraftTypeClass::As_Reference(AIRCRAFT_MIG).Level <= (unsigned)Control.TechLevel &&
			BQuantity[STRUCT_AIRSTRIP] > 0 && needMig &&
			aibHarvOk &&
			Available_Money() >= (int)AircraftTypeClass::As_Reference(AIRCRAFT_MIG).Cost_Of()) {
			BuildAircraft = AIRCRAFT_MIG;
			return(TICKS_PER_SECOND);
		}
	}
	return(TICKS_PER_SECOND);
}


/***********************************************************************************************
 * HouseClass::Production_Begun -- Records that production has begun.                          *
 *                                                                                             *
 *    This routine is used to inform the Expert System that production of the specified object *
 *    has begun. This allows the AI to proceed with picking another object to begin production *
 *    on.                                                                                      *
 *                                                                                             *
 * INPUT:   product  -- Pointer to the object that production has just begun on.               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/29/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Production_Begun(TechnoClass const * product)
{
	assert(Houses.ID(this) == ID);

	if (product != NULL) {
		const char* type_name = "UNKNOWN";
		RTTIType rtti = product->What_Am_I();
		
		switch (rtti) {
			case RTTI_UNIT: {
				type_name = "UNIT";
				if (*((UnitClass*)product) == BuildUnit) {
					BuildUnit = UNIT_NONE;
					UnitInProduction = true;
					
					if (AILog.IsEnabled()) {
						const char* uname = product->Techno_Type_Class()->Name();
						AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
							"Production_Begun: UNIT=%s(id=%d), house=%d",
							uname ? uname : "???", (int)*((UnitClass*)product), (int)ID);
					}
				}
				break;
			}

			case RTTI_VESSEL: {
				type_name = "VESSEL";
				if (*((VesselClass*)product) == BuildVessel) {
					BuildVessel = VESSEL_NONE;
					VesselInProduction = true;
					
					if (AILog.IsEnabled()) {
						const char* vname = product->Techno_Type_Class()->Name();
						AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
							"Production_Begun: VESSEL=%s(id=%d), house=%d",
							vname ? vname : "???", (int)*((VesselClass*)product), (int)ID);
					}
				}
				break;
			}

			case RTTI_INFANTRY: {
				type_name = "INFANTRY";
				if (*((InfantryClass*)product) == BuildInfantry) {
					BuildInfantry = INFANTRY_NONE;
					InfantryInProduction = true;
					
					if (AILog.IsEnabled()) {
						const char* iname = product->Techno_Type_Class()->Name();
						AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
							"Production_Begun: INFANTRY=%s(id=%d), house=%d",
							iname ? iname : "???", (int)*((InfantryClass*)product), (int)ID);
					}
				}
				break;
			}

			case RTTI_BUILDING: {
				type_name = "BUILDING";
				if (*((BuildingClass*)product) == BuildStructure) {
					BuildStructure = STRUCT_NONE;
					BuildingInProduction = true;
					
					if (AILog.IsEnabled()) {
						const char* bname = product->Techno_Type_Class()->Name();
						AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
							"Production_Begun: BUILDING=%s(id=%d), house=%d",
							bname ? bname : "???", (int)*((BuildingClass*)product), (int)ID);
					}
					
					// AIBOOST 26.12 (user): silo deferral state machine. "ставит несколько
					// штук, потом пауза на 3 здания" - count silo production starts; when a
					// batch of g_AISiloBatchSize is complete, arm a pause that expires only
					// after g_AISiloPauseBuildings OTHER buildings have begun production
					// (the storage-full silo rule in AI_Building is suppressed meanwhile).
					// "после установления дока надо сбросить требовние строит silo и снова
					// откаладывать silo на 3 других здания" - a dock (shipyard / sub pen)
					// entering production resets the batch and re-arms the pause.
					if (!IsHuman) {
						if (*((BuildingClass*)product) == STRUCT_SHIP_YARD || *((BuildingClass*)product) == STRUCT_SUB_PEN) {
							AISiloBatchCount = 0;
							AISiloPauseBuildings = g_AISiloPauseBuildings;
							if (AILog.IsEnabled()) {
								AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
									"AI_Building: dock begun (house=%d) - silo requirement reset, silos deferred for %d buildings",
									(int)ID, (int)g_AISiloPauseBuildings);
							}
						} else if (*((BuildingClass*)product) == STRUCT_STORAGE) {
							AISiloBatchCount++;
							if (AISiloBatchCount >= g_AISiloBatchSize) {
								AISiloBatchCount = 0;
								AISiloPauseBuildings = g_AISiloPauseBuildings;
								if (AILog.IsEnabled()) {
									AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
										"AI_Building: silo batch complete (house=%d) - silos deferred for %d buildings",
										(int)ID, (int)g_AISiloPauseBuildings);
								}
							}
						} else if (AISiloPauseBuildings > 0) {
							AISiloPauseBuildings--;
						}
					}
				}
				break;
			}

			case RTTI_AIRCRAFT: {
				type_name = "AIRCRAFT";
				if (*((AircraftClass*)product) == BuildAircraft) {
					BuildAircraft = AIRCRAFT_NONE;
					AircraftInProduction = true;
					
					if (AILog.IsEnabled()) {
						const char* aname = product->Techno_Type_Class()->Name();
						AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
							"Production_Begun: AIRCRAFT=%s(id=%d), house=%d",
							aname ? aname : "???", (int)*((AircraftClass*)product), (int)ID);
					}
				}
				break;
			}

			default:
				break;
		}
	}
}


/***********************************************************************************************
 * HouseClass::Tracking_Remove -- Remove object from house tracking system.                    *
 *                                                                                             *
 *    This routine informs the Expert System that the specified object is no longer part of    *
 *    this house's inventory. This occurs when the object is destroyed or captured.            *
 *                                                                                             *
 * INPUT:   techno   -- Pointer to the object to remove from the tracking systems of this      *
 *                      house.                                                                 *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/29/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Tracking_Remove(TechnoClass const * techno)
{
	assert(Houses.ID(this) == ID);

	int type;

	switch (techno->What_Am_I()) {
		case RTTI_BUILDING:
			CurBuildings--;
			BQuantity[((BuildingTypeClass const &)techno->Class_Of()).Type]--;
			break;

		case RTTI_AIRCRAFT:
			CurAircraft--;
			AQuantity[((AircraftTypeClass const &)techno->Class_Of()).Type]--;
			break;

		case RTTI_INFANTRY:
			CurInfantry--;
			if (!((InfantryClass *)techno)->IsTechnician) {
				type = ((InfantryTypeClass const &)techno->Class_Of()).Type;
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
				if (type >= INFANTRY_RA_COUNT) type -= INFANTRY_RA_COUNT;
#endif
				IQuantity[type]--;
			}
			break;

		case RTTI_UNIT:
			CurUnits--;
			type = ((UnitTypeClass const &)techno->Class_Of()).Type;
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
			if (type >= UNIT_RA_COUNT) type -= UNIT_RA_COUNT;
#endif
			UQuantity[type]--;
			break;

		case RTTI_VESSEL:
			CurVessels--;
			type = ((VesselTypeClass const &)techno->Class_Of()).Type;
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
			if (type >= VESSEL_RA_COUNT) type -= VESSEL_RA_COUNT;
#endif
			VQuantity[type]--;
			break;

		default:
			break;
	}
}


/***********************************************************************************************
 * HouseClass::Tracking_Add -- Informs house of new inventory item.                            *
 *                                                                                             *
 *    This function is called when the specified object is now available as part of the house's*
 *    inventory. This occurs when the object is newly produced and also when it is captured    *
 *    by this house.                                                                           *
 *                                                                                             *
 * INPUT:   techno   -- Pointer to the object that is now part of the house inventory.         *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/29/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Tracking_Add(TechnoClass const * techno)
{
	assert(Houses.ID(this) == ID);

	StructType building;
	AircraftType aircraft;
	InfantryType infantry;
	UnitType unit;
	VesselType vessel;
	int quant;

	switch (techno->What_Am_I()) {
		case RTTI_BUILDING:
			CurBuildings++;
			building = ((BuildingTypeClass const &)techno->Class_Of()).Type;
			BQuantity[building]++;
			BScan |= (1L << building);
			if (Session.Type == GAME_INTERNET) {
				BuildingTotals->Increment_Unit_Total(techno->Class_Of().ID);
			}
			break;

		case RTTI_AIRCRAFT:
			CurAircraft++;
			aircraft = ((AircraftTypeClass const &)techno->Class_Of()).Type;
			AQuantity[aircraft]++;
			AScan |= (1L << aircraft);
			if (Session.Type == GAME_INTERNET) {
				AircraftTotals->Increment_Unit_Total(techno->Class_Of().ID);
			}
			break;

		case RTTI_INFANTRY:
			CurInfantry++;
			infantry = ((InfantryTypeClass const &)techno->Class_Of()).Type;
			if (!((InfantryClass *)techno)->IsTechnician) {
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
				quant = infantry;
				if (quant >= INFANTRY_RA_COUNT) quant -= INFANTRY_RA_COUNT;
				IQuantity[quant]++;
#else
				IQuantity[infantry]++;
#endif
				if (!((InfantryTypeClass const &)techno->Class_Of()).IsCivilian && Session.Type == GAME_INTERNET) {
					InfantryTotals->Increment_Unit_Total(techno->Class_Of().ID);
				}
				IScan |= (1L << infantry);
			}
			break;

		case RTTI_UNIT:
			CurUnits++;
			unit = ((UnitTypeClass const &)techno->Class_Of()).Type;

#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
			quant = unit;
			if (quant >= UNIT_RA_COUNT) quant -= UNIT_RA_COUNT;
			UQuantity[quant]++;
#else
			UQuantity[unit]++;
#endif
			UScan |= (1L << unit);
			if (Session.Type == GAME_INTERNET) {
				UnitTotals->Increment_Unit_Total(techno->Class_Of().ID);
			}
			break;

		case RTTI_VESSEL:
			CurVessels++;
			vessel = ((VesselTypeClass const &)techno->Class_Of()).Type;
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
			quant = vessel;
			if (quant >= VESSEL_RA_COUNT) quant -= VESSEL_RA_COUNT;
			VQuantity[quant]++;
#else
			VQuantity[vessel]++;
#endif
			VScan |= (1L << vessel);
			if (Session.Type == GAME_INTERNET) {
				VesselTotals->Increment_Unit_Total(techno->Class_Of().ID);
			}
			break;

		default:
			break;
	}
}


/***********************************************************************************************
 * HouseClass::Factory_Counter -- Fetches a pointer to the factory counter value.              *
 *                                                                                             *
 *    Use this routine to fetch a pointer to the variable that holds the number of factories   *
 *    that can produce the specified object type. This is a helper routine used when           *
 *    examining the number of factories as well as adjusting their number.                     *
 *                                                                                             *
 * INPUT:   rtti  -- The RTTI of the object that could be produced.                            *
 *                                                                                             *
 * OUTPUT:  Returns with the number of factories owned by this house that could produce the    *
 *          object of the type specified.                                                      *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/30/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
int * HouseClass::Factory_Counter(RTTIType rtti)
{
	switch (rtti) {
		case RTTI_UNITTYPE:
		case RTTI_UNIT:
			return(&UnitFactories);

		case RTTI_VESSELTYPE:
		case RTTI_VESSEL:
			return(&VesselFactories);

		case RTTI_AIRCRAFTTYPE:
		case RTTI_AIRCRAFT:
			return(&AircraftFactories);

		case RTTI_INFANTRYTYPE:
		case RTTI_INFANTRY:
			return(&InfantryFactories);

		case RTTI_BUILDINGTYPE:
		case RTTI_BUILDING:
			return(&BuildingFactories);

		default:
			break;
	}
	return(NULL);
}


/***********************************************************************************************
 * HouseClass::Active_Remove -- Remove this object from active duty for this house.            *
 *                                                                                             *
 *    This routine will recognize the specified object as having been removed from active      *
 *    duty.                                                                                    *
 *                                                                                             *
 * INPUT:   techno   -- Pointer to the object to remove from active duty.                      *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/16/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Active_Remove(TechnoClass const * techno)
{
	if (techno == NULL) return;

	if (techno->What_Am_I() == RTTI_BUILDING) {
		int * fptr = Factory_Counter(((BuildingClass *)techno)->Class->ToBuild);
		if (fptr != NULL) {
			*fptr = *fptr - 1;
		}
	}
}


/***********************************************************************************************
 * HouseClass::Active_Add -- Add an object to active duty for this house.                      *
 *                                                                                             *
 *    This routine will recognize the specified object as having entered active duty. Any      *
 *    abilities granted to the house by that object are now available.                         *
 *                                                                                             *
 * INPUT:   techno   -- Pointer to the object that is entering active duty.                    *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/16/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Active_Add(TechnoClass const * techno)
{
	if (techno == NULL) return;

	if (techno->What_Am_I() == RTTI_BUILDING) {
		int * fptr = Factory_Counter(((BuildingClass *)techno)->Class->ToBuild);
		if (fptr != NULL) {
			*fptr = *fptr + 1;
		}
	}
}


/***********************************************************************************************
 * HouseClass::Which_Zone -- Determines what zone a coordinate lies in.                        *
 *                                                                                             *
 *    This routine will determine what zone the specified coordinate lies in with respect to   *
 *    this house's base. A location that is too distant from the base, even though it might    *
 *    be a building, is not considered part of the base and returns ZONE_NONE.                 *
 *                                                                                             *
 * INPUT:   coord -- The coordinate to examine.                                                *
 *                                                                                             *
 * OUTPUT:  Returns with the base zone that the specified coordinate lies in.                  *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   10/02/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
ZoneType HouseClass::Which_Zone(COORDINATE coord) const
{
	assert(Houses.ID(this) == ID);

	if (coord == 0) return(ZONE_NONE);

	int distance = Distance(Center, coord);
	if (distance <= Radius) return(ZONE_CORE);
	if (distance > Radius*4) return(ZONE_NONE);

	DirType facing = Direction(Center, coord);
	if (facing < DIR_NE || facing > DIR_NW) return(ZONE_NORTH);
	if (facing >= DIR_NE && facing < DIR_SE) return(ZONE_EAST);
	if (facing >= DIR_SE && facing < DIR_SW) return(ZONE_SOUTH);
	return(ZONE_WEST);
}


/***********************************************************************************************
 * HouseClass::Which_Zone -- Determines which base zone the specified object lies in.          *
 *                                                                                             *
 *    Use this routine to determine what zone the specified object lies in.                    *
 *                                                                                             *
 * INPUT:   object   -- Pointer to the object that will be checked for zone occupation.        *
 *                                                                                             *
 * OUTPUT:  Returns with the base zone that the object lies in. For objects that are too       *
 *          distant from the center of the base, ZONE_NONE is returned.                        *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   10/02/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
ZoneType HouseClass::Which_Zone(ObjectClass const * object) const
{
	assert(Houses.ID(this) == ID);

	if (!object) return(ZONE_NONE);
	return(Which_Zone(object->Center_Coord()));
}


/***********************************************************************************************
 * HouseClass::Which_Zone -- Determines which base zone the specified cell lies in.            *
 *                                                                                             *
 *    This routine is used to determine what base zone the specified cell is in.               *
 *                                                                                             *
 * INPUT:   cell  -- The cell to examine.                                                      *
 *                                                                                             *
 * OUTPUT:  Returns the base zone that the cell lies in or ZONE_NONE if the cell is too far    *
 *          away.                                                                              *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   10/02/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
ZoneType HouseClass::Which_Zone(CELL cell) const
{
	assert(Houses.ID(this) == ID);

	return(Which_Zone(Cell_Coord(cell)));
}


/***********************************************************************************************
 * HouseClass::Recalc_Attributes -- Recalcs all houses existence bits.                         *
 *                                                                                             *
 *    This routine will go through all game objects and reset the existence bits for the       *
 *    owning house. This method ensures that if the object exists, then the corresponding      *
 *    existence bit is also set.                                                               *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   10/02/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Recalc_Attributes(void)
{
	/*
	**	Clear out all tracking values that will be filled in by this
	**	routine. This allows the filling in process to not worry about
	**	old existing values.
	*/
	int index;
	for (index = 0; index < Houses.Count(); index++) {
		HouseClass * house = Houses.Ptr(index);

		if (house != NULL) {
			house->BScan = 0;
			house->ActiveBScan = 0;
			house->IScan = 0;
			house->ActiveIScan = 0;
			house->UScan = 0;
			house->ActiveUScan = 0;
			house->AScan = 0;
			house->ActiveAScan = 0;
			house->VScan = 0;
			house->ActiveVScan = 0;
		}
	}

	/*
	**	A second pass through the sentient objects is required so that the appropriate scan
	**	bits will be set for the owner house.
	*/
	for (index = 0; index < Units.Count(); index++) {
		UnitClass const * unit = Units.Ptr(index);
		unit->House->UScan |= (1L << unit->Class->Type);
		if (unit->IsLocked && (Session.Type != GAME_NORMAL || !unit->House->IsHuman || unit->IsDiscoveredByPlayer)) {
			if (!unit->IsInLimbo) {
				unit->House->ActiveUScan |= (1L << unit->Class->Type);
			}
		}
	}
	for (index = 0; index < Infantry.Count(); index++) {
		InfantryClass const * infantry = Infantry.Ptr(index);
		infantry->House->IScan |= (1L << infantry->Class->Type);
		if (infantry->IsLocked && (Session.Type != GAME_NORMAL || !infantry->House->IsHuman || infantry->IsDiscoveredByPlayer)) {
			if (!infantry->IsInLimbo) {
				infantry->House->ActiveIScan |= (1L << infantry->Class->Type);
				infantry->House->OldIScan |= (1L << infantry->Class->Type);
			}
		}
	}
	for (index = 0; index < Aircraft.Count(); index++) {
		AircraftClass const * aircraft = Aircraft.Ptr(index);
		aircraft->House->AScan |= (1L << aircraft->Class->Type);
		if (aircraft->IsLocked && (Session.Type != GAME_NORMAL || !aircraft->House->IsHuman || aircraft->IsDiscoveredByPlayer)) {
			if (!aircraft->IsInLimbo) {
				aircraft->House->ActiveAScan |= (1L << aircraft->Class->Type);
				aircraft->House->OldAScan |= (1L << aircraft->Class->Type);
			}
		}
	}
	for (index = 0; index < Buildings.Count(); index++) {
		BuildingClass const * building = Buildings.Ptr(index);
		if (building->Class->Type < 32) {
			building->House->BScan |= (1L << building->Class->Type);
			if (building->IsLocked && (Session.Type != GAME_NORMAL || !building->House->IsHuman || building->IsDiscoveredByPlayer)) {
				if (!building->IsInLimbo) {
					building->House->ActiveBScan |= (1L << building->Class->Type);
					building->House->OldBScan |= (1L << building->Class->Type);
				}
			}
		}
	}
	for (index = 0; index < Vessels.Count(); index++) {
		VesselClass const * vessel = Vessels.Ptr(index);
		vessel->House->VScan |= (1L << vessel->Class->Type);
		if (vessel->IsLocked && (Session.Type != GAME_NORMAL || !vessel->House->IsHuman || vessel->IsDiscoveredByPlayer)) {
			if (!vessel->IsInLimbo) {
				vessel->House->ActiveVScan |= (1L << vessel->Class->Type);
				vessel->House->OldVScan |= (1L << vessel->Class->Type);
			}
		}
	}
}


/***********************************************************************************************
 * HouseClass::Zone_Cell -- Finds the cell closest to the center of the zone.                  *
 *                                                                                             *
 *    This routine is used to find the cell that is closest to the center point of the         *
 *    zone specified. Typical use of this routine is for building and unit placement so that   *
 *    they can "cover" the specified zone.                                                     *
 *                                                                                             *
 * INPUT:   zone  -- The zone that the center point is to be returned.                         *
 *                                                                                             *
 * OUTPUT:  Returns with the cell that is closest to the center point of the zone specified.   *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   10/02/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
CELL HouseClass::Zone_Cell(ZoneType zone) const
{
	assert(Houses.ID(this) == ID);

	switch (zone) {
		case ZONE_CORE:
			return(Coord_Cell(Center));

		case ZONE_NORTH:
			return(Coord_Cell(Coord_Move(Center, DIR_N, Radius*3)));

		case ZONE_EAST:
			return(Coord_Cell(Coord_Move(Center, DIR_E, Radius*3)));

		case ZONE_WEST:
			return(Coord_Cell(Coord_Move(Center, DIR_W, Radius*3)));

		case ZONE_SOUTH:
			return(Coord_Cell(Coord_Move(Center, DIR_S, Radius*3)));

		default:
			break;
	}
	return(0);
}


/***********************************************************************************************
 * HouseClass::Where_To_Go -- Determines where the object should go and wait.                  *
 *                                                                                             *
 *    This function is called for every new unit produced or delivered in order to determine   *
 *    where the unit should "hang out" to await further orders. The best area for the          *
 *    unit to loiter is returned as a cell location.                                           *
 *                                                                                             *
 * INPUT:   object   -- Pointer to the object that needs to know where to go.                  *
 *                                                                                             *
 * OUTPUT:  Returns with the cell that the unit should move to.                                *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   10/02/1995 JLB : Created.                                                                 *
 *   11/04/1996 JLB : Simplified to use helper functions                                       *
 *=============================================================================================*/
CELL HouseClass::Where_To_Go(FootClass const * object) const
{
	assert(Houses.ID(this) == ID);
	assert(object != NULL);

	ZoneType zone;			// The zone that the object should go to.
	if (object->Anti_Air() + object->Anti_Armor() + object->Anti_Infantry() == 0) {
		zone = ZONE_CORE;
	} else {
		zone = Random_Pick(ZONE_NORTH, ZONE_WEST);
	}

	CELL cell = Random_Cell_In_Zone(zone);
	assert(cell != 0);

	return(Map.Nearby_Location(cell, SPEED_TRACK, Map[cell].Zones[MZONE_NORMAL], MZONE_NORMAL));
}


/***********************************************************************************************
 * HouseClass::Find_Juicy_Target -- Finds a suitable field target.                             *
 *                                                                                             *
 *    This routine is used to find targets out in the field and away from base defense.        *
 *    Typical of this would be the attack helicopters and the roving attack bands of           *
 *    hunter killers.                                                                          *
 *                                                                                             *
 * INPUT:   coord -- The coordinate of the attacker. Closer targets are given preference.      *
 *                                                                                             *
 * OUTPUT:  Returns with a suitable target to attack.                                          *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   10/12/1995 JLB : Created.                                                                 *
 *=============================================================================================*/
TARGET HouseClass::Find_Juicy_Target(COORDINATE coord) const
{
	assert(Houses.ID(this) == ID);

	UnitClass * best = 0;
	int value = 0;
	for (int index = 0; index < Units.Count(); index++) {
		UnitClass * unit = Units.Ptr(index);

		if (unit && !unit->IsInLimbo && !Is_Ally(unit) && unit->House->Which_Zone(unit) == ZONE_NONE) {
			int val = Distance(coord, unit->Center_Coord());

			if (unit->Anti_Air()) val *= 2;

			if (*unit == UNIT_MCV) val = 1; // By Bast75, let give this highest prio!!!

			if (*unit == UNIT_DEMOTRUCK) val = 2; // By Bast75, let give this second highest prio!!!

			if (*unit == UNIT_MAD) val = 3; // By Bast75, let give this 3th highest prio!!!

			// By Bast75, we make the prio for harvesters not always the same.
			if (*unit == UNIT_HARVESTER) {
				if (DoAntiHarvesterRun) {
					val = 4; // extreme prio, but not more than MCV's, Demo trucks and Mad tanks
				}
				else {
					val = (int)(value / 1.2); //low prio (original = /2
				}
			}

			if (value == 0 || val < value) {
				value = val;
				best = unit;
			}
		}
	}
	if (best) {
		return(best->As_Target());
	}
	return(TARGET_NONE);
}


/***********************************************************************************************
 * HouseClass::Get_Quantity -- Fetches the total number of aircraft of the specified type.     *
 *                                                                                             *
 *    Call this routine to fetch the total quantity of aircraft of the type specified that is  *
 *    owned by this house.                                                                     *
 *                                                                                             *
 * INPUT:   aircraft -- The aircraft type to check the quantity of.                            *
 *                                                                                             *
 * OUTPUT:  Returns with the total quantity of all aircraft of that type that is owned by this *
 *          house.                                                                             *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/09/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
int  HouseClass::Get_Quantity(AircraftType aircraft)
{
	return(AQuantity[aircraft]);
}


/***********************************************************************************************
 * HouseClass::Fetch_Factory -- Finds the factory associated with the object type specified.   *
 *                                                                                             *
 *    This is the counterpart to the Set_Factory function. It will return with a factory       *
 *    pointer that is associated with the object type specified.                               *
 *                                                                                             *
 * INPUT:   rtti  -- The RTTI of the object type to find the factory for.                      *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the factory (if present) that can manufacture the        *
 *          object type specified.                                                             *
 *                                                                                             *
 * WARNINGS:   If this returns a non-NULL pointer, then the factory is probably already busy   *
 *             producing another unit of that category.                                        *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/09/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
FactoryClass * HouseClass::Fetch_Factory(RTTIType rtti) const
{
	int factory_index = -1;

	switch (rtti) {
		case RTTI_INFANTRY:
		case RTTI_INFANTRYTYPE:
			factory_index = InfantryFactory;
			break;

		case RTTI_UNIT:
		case RTTI_UNITTYPE:
			factory_index = UnitFactory;
			break;

		case RTTI_BUILDING:
		case RTTI_BUILDINGTYPE:
			factory_index = BuildingFactory;
			break;

		case RTTI_AIRCRAFT:
		case RTTI_AIRCRAFTTYPE:
			factory_index = AircraftFactory;
			break;

		case RTTI_VESSEL:
		case RTTI_VESSELTYPE:
			factory_index = VesselFactory;
			break;

		default:
			factory_index = -1;
			break;
	}

	/*
	**	Fetch the actual pointer to the factory object. If there is
	**	no object factory that matches the specified rtti type, then
	**	null is returned.
	*/
	if (factory_index != -1) {
		return(Factories.Raw_Ptr(factory_index));
	}
	return(NULL);
}


/***********************************************************************************************
 * HouseClass::Set_Factory -- Assign specified factory to house tracking.                      *
 *                                                                                             *
 *    Call this routine when a factory has been created and it now must be passed on to the    *
 *    house for tracking purposes. The house maintains several factory pointers and this       *
 *    routine will ensure that the factory pointer gets stored correctly.                      *
 *                                                                                             *
 * INPUT:   rtti  -- The RTTI of the object the factory it to manufacture.                     *
 *                                                                                             *
 *          factory  -- The factory object pointer.                                            *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/09/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Set_Factory(RTTIType rtti, FactoryClass * factory)
{
	int * factory_index = 0;

	assert(rtti != RTTI_NONE);

	switch (rtti) {
		case RTTI_UNIT:
		case RTTI_UNITTYPE:
			factory_index = &UnitFactory;
			break;

		case RTTI_INFANTRY:
		case RTTI_INFANTRYTYPE:
			factory_index = &InfantryFactory;
			break;

		case RTTI_VESSEL:
		case RTTI_VESSELTYPE:
			factory_index = &VesselFactory;
			break;

		case RTTI_BUILDING:
		case RTTI_BUILDINGTYPE:
			factory_index = &BuildingFactory;
			break;

		case RTTI_AIRCRAFT:
		case RTTI_AIRCRAFTTYPE:
			factory_index = &AircraftFactory;
			break;
	}

	assert(factory_index != NULL);

	/*
	**	Assign the factory to the appropriate slot. For the case of clearing
	**	the factory out, then -1 is assigned.
	*/
	if (factory != NULL) {
		*factory_index = factory->ID;
	} else {
		*factory_index = -1;
	}
}


/***********************************************************************************************
 * HouseClass::Factory_Count -- Fetches the number of factories for specified type.            *
 *                                                                                             *
 *    This routine will count the number of factories owned by this house that can build       *
 *    objects of the specified type.                                                           *
 *                                                                                             *
 * INPUT:   rtti  -- The type of object (RTTI) that the factories are to be counted for.       *
 *                                                                                             *
 * OUTPUT:  Returns with the number of factories that can build the object type specified.     *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/30/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
int HouseClass::Factory_Count(RTTIType rtti) const
{
	int const * ptr = ((HouseClass *)this)->Factory_Counter(rtti);
	if (ptr != NULL) {
		return(*ptr);
	}
	return(0);
}


/***********************************************************************************************
 * HouseClass::Get_Quantity -- Gets the quantity of the building type specified.               *
 *                                                                                             *
 *    This will return the total number of buildings of that type owned by this house.         *
 *                                                                                             *
 * INPUT:   building -- The building type to check.                                            *
 *                                                                                             *
 * OUTPUT:  Returns with the number of buildings of that type owned by this house.             *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/09/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
int  HouseClass::Get_Quantity(StructType building)
{
	return(BQuantity[building]);
}


/***********************************************************************************************
 * HouseClass::Read_INI -- Reads house specific data from INI.                                 *
 *                                                                                             *
 *    This routine reads the house specific data for a particular                              *
 *    scenario from the scenario INI file. Typical data includes starting                      *
 *    credits, maximum unit count, etc.                                                        *
 *                                                                                             *
 * INPUT:   buffer   -- Pointer to loaded scenario INI file.                                   *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   05/24/1994 JLB : Created.                                                                 *
 *   05/18/1995 JLB : Creates all houses.                                                      *
 *=============================================================================================*/
void HouseClass::Read_INI(CCINIClass & ini)
{
	HouseClass 	* p;				// Pointer to current player data.
	char const	* hname;			//	Pointer to house name.

	if (AILog.IsEnabled()) {
		AILog.Log(AI_LOG_INFO, AI_MOD_INI, "HouseClass::Read_INI START");
	}

	for (HousesType index = HOUSE_FIRST; index < HOUSE_COUNT; index++) {
		hname = HouseTypeClass::As_Reference(index).IniName;

		p = new HouseClass(index);
		p->Control.TechLevel = ini.Get_Int(hname, "TechLevel", Scen.Scenario);
		p->Control.MaxBuilding = ini.Get_Int(hname, "MaxBuilding", p->Control.MaxBuilding);
		p->Control.MaxUnit = ini.Get_Int(hname, "MaxUnit", p->Control.MaxUnit);
		p->Control.MaxInfantry = ini.Get_Int(hname, "MaxInfantry", p->Control.MaxInfantry);
		p->Control.MaxVessel = ini.Get_Int(hname, "MaxVessel", p->Control.MaxVessel);
		if (p->Control.MaxVessel == 0) p->Control.MaxVessel = p->Control.MaxUnit;
		p->Control.InitialCredits = ini.Get_Int(hname, "Credits", 0) * 100;
		p->Credits = p->Control.InitialCredits;

		int iq = ini.Get_Int(hname, "IQ", 0);
		if (iq > Rule.MaxIQ) iq = 1;
		p->IQ = p->Control.IQ = iq;

		p->Control.Edge = ini.Get_SourceType(hname, "Edge", SOURCE_NORTH);
		p->IsPlayerControl = ini.Get_Bool(hname, "PlayerControl", false);

		int owners = ini.Get_Owners(hname, "Allies", (1 << HOUSE_NEUTRAL));
		p->Make_Ally(index);
		p->Make_Ally(HOUSE_NEUTRAL);
		for (HousesType h = HOUSE_FIRST; h < HOUSE_COUNT; h++) {
			if ((owners & (1 << h)) != 0) {
				p->Make_Ally(h);
			}
		}
		
		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_INI, 
				"House INI loaded: name=%s, credits=%ld, iq=%d, techlevel=%d",
				hname, p->Control.InitialCredits, iq, p->Control.TechLevel);
		}
	}
	
	if (AILog.IsEnabled()) {
		AILog.Log(AI_LOG_INFO, AI_MOD_INI, "HouseClass::Read_INI COMPLETED");
	}
}


/***********************************************************************************************
 * HouseClass::Write_INI -- Writes the house data to the INI database.                         *
 *                                                                                             *
 *    This routine will write out all data necessary to recreate it in anticipation of a       *
 *    new scenario. All houses (that are active) will have their scenario type data written    *
 *    out.                                                                                     *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the INI database to write the data to.                       *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/09/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Write_INI(CCINIClass & ini)
{
	/*
	**	The identity house control object. Only if the house value differs from the
	**	identity, will the data be written out.
	*/
	HouseStaticClass control;

	for (HousesType i = HOUSE_FIRST; i < HOUSE_COUNT; i++) {
		HouseClass * p = As_Pointer(i);

		if (p != NULL) {
			char const * name = p->Class->IniName;

			ini.Clear(name);
			if (i >= HOUSE_MULTI1) continue;

			if (p->Control.InitialCredits != control.InitialCredits) {
				ini.Put_Int(name, "Credits", (int)(p->Control.InitialCredits / 100));
			}

			if (p->Control.Edge != control.Edge) {
				ini.Put_SourceType(name, "Edge", p->Control.Edge);
			}

			if (p->Control.MaxUnit > 0 && p->Control.MaxUnit != control.MaxUnit) {
				ini.Put_Int(name, "MaxUnit", p->Control.MaxUnit);
			}

			if (p->Control.MaxInfantry > 0 && p->Control.MaxInfantry != control.MaxInfantry) {
				ini.Put_Int(name, "MaxInfantry", p->Control.MaxInfantry);
			}

			if (p->Control.MaxBuilding > 0 && p->Control.MaxBuilding != control.MaxBuilding) {
				ini.Put_Int(name, "MaxBuilding", p->Control.MaxBuilding);
			}

			if (p->Control.MaxVessel > 0 && p->Control.MaxVessel != control.MaxVessel) {
				ini.Put_Int(name, "MaxVessel", p->Control.MaxVessel);
			}

			if (p->Control.TechLevel != control.TechLevel) {
				ini.Put_Int(name, "TechLevel", p->Control.TechLevel);
			}

			if (p->Control.IQ != control.IQ) {
				ini.Put_Int(name, "IQ", p->Control.IQ);
			}

			if (p->IsPlayerControl != false && p != PlayerPtr) {
				ini.Put_Bool(name, "PlayerControl", p->IsPlayerControl);
			}

			ini.Put_Owners(name, "Allies", p->Control.Allies & ~((1 << p->Class->House) | (1 << HOUSE_NEUTRAL)));
		}
	}
}


/***********************************************************************************************
 * HouseClass::Is_No_YakMig -- Determines if no more yaks or migs should be allowed.           *
 *                                                                                             *
 *    This routine will examine the current yak and mig situation verses airfields. If there   *
 *    are equal aircraft to airfields, then this routine will return TRUE.                     *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  bool; Are all airfields full and thus no more yaks or migs are allowed?            *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/23/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::Is_No_YakMig(void) const
{
	int quantity = AQuantity[AIRCRAFT_YAK] + AQuantity[AIRCRAFT_MIG];

	/*
	**	Adjust the quantity down one if there is an aircraft in production. This will
	**	allow production to resume after being held.
	*/
	FactoryClass const * factory = Fetch_Factory(RTTI_AIRCRAFT);
	if (factory != NULL && factory->Get_Object() != NULL) {
		AircraftClass const * air = (AircraftClass const *)factory->Get_Object();
		if (*air == AIRCRAFT_MIG || *air == AIRCRAFT_YAK) {
			quantity -= 1;
		}
	}

	if (quantity >= BQuantity[STRUCT_AIRSTRIP]) {
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * HouseClass::Is_Hack_Prevented -- Is production of the specified type and id prohibted?      *
 *                                                                                             *
 *    This is a special hack check routine to see if the object type and id specified is       *
 *    prevented from being produced. The Yak and the Mig are so prevented if there would be    *
 *    insufficient airfields for them to land upon.                                            *
 *                                                                                             *
 * INPUT:   rtti  -- The RTTI type of the value specified.                                     *
 *                                                                                             *
 *          value -- The type number (according to the RTTI type specified).                   *
 *                                                                                             *
 * OUTPUT:  bool; Is production of this object prohibited?                                     *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/23/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::Is_Hack_Prevented(RTTIType rtti, int value) const
{
	if (rtti == RTTI_AIRCRAFTTYPE && (value == AIRCRAFT_MIG || value == AIRCRAFT_YAK)) {
		return(Is_No_YakMig());
	}
	return(false);
}


/***********************************************************************************************
 * HouseClass::Fire_Sale -- Cause all buildings to be sold.                                    *
 *                                                                                             *
 *    This routine will sell back all buildings owned by this house.                           *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  bool; Was a fire sale performed?                                                   *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/23/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::Fire_Sale(void)
{
	if (CurBuildings > 0) {
		for (int index = 0; index < Buildings.Count(); index++) {
			BuildingClass * b = Buildings.Ptr(index);

			if (b != NULL && !b->IsInLimbo && b->House == this && b->Strength > 0) {
				b->Sell_Back(1);
			}
		}
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * HouseClass::Do_All_To_Hunt -- Send all units to hunt.                                       *
 *                                                                                             *
 *    This routine will cause all combatants of this house to go into hunt mode. The effect of *
 *    this is to throw everything this house has to muster at the enemies of this house.       *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/23/1996 JLB : Created.                                                                 *
 *   10/02/1996 JLB : Handles aircraft too.                                                    *
 *=============================================================================================*/
void HouseClass::Do_All_To_Hunt(void) const
{
	int index;

	for (index = 0; index < Units.Count(); index++) {
		UnitClass * unit = Units.Ptr(index);

		if (unit->House == this && unit->IsDown && !unit->IsInLimbo) {
			if (unit->Team) unit->Team->Remove(unit);
			unit->Assign_Mission(MISSION_HUNT);
		}
	}

	for (index = 0; index < Infantry.Count(); index++) {
		InfantryClass * infantry = Infantry.Ptr(index);

		if (infantry->House == this && infantry->IsDown && !infantry->IsInLimbo) {
			if (infantry->Team) infantry->Team->Remove(infantry);
			infantry->Assign_Mission(MISSION_HUNT);
		}
	}

	for (index = 0; index < Vessels.Count(); index++) {
		VesselClass * vessel = Vessels.Ptr(index);

		if (vessel->House == this && vessel->IsDown && !vessel->IsInLimbo) {
			if (vessel->Team) vessel->Team->Remove(vessel);
			vessel->Assign_Mission(MISSION_HUNT);
		}
	}

	for (index = 0; index < Aircraft.Count(); index++) {
		AircraftClass * aircraft = Aircraft.Ptr(index);

		if (aircraft->House == this && aircraft->IsDown && !aircraft->IsInLimbo) {
			if (aircraft->Team) aircraft->Team->Remove(aircraft);
			aircraft->Assign_Mission(MISSION_HUNT);
		}
	}
}


/***********************************************************************************************
 * HouseClass::Is_Allowed_To_Ally -- Determines if this house is allied to make allies.        *
 *                                                                                             *
 *    Use this routine to determine if this house is legally allowed to ally with the          *
 *    house specified. There are many reason why an alliance is not allowed. Typically, this   *
 *    is when there would be no more opponents left to fight or if this house has been         *
 *    defeated.                                                                                *
 *                                                                                             *
 * INPUT:   house -- The house that alliance with is desired.                                  *
 *                                                                                             *
 * OUTPUT:  bool; Is alliance with the house specified prohibited?                             *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/23/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool HouseClass::Is_Allowed_To_Ally(HousesType house) const
{
	/*
	**	Is not allowed to ally with a house that is patently invalid, such
	**	as one that is illegally defined.
	*/
	if (house == HOUSE_NONE) {
		return(false);
	}

	/*
	**	One cannot ally twice with the same house.
	*/
	if (Is_Ally(house)) {
		return(false);
	}

	/*
	**	If the scenario is being set up, then alliances are always
	**	allowed. No further checking is required.
	*/
	if (ScenarioInit) {
		return(true);
	}

	/*
	**	Alliances (outside of scneario init time) are allowed only if
	**	this is a multiplayer game. Otherwise, they are prohibited.
	*/
	if (Session.Type == GAME_NORMAL) {
		return(false);
	}

	/*
	**	When the house is defeated, it can no longer make alliances.
	*/
	if (IsDefeated) {
		return(false);
	}

#ifdef FIXIT_VERSION_3
	// Fix to prevent ally with computer.
	if ( !HouseClass::As_Pointer(house)->IsHuman) {
		return(false);
	}
#else	//	FIXIT_VERSION_3
#ifdef FIXIT_NO_COMP_ALLY
	// Fix to prevent ally with computer.
	if (PlayingAgainstVersion > VERSION_RED_ALERT_104 && !HouseClass::As_Pointer(house)->IsHuman) {
		return(false);
	}
#endif
#endif	//	FIXIT_VERSION_3

	/*
	**	Count the number of active houses in the game as well as the
	**	number of existing allies with this house.
	*/
	int housecount = 0;
	int allycount = 0;
	for (HousesType house2 = HOUSE_MULTI1; house2 < HOUSE_COUNT; house2++) {
		HouseClass * hptr = HouseClass::As_Pointer(house2);
		if (hptr != NULL && hptr->IsActive && !hptr->IsDefeated) {
			housecount++;
			if (Is_Ally(hptr)) {
				allycount++;
			}
		}
	}

	/*
	**	Alliance is not allowed if there wouldn't be any enemies left to
	**	fight.
	*/
	if (housecount == allycount+1) {
		return(false);
	}

	return(true);
}


/***********************************************************************************************
 * HouseClass::Computer_Paranoid -- Cause the computer players to becom paranoid.              *
 *                                                                                             *
 *    This routine will cause the computer players to become suspicious of the human           *
 *    players and thus the computer players will band together in order to defeat the          *
 *    human players.                                                                           *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/23/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Computer_Paranoid(void)
{
	if (Session.Type != GAME_GLYPHX_MULTIPLAYER) {		// Re-enable this for multiplayer if we support classic team/ally mode. ST - 10/29/2019
	
		/*
		**	Loop through every computer controlled house and make allies with all other computer
		**	controlled houses and then make enemies with all other human controlled houses.
		*/
		for (HousesType house = HOUSE_MULTI1; house < HOUSE_COUNT; house++) {
			HouseClass * hptr = HouseClass::As_Pointer(house);
			if (hptr != NULL && hptr->IsActive && !hptr->IsDefeated && !hptr->IsHuman) {
				hptr->IsParanoid = true;

				/*
				**	Break alliance with every human it is allied with and make friends with
				**	any other computer players.
				*/
				for (HousesType house2 = HOUSE_MULTI1; house2 < HOUSE_COUNT; house2++) {
					HouseClass * hptr2 = HouseClass::As_Pointer(house2);
					if (hptr2 != NULL && hptr2->IsActive && !hptr2->IsDefeated) {
						if (hptr2->IsHuman) {
							hptr->Make_Enemy(house2);
						} else {
							hptr->Make_Ally(house2);
						}
					}
				}
			}
		}
	}
}


/***********************************************************************************************
 * HouseClass::Adjust_Power -- Adjust the power value of the house.                            *
 *                                                                                             *
 *    This routine will update the power output value of the house. It will cause any buildgins*
 *    that need to be redrawn to do so.                                                        *
 *                                                                                             *
 * INPUT:   adjust   -- The amount to adjust the power output value.                           *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   11/01/1996 BWG : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Adjust_Power(int adjust)
{
	Power += adjust;

	Update_Spied_Power_Plants();
}


/***********************************************************************************************
 * HouseClass::Adjust_Drain -- Adjust the power drain value of the house.                      *
 *                                                                                             *
 *    This routine will update the drain value of the house. It will cause any buildings that  *
 *    need to be redraw to do so.                                                              *
 *                                                                                             *
 * INPUT:   adjust   -- The amount to adjust the drain (positive means more drain).            *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   11/01/1996 BWG : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Adjust_Drain(int adjust)
{
	Drain += adjust;
	Update_Spied_Power_Plants();
}


/***********************************************************************************************
 * HouseClass::Update_Spied_Power_Plants -- Redraw power graphs on spied-upon power plants.    *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   10/11/1996 BWG : Created.                                                                 *
 *=============================================================================================*/
void HouseClass::Update_Spied_Power_Plants(void)
{
	int count = CurrentObject.Count();
	if (count) {
		for (int index = 0; index < count; index++) {
			ObjectClass const * tech = CurrentObject[index];
			if (tech && tech->What_Am_I()==RTTI_BUILDING) {
				BuildingClass *bldg = (BuildingClass *)tech;
				if (!bldg->IsOwnedByPlayer && *bldg == STRUCT_POWER || *bldg == STRUCT_ADVANCED_POWER) {
					if ( bldg->Spied_By() & (1<<(PlayerPtr->Class->House)) ) {
						bldg->Mark(MARK_CHANGE);
					}
				}
			}
		}
	}
}


/***********************************************************************************************
 * HouseClass::Find_Cell_In_Zone -- Finds a legal placement cell within the zone.              *
 *                                                                                             *
 *    Use this routine to determine where the specified object should go if it were to go      *
 *    some random (but legal) location within the zone specified.                              *
 *                                                                                             *
 * INPUT:   techno   -- The object that is desirous of going into the zone specified.          *
 *                                                                                             *
 *          zone     -- The zone to find a location within.                                    *
 *                                                                                             *
 * OUTPUT:  Returns with the cell that the specified object could be placed in the zone. If    *
 *          no valid location could be found, then 0 is returned.                              *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   11/01/1996 JLB : Created.                                                                 *
 *   11/04/1996 JLB : Not so strict on zone requirement.                                       *
 *=============================================================================================*/
CELL HouseClass::Find_Cell_In_Zone(TechnoClass const * techno, ZoneType zone) const
{
	if (techno == NULL) return(0);

	int bestval = -1;
	int bestcell = 0;
	TechnoTypeClass const * ttype = techno->Techno_Type_Class();

	/*
	**	Pick a random location within the zone specified.
	*/
	CELL trycell = Random_Cell_In_Zone(zone);

	short const * list = NULL;
	if (techno->What_Am_I() == RTTI_BUILDING) {
		list = techno->Occupy_List(true);
	}

	/*
	**	Find a legal placement position as close as possible to the picked location while still
	**	remaining within the zone.
	*/
	for (CELL cell = 0; cell < MAP_CELL_TOTAL; cell++) {
//		if (Map.In_Radar(cell)) {
		if (Map.In_Radar(cell) && Which_Zone(cell) != ZONE_NONE) {
			bool ok = ttype->Legal_Placement(cell);

			/*
			**	Another (adjacency) check is required for buildings.
			*/
			if (ok && list != NULL && !Map.Passes_Proximity_Check(ttype, techno->House->Class->House, list, cell)) {
				ok = false;
			}

			if (ok) {
				int dist = Distance(Cell_Coord(cell), Cell_Coord(trycell));
				if (bestval == -1 || dist < bestval) {
					bestval = dist;
					bestcell = cell;
				}
			}
		}
	}

	/*
	**	Return the best location to move to.
	*/
	return(bestcell);
}


/***********************************************************************************************
 * HouseClass::Random_Cell_In_Zone -- Find a (technically) legal cell in the zone specified.   *
 *                                                                                             *
 *    This routine will pick a random cell within the zone specified. The pick will be         *
 *    clipped to the map edge when necessary.                                                  *
 *                                                                                             *
 * INPUT:   zone  -- The zone to pick a cell from.                                             *
 *                                                                                             *
 * OUTPUT:  Returns with a picked cell within the zone. If the entire zone lies outside of the *
 *          map, then a cell in the core zone is returned instead.                             *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   11/04/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
CELL HouseClass::Random_Cell_In_Zone(ZoneType zone) const
{
	COORDINATE coord = 0;
	int maxdist = 0;
	switch (zone) {
		case ZONE_CORE:
			coord = Coord_Scatter(Center, Random_Pick(0, Radius), true);
			break;

		case ZONE_NORTH:
			maxdist = min(Radius*3, (Coord_Y(Center) - Cell_To_Lepton(Map.MapCellY)) - CELL_LEPTON_H);
			if (maxdist < 0) break;
			coord = Coord_Move(Center, (DirType)(Random_Pick(DIR_N, DIR_E)-((DirType)32)), Random_Pick(min(Radius*2, maxdist), min(Radius*3, maxdist)));
			break;

		case ZONE_EAST:
			maxdist = min(Radius*3, (Cell_To_Lepton(Map.MapCellX + Map.MapCellWidth) - Coord_X(Center)) - CELL_LEPTON_W);
			if (maxdist < 0) break;
			coord = Coord_Move(Center, Random_Pick(DIR_NE, DIR_SE), Random_Pick(min(Radius*2, maxdist), min(Radius*3, maxdist)));
			break;

		case ZONE_SOUTH:
			maxdist = min(Radius*3, (Cell_To_Lepton(Map.MapCellY + Map.MapCellHeight) - Coord_Y(Center)) - CELL_LEPTON_H);
			if (maxdist < 0) break;
			coord = Coord_Move(Center, Random_Pick(DIR_SE, DIR_SW), Random_Pick(min(Radius*2, maxdist), min(Radius*3, maxdist)));
			break;

		case ZONE_WEST:
			maxdist = min(Radius*3, (Coord_X(Center) - Cell_To_Lepton(Map.MapCellX)) - CELL_LEPTON_W);
			if (maxdist < 0) break;
			coord = Coord_Move(Center, Random_Pick(DIR_SW, DIR_NW), Random_Pick(min(Radius*2, maxdist), min(Radius*3, maxdist)));
			break;
	}

	/*
	**	Double check that the location is valid and if so, convert it into a cell
	**	number.
	*/
	CELL cell;
	if (coord == 0 || !Map.In_Radar(Coord_Cell(coord))) {
		if (zone == ZONE_CORE) {

			/*
			**	Finding a cell within the core failed, so just pick the center
			**	cell. This cell is guaranteed to be valid.
			*/
			cell = Coord_Cell(Center);
		} else {

			/*
			**	If the edge fails, then try to find a cell within the core.
			*/
			cell = Random_Cell_In_Zone(ZONE_CORE);
		}
	} else {
		cell = Coord_Cell(coord);
	}

	/*
	**	If the randomly picked location is not in the legal map area, then clip it to
	**	the legal map area.
	*/
	if (!Map.In_Radar(cell)) {
		int x = Cell_X(cell);
		int y = Cell_Y(cell);

		if (x < Map.MapCellX) x = Map.MapCellX;
		if (y < Map.MapCellY) y = Map.MapCellY;
		if (x >= Map.MapCellX + Map.MapCellWidth) x = Map.MapCellX + Map.MapCellWidth -1;
		if (y >= Map.MapCellY + Map.MapCellHeight) y = Map.MapCellY + Map.MapCellHeight -1;
		cell = XY_Cell(x, y);
	}
	return(cell);
}

/***********************************************************************************************
 * HouseClass::AI_Build_Order_Phase -- Rigid AI build order phase tracking.                     *
 *                                                                                             *
 *    The user-defined strict order: 1 power -> 2 barracks -> 3 refinery -> 4 war factory      *
 *    -> 5 dock (only while the LLM demands one) -> 6 second refinery -> 7 repair bay (Service *
 *    Depot; the MCV prerequisite) -> 8 second war factory -> everything else (radar / tech /   *
 *    air / kennel / superweapons). Returns the first incomplete phase index, or                *
 *    AI_BUILD_ORDER_DONE when every ordered phase is complete.                                 *
 *                                                                                               *
 *    AIBOOST 26.12 (user): skirmish replaces the 7/8 tail with the standing economy chain      *
 *    7 third refinery -> 8 repair bay -> (MCV via AI_Unit) -> 9 fourth refinery -> 10 second   *
 *    war factory, so the bot never stalls after the Tanya/heli capability. Campaign keeps      *
 *    the classic order.                                                                        *
 *                                                                                             *
 *    Phases are guarded by the doctrine limits (AIRefineryLimit etc.) and by placement bans,  *
 *    so a doctrine that never wants a building can never deadlock the order.                   *
 *=============================================================================================*/
int HouseClass::AI_Build_Order_Phase(void) const
{
	// Deliberate rush doctrines (3 = naval, 4 = air) own their own order; the
	// strict gate reports "everything done" for them.
	// AIBOOST 30.12 (user): the infantry rush (5) NO LONGER reports DONE here -
	// it runs its own strict mini-order (power -> barracks -> refinery, see
	// below) so the first barracks always follows the power plant and the
	// refinery can never jump the queue (the 30.12 23:38 game built PROC before
	// the first BARR, then a kennel and up to 5 barracks). Phases past the
	// refinery report DONE, which also gates the single support kennel until the
	// infantry wave is under way.
	if (AIPersonalStrategyMode == 3 || AIPersonalStrategyMode == 4) {
		return(AI_BUILD_ORDER_DONE);
	}

	bool soviet = (ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD);
	// AIBoost 24.12 (user): the strict order starts with the SIMPLE power plant -
	// only STRUCT_POWER counts for phase 1 (APWR no longer satisfies it; the
	// power queue builds STRUCT_POWER first, APWR only as a last resort).
	int powerHave = (int)BQuantity[STRUCT_POWER];
	// AIBoost fix 24.12: count BOTH infantry production building types for every
	// faction. The old split (soviet = TENT, allies = BARRACKS) was wrong for this
	// content: the AI_Building queue queues STRUCT_BARRACKS for every house and the
	// Production_Begun log shows BARR being built by USSR while STRUCT_TENT was
	// never built once in any recorded game. Counting only TENT for the Soviets
	// froze phase 2 forever, which blocked the refinery (phase 3), the war factory
	// (phase 4) and everything after them - the rigid order stalled while only the
	// ungated junk (kennel / flame turrets) got built (24.12 13:44 game).
	int barrHave = (int)BQuantity[STRUCT_BARRACKS] + (int)BQuantity[STRUCT_TENT];
	int refHave = (int)BQuantity[STRUCT_REFINERY];
	int facHave = (int)BQuantity[STRUCT_WEAP];

	// AIBOOST 30.12 (user): infantry rush (5) strict mini-order -
	//   phase 1: one simple power plant (same rule as the classic chain),
	//   phase 2: the FIRST barracks / tent (only while the doctrine wants one),
	//   phase 3: the first ore refinery,
	//   DONE:    everything else (2nd barracks, the single support kennel, the
	//            repair bay, ...) queues only once the core rush is standing.
	// AI_BuildOrderBlocked compares against these phases, so the queue order is
	// power -> barracks -> refinery -> extras.
	if (AIPersonalStrategyMode == 5) {
		if (powerHave < 1) return(1);
		if (AIBarracksLimit > 0 && barrHave < 1) return(2);
		if (AIRefineryLimit > 0 && refHave < 1) return(3);
		return(AI_BUILD_ORDER_DONE);
	}

	// Phase 1: at least one SIMPLE power plant exists (user's strict order;
	// advanced plants do not count - see the power queue above).
	if (powerHave < 1) return(1);
	// Phase 2: barracks / tent present (only when the doctrine actually wants one).
	if (AIBarracksLimit > 0 && barrHave < 1) return(2);
	// Phase 3: first ore refinery present.
	if (AIRefineryLimit > 0 && refHave < 1) return(3);
	// Phase 4: war factory (vehicle) present.
	if (AIWarFactoryLimit > 0 && facHave < 1) return(4);
	// Phase 5: dock, but only while the LLM actually demands one and the dock is
	// still reachable (not banned after placement failures, expansion not given up).
	// (The user's strict order 24.12: power -> barracks -> refinery -> factory ->
	// dock attempt; a second factory / refinery / repair bay come AFTER the dock.)
	// AINavalMCVPending: the dock chain failed and the MCV fallback waits for its
	// prerequisites (repair bay = phase 7) - the dock phase must be skipped now,
	// otherwise the order would freeze at 5 and the repair bay could never come up.
	if (AILLMNavyDecision == LLM_NAVY_USE || AILLMNavyDecision == LLM_NAVY_ONLY) {
		StructType dockType = soviet ? STRUCT_SUB_PEN : STRUCT_SHIP_YARD;
		if ((int)BQuantity[dockType] < 1 && !Is_Build_Banned(dockType) && !AINavalGiveUp && !AINavalMCVPending) {
			return(5);
		}
	}
	// Phase 6: second ore refinery (only when the doctrine wants more than one).
	if (AIRefineryLimit > 1 && refHave < 2 && !Is_Build_Banned(STRUCT_REFINERY)) return(6);

	// ---------------------------------------------------------------------------
	// AIBOOST 26.12 (user): the standing skirmish economy chain. The 26.12 17:24
	// match stalled exactly here: after the Tanya/heli capability (DOME + ATEK +
	// HPAD chain) the order reported DONE and NOTHING more was ever queued - no
	// third refinery, no repair bay, no MCV, no second war factory - while the
	// bot spammed 29 tanks + 32 Longbows into a 100/470 power brownout. The user
	// doctrine: "сразу должен третий ore factory ставить, потом ремонтный завод,
	// еще mcv и еще ore factory, и военный завод, может это раздавать хелипадами,
	// но не стопорить". Helipads may interleave (the strategic-target block runs
	// at CRITICAL in every phase) but must never interrupt the chain; the pad
	// EXPANSION doctrine waits for AI_BUILD_ORDER_DONE, so it cannot stall it.
	// Campaign keeps the classic tail below.
	// ---------------------------------------------------------------------------
	if (Session.Type != GAME_NORMAL) {
		// Phase 7: THIRD ore refinery.
		if (AIRefineryLimit >= 3 && refHave < 3 && !Is_Build_Banned(STRUCT_REFINERY)) return(7);
		// Phase 8: repair bay (Service Depot) - the MCV prerequisite (AI_Unit
		// queues the MCV deterministically once the depot exists).
		// AIBOOST 31.12 (user follow-up): under a ground rush this phase is
		// SKIPPED until the tanks accumulate (and skipped entirely on small
		// maps), so phases 9/10 (PROC#4, WEAP#2) keep flowing while the FIX->MCV
		// chain waits; once AI_ExpansionChainAllowed() flips, phase 8 resumes
		// and the chain proceeds in the original 26.12 order.
		if (AIRepairBayLimit > 0 && (int)BQuantity[STRUCT_REPAIR] < 1 && !Is_Build_Banned(STRUCT_REPAIR)
			&& AI_ExpansionChainAllowed()) return(8);
		// Phase 9: FOURTH ore refinery (after the MCV).
		if (AIRefineryLimit >= 4 && refHave < 4 && !Is_Build_Banned(STRUCT_REFINERY)) return(9);
		// Phase 10: second war factory.
		if (AIWarFactoryLimit > 1 && facHave < 2 && !Is_Build_Banned(STRUCT_WEAP)) return(10);
		return(AI_BUILD_ORDER_DONE);
	}

	// AIBoost 24.12 (user): the radar -> tech centre -> helipad chain must NOT be
	// delayed by the repair bay (phase 7, the MCV prerequisite) or the second war
	// factory (phase 8). The Chinook+Tanya capability is a STANDING mechanic for
	// every computer house (the standing air chain below runs for all doctrines
	// except the rush modes 3/5/6), so the priority applies whether or not the LLM
	// happens to publish TANYA_DROP right now - a TANK_RUSH directive used to send
	// the AI down phases 7/8 first and the helipad came up far too late (24.12
	// 18:56 game). FIX / second MCV / expansion still get built, just afterwards,
	// at normal urgency with surplus credits.
	if (LLMStrategist_WantsTanyaDrop() ||
		(AIPersonalStrategyMode != 3 && AIPersonalStrategyMode != 5 && AIPersonalStrategyMode != 6))
		return(AI_BUILD_ORDER_DONE);
	// Phase 7: repair bay (Service Depot) - prerequisite of the second MCV.
	if (AIRepairBayLimit > 0 && (int)BQuantity[STRUCT_REPAIR] < 1 && !Is_Build_Banned(STRUCT_REPAIR)) return(7);
	// Phase 8: a second war factory ("ещё завод") before radar / air infrastructure.
	if (AIWarFactoryLimit > 1 && facHave < 2 && !Is_Build_Banned(STRUCT_WEAP)) return(8);
	return(AI_BUILD_ORDER_DONE);
}

/***********************************************************************************************
 * HouseClass::AI_BuildOrderBlocked -- Rigid build order gate.                                  *
 *                                                                                             *
 *    Returns true when `st` belongs to a later phase than the current one and must therefore   *
 *    not be queued / tie-break won yet. Special cases:                                          *
 *      - STRUCT_POWER / STRUCT_ADVANCED_POWER are allowed in every phase (the power plant      *
 *        chain toward water depends on them).                                                   *
 *      - STRUCT_STORAGE / STRUCT_MSLO are economy support and never gated (a full silo stalls  *
 *        the harvesters).                                                                       *
 *      - The first war factory (or a rebuild after loss) is always allowed; a second factory   *
 *        waits for phase 8.                                                                     *
 // *        waits for phase 8 (the phase-5 tank-spam experiment was reverted).                    *
 *      - Special strategy modes (3 = naval rush, 4 = air rush, 5 = infantry rush) bypass the    *
 *        whole gate; they deliberately skip parts of the order.                                 *
 *=============================================================================================*/
bool HouseClass::AI_BuildOrderBlocked(StructType st) const
{
	// Naval (3) / air (4) rush doctrines own the order; do not interfere.
	// AIBOOST 30.12: the infantry rush (5) NO LONGER bypasses the gate - it runs
	// its own strict mini-order in AI_Build_Order_Phase (power -> barracks ->
	// refinery) and goes through the phase comparison below like every other
	// house (without this the rush built PROC before the first barracks, then a
	// kennel and up to 5 barracks - 30.12 23:38 game).
	if (AIPersonalStrategyMode == 3 || AIPersonalStrategyMode == 4) {
		return(false);
	}

	// Power plants and ore storage are always allowed (chain + economy).
	if (st == STRUCT_POWER || st == STRUCT_ADVANCED_POWER) return(false);
	if (st == STRUCT_STORAGE || st == STRUCT_MSLO) return(false);

	// AIBoost 24.12: the helipad (the standing Chinook/Tanya-drop capability) is
	// allowed as soon as the war factory exists - it must NOT wait for the dock
	// phase or the rest of the ordered buildout. The dock phase can stall for an
	// entire match (phantom "accessible" water spot, frozen naval chain) and the
	// helipad gate held it hostage: no helipad -> no Chinook -> the Tanya drop
	// never happened while Tanya fought on the ground all game (24.12 15:24
	// game). The parity-repair bypass stays as a safety net for lost pads.
	if (st == STRUCT_HELIPAD && (int)BQuantity[STRUCT_WEAP] >= 1) return(false);

	int phase = AI_Build_Order_Phase();

	// War factory: the first one (or a rebuild after loss) is always allowed;
	// a second factory waits for phase 8 (after the dock, the second refinery
	// and the repair bay) and is free again once the order moved on.
	if (st == STRUCT_WEAP) {
		int have = (int)BQuantity[STRUCT_WEAP];
		if (have < 1) return(false);
		// AIBOOST (25.12): skirmish economy parity - extra war factories are a
		// luxury. With the ore multiplier and the production hack gone (25.12),
		// 4-8 factories would drain the credits the tank doctrine needs (the
		// 24.12 match: 6 WEAP starts vs 7 tanks). Hold every factory beyond
		// the first until the bot actually fields combat tanks (harvesters
		// excluded). Campaign keeps the old phase rule below.
		if (Session.Type != GAME_NORMAL) {
			int combatTanks = (int)UQuantity[UNIT_LTANK] + (int)UQuantity[UNIT_MTANK]
							+ (int)UQuantity[UNIT_MTANK2] + (int)UQuantity[UNIT_HTANK];
			if (combatTanks < 3) return(true);
		}
		// AIBOOST 26.12: the second war factory is phase 10 in the skirmish chain
		// (7=PROC#3, 8=REPAIR, 9=PROC#4), phase 8 in the classic campaign order.
		if (have < AIWarFactoryLimit) return(Session.Type != GAME_NORMAL ? (phase < 10) : (phase < 8));
		return(false);
	}

	// Phase of the candidate structure (AI_BUILD_ORDER_DONE = "everything else").
	int refHave = (int)BQuantity[STRUCT_REFINERY];
	int stPhase;
	switch (st) {
		case STRUCT_BARRACKS:
		case STRUCT_TENT: {
			// AIBoost fix 24.12: "first barracks" means ANY infantry production
			// building. The per-type check let a house that already owns a BARRACKS
			// also queue a TENT as its "first" barracks (and vice versa), wasting
			// cash and delaying the refinery. Count both types, same sum as
			// AI_Build_Order_Phase.
			int anyBarracks = (int)BQuantity[STRUCT_BARRACKS] + (int)BQuantity[STRUCT_TENT];
			stPhase = (anyBarracks < 1) ? 2 : AI_BUILD_ORDER_DONE;
			break;
		}
		case STRUCT_REFINERY:
			// AIBOOST 26.12: skirmish follows the standing economy chain
			// (6=PROC#2, 7=PROC#3, 8=REPAIR, 9=PROC#4); campaign keeps the
			// classic 6=PROC#2 -> done.
			if (Session.Type != GAME_NORMAL) {
				stPhase = (refHave < 1) ? 3
					: ((refHave < 2) ? 6
					: ((refHave < 3) ? 7
					: ((refHave < 4) ? 9 : AI_BUILD_ORDER_DONE)));
			} else {
				stPhase = (refHave < 1) ? 3 : ((refHave < 2) ? 6 : AI_BUILD_ORDER_DONE);
			}
			break;
		case STRUCT_SUB_PEN:
		case STRUCT_SHIP_YARD:
			stPhase = ((int)BQuantity[st] < 1) ? 5 : AI_BUILD_ORDER_DONE;
			// stPhase = ((int)BQuantity[st] < 1) ? 6 : AI_BUILD_ORDER_DONE;
			break;
		case STRUCT_REPAIR:
			// AIBOOST 26.12: the repair bay is phase 8 in the skirmish chain,
			// phase 7 in the classic campaign order.
			stPhase = ((int)BQuantity[STRUCT_REPAIR] < 1)
				? ((Session.Type != GAME_NORMAL) ? 8 : 7)
				: AI_BUILD_ORDER_DONE;
			break;
		// case STRUCT_PILLBOX:
		// case STRUCT_CAMOPILLBOX:
		// case STRUCT_FLAME_TURRET:
		// case STRUCT_TURRET:
		// case STRUCT_TESLA:
		// case STRUCT_SAM:
		// case STRUCT_AAGUN:
			// AIBoost early-game defense trigger: proactive base defense is
			// DEFERRED until the first ore refinery is up (phase 4). Ungated it
			// drained the opening cash on pillboxes / flame turrets ("spent it
			// all, nothing left for ore") and fed the build->sell->rebuild loop
			// (AI_Raise_Money sells defenses, the chain re-queued them). Rush
			// doctrines (3/4/5) bypass this gate entirely (early return above).
			// stPhase = 4;
			break;
		default:
			// Radar, tech, air pads, kennel, superweapons, walls, ...
			stPhase = AI_BUILD_ORDER_DONE;
			break;
	}

	return(phase < stPhase);
}

// /***********************************************************************************************
 // * HouseClass::AI_EconomyReserve -- Cash floor for the rigid early build order.                 *
 // *                                                                                             *
 // *    While the ordered buildout still owes its first ore refinery / first war factory and the  *
 // *    house has no harvester (no income yet), the computer must keep this much cash in hand:    *
 // *    production that would drop the balance to/below the reserve is blocked, so infantry /     *
 // *    unit floods can never again drain the opening credits below the refinery + factory costs  *
 // *    ("spent it all on E1s, no ore" - 24.12 games). The reserve lifts automatically once:      *
 // *      - a harvester exists (the refinery hands out a free harvester on completion, so income  *
 // *        starts the moment the first refinery finishes),                                       *
 // *      - the ordered buildout is done,                                                          *
 // *      - a rush doctrine (3/4/5) owns the order,                                                *
 // *      - IsTiberiumShort blocks the refinery queue anyway (a reserve for a building that can   *
 // *        never be queued would only freeze production with nothing to save for).               *
 // *=============================================================================================*/
// int HouseClass::AI_EconomyReserve(void) const
// {
	// Human players manage their own economy.
	// if (IsHuman) return(0);

	// Deliberate rush doctrines own their own order (AI_Build_Order_Phase reports
	// DONE for them anyway; keep the guard explicit).
	// if (AIPersonalStrategyMode == 3 || AIPersonalStrategyMode == 4 || AIPersonalStrategyMode == 5) {
		// return(0);
	// }

	// Income exists (harvester mining or en route) - nothing to save for.
	// if (UQuantity[UNIT_HARVESTER] > 0) return(0);

	// Ordered buildout complete - the economy is self-sustaining by now.
	// if (AI_Build_Order_Phase() >= AI_BUILD_ORDER_DONE) return(0);

	// IsTiberiumShort blocks the refinery queue itself (see AI_Building); do not
	// hoard cash for a building that can never be queued.
	// if (IsTiberiumShort) return(0);

	// int reserve = 0;

	// First ore refinery (phase 3) - only when the doctrine actually wants one.
	// if (AIRefineryLimit > 0 && (int)BQuantity[STRUCT_REFINERY] < 1) {
		// reserve += BuildingTypeClass::As_Reference(STRUCT_REFINERY).Cost_Of();
	// }

	// First war factory (phase 4) - the user explicitly asked to keep enough cash
	// for the factory as well (the reserve must cover both refinery and factory).
	// if (AIWarFactoryLimit > 0 && (int)BQuantity[STRUCT_WEAP] < 1) {
		// reserve += BuildingTypeClass::As_Reference(STRUCT_WEAP).Cost_Of();
	// }

	// return(reserve);
// }


/***********************************************************************************************
 * HouseClass::Find_Naval_Dock_Spot -- Is there a legal water-adjacent dock spot in the zones?   *
 *                                                                                             *
 *    Mirrors Find_Cell_In_Zone's per-cell predicate exactly (radar + base zone + the dock's    *
 *    own Legal_Placement + friendly-proximity), so a non-zero result means "the game's own     *
 *    placement logic can put this dock here right now". Used to decide whether the LLM-demanded *
 *    dock can be built yet, or whether the base must first be extended toward water.           *
 *                                                                                             *
 * INPUT:   dockType -- STRUCT_SUB_PEN (Soviet) or STRUCT_SHIP_YARD (Allied).                  *
 * OUTPUT:  Returns with a legal dock cell, or 0 when none lies within the current base zones.  *
 *=============================================================================================*/
CELL HouseClass::Find_Naval_Dock_Spot(StructType dockType) const
{
	BuildingTypeClass const * btype = &BuildingTypeClass::As_Reference(dockType);
	short const * list = btype->Occupy_List(true);
	HousesType house = Class->House;
	COORDINATE goal = AINavalChainGoal;

	// Shore-slide: among all legal water-adjacent dock cells in the current zones,
	// prefer the one closest to the water goal (the best beach head). Scanning for
	// the closest - rather than the first - legal cell means a blocked or suboptimal
	// spot is naturally skipped in favour of the next viable shoreline cell, so the
	// dock "slides" along the coast instead of stalling on one occupied cell.
	int bestval = -1;
	CELL bestcell = 0;
	for (CELL cell = 0; cell < MAP_CELL_TOTAL; cell++) {
		if (!Map.In_Radar(cell)) continue;
		if (Which_Zone(cell) == ZONE_NONE) continue;			// must lie in the current base zones
		if (!btype->Legal_Placement(cell)) continue;				// dock legality (incl. water adjacency)
		if (list != NULL && !Map.Passes_Proximity_Check(btype, house, list, cell)) continue;
		int dist = (goal != 0) ? Distance(Cell_Coord(cell), goal) : 0;
		if (bestval == -1 || dist < bestval) {
			bestval = dist;
			bestcell = cell;
		}
	}
	return(bestcell);
}


/***********************************************************************************************
 * HouseClass::Find_Naval_Chain_Cell -- Next chain-building cell walking toward the water goal.  *
 *                                                                                             *
 *    Picks the in-zone legal cell of the given type that is closest to AINavalChainGoal. Once   *
 *    that cell is occupied by a placed building, the next call returns the next-closest cell,   *
 *    so a chain of ore silos "walks" the base outward toward the water (each silo shifts        *
 *    Center/Radius via Recalc_Center, extending the zones).                                     *
 *                                                                                             *
 * INPUT:   type -- the building type being placed (an ore silo during the chain).              *
 * OUTPUT:  Returns with the best cell, or 0 when nothing legal lies toward the goal.           *
 *=============================================================================================*/
CELL HouseClass::Find_Naval_Chain_Cell(StructType type) const
{
	if (AINavalChainGoal == 0) return(0);

	BuildingTypeClass const * btype = &BuildingTypeClass::As_Reference(type);
	short const * list = btype->Occupy_List(true);
	HousesType house = Class->House;
	COORDINATE goal = AINavalChainGoal;
	int bestval = -1;
	CELL bestcell = 0;

	for (CELL cell = 0; cell < MAP_CELL_TOTAL; cell++) {
		if (!Map.In_Radar(cell)) continue;
		if (Which_Zone(cell) == ZONE_NONE) continue;
		if (!btype->Legal_Placement(cell)) continue;
		if (list != NULL && !Map.Passes_Proximity_Check(btype, house, list, cell)) continue;
		int dist = Distance(Cell_Coord(cell), goal);
		if (bestval == -1 || dist < bestval) {
			bestval = dist;
			bestcell = cell;
		}
	}
	return(bestcell);
}


/***********************************************************************************************
 * HouseClass::Find_Naval_MCV_Cell -- CONST-deploy cell near the water goal for the MCV.       *
 *                                                                                             *
 *    MCV fallback mode: the ore-silo chain could not reach the water, so the MCV is sent         *
 *    to deploy a new construction yard at the water goal instead. The goal cell itself is      *
 *    water (unbuildable), so scan a window around it and pick the cell whose NW neighbour       *
 *    (where the MCV places the CONST on arrival, see UnitClass::Try_To_Deploy) is a legal       *
 *    CONST placement, closest to the goal. Mirrors the Goto_Clear_Spot waypoint-branch         *
 *    predicate so the arrival/deploy handoff works unchanged.                                  *
 *                                                                                             *
 * OUTPUT:  Returns with the best MCV destination cell, or 0 when no legal spot lies nearby.    *
 *=============================================================================================*/
CELL HouseClass::Find_Naval_MCV_Cell(void) const
{
	if (AINavalChainGoal == 0) return(0);

	BuildingTypeClass const * constype = &BuildingTypeClass::As_Reference(STRUCT_CONST);
	COORDINATE goal = AINavalChainGoal;
	CELL goalcell = Coord_Cell(goal);
	int gx = Cell_X(goalcell);
	int gy = Cell_Y(goalcell);
	enum { RADIUS = 20 };
	int bestval = -1;
	CELL bestcell = 0;

	int x1 = gx - RADIUS;
	int x2 = gx + RADIUS;
	int y1 = gy - RADIUS;
	int y2 = gy + RADIUS;
	if (x1 < Map.MapCellX) x1 = Map.MapCellX;
	if (y1 < Map.MapCellY) y1 = Map.MapCellY;
	if (x2 >= Map.MapCellX + Map.MapCellWidth) x2 = Map.MapCellX + Map.MapCellWidth - 1;
	if (y2 >= Map.MapCellY + Map.MapCellHeight) y2 = Map.MapCellY + Map.MapCellHeight - 1;

	for (int y = y1; y <= y2; y++) {
		for (int x = x1; x <= x2; x++) {
			CELL cell = XY_Cell(x, y);
			// The MCV drives to `cell` and deploys at its NW neighbour on arrival.
			CELL checkcell = Adjacent_Cell(cell, FACING_NW);
			if (!constype->Legal_Placement(checkcell)) continue;
			int dist = Distance(Cell_Coord(cell), goal);
			if (bestval == -1 || dist < bestval) {
				bestval = dist;
				bestcell = cell;
			}
		}
	}
	return(bestcell);
}


/***********************************************************************************************
 * HouseClass::Find_Nearest_Water_Coord -- Nearest water/river cell to the base center.         *
 *                                                                                             *
 *    Full-map scan (run once per expansion and cached in AINavalChainGoal). Returns 0 when the *
 *    map has no water at all, in which case naval expansion is pointless and gets given up.    *
 *                                                                                             *
 * OUTPUT:  Returns with the coordinate of the nearest water cell, or 0.                        *
 *=============================================================================================*/
COORDINATE HouseClass::Find_Nearest_Water_Coord(void) const
{
	int bestval = -1;
	COORDINATE best = 0;

	for (int y = Map.MapCellY; y < Map.MapCellY + Map.MapCellHeight; y++) {
		for (int x = Map.MapCellX; x < Map.MapCellX + Map.MapCellWidth; x++) {
			CELL cell = XY_Cell(x, y);
			if (!Map.In_Radar(cell)) continue;
			LandType land = Map[cell].Land_Type();
			if (land != LAND_WATER && land != LAND_RIVER) continue;
			int dist = Distance(Center, Cell_Coord(cell));
			if (bestval == -1 || dist < bestval) {
				bestval = dist;
				best = Cell_Coord(cell);
			}
		}
	}
	return(best);
}


// Consecutive "dock queued but never placed" stale cycles per house (see
// AI_Naval_Expansion). Cleared by Naval_Chain_Reset and on a fresh chain
// attempt; two in a row give the naval expansion up for good.
static int g_NavalDockStaleCount[HOUSE_COUNT] = {0};


/***********************************************************************************************
 * HouseClass::Naval_Chain_Reset -- Clear the naval expansion state.                            *
 *                                                                                             *
 *    Called when the dock becomes buildable (success) or when the LLM stops demanding a dock.   *
 *=============================================================================================*/
void HouseClass::Naval_Chain_Reset(char const * reason)
{
	if (AILog.IsEnabled() && (AINavalChainActive || AINavalChainFailed || AINavalMCVDeployMode || AINavalBuildMCV || AINavalMCVPending || AINavalChainCount > 0)) {
		AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY, "house %d: naval expansion reset (%s), silos_used=%d",
			(int)ID, reason != NULL ? reason : "?", AINavalChainCount);
	}
	AINavalChainActive = false;
	AINavalChainFailed = false;
	AINavalMCVDeployMode = false;
	AINavalBuildMCV = false;
	AINavalMCVPending = false;
	AINavalDockQueued = false;
	AINavalDockQueuedTick = 0;
	AINavalChainCount = 0;
	AINavalChainStall = 0;
	AINavalChainAttempts = 0;
	AINavalChainGoal = 0;
	AINavalChainAnchor = 0;
	AINavalChainStartSilos = 0;
	AINavalMCVTargetCell = 0;
	AINavalSpotCell = 0;
	AINavalSpotCheckTick = 0;
	AINavalDockAccessible = false;
	AINavalGiveUp = false;
	if ((int)ID >= 0 && (int)ID < HOUSE_COUNT) g_NavalDockStaleCount[(int)ID] = 0;
}


/***********************************************************************************************
 * HouseClass::AI_Naval_Expansion -- State machine: reach water for the LLM-demanded dock.      *
 *                                                                                             *
 *    Runs from AI_Building whenever the LLM demands a dock. Heavy scans (dock-spot search,      *
 *    nearest-water search) are throttled to ~1.5s; the state machine itself is cheap.          *
 *                                                                 *
 *    1. Dock spot already legal in the zones  -> stop the chain, the dock gets queued +          *
 *       prioritized (accessible flag + goal latched for the shore-slide placement bias).         *
 *    2. No water on the map at all             -> give up (expansion pointless).                *
 *    3. Chain mode: queue ore silos toward the water goal (AI_Building queues them,             *
 *       Find_Build_Location biases their placement). Up to AINavalChainMaxPlants silos.         *
 *    4. Chain exhausted / timed out           -> MCV mode: route a free MCV to the water goal   *
 *       and deploy there; with no free MCV, queue building one (needs factory + repair bay)     *
 *       and route it once it exists. Give up only when even that is impossible.                 *
 *                                                                                             *
 * INPUT:   dockType -- STRUCT_SUB_PEN or STRUCT_SHIP_YARD for this faction.                    *
 *=============================================================================================*/
void HouseClass::AI_Naval_Expansion(StructType dockType)
{
	if (AINavalGiveUp) {
		return;
	}

	// Throttled heavy scans; reuse cached results in between.
	unsigned long now = GetTickCount();
	if (AINavalSpotCheckTick == 0 || (long)(now - AINavalSpotCheckTick) >= 1500) {
		AINavalSpotCheckTick = now;
		AINavalSpotCell = Find_Naval_Dock_Spot(dockType);
		if (AINavalChainGoal == 0) {
			AINavalChainGoal = Find_Nearest_Water_Coord();
		}
		// MCV mode: keep the cached deploy cell near the water goal fresh (the
		// previous one may have been built on / blocked since the last scan).
		if (AINavalChainGoal != 0 && (AINavalChainFailed || AINavalMCVDeployMode)) {
			CELL oldtarget = AINavalMCVTargetCell;
			AINavalMCVTargetCell = Find_Naval_MCV_Cell();
			if (AILog.IsEnabled() && AINavalMCVTargetCell != oldtarget) {
				AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY,
					"house %d: naval MCV deploy target cell=%d (goal=%d, %s)",
					(int)ID, (int)AINavalMCVTargetCell, (int)AINavalChainGoal,
					AINavalMCVTargetCell != 0 ? "routed" : "no legal spot near water");
			}
		}
	}
	AINavalDockAccessible = (AINavalSpotCell != 0);

	// Dock already built: this expansion cycle is complete - clear everything. The
	// dock-queue gate no longer needs the accessible flag (BQuantity < AINavalLimit
	// keeps any further dock demand on the normal path).
	if (BQuantity[dockType] > 0) {
		if (AINavalChainActive || AINavalChainFailed || AINavalMCVDeployMode || AINavalBuildMCV || AINavalMCVPending || AINavalDockQueued
			|| AINavalChainCount > 0 || AINavalChainAttempts > 0 || AINavalChainGoal != 0) {
			Naval_Chain_Reset("dock built");
		}
		return;
	}

	// Dock queued / under construction: wait for it instead of restarting the chain
	// behind it. The old bug: the chain restarted after the dock spot was found (and
	// kept running while the dock was being built) and drained credits on chain
	// buildings the dock did not need. A stale queue (dock never finished, e.g. the
	// factory was destroyed) expires after 240s so the chain can retry.
	if (AINavalDockQueued) {
		if ((long)(now - AINavalDockQueuedTick) > 240000) {
			AINavalDockQueued = false;
			// Stale dock queue with BQuantity[dockType] still 0 (the "dock built"
			// branch above already returned otherwise): the "accessible" water spot
			// is a phantom - the dock is queued over and over but never placed, it
			// wins the build tie every tick and starves every other building, and
			// the re-armed tick kept this stale timer from ever firing (24.12 15:24
			// game: the phantom Sub Pen froze the naval chain and the helipad - and
			// with it the whole Tanya drop - for the entire match). Ban the dock
			// type so it stops winning the tie and closes the dock build-order
			// phase; two stale cycles in a row give the naval expansion up.
			int h = (int)ID;
			if (h < 0 || h >= HOUSE_COUNT) h = 0;
			g_NavalDockStaleCount[h]++;
			if (g_NavalDockStaleCount[h] >= 2) {
				Naval_Chain_Reset("dock spot proven unplaceable twice");
				AINavalGiveUp = true;
				if (AILog.IsEnabled()) {
					AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY,
						"house %d: dock queue stale twice with nothing built - naval expansion given up", (int)ID);
				}
				return;
			}
			AIBuildBanUntilMs[dockType] = now + AIBuildBanMs;
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY,
					"house %d: dock queue stale (nothing built in 240s, type %d) - banned for %u ms, chain may resume",
					(int)ID, (int)dockType, (unsigned)AIBuildBanMs);
			}
		} else {
			return;
		}
	}

	// Success: a legal water-adjacent dock spot exists -> let the dock be built.
	// Stop the chain but LATCH the accessible flag and KEEP the water goal: the dock
	// queue gate (AI_Building) reads AINavalDockAccessible this very tick, and the
	// shore-slide placement bias reads AINavalChainGoal. The old full Naval_Chain_Reset
	// cleared both in the same tick, so the dock-queue gate always saw false and the
	// dock was never queued (the "never builds a dock" bug).
	if (AINavalDockAccessible) {
		if (AINavalChainActive || AINavalChainFailed || AINavalMCVDeployMode || AINavalBuildMCV || AINavalMCVPending || AINavalDockQueued || AINavalChainCount > 0 || AINavalChainAttempts > 0) {
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY,
					"house %d: naval chain stopped (dock spot accessible, cell=%d), silos_used=%d",
					(int)ID, (int)AINavalSpotCell, AINavalChainCount);
			}
			AINavalChainActive = false;
			AINavalChainFailed = false;
			AINavalMCVDeployMode = false;
			AINavalBuildMCV = false;
			AINavalMCVPending = false;
			AINavalChainCount = 0;
			AINavalChainStall = 0;
			AINavalChainAttempts = 0;
			AINavalChainStartSilos = 0;
			// NOTE: AINavalChainGoal, AINavalSpotCell and AINavalDockAccessible are
			// deliberately preserved so the dock is queued + shore-slided this tick.
		}
		return;
	}

	// No water anywhere on the map: expansion is pointless.
	if (AINavalChainGoal == 0) {
		AINavalGiveUp = true;
		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY, "house %d: naval expansion - no water on map, giving up", (int)ID);
		}
		return;
	}

	// The chain (and its timeout) only runs while the rigid build order has reached the
	// dock phase (5): power / barracks / refinery / factory must be complete first, so
	// the economy is established and the chain silos cannot starve the refinery. Before
	// phase 5 the basic buildings win the queue; the dock-spot scan above still keeps
	// AINavalDockAccessible fresh so an already-accessible dock is built as soon as the
	// order reaches it (no chain needed). Exception: once the MCV fallback is engaged
	// (AINavalMCVDeployMode / AINavalBuildMCV / AINavalMCVPending) we keep running past
	// this gate - the pending state especially, because the build order then sits in
	// phases 6-8 (building the repair bay the MCV needs) while this state machine
	// waits for the prerequisites.
	if (AI_Build_Order_Phase() != 5 && !AINavalMCVDeployMode && !AINavalBuildMCV && !AINavalMCVPending) {
		return;
	}

	// --- Chain mode: walk ore silos toward the water goal. ------------------------------
	// Silos replaced the power-plant chain: cheap ($$$ -> no credit drain), power-free
	// and always placeable, so the chain can never starve the economy or oscillate on
	// unaffordable APWR production (the 24.12 "back and forth" bug).
	if (!AINavalChainFailed) {
		if (!AINavalChainActive) {
			AINavalChainActive = true;
			AINavalChainAttempts++;
			int h = (int)ID;
			if (h < 0 || h >= HOUSE_COUNT) h = 0;
			g_NavalDockStaleCount[h] = 0;   // fresh attempt: stale counter starts over
			AINavalChainStartSilos = BQuantity[STRUCT_STORAGE];
			AINavalChainAnchor = Center;
			AINavalModeStartMs = now;
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY,
					"house %d: naval chain started (attempt %d, up to %d ore silos toward water)",
					(int)ID, AINavalChainAttempts, AINavalChainMaxPlants);
			}
		}
		int curSilos = BQuantity[STRUCT_STORAGE];
		AINavalChainCount = curSilos - AINavalChainStartSilos;
		if (AINavalChainCount < 0) {
			AINavalChainCount = 0;
		}
		// Progress log (throttled): how far the base center still is from the water goal
		// and how many chain silos have been placed. Shows whether the chain actually
		// walks toward the water or stalls.
		if (AINavalChainLogTick == 0 || (long)(now - AINavalChainLogTick) >= 15000) {
			AINavalChainLogTick = now;
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY,
					"house %d: naval chain progress: silos=%d/%d center->goal dist=%d",
					(int)ID, AINavalChainCount, AINavalChainMaxPlants, (int)Distance(Center, AINavalChainGoal));
			}
		}
		if (AINavalChainCount >= AINavalChainMaxPlants || (long)(now - AINavalModeStartMs) > 420000) {
			// Chain budget exhausted (or timed out) without reaching water -> MCV fallback.
			AINavalChainFailed = true;
			AINavalChainActive = false;
			AINavalModeStartMs = now;
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY, "house %d: naval chain %s -> MCV expansion fallback",
					(int)ID, AINavalChainCount >= AINavalChainMaxPlants ? "exhausted" : "timed out");
			}
			// fall through to MCV mode
		} else {
			return;	// chain still has budget; AI_Building queues the chain silo
		}
	}

	// --- MCV mode: route an MCV to the water goal and deploy there. ---------------------
	// A second MCV is impractical in Red Alert (it needs a war factory + Service Depot,
	// and the Service Depot is a later build-order phase than the dock), so in practice
	// the starting MCV is already deployed as the CONST and there is no free MCV to
	// redeploy. Routing fallback engages only when a free (mobile) MCV actually exists;
	// with no free MCV, queue building one (the requested fallback: "если не выходит,
	// ставить в очередь постройку mcv флагом"). The MCV needs a war factory + repair bay,
	// which the rigid build order only reaches AFTER the dock phase - so while the
	// prerequisites are missing the house waits in AINavalMCVPending: the build order
	// skips the (unreachable) dock phase, builds the economy + repair bay, and this
	// state machine retries every tick. The MCV+CONST doctrine limit is deliberately
	// bypassed for this one-shot naval expansion MCV (it is not general base expansion).
	if (UQuantity[UNIT_MCV] == 0) {
		bool MCVProducible = (IsBaseBuilding && !IsTiberiumShort && BQuantity[STRUCT_WEAP] > 0
			&& BQuantity[STRUCT_REPAIR] > 0
			&& (UnitTypeClass::As_Reference(UNIT_MCV).Level <= (unsigned)Control.TechLevel));
		if (MCVProducible) {
			AINavalMCVPending = false;
			if (!AINavalBuildMCV) {
				AINavalBuildMCV = true;
				if (AILog.IsEnabled()) {
					AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY,
						"house %d: naval chain failed and no free MCV - queuing MCV construction for water expansion", (int)ID);
				}
			}
			// AI_Unit queues the MCV (it skips the 33% coin flip while this flag is
			// set); wait for it to finish, then give up if it never shows.
			if ((long)(now - AINavalModeStartMs) > 420000) {
				AINavalGiveUp = true;
				AINavalBuildMCV = false;
				if (AILog.IsEnabled()) {
					AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY,
						"house %d: waiting for MCV construction timed out - naval expansion given up", (int)ID);
				}
			}
			return;
		}
		// Prerequisites missing (no war factory / repair bay yet, or production off):
		// wait in pending mode instead of giving up. AINavalMCVPending lets the rigid
		// build order skip the unreachable dock phase so the second refinery, the
		// repair bay and the second factory still get built; once the repair bay
		// appears, the MCV gets queued above. Pending has its own generous budget
		// (the repair bay legitimately takes minutes to come up).
		AINavalBuildMCV = false;
		AINavalMCVPending = true;
		if ((long)(now - AINavalModeStartMs) > 900000) {
			AINavalGiveUp = true;
			AINavalMCVPending = false;
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY,
					"house %d: naval MCV prerequisites never appeared (no repair bay in 900s) - naval expansion given up", (int)ID);
			}
		}
		return;
	}
	// A free MCV exists: route it to the water goal and deploy there.
	if (AINavalBuildMCV || AINavalMCVPending) {
		AINavalBuildMCV = false;
		AINavalMCVPending = false;
		AINavalModeStartMs = now;	// fresh routing budget now that the MCV exists
	}
	AINavalMCVDeployMode = true;
	if ((long)(now - AINavalModeStartMs) > 300000) {
		// MCV expansion ran too long without success: stop trying for this game.
		AINavalGiveUp = true;
		AINavalMCVDeployMode = false;
		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY, "house %d: naval MCV expansion timed out, giving up", (int)ID);
		}
	}
}


/***********************************************************************************************
 * HouseClass::Base_Expansion_Reset -- Clear the base-expansion state.                        *
 *                                                                                             *
 *    Called when room exists again (expansion succeeded) or the chain was abandoned.          *
 *=============================================================================================*/
void HouseClass::Base_Expansion_Reset(char const * reason)
{
	AIBaseExpansionState & bst = BaseExpState((int)ID);
	if (AILog.IsEnabled() && (bst.Active || bst.Failed || bst.MCVDeployMode || bst.BuildMCV || bst.MCVPending || bst.ChainCount > 0 || bst.Goal != 0)) {
		AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "house %d: base expansion reset (%s), silos_used=%d",
			(int)ID, reason != NULL ? reason : "?", bst.ChainCount);
	}
	memset(&bst, 0, sizeof(bst));
	// AIBOOST 02.02 (user fix 4): the walkway snake and the stall debounces belong
	// to the ended episode; the next one starts fresh from the base doorstep.
	g_BaseExpChainLastPick[(int)ID] = 0;
	g_BaseExpChainLastCount[(int)ID] = 0;
	g_BaseExpChainNoProgressMs[(int)ID] = 0;
	g_BaseExpNonStarvedStreak[(int)ID] = 0;
}


/***********************************************************************************************
 * HouseClass::Has_Placement_In_Zone -- Can this structure be placed in the current base zones? *
 *                                                                                             *
 *    Mirrors Find_Cell_In_Zone's per-cell predicate (radar + base zone + the type's own       *
 *    Legal_Placement + friendly proximity), so false means the game's own placement logic     *
 *    has no legal cell for this structure anywhere in the base zones -> space-starved.        *
 *=============================================================================================*/
bool HouseClass::Has_Placement_In_Zone(StructType type) const
{
	if ((unsigned)type >= STRUCT_COUNT) return(false);
	BuildingTypeClass const * btype = &BuildingTypeClass::As_Reference(type);
	short const * list = btype->Occupy_List(true);
	HousesType house = Class->House;

	for (CELL cell = 0; cell < MAP_CELL_TOTAL; cell++) {
		if (!Map.In_Radar(cell)) continue;
		if (Which_Zone(cell) == ZONE_NONE) continue;
		if (!btype->Legal_Placement(cell)) continue;
		if (list != NULL && !Map.Passes_Proximity_Check(btype, house, list, cell)) continue;
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * HouseClass::AI_BaseExpansion_Probe -- Which structure is the base currently trying to fit?  *
 *                                                                                             *
 *    The rigid build-order phase structure while the order is incomplete (dock phase skipped - *
 *    that is naval expansion's problem), otherwise the next economy building the house wants. *
 *=============================================================================================*/
StructType HouseClass::AI_BaseExpansion_Probe(void) const
{
	int phase = AI_Build_Order_Phase();
	if (phase < AI_BUILD_ORDER_DONE) {
		switch (phase) {
			case 1:
				return(STRUCT_POWER);
			case 2:
				return(STRUCT_BARRACKS);
			case 3:
			case 6:
			case 7:
			case 9:
				return(STRUCT_REFINERY);
			case 4:
			case 10:
				return(STRUCT_WEAP);
			case 8:
				return(STRUCT_REPAIR);
			case 5:
				// A dock needs water, not open land: naval expansion handles it.
				return(STRUCT_NONE);
			default:
				break;
		}
	}
	if (AIRefineryLimit > 0 && (int)BQuantity[STRUCT_REFINERY] < AIRefineryLimit) return(STRUCT_REFINERY);
	if (AIWarFactoryLimit > 0 && (int)BQuantity[STRUCT_WEAP] < AIWarFactoryLimit) return(STRUCT_WEAP);
	return(STRUCT_STORAGE);
}


/***********************************************************************************************
 * HouseClass::Find_Base_Expansion_Coord -- Nearest open buildable area outside the crowd.     *
 *                                                                                             *
 *    Full-map scan for the nearest cell outside the core base radius (dist > Radius) that is   *
 *    a legal ore-silo cell and sits in an open pocket (>= 8 of its 5x5 neighbourhood cells     *
 *    are clear to build). If no roomy pocket exists yet (ore still being cleared), falls back  *
 *    to the nearest legal silo cell outside the core so the chain can start walking.           *
 *=============================================================================================*/
COORDINATE HouseClass::Find_Base_Expansion_Coord(void) const
{
	if (Center == 0) return(0);
	BuildingTypeClass const * silo = &BuildingTypeClass::As_Reference(STRUCT_STORAGE);
	COORDINATE best = 0;
	int bestval = -1;

	for (int y = Map.MapCellY; y < Map.MapCellY + Map.MapCellHeight; y++) {
		for (int x = Map.MapCellX; x < Map.MapCellX + Map.MapCellWidth; x++) {
			CELL cell = XY_Cell(x, y);
			if (!Map.In_Radar(cell)) continue;
			int dist = Distance(Cell_Coord(cell), Center);
			if (dist <= Radius) continue;		// outside the crowded core base
			if (!silo->Legal_Placement(cell)) continue;
			int open = 0;
			for (int dy = -2; dy <= 2; dy++) {
				int ny = y + dy;
				if (ny < Map.MapCellY || ny >= Map.MapCellY + Map.MapCellHeight) continue;
				for (int dx = -2; dx <= 2; dx++) {
					int nx = x + dx;
					if (nx < Map.MapCellX || nx >= Map.MapCellX + Map.MapCellWidth) continue;
					CELL nc = XY_Cell(nx, ny);
					if (!Map.In_Radar(nc)) continue;
					if (Map[nc].Is_Clear_To_Build(SPEED_NONE)) open++;
				}
			}
			if (open < 8) continue;				// need an open pocket, not one cleared cell
			if (best == 0 || dist < bestval) {
				best = Cell_Coord(cell);
				bestval = dist;
			}
		}
	}

	if (best == 0) {
		for (int y = Map.MapCellY; y < Map.MapCellY + Map.MapCellHeight; y++) {
			for (int x = Map.MapCellX; x < Map.MapCellX + Map.MapCellWidth; x++) {
				CELL cell = XY_Cell(x, y);
				if (!Map.In_Radar(cell)) continue;
				int dist = Distance(Cell_Coord(cell), Center);
				if (dist <= Radius) continue;
				if (!silo->Legal_Placement(cell)) continue;
				if (best == 0 || dist < bestval) {
					best = Cell_Coord(cell);
					bestval = dist;
				}
			}
		}
	}
	return(best);
}


/***********************************************************************************************
 * HouseClass::Find_Base_Chain_Cell -- Next chain-building cell walking toward the open goal.  *
 *                                                                                             *
 *    Mirror of Find_Naval_Chain_Cell: picks the in-zone legal cell of the given type closest   *
 *    to the base-expansion goal, so a chain of ore silos steps through narrow gaps / cleared   *
 *    ore strips toward the open area (each silo shifts Center/Radius via Recalc_Center).       *
 *=============================================================================================*/
CELL HouseClass::Find_Base_Chain_Cell(StructType type) const
{
	AIBaseExpansionState const & bst = BaseExpState((int)ID);
	if (bst.Failed || bst.GiveUp || bst.Goal == 0) return(0);

	BuildingTypeClass const * btype = &BuildingTypeClass::As_Reference(type);
	short const * list = btype->Occupy_List(true);
	HousesType house = Class->House;
	COORDINATE goal = bst.Goal;
	// AIBOOST 01.02 (user fix 3): keep the few best candidates and return the
	// first one that does NOT seal the ground route to the goal - the silo chain
	// must walk the narrow pass outward as a path ("их смысл ставить чтобы узкой
	// проход дорожкой пройти"), never pack it ("бот застроил проход"). If no
	// outward step keeps a bypass open, the chain waits (0) instead of spending
	// silos on a sealing / dead-end step.
	enum { MAXCAND = 5 };
	CELL candcell[MAXCAND];
	int canddist[MAXCAND];
	int candcount = 0;

	for (CELL cell = 0; cell < MAP_CELL_TOTAL; cell++) {
		if (!Map.In_Radar(cell)) continue;
		if (Which_Zone(cell) == ZONE_NONE) continue;
		// AIBOOST 01.01 (user fix 2): outward frontier only (dist > Radius) -
		// never the base's own interior gaps (the 01.01 23:55 base-filling bug).
		if (Distance(Cell_Coord(cell), Center) <= Radius) continue;
		if (!btype->Legal_Placement(cell)) continue;
		if (list != NULL && !Map.Passes_Proximity_Check(btype, house, list, cell)) continue;
		int dist = Distance(Cell_Coord(cell), goal);
		// Insert into the best-MAXCAND array (sorted by distance to goal).
		if (candcount == MAXCAND && dist >= canddist[MAXCAND - 1]) continue;
		int pos = candcount < MAXCAND ? candcount : MAXCAND - 1;
		while (pos > 0 && canddist[pos - 1] > dist) {
			canddist[pos] = canddist[pos - 1];
			candcell[pos] = candcell[pos - 1];
			pos--;
		}
		canddist[pos] = dist;
		candcell[pos] = cell;
		if (candcount < MAXCAND) candcount++;
	}

	// AIBOOST 02.02 (user fix 4): walkway discipline. The chain is a PATH through the
	// narrow pass ("их смысл ставить чтобы узкой проход дорожкой пройти"), not a dump:
	// every silo after the first must step off the previously picked cell (within
	// 3 cells - a 2x2 silo anchor touches at distance 2, 3 leaves a walkable step) and
	// get strictly closer to the goal. That turns the 02.01 13:49-13:52 9-12-silo
	// clusters (which packed the pass and trapped the tanks/harvesters) into an
	// outward snake. If no best-5 candidate satisfies the step, the chain waits (0)
	// and the no-progress watchdog in AI_Base_Expansion fails over to the MCV.
	CELL const lastpick = g_BaseExpChainLastPick[(int)ID];
	int lastdist = -1;
	if (lastpick != 0) {
		lastdist = Distance(Cell_Coord(lastpick), goal);
		int ldx = Cell_X(lastpick);
		int ldy = Cell_Y(lastpick);
		for (int i = 0; i < candcount; i++) {
			int dx = Cell_X(candcell[i]) - ldx;
			int dy = Cell_Y(candcell[i]) - ldy;
			if (dx < 0) dx = -dx;
			if (dy < 0) dy = -dy;
			if (dx > 3 || dy > 3) continue;		// must step off the last silo
			if (canddist[i] >= lastdist) continue;	// must get strictly closer
			if (Base_Expansion_Route_Kept(candcell[i]) && Base_Exit_Kept(candcell[i])) {
				g_BaseExpChainLastPick[(int)ID] = candcell[i];
				return(candcell[i]);
			}
		}
		return(0);
	}

	for (int i = 0; i < candcount; i++) {
		if (Base_Expansion_Route_Kept(candcell[i]) && Base_Exit_Kept(candcell[i])) {
			g_BaseExpChainLastPick[(int)ID] = candcell[i];
			return(candcell[i]);
		}
	}
	return(0);
}


/***********************************************************************************************
 * HouseClass::Count_Clear_Cells_In_Zone -- Buildable land the base zones currently offer.       *
 *                                                                                             *
 *    Counts radar cells inside the base zones that are clear to build (no object / ore overlay). *
 *    Harvesters mining ore deplete the overlay and raise this count, so a growing count is the  *
 *    signal "trucks are clearing space" - the base-expansion chain waits on it (plateau) before *
 *    it starts, letting the normal build path place buildings on the freshly cleared land.      *
 *=============================================================================================*/
int HouseClass::Count_Clear_Cells_In_Zone(void) const
{
	int count = 0;
	for (CELL cell = 0; cell < MAP_CELL_TOTAL; cell++) {
		if (!Map.In_Radar(cell)) continue;
		if (Which_Zone(cell) == ZONE_NONE) continue;
		if (Map[cell].Is_Clear_To_Build(SPEED_NONE)) count++;
	}
	return(count);
}


/***********************************************************************************************
 * AIBOOST 01.02 (user fix 3) -- base-expansion route flood-fill scratch.                       *
 *                                                                                             *
 *    "бот застроил проход и застрял ... их смысл ставить чтобы узкой проход дорожкой пройти":   *
 *    a silo chain must WALK a narrow pass outward as a path, and neither chain silos nor       *
 *    ordinary buildings may seal the last ground route between the base and the open area.     *
 *    These statics back Base_Expansion_Route_Kept's flood fill (single-threaded game loop, so  *
 *    one shared scratch is safe; the map is 128x128 max).                                      *
 *=============================================================================================*/
static bool g_BaseExpRouteSeen[MAP_CELL_TOTAL];	// flood-fill visited set
static int  g_BaseExpRouteQueue[MAP_CELL_TOTAL];	// flood-fill BFS queue
static bool g_BaseExpBaseTouch[MAP_CELL_TOTAL];	// cells touching our base (flood success)


/***********************************************************************************************
 * Base_Expansion_Flood_TouchesBase -- Flood from the goal over ground-passable cells.           *
 *                                                                                             *
 *    Passability = Is_Clear_To_Move(SPEED_TRACK, true, false): infantry ignored, vehicles and   *
 *    buildings block, terrain cost for tracks (walls block). With `blocked`, the candidate's    *
 *    3x3 window is treated as occupied (conservative for any footprint <= 3x3 whatever the     *
 *    anchor convention). Success = the flood reaches a g_BaseExpBaseTouch cell (the goal side   *
 *    still connects to the base doorstep). Caller fills g_BaseExpBaseTouch first.               *
 *=============================================================================================*/
static bool Base_Expansion_Flood_TouchesBase(CELL goalcell, CELL blockcell, bool blocked)
{
	int const xlo = Map.MapCellX;
	int const ylo = Map.MapCellY;
	int const xhi = Map.MapCellX + Map.MapCellWidth;
	int const yhi = Map.MapCellY + Map.MapCellHeight;

	memset(g_BaseExpRouteSeen, 0, sizeof(g_BaseExpRouteSeen));
	if (blocked) {
		int bx = Cell_X(blockcell);
		int by = Cell_Y(blockcell);
		for (int dy = -1; dy <= 1; dy++) {
			int ny = by + dy;
			if (ny < ylo || ny >= yhi) continue;
			for (int dx = -1; dx <= 1; dx++) {
				int nx = bx + dx;
				if (nx < xlo || nx >= xhi) continue;
				g_BaseExpRouteSeen[XY_Cell(nx, ny)] = true;
			}
		}
	}
	int head = 0;
	int tail = 0;
	g_BaseExpRouteSeen[goalcell] = true;
	g_BaseExpRouteQueue[tail++] = goalcell;	// seed even if occupied: expand from it
	bool touches = g_BaseExpBaseTouch[goalcell];
	while (head < tail) {
		CELL c = g_BaseExpRouteQueue[head++];
		int x = Cell_X(c);
		int y = Cell_Y(c);
		for (int dy = -1; dy <= 1; dy++) {
			int ny = y + dy;
			if (ny < ylo || ny >= yhi) continue;
			for (int dx = -1; dx <= 1; dx++) {
				if (dx == 0 && dy == 0) continue;
				int nx = x + dx;
				if (nx < xlo || nx >= xhi) continue;
				CELL nc = XY_Cell(nx, ny);
				if (g_BaseExpRouteSeen[nc]) continue;
				if (!Map[nc].Is_Clear_To_Move(SPEED_TRACK, true, false)) continue;
				g_BaseExpRouteSeen[nc] = true;
				if (g_BaseExpBaseTouch[nc]) touches = true;
				if (tail < MAP_CELL_TOTAL) g_BaseExpRouteQueue[tail++] = nc;
			}
		}
	}
	return(touches);
}


/***********************************************************************************************
 * HouseClass::Base_Expansion_Route_Kept -- Would a building at `cell` seal the pass?           *
 *                                                                                             *
 *    Flood-fills from the base-expansion goal over ground-passable cells with the candidate's   *
 *    footprint blocked; success = the flood still touches our base doorstep (a cell adjacent    *
 *    to one of our buildings). Failure WITH the candidate but success WITHOUT it means the      *
 *    candidate is the last connector: placing it seals the pass ("бот зданиями проход            *
 *    застроил") - the building must NOT go there. If the goal was already cut off even without  *
 *    the candidate, the check is vacuous (allow): the placement is not making connectivity      *
 *    worse (e.g. the goal sits across impassable rock; the MCV fallback owns that case).        *
 *=============================================================================================*/
bool HouseClass::Base_Expansion_Route_Kept(CELL cell) const
{
	AIBaseExpansionState const & bst = BaseExpState((int)ID);
	if (bst.Goal == 0) {
		return(true);
	}

	int const xlo = Map.MapCellX;
	int const ylo = Map.MapCellY;
	int const xhi = Map.MapCellX + Map.MapCellWidth;
	int const yhi = Map.MapCellY + Map.MapCellHeight;

	// Mark the base doorstep: every cell adjacent (8-way) to one of our buildings.
	memset(g_BaseExpBaseTouch, 0, sizeof(g_BaseExpBaseTouch));
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass const * b = Buildings.Ptr(index);
		if (b == NULL || b->IsInLimbo || (HouseClass *)b->House != this || b->Strength <= 0) {
			continue;
		}
		CELL bcell = Coord_Cell(b->Center_Coord());
		int bx = Cell_X(bcell);
		int by = Cell_Y(bcell);
		for (int dy = -1; dy <= 1; dy++) {
			int ny = by + dy;
			if (ny < ylo || ny >= yhi) continue;
			for (int dx = -1; dx <= 1; dx++) {
				int nx = bx + dx;
				if (nx < xlo || nx >= xhi) continue;
				g_BaseExpBaseTouch[XY_Cell(nx, ny)] = true;
			}
		}
	}

	CELL goalcell = Coord_Cell(bst.Goal);
	if (Base_Expansion_Flood_TouchesBase(goalcell, cell, true)) {
		return(true);	// candidate does not cut the goal side off from the base
	}
	// Baseline: was the goal already disconnected without the candidate?
	return(!Base_Expansion_Flood_TouchesBase(goalcell, 0, false));
}


/***********************************************************************************************
 * HouseClass::Base_Exit_Kept -- Would a building at `cell` plug the base's last exit?         *
 *                                                                                             *
 *    AIBOOST 02.02 (user fix 5): "опять застроил выход на двух базах". The relief route-keeps *
 *    check only protects the GOAL connectivity, and buildings placed before any episode are   *
 *    ungated: once the base's only ground exit to open land is plugged, the goal baseline      *
 *    flood goes vacuous ("goal already cut off") and every later placement is allowed - the   *
 *    base packs its own doorway and the tanks/harvesters stay trapped inside.                  *
 *    BFS from every doorstep cell of our live buildings over ground-passable cells with the   *
 *    candidate's 3x3 blocked; success = the flood reaches open land (a ZONE_NONE cell, i.e.   *
 *    ground outside any base zone). Baseline comparison: if the base had no open exit even    *
 *    without the candidate (rock-sealed pocket), the check is vacuous (allow).                 *
 *=============================================================================================*/
bool HouseClass::Base_Exit_Kept(CELL cell) const
{
	int const xlo = Map.MapCellX;
	int const ylo = Map.MapCellY;
	int const xhi = Map.MapCellX + Map.MapCellWidth;
	int const yhi = Map.MapCellY + Map.MapCellHeight;

	// Mark the doorstep: every cell adjacent (8-way) to one of our live buildings.
	memset(g_BaseExpBaseTouch, 0, sizeof(g_BaseExpBaseTouch));
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass const * b = Buildings.Ptr(index);
		if (b == NULL || b->IsInLimbo || (HouseClass *)b->House != this || b->Strength <= 0) {
			continue;
		}
		CELL bcell = Coord_Cell(b->Center_Coord());
		int bx = Cell_X(bcell);
		int by = Cell_Y(bcell);
		for (int dy = -1; dy <= 1; dy++) {
			int ny = by + dy;
			if (ny < ylo || ny >= yhi) continue;
			for (int dx = -1; dx <= 1; dx++) {
				int nx = bx + dx;
				if (nx < xlo || nx >= xhi) continue;
				g_BaseExpBaseTouch[XY_Cell(nx, ny)] = true;
			}
		}
	}

	// Two BFS runs through the shared scratch: unblocked (baseline) first, then
	// with the candidate's 3x3 blocked. Success = the flood reaches open land.
	bool reach = false;
	for (int pass = 0; pass < 2; pass++) {
		bool const blocked = (pass == 1);
		memset(g_BaseExpRouteSeen, 0, sizeof(g_BaseExpRouteSeen));
		if (blocked) {
			int bx = Cell_X(cell);
			int by = Cell_Y(cell);
			for (int dy = -1; dy <= 1; dy++) {
				int ny = by + dy;
				if (ny < ylo || ny >= yhi) continue;
				for (int dx = -1; dx <= 1; dx++) {
					int nx = bx + dx;
					if (nx < xlo || nx >= xhi) continue;
					g_BaseExpRouteSeen[XY_Cell(nx, ny)] = true;
				}
			}
		}
		int head = 0;
		int tail = 0;
		for (int c = 0; c < MAP_CELL_TOTAL; c++) {
			if (!g_BaseExpBaseTouch[c] || g_BaseExpRouteSeen[c]) continue;
			g_BaseExpRouteSeen[c] = true;
			if (tail < MAP_CELL_TOTAL) g_BaseExpRouteQueue[tail++] = c;
		}
		reach = false;
		while (head < tail) {
			CELL cur = g_BaseExpRouteQueue[head++];
			int x = Cell_X(cur);
			int y = Cell_Y(cur);
			for (int dy = -1; dy <= 1; dy++) {
				int ny = y + dy;
				if (ny < ylo || ny >= yhi) continue;
				for (int dx = -1; dx <= 1; dx++) {
					if (dx == 0 && dy == 0) continue;
					int nx = x + dx;
					if (nx < xlo || nx >= xhi) continue;
					CELL nc = XY_Cell(nx, ny);
					if (g_BaseExpRouteSeen[nc]) continue;
					if (!Map[nc].Is_Clear_To_Move(SPEED_TRACK, true, false)) continue;
					if (Which_Zone(nc) == ZONE_NONE) { reach = true; g_BaseExpRouteSeen[nc] = true; break; }
					g_BaseExpRouteSeen[nc] = true;
					if (tail < MAP_CELL_TOTAL) g_BaseExpRouteQueue[tail++] = nc;
				}
				if (reach) break;
			}
			if (reach) break;
		}
		if (pass == 0) {
			if (!reach) {
				return(true);	// baseline: base already has no open exit -> vacuous, allow
			}
		} else if (!reach) {
			// The candidate is the last connector to open land -> refuse.
			static unsigned long last_exit_log[HOUSE_COUNT] = { 0 };
			unsigned long const now_tick = GetTickCount();
			if (AILog.IsEnabled() && (last_exit_log[(int)ID] == 0 || (long)(now_tick - last_exit_log[(int)ID]) >= 5000)) {
				last_exit_log[(int)ID] = now_tick;
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
					"house %d: refused placement cell %d - would plug the base's last ground exit (open land unreachable)",
					(int)ID, (int)cell);
			}
			return(false);
		}
	}
	return(true);
}


/***********************************************************************************************
 * HouseClass::Find_Base_MCV_Cell -- CONST-deploy cell near the base-expansion goal.           *
 *                                                                                             *
 *    Mirror of Find_Naval_MCV_Cell: the goal is the open area, scan a window around it and     *
 *    pick the cell whose NW neighbour (where Try_To_Deploy places the CONST) is a legal CONST  *
 *    placement, closest to the goal.                                                          *
 *=============================================================================================*/
CELL HouseClass::Find_Base_MCV_Cell(void) const
{
	AIBaseExpansionState const & bst = BaseExpState((int)ID);
	if (bst.Goal == 0) return(0);

	BuildingTypeClass const * constype = &BuildingTypeClass::As_Reference(STRUCT_CONST);
	COORDINATE goal = bst.Goal;
	CELL goalcell = Coord_Cell(goal);
	int gx = Cell_X(goalcell);
	int gy = Cell_Y(goalcell);
	enum { RADIUS = 20 };
	// AIBOOST 01.02 (user fix 3): "развернулся mcv бот зданиями проход застроил" -
	// prefer a CONST deploy spot that does NOT seal the ground route between the
	// old base and the goal. Keep the few closest candidates and return the first
	// whose CONST footprint keeps the route open. If none does, deploy at the
	// closest anyway (a deployed base beats an MCV that wanders until the mode
	// times out; later buildings are still route-checked while the episode lives).
	enum { MAXCAND = 6 };
	CELL candcell[MAXCAND];
	CELL candblock[MAXCAND];
	int canddist[MAXCAND];
	int candcount = 0;

	int x1 = gx - RADIUS;
	int x2 = gx + RADIUS;
	int y1 = gy - RADIUS;
	int y2 = gy + RADIUS;
	if (x1 < Map.MapCellX) x1 = Map.MapCellX;
	if (y1 < Map.MapCellY) y1 = Map.MapCellY;
	if (x2 >= Map.MapCellX + Map.MapCellWidth) x2 = Map.MapCellX + Map.MapCellWidth - 1;
	if (y2 >= Map.MapCellY + Map.MapCellHeight) y2 = Map.MapCellY + Map.MapCellHeight - 1;

	for (int y = y1; y <= y2; y++) {
		for (int x = x1; x <= x2; x++) {
			CELL cell = XY_Cell(x, y);
			CELL checkcell = Adjacent_Cell(cell, FACING_NW);
			if (!constype->Legal_Placement(checkcell)) continue;
			int dist = Distance(Cell_Coord(cell), goal);
			// Insert into the best-MAXCAND array (sorted by distance to goal).
			if (candcount == MAXCAND && dist >= canddist[MAXCAND - 1]) continue;
			int pos = candcount < MAXCAND ? candcount : MAXCAND - 1;
			while (pos > 0 && canddist[pos - 1] > dist) {
				canddist[pos] = canddist[pos - 1];
				candcell[pos] = candcell[pos - 1];
				candblock[pos] = candblock[pos - 1];
				pos--;
			}
			canddist[pos] = dist;
			candcell[pos] = cell;
			candblock[pos] = checkcell;
			if (candcount < MAXCAND) candcount++;
		}
	}

	for (int i = 0; i < candcount; i++) {
		if (Base_Expansion_Route_Kept(candblock[i]) && Base_Exit_Kept(candblock[i])) {
			return(candcell[i]);
		}
	}
	return(candcount > 0 ? candcell[0] : 0);
}


/***********************************************************************************************
 * HouseClass::AI_BaseExpansion_MCVTarget -- MCV routing target for base expansion.           *
 *                                                                                             *
 *    Used by UnitClass::Goto_Clear_Spot (mirror of the naval MCV deploy-mode hook).           *
 *=============================================================================================*/
bool HouseClass::AI_BaseExpansion_MCVTarget(CELL & target) const
{
	AIBaseExpansionState const & bst = BaseExpState((int)ID);
	if (bst.MCVDeployMode && !bst.GiveUp && bst.TargetCell != 0) {
		target = bst.TargetCell;
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * HouseClass::AI_Base_Expansion -- State machine: relief for a space-starved base.           *
 *                                                                                             *
 *    Mirror of AI_Naval_Expansion, driven by "the ordered building has no legal placement     *
 *    cell in the base zones" instead of an LLM dock demand:                                   *
 *                                                                                             *
 *    1. Room exists again                     -> stop the chain / reset (expansion complete).  *
 *    2. Chain mode: queue ore silos toward the nearest open buildable area (AI_Building queues *
 *       them at HIGH, Find_Build_Location walks them through narrow gaps via Find_Base_Chain_  *
 *       Cell, each silo extends Center/Radius). Up to 12 silos / 360 s.                       *
 *    3. Chain exhausted / timed out           -> MCV mode: route a free MCV to the goal and    *
 *       deploy there; with none free, queue building one (needs war factory + repair bay) and  *
 *       route it once it exists. Give up only when even that is impossible.                    *
 *=============================================================================================*/
void HouseClass::AI_Base_Expansion(void)
{
	if (IsHuman || !IsBaseBuilding) return;
	AIBaseExpansionState & bst = BaseExpState((int)ID);
	if (bst.GiveUp) return;

	// The naval dock chain has priority: both use the silo vehicle and the dock
	// demand is explicit.
	if (AINavalChainActive && AINavalChainGoal != 0) return;

	unsigned long now = GetTickCount();

	// Throttled heavy scans (1.5 s); reuse cached results in between.
	if (bst.SpotCheckTick == 0 || (long)(now - bst.SpotCheckTick) >= 1500) {
		bst.SpotCheckTick = now;
		StructType probe = AI_BaseExpansion_Probe();
		bool starved = false;
		if (probe != STRUCT_NONE) {
			starved = !Has_Placement_In_Zone(probe);
		}
		// A recent placement failure forces starvation for a short window even if
		// a legal cell exists on paper (flush / proximity edge cases).
		if (!starved && (long)(bst.ForceStarvedUntilMs - now) > 0) {
			starved = true;
		}
		bst.Starved = starved;
		if (starved) {
			g_BaseExpNonStarvedStreak[(int)ID] = 0;
			if (bst.StarvedScans < 1000) bst.StarvedScans++;
			// AIBOOST 01.02 (user fix 3): bound the harvester-clear wait - the
			// 02.01 10:44-10:51 houses 14/15 sat 7+ min in "harvesters still
			// clearing land" because the cleared count kept creeping up (trucks
			// mining + buildings consuming make it oscillate), so the 45 s
			// plateau alone never came. StarvedSinceMs caps the wait at 90 s.
			if (bst.StarvedSinceMs == 0) bst.StarvedSinceMs = now;
		} else {
			// AIBOOST 02.02 (user fix 4): debounce. A SINGLE transient non-starved
			// scan must not wipe the 90 s clock nor trigger the room-available reset
			// (house 16, 02.01 13:52-13:53: starved/cleared oscillation reset both
			// every scan, the chain never launched and the house sat idle to the end).
			// Only a sustained non-starved stretch (3 scans ~4.5 s) clears them.
			if (g_BaseExpNonStarvedStreak[(int)ID] < 1000) g_BaseExpNonStarvedStreak[(int)ID]++;
			if (g_BaseExpNonStarvedStreak[(int)ID] >= 3) {
				bst.StarvedScans = 0;
				bst.StarvedSinceMs = 0;
			}
		}
		// AIBOOST 01.01 (user fix 2): track how much buildable land the zones offer.
		// Harvesters mining ore deplete the overlay and RAISE this count, so a growing
		// count is the signal "trucks are clearing space". While it grows we defer the
		// silo chain and let the normal build path place the ordered building on the
		// freshly cleared land (the user's "как там появится место двигать туда новые
		// постройки"). Only a plateau (trucks did what they can) launches the chain.
		int cleared = Count_Clear_Cells_In_Zone();
		if (!bst.ClearedInit) {
			bst.ClearedInit = true;
			bst.ClearedCells = cleared;
			bst.ClearedGrowthMs = now;
		} else if (cleared > bst.ClearedCells) {
			bst.ClearedGrowthMs = now;		// harvester made progress -> keep waiting
		}
		bst.ClearedCells = cleared;
		if (bst.Goal == 0 && (starved || bst.Active || bst.Failed || bst.MCVDeployMode)) {
			bst.Goal = Find_Base_Expansion_Coord();
			if (AILog.IsEnabled() && bst.Goal != 0) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
					"house %d: base expansion goal set (coord=%d, dist=%d, probe=%d)",
					(int)ID, (int)bst.Goal, (int)Distance(bst.Goal, Center), (int)probe);
			}
		}
		// Cache outward-chain-cell availability (Find_Base_Chain_Cell now requires
		// dist > Radius). AI_Building only queues the chain silo while this is true,
		// so a silo is never placed into an inside-the-base gap when no outward step
		// exists yet (the 01.01 23:55 base-filling bug).
		bst.ChainCellReady = (Find_Base_Chain_Cell(STRUCT_STORAGE) != 0);
		// Diagnostic (15 s throttle): starving while the relief is still pending.
		if (starved && !bst.Active && !bst.Failed && !bst.MCVDeployMode && !bst.BuildMCV && !bst.MCVPending) {
			bool plateaued = (long)(now - bst.ClearedGrowthMs) >= 45000;
			if ((!plateaued || !bst.ChainCellReady) && (bst.LogTick == 0 || (long)(now - bst.LogTick) >= 15000)) {
				bst.LogTick = now;
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
					"house %d: base expansion starved (probe=%d) - %s (cleared=%d)",
					(int)ID, (int)probe,
					!plateaued ? "harvesters still clearing land" : "no outward chain cell yet",
					bst.ClearedCells);
			}
		}
		if (bst.Goal != 0 && (bst.Failed || bst.MCVDeployMode)) {
			// AIBOOST 01.02 (user fix 3): commit to the first found deploy cell.
			// Re-scanning every 1.5 s made the target flip (3297 <-> 0) whenever
			// the MCV or a unit stood on a candidate, and the MCV shuttled between
			// the old base and the goal without ever deploying (the 02.01
			// 10:44-10:49 loop). Keep the target until the mode ends; if none is
			// found yet, retry on the next scan.
			if (bst.TargetCell == 0) {
				bst.TargetCell = Find_Base_MCV_Cell();
				if (AILog.IsEnabled() && bst.TargetCell != 0) {
					AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
						"house %d: base expansion MCV deploy target cell=%d (goal=%d, routed)",
						(int)ID, (int)bst.TargetCell, (int)bst.Goal);
				}
			}
		}
	}

	// Room exists again: expansion complete.
	if (!bst.Starved && bst.StarvedScans == 0) {
		if (bst.Active || bst.Failed || bst.MCVDeployMode || bst.BuildMCV || bst.MCVPending || bst.ChainCount > 0) {
			Base_Expansion_Reset("room available");
		}
		return;
	}

	// Debounce: a transient "no cell" must not launch a chain.
	if (!bst.Active && !bst.Failed && !bst.MCVDeployMode && !bst.BuildMCV && !bst.MCVPending && bst.StarvedScans < 2) {
		return;
	}
	if (bst.Goal == 0) {
		return;
	}

	// --- Chain mode: walk ore silos toward the open-area goal. ---------------------
	if (!bst.Failed) {
		if (!bst.Active) {
			// AIBOOST 01.01 (user fix 2): let the harvesters clear ore FIRST. Launch
			// the silo path only once (a) the buildable-land count has stopped growing
			// for 45 s (trucks did what they can - if the ordered building would fit on
			// the cleared land, Has_Placement_In_Zone is true and we never get here)
			// AND (b) an OUTWARD chain cell actually exists (dist > Radius, legal,
			// proximate), so the first silo steps the frontier instead of filling the
			// base. Otherwise wait - the normal build path keeps using new cleared land.
			// AIBOOST 01.02 (user fix 3): the wait is BOUNDED - 90 s since the
			// first starved scan even if the cleared count keeps creeping (see
			// StarvedSinceMs above); the 45 s plateau alone never came for the
			// 02.01 10:44-10:51 houses 14/15 and they sat idle 7+ min.
			bool plateaued = (long)(now - bst.ClearedGrowthMs) >= 45000
				|| (bst.StarvedSinceMs != 0 && (long)(now - bst.StarvedSinceMs) >= 90000);
			if (!plateaued || !bst.ChainCellReady) {
				return;
			}
			bst.Active = true;
			bst.ChainAttempts++;
			bst.ChainStartSilos = BQuantity[STRUCT_STORAGE];
			bst.Anchor = Center;
			bst.ModeStartMs = now;
			bst.ChainMaxPlants = 12;
			bst.ChainStartDist = Distance(Center, bst.Goal);
			// AIBOOST 02.02 (user fix 4): fresh snake + no-progress clock per attempt.
			g_BaseExpChainLastPick[(int)ID] = 0;
			g_BaseExpChainLastCount[(int)ID] = 0;
			g_BaseExpChainNoProgressMs[(int)ID] = now;
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
					"house %d: base expansion chain started (attempt %d, up to %d ore silos toward open area, goal=%d)",
					(int)ID, bst.ChainAttempts, bst.ChainMaxPlants, (int)bst.Goal);
			}
		}
		int curSilos = BQuantity[STRUCT_STORAGE];
		bst.ChainCount = curSilos - bst.ChainStartSilos;
		if (bst.ChainCount < 0) bst.ChainCount = 0;
		// AIBOOST 02.02 (user fix 4): no-progress clock - house 16 (02.01 13:50:36-
		// 13:51:42) ran a chain that placed NOTHING for 66 s (every outward candidate
		// was the last connector) and then only escaped via a lucky reset. 45 s
		// without a single silo landed = fail over to the MCV fallback instead.
		if (bst.ChainCount != g_BaseExpChainLastCount[(int)ID]) {
			g_BaseExpChainLastCount[(int)ID] = bst.ChainCount;
			g_BaseExpChainNoProgressMs[(int)ID] = now;
		}
		bool noprog = (long)(now - g_BaseExpChainNoProgressMs[(int)ID]) >= 45000;
		if (bst.LogTick == 0 || (long)(now - bst.LogTick) >= 15000) {
			bst.LogTick = now;
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
					"house %d: base expansion chain progress: silos=%d/%d center->goal dist=%d center=%d radius=%d",
					(int)ID, bst.ChainCount, bst.ChainMaxPlants,
					(int)Distance(Center, bst.Goal), (int)Center, (int)Radius);
			}
		}
		// AIBOOST 01.02 (user fix 3): dead-end walk detection - if 6+ silos landed
		// and the goal is still ~as far away, the chain is not opening a route
		// (blocked pass / wrong direction); fail over to the MCV fallback instead
		// of spending the whole 12-silo budget sealing ground.
		bool stalled = bst.ChainCount >= 6
			&& (long)Distance(Center, bst.Goal) * 10 >= (long)bst.ChainStartDist * 9;
		if (stalled || noprog || bst.ChainCount >= bst.ChainMaxPlants || (long)(now - bst.ModeStartMs) > 360000) {
			bst.Failed = true;
			bst.Active = false;
			bst.ModeStartMs = now;
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "house %d: base expansion chain %s -> MCV fallback",
					(int)ID,
					noprog ? "no silo placed for 45 s"
					: stalled ? "stalled (no progress toward goal)"
					: bst.ChainCount >= bst.ChainMaxPlants ? "exhausted" : "timed out");
			}
			// fall through to MCV mode
		} else {
			return;	// chain still has budget; AI_Building queues the chain silo
		}
	}

	// --- MCV mode: route a free MCV to the goal and deploy there. -----------------
	if (UQuantity[UNIT_MCV] == 0) {
		bool MCVProducible = (IsBaseBuilding && !IsTiberiumShort && BQuantity[STRUCT_WEAP] > 0
			&& BQuantity[STRUCT_REPAIR] > 0
			&& (UnitTypeClass::As_Reference(UNIT_MCV).Level <= (unsigned)Control.TechLevel));
		if (MCVProducible) {
			bst.MCVPending = false;
			if (!bst.BuildMCV) {
				bst.BuildMCV = true;
				if (AILog.IsEnabled()) {
					AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
						"house %d: base expansion chain failed and no free MCV - queuing MCV construction", (int)ID);
				}
			}
			if ((long)(now - bst.ModeStartMs) > 420000) {
				bst.GiveUp = true;
				bst.BuildMCV = false;
				if (AILog.IsEnabled()) {
					AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
						"house %d: waiting for base expansion MCV construction timed out - giving up", (int)ID);
				}
			}
			return;
		}
		// Prerequisites missing (no war factory / repair bay yet): wait pending.
		bst.BuildMCV = false;
		bst.MCVPending = true;
		if ((long)(now - bst.ModeStartMs) > 900000) {
			bst.GiveUp = true;
			bst.MCVPending = false;
			if (AILog.IsEnabled()) {
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
					"house %d: base expansion MCV prerequisites never appeared (no repair bay in 900s) - giving up", (int)ID);
			}
		}
		return;
	}
	if (bst.BuildMCV || bst.MCVPending) {
		bst.BuildMCV = false;
		bst.MCVPending = false;
		bst.ModeStartMs = now;
	}
	bst.MCVDeployMode = true;
	if ((long)(now - bst.ModeStartMs) > 300000) {
		bst.GiveUp = true;
		bst.MCVDeployMode = false;
		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, "house %d: base expansion MCV redeploy timed out, giving up", (int)ID);
		}
	}
}


/***********************************************************************************************
 * HouseClass::Get_Ally_Flags --  Get the bit flags denoting the allies this house has.		  *
 *                                                                                             *
 * INPUT:   none																										  *
 *                                                                                             *
 * OUTPUT:  Returns the bit field storing which houses this house is allied with.              *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/12/2019 JAS : Created.                                                                 *
 *=============================================================================================*/
unsigned HouseClass::Get_Ally_Flags()
{
	return Allies;
}



/***********************************************************************************************
 * HouseClass::Check_Pertinent_Structures -- See if any useful structures remain               *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   1/31/2020 3:34PM ST : Created.                                                            *
 *=============================================================================================*/
void HouseClass::Check_Pertinent_Structures(void)
{
	/*
	** New default win mode to avoid griefing. ST - 1/31/2020 3:33PM
	**
	** Game is over when no pertinent structures remain
	*/

	if (!Special.IsEarlyWin) {
		return;
	}
		  
	if (IsToDie || IsToWin || IsToLose) {
		return;
	}

	// MBL 07.15.2020 - Prevention of recent issue with constant "player defeated logic" and message to client spamming
	// Per https://jaas.ea.com/browse/TDRA-7433
	//
	if (IsDefeated) {
		return;
	}

	bool any_good_buildings = false;
	
	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass *b = Buildings.Ptr(index);

		if (b && b->IsActive && b->House == this) {
			if (!b->Class->IsWall && *b != STRUCT_APMINE && *b != STRUCT_AVMINE) {
				if (!Special.ModernBalance || (*b != STRUCT_SHIP_YARD && *b != STRUCT_FAKE_YARD && *b != STRUCT_SUB_PEN && *b != STRUCT_FAKE_PEN)) {
					if (!b->IsInLimbo && b->Strength > 0) {
						any_good_buildings = true;
						break;
					}
				}
			}
		}
	}
	
	if (!any_good_buildings) {
		for (int index = 0; index < Units.Count(); index++) {
			UnitClass * unit = Units.Ptr(index);

			if (unit && unit->IsActive && *unit == UNIT_MCV && unit->House == this) {
				if (!unit->IsInLimbo && unit->Strength > 0) {
					any_good_buildings = true;
					break;
				}
			}
		}
	}

	if (!any_good_buildings) {
		Flag_To_Die();
	}
}





/***********************************************************************************************
 * HouseClass::Init_Unit_Trackers -- Allocate the unit trackers for the house                  *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   4/23/2020 11:06PM ST : Created.                                                           *
 *=============================================================================================*/
void HouseClass::Init_Unit_Trackers(void)
{		
	if (Session.Type == GAME_INTERNET || Session.Type == GAME_GLYPHX_MULTIPLAYER) {
		AircraftTotals = new UnitTrackerClass( (int) AIRCRAFT_COUNT);
		InfantryTotals = new UnitTrackerClass( (int) INFANTRY_COUNT);
		UnitTotals = new UnitTrackerClass ( (int) UNIT_COUNT);
		BuildingTotals = new UnitTrackerClass ( (int) STRUCT_COUNT);
		VesselTotals = new UnitTrackerClass ( (int) VESSEL_COUNT);

		DestroyedAircraft = new UnitTrackerClass ( (int) AIRCRAFT_COUNT);
		DestroyedInfantry = new UnitTrackerClass( (int) INFANTRY_COUNT);
		DestroyedUnits = new UnitTrackerClass ( (int) UNIT_COUNT);
		DestroyedBuildings = new UnitTrackerClass ( (int) STRUCT_COUNT);
		DestroyedVessels = new UnitTrackerClass ( (int) VESSEL_COUNT);

		CapturedBuildings = new UnitTrackerClass ( (int) STRUCT_COUNT);
		TotalCrates = new UnitTrackerClass ( CRATE_COUNT );
	} else {
		
		AircraftTotals = NULL;
		InfantryTotals = NULL;
		UnitTotals = NULL;
		BuildingTotals = NULL;
		VesselTotals = NULL;

		DestroyedAircraft = NULL;
		DestroyedInfantry = NULL;
		DestroyedUnits = NULL;
		DestroyedBuildings = NULL;
		DestroyedVessels = NULL;

		CapturedBuildings = NULL;
		TotalCrates = NULL;
	}	
}



/***********************************************************************************************
 * HouseClass::Free_Unit_Trackers -- Free the unit trackers for the house                      *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   4/23/2020 11:06PM ST : Created.                                                           *
 *=============================================================================================*/
void HouseClass::Free_Unit_Trackers(void)
{		
	if (AircraftTotals) {
		delete AircraftTotals;
		AircraftTotals = NULL;
	}

	if (InfantryTotals) {
		delete InfantryTotals;
		InfantryTotals = NULL;
	}

	if (UnitTotals) {
		delete UnitTotals;
		UnitTotals = NULL;
	}

	if (BuildingTotals) {
		delete BuildingTotals;
		BuildingTotals = NULL;
	}

	if (VesselTotals) {
		delete VesselTotals;
		VesselTotals = NULL;
	}

	if (DestroyedAircraft) {
		delete DestroyedAircraft;
		DestroyedAircraft = NULL;
	}

	if (DestroyedInfantry) {
		delete DestroyedInfantry;
		DestroyedInfantry = NULL;
	}

	if (DestroyedUnits) {
		delete DestroyedUnits;
		DestroyedUnits = NULL;
	}

	if (DestroyedBuildings) {
		delete DestroyedBuildings;
		DestroyedBuildings = NULL;
	}

	if (DestroyedVessels) {
		delete DestroyedVessels;
		DestroyedVessels = NULL;
	}

	if (CapturedBuildings) {
		delete CapturedBuildings;
		CapturedBuildings = NULL;
	}

	if (TotalCrates) {
		delete TotalCrates;
		TotalCrates = NULL;
	}
}


void HouseClass::AI_UpdateLLMNavyAnalysis(void)
{
	assert(Houses.ID(this) == ID);

	if (!Rule.AIUseLLM) {
		// Only log once per house: this runs every AI tick.
		static bool warned = false;
		if (!warned) {
			warned = true;
			AILog.Log(AI_LOG_WARN, AI_MOD_AI_NAVY,
				"AI_UpdateLLMNavyAnalysis: skipped for house %d - Rule.AIUseLLM is FALSE (check STRATEGY_SETTINGS.INI [StrategySettings])",
				(int)ID);
		}
		return;
	}

	// Pick up the finished analysis result (written by the worker thread).
	// This is the single variable we asked the LLM for: useNavy.
	int decision = LLMStrategy_GetNavyDecision((int)ID);
	if (decision != LLM_NAVY_UNKNOWN && decision != AILLMNavyDecision) {
		AILLMNavyDecision = decision;

		const char* decision_name = "unknown";
		if (decision == LLM_NAVY_USE) decision_name = "use_navy";
		else if (decision == LLM_NAVY_ONLY) decision_name = "only_navy";
		else if (decision == LLM_NAVY_GROUND) decision_name = "ground_only";

		char logbuf[256];
		sprintf_s(logbuf, sizeof(logbuf), "house %d: useNavy=%s (%d), water_pct=%d",
			(int)ID, decision_name, decision, LLMStrategy_GetLastWaterPercent());
		LLMStrategy_Log(logbuf);

		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY,
				"LLM useNavy decision RECEIVED: house=%d useNavy=%s (%d) water_pct=%d - final for this game",
				(int)ID, decision_name, decision, LLMStrategy_GetLastWaterPercent());
		}

		// use_navy / only_navy: apply the naval-war state and limits RIGHT NOW.
		// AI_CalcDynamics normally runs only on rare occasions inside AI_Building
		// (10% of ticks, and skipped entirely while a building is in production),
		// so without this immediate pass the decision could stay unapplied for
		// minutes - and no dock (shipyard / sub pen) would ever be queued.
		if (decision == LLM_NAVY_USE || decision == LLM_NAVY_ONLY) {
			AI_CalcDynamics();

			sprintf_s(logbuf, sizeof(logbuf), "house %d: AI_CalcDynamics applied immediately - naval war ON, dock build forced", (int)ID);
			LLMStrategy_Log(logbuf);
		}
	}

	// This tactic is a one-time global decision: no interval refresh. Once the
	// decision has been received we never ask again during this game.
	if (AILLMNavyDecision >= 0) {
		return;
	}

	// While no decision exists yet, keep trying to get the request started: the
	// worker slot is shared by all houses and can be busy or in cooldown after a
	// failed attempt. Throttle retries so we do not spam every AI tick.
	unsigned long now = (unsigned long)GetTickCount();
	if (AILLMNavyLastRequestTick != 0 && (now - AILLMNavyLastRequestTick) < 5000UL) {
		return;
	}

	int faction_is_soviet = (ActLike == HOUSE_USSR || ActLike == HOUSE_UKRAINE || ActLike == HOUSE_BAD) ? 1 : 0;

	if (AILog.IsEnabled()) {
		AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY,
			"AI_UpdateLLMNavyAnalysis: requesting ONE-TIME navy analysis for house=%d faction=%s (%s attempt)",
			(int)ID, faction_is_soviet ? "USSR" : "Allies", AILLMNavyRequested ? "retry" : "first");
	}

	if (LLMStrategy_RequestNavyAnalysis((int)ID, faction_is_soviet)) {
		AILLMNavyRequested = true;
		AILLMNavyLastRequestTick = now;

		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY,
				"LLM Navy analysis REQUESTED: house=%d faction=%s - waiting for useNavy decision",
				(int)ID, faction_is_soviet ? "USSR" : "Allies");
		}
	} else {
		// Could not start (worker busy / cooldown / map render failed): retry soon.
		AILLMNavyLastRequestTick = now;

		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_WARN, AI_MOD_AI_NAVY,
				"LLM Navy analysis could NOT be started for house=%d - will retry in ~5s",
				(int)ID);
		}
	}
}

/*******************************************************************************
* AI_ApplyInfantryRushDoctrine -- SPEC 2026-12-30: apply the INFANTRY RUSH     *
* doctrine (AIPersonalStrategyMode 5) to one computer house.                   *
*                                                                              *
*    force=false (LLM path): honours the useNavy contract - skips when the     *
*    rules INI pins the strategy (Rule.AIStrategyMode != 0) or the naval rush  *
*    doctrine (mode 3) is already active.                                      *
*    force=true (ForceInfantryRush test flag): the hammer - overrides the pin  *
*    and an active mode 3 (AI_StrategySwitcher stops re-pinning / re-rolling   *
*    locked houses - see the ForceInfantryRush gates there).                   *
*                                                                              *
*    On success: mode 5 + the LLMStrategy "rush applied" latch (full infantry  *
*    weights in AI_Infantry, no StrategySwitcher re-roll) + an immediate       *
*    AI_CalcDynamics pass so the mode-5 production limits apply right away     *
*    (CalcDynamics otherwise runs on only ~10% of ticks - same immediate pass  *
*    the naval decision uses in AI_UpdateLLMNavyAnalysis).                     *
*                                                                              *
* INPUT:   house -- target computer house; force, source -- see above          *
* OUTPUT:  bool; was the doctrine applied?                                     *
* WARNINGS: none                                                               *
*=============================================================================================*/
static bool AI_ApplyInfantryRushDoctrine(HouseClass* house, bool force, const char* source)
{
	if (house == NULL || house->IsHuman) return(false);

	if (!force && Rule.AIStrategyMode != 0) {
		AILog.Log(AI_LOG_INFO, AI_MOD_LLM,
			"AI_ApplyInfantryRushDoctrine: house %d skipped - AIStrategyMode=%d is pinned in the rules INI (set AIStrategyMode=0 to let the LLM / test flags steer the strategy)",
			(int)house->ID, Rule.AIStrategyMode);
		return(false);
	}
	if (!force && house->AIPersonalStrategyMode == 3) {
		AILog.Log(AI_LOG_INFO, AI_MOD_LLM,
			"AI_ApplyInfantryRushDoctrine: house %d skipped - naval rush doctrine (mode 3) already active",
			(int)house->ID);
		return(false);
	}

	int old_mode = house->AIPersonalStrategyMode;
	house->AIPersonalStrategyMode = 5;
	LLMStrategy_MarkRushApplied((int)house->ID);

	char logbuf[256];
	sprintf_s(logbuf, sizeof(logbuf),
		"house %d: INFANTRY RUSH doctrine applied (mode %d -> 5, source=%s)",
		(int)house->ID, old_mode, source ? source : "?");
	LLMStrategy_Log(logbuf);
	AILog.Log(AI_LOG_INFO, AI_MOD_LLM, "%s", logbuf);

	// Apply the mode-5 production limits RIGHT NOW (AI_CalcDynamics normally
	// runs only on ~10% of ticks inside AI_Building).
	house->AI_CalcDynamics();
	return(true);
}

/*******************************************************************************
* HouseClass::AI_UpdateLLMRushAnalysis -- SPEC 2026-12-30 / AIBOOST 31.12:   *
* one-shot start-of-match INFANTRY RUSH decision (deterministic).            *
*                                                                              *
*    Called every AI tick from HouseClass::AI for computer houses (OUTSIDE the*
*    Rule.AIUseLLM gate so STRATEGY_SETTINGS.INI hard flags work). Per-house  *
*    state machine (all state lives in LLMStrategy.cpp module arrays, reset   *
*    every match - HouseClass layout is frozen):                              *
*      1. ForceInfantryRush test flag   -> apply the doctrine, close.          *
*      2. DisableInfantryRush test flag -> close (never rush).                 *
*      3. AIStrategyMode pin (>0)       -> close (the rules INI owns the       *
*         strategy; AI_StrategySwitcher already set the mode).                 *
*      4. DETERMINISTIC decision (user 31.12: "сделай без ллм по расстоянию    *
*         и параметр вероятности 50% в ini выбора этой стратегии"): wait for   *
*         both base anchors, compute the Chebyshev base distance; farther      *
*         than AILLMInfantryRushMaxBaseDist -> close (normal build order).     *
*         Otherwise ONE dice roll of AIInfantryRushChance percent -> yes =     *
*         INFANTRY_RUSH doctrine (mode 5), no = keep normal build order.       *
*         The LLM is no longer queried for this decision at all (the old       *
*         LLMStrategy_RequestRushAnalysis / GetRushDecision path is dead       *
*         code, left in place).                                                *
*    Windows are throttled to one per ~5 s (bases may not be placed yet        *
*    at match start).                                                          *
*                                                                              *
* INPUT:   none.                                                               *
* OUTPUT:  none.                                                               *
* WARNINGS: none                                                               *
*=============================================================================================*/
void HouseClass::AI_UpdateLLMRushAnalysis(void)
{
	assert(Houses.ID(this) == ID);

	if (IsHuman) return;
	if (LLMStrategy_RushProcessed((int)ID)) return;

	// One poll/request window per ~5 s (the decision takes seconds to arrive
	// and the bases may not be placed yet at match start).
	unsigned long now = (unsigned long)GetTickCount();
	if (!LLMStrategy_RushThrottleOK((int)ID, now)) return;

	// --- 1/2. Hard test flags (STRATEGY_SETTINGS.INI [AITestFlags]) ---------
	if (Rule.AITestForceInfantryRush) {
		if (Rule.AITestDisableInfantryRush) {
			AILog.Log(AI_LOG_WARN, AI_MOD_LLM,
				"AI_UpdateLLMRushAnalysis: house %d - ForceInfantryRush WINS over DisableInfantryRush (both set)",
				(int)ID);
		}
		AI_ApplyInfantryRushDoctrine(this, true, "test flag ForceInfantryRush");
		LLMStrategy_MarkRushProcessed((int)ID);
		return;
	}
	if (Rule.AITestDisableInfantryRush) {
		AILog.Log(AI_LOG_INFO, AI_MOD_LLM,
			"AI_UpdateLLMRushAnalysis: house %d - infantry rush HARD-DISABLED by test flag DisableInfantryRush",
			(int)ID);
		LLMStrategy_MarkRushProcessed((int)ID);
		return;
	}

	// --- 3. Deterministic path (AIBOOST 31.12, user): "сделай без ллм по
	// расстоянию и параметр вероятности 50% в ini выбора этой стратегии".
	// The LLM is no longer queried for the start-of-match rush decision.
	// Only the AIStrategyMode pin still gates: a pinned strategy (>0) is
	// owned by the rules INI (AI_StrategySwitcher already applied it), so
	// we must not override it with a rush.
	if (Rule.AIStrategyMode != 0) {
		AILog.Log(AI_LOG_INFO, AI_MOD_LLM,
			"AI_UpdateLLMRushAnalysis: house %d - infantry-rush decision skipped (AIStrategyMode=%d is pinned in the INI)",
			(int)ID, Rule.AIStrategyMode);
		LLMStrategy_MarkRushProcessed((int)ID);
		return;
	}

	// Enemy + base anchors: retry silently until both exist (early match).
	HouseClass* enemy = LLMStrategist_FindMainEnemy(this);
	if (enemy == NULL) return;

	int mx = 0, my = 0, ex = 0, ey = 0;
	if (!LLMStrategist_FindBaseCell(this, mx, my) || !LLMStrategist_FindBaseCell(enemy, ex, ey)) {
		return;	// bases not placed yet
	}

	int dx = mx - ex; if (dx < 0) dx = -dx;
	int dy = my - ey; if (dy < 0) dy = -dy;
	int dist = (dx > dy) ? dx : dy;

	// Bases farther apart than the rule limit never roll (normal build
	// order) - the distance is the TRIGGER, the chance roll is the decision.
	if (dist > Rule.AILLMInfantryRushMaxBaseDist) {
		AILog.Log(AI_LOG_INFO, AI_MOD_LLM,
			"AI_UpdateLLMRushAnalysis: house %d - bases %d cells apart > max %d (AILLMInfantryRushMaxBaseDist) - no infantry rush, normal build",
			(int)ID, dist, Rule.AILLMInfantryRushMaxBaseDist);
		LLMStrategy_MarkRushProcessed((int)ID);
		return;
	}

	// Close bases: ONE dice roll per house per match (AIInfantryRushChance
	// percent, STRATEGY_SETTINGS.INI [StrategySettings], default 50). Yes -> INFANTRY_RUSH
	// doctrine (mode 5); no -> normal build order. The roll is logged so
	// the action log shows exactly why a house did or did not rush.
	if (Percent_Chance(Rule.AIInfantryRushChance)) {
		AILog.Log(AI_LOG_INFO, AI_MOD_LLM,
			"AI_UpdateLLMRushAnalysis: house %d - bases %d <= %d cells, chance roll %d%% SUCCEEDED - applying INFANTRY_RUSH doctrine",
			(int)ID, dist, Rule.AILLMInfantryRushMaxBaseDist, Rule.AIInfantryRushChance);
		AI_ApplyInfantryRushDoctrine(this, false, "base proximity + AIInfantryRushChance roll");
	} else {
		AILog.Log(AI_LOG_INFO, AI_MOD_LLM,
			"AI_UpdateLLMRushAnalysis: house %d - bases %d <= %d cells, chance roll %d%% FAILED - keeping the normal build order",
			(int)ID, dist, Rule.AILLMInfantryRushMaxBaseDist, Rule.AIInfantryRushChance);
	}
	LLMStrategy_MarkRushProcessed((int)ID);
}

void HouseClass::AI_CalcDynamics(void)
{
	assert(Houses.ID(this) == ID);

	if (!IsHuman) {
		//Dynamic calculations:

		//Recalculate all enemies and friends stuff:
		IsHumanFriend = 0;
		CountEnemiesForThisAI = 0;
		CountFriendliesForThisAI = 0;
		CountHousesStillAlive = 0;
		EnemyVessels = 0;
		//for (HousesType h = HOUSE_MULTI1; h < HOUSE_COUNT; h++) {
		for (HousesType h = HOUSE_FIRST; h < HOUSE_COUNT; h++) {
			HouseClass const * hptr = HouseClass::As_Pointer(h);
			if (hptr != NULL) {
				if (hptr->CurBuildings > 0) {
					CountHousesStillAlive++;
					if (!Is_Ally(h)) {
						CountEnemiesForThisAI++;
						EnemyVessels += Vessels.Count();
					}
					else {
						if (ID != hptr->ID) {
							CountFriendliesForThisAI++;
							if (hptr->IsHuman) {
								IsHumanFriend = 1;
							}
						}
					}
				}
			}
		}
		if (EnemyVessels > 0 && CountEnemiesForThisAI > 0) {
			AverageEnemyVessels = (int)(EnemyVessels / CountEnemiesForThisAI);
		}
		else {
			AverageEnemyVessels = 0;
		}
		
		// Log dynamics calculation
		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
				"AI_CalcDynamics: house=%d, houses_alive=%d, enemies=%d, friendlies=%d, enemy_vessels=%d, avg_enemy_vessels=%d",
				(int)ID, CountHousesStillAlive, CountEnemiesForThisAI, CountFriendliesForThisAI,
				EnemyVessels, AverageEnemyVessels);
		}

		//Dynamic boost calculations:
		TotalBoost = 0;
		DynamicBoost = 0;
		if (CountEnemiesForThisAI - (CountFriendliesForThisAI + 1) < 0) { DynamicBoost = -1; }
		if (CountEnemiesForThisAI - (CountFriendliesForThisAI + 1) < -2) { DynamicBoost = -2; }
		if (CountEnemiesForThisAI - (CountFriendliesForThisAI + 1) == 0) { DynamicBoost = 0; }
		if (CountEnemiesForThisAI - (CountFriendliesForThisAI + 1) > 0) { DynamicBoost = 1; }
		if (CountEnemiesForThisAI - (CountFriendliesForThisAI + 1) > 2) { DynamicBoost = 2; }
		TotalBoost = Rule.AIBoostIQLevel + DynamicBoost;
		if (TotalBoost > Rule.AIDynamicBoostIQMax) {
			TotalBoost = Rule.AIDynamicBoostIQMax;
		}
		if (TotalBoost < Rule.AIDynamicBoostIQMin) {
			TotalBoost = Rule.AIDynamicBoostIQMin;
		}

		if (FFAgame) {
			//Nobody have friends, all AI's are the same and use the .ini settings.
			TotalBoost = Rule.AIBoostIQLevel;
		}
		else {
			//Playing in teams (Not an FFA)

			if (Rule.AIDynamicBoostIQLevelAllowed == 1) {
				//Dynamic boost, use the above calculated stuff.
			}
			else {
				//No dynamic boost

				if (IsHumanFriend == 1) {
					//I'm a friend of the Human, i will use 'AIBoostIQLevelForAllies' to compensate stupid human's actions.
					TotalBoost = Rule.AIBoostIQLevelForAllies;
				}
				else {
					//I hate the human and his so called friends, default AIBoostIQLevel
					TotalBoost = Rule.AIBoostIQLevel;
				}
			}
		}

		// AIBOOST (25.12): Skirmish / online economy parity - the bot mines ore
		// at exactly the player's rate. The hidden tiberium multiplier
		// (AIBoostIQLevel / dynamic boost) stays a campaign-only feature.
		if (Session.Type != GAME_NORMAL) {
			TotalBoost = 1;
			DynamicBoost = 0;
		}

		//By Bast75 : Added ground war & naval war detection
        // Rescan to make sure we still have the correct game mode.
		AIDetectHumanGroundWar = false; // Rescan to make sure we still have the correct game mode
		AIDetectedNavalWar = false; // Rescan to make sure we still have the correct game mode
		//for (HousesType h = HOUSE_MULTI1; h < HOUSE_COUNT; h++) {
		for (HousesType h = HOUSE_FIRST; h < HOUSE_COUNT; h++) {
			HouseClass const * hptr = HouseClass::As_Pointer(h);
			if (hptr != NULL) {
				//PlayerCount++;
				if (hptr->IsHuman) {
					HumanBuildingCount = hptr->CurBuildings;
					NrOfHumanTanks = (int)hptr->CurUnits - (int)hptr->UQuantity[UNIT_HARVESTER]; // count all units except the harvesters
					if (hptr->BQuantity[STRUCT_WEAP] > 2
						|| hptr->BQuantity[STRUCT_TENT] > 2
						|| hptr->BQuantity[STRUCT_BARRACKS] > 2
						|| NrOfHumanTanks > Rule.AIHumanGroundWarTankTrigger
						) {
						//human house has multiple war-factories and/or multiple barracks/tents, or more as x tanks -> ground-war enabled
						AIDetectHumanGroundWar = true;
					}
					// REMOVED (vanilla detection): a human house owning a sub pen /
					// shipyard no longer enables our naval war. Docks are now built
					// ONLY from the LLM useNavy decision (use_navy / only_navy).
				}
				else {
					//if (hptr->BQuantity[STRUCT_SUB_PEN] > Rule.AINavalLimitBasic || hptr->BQuantity[STRUCT_SHIP_YARD] > Rule.AINavalLimitBasic) {
					//	//A AI house has switched to Navalwar=true, so we are allowed to switch too.
					//	AIDetectedNavalWar = true;
					//}
				}
				if (!airthreat) {
					if (hptr != NULL && !Is_Ally(h) && hptr->AScan != 0) {
						airthreat = true;
					}
				}
			}
		}

		// REMOVED (vanilla detection): strategy modes 2/3 no longer force a naval
		// war on their own. AIDetectedNavalWar is now set ONLY by the LLM useNavy
		// decision below (and by the explicit AISpeedRush=1 INI mode further down).

		// LM Studio (LLM) "useNavy" analysis result overrides the naval/ground war detection.
		// 0 = use_navy (mixed war), 1 = only_navy (naval + air focus), 2 = ground_only.
		int old_strategy_mode = AIPersonalStrategyMode;
		if (Rule.AIUseLLM && AILLMNavyDecision >= 0) {
			const char* decision_name = "unknown";
			if (AILLMNavyDecision == LLM_NAVY_USE) decision_name = "use_navy";
			else if (AILLMNavyDecision == LLM_NAVY_ONLY) decision_name = "only_navy";
			else if (AILLMNavyDecision == LLM_NAVY_GROUND) decision_name = "ground_only";

			AILog.Log(AI_LOG_INFO, AI_MOD_AI_NAVY,
				"AI_CalcDynamics: applying LLM useNavy=%s for house %d (AIStrategyMode=%d, ApplyStrategy=%d, water_pct=%d)",
				decision_name, (int)ID, Rule.AIStrategyMode, Rule.AILLMApplyStrategy ? 1 : 0,
				LLMStrategy_GetLastWaterPercent());

			if (AILLMNavyDecision == LLM_NAVY_USE) {
				AIDetectedNavalWar = true;
				AIDetectHumanGroundWar = true;
			}
			else if (AILLMNavyDecision == LLM_NAVY_ONLY) {
				AIDetectedNavalWar = true;
				AIDetectHumanGroundWar = false;
				if (Rule.AILLMApplyStrategy && Rule.AIStrategyMode == 0
					&& (AIPersonalStrategyMode == 1 || AIPersonalStrategyMode == 2)
					&& LLMStrategy_GetLastWaterPercent() >= Rule.AILLMOnlyNavyMinWaterPercent) {
					AIPersonalStrategyMode = 3; // Naval rush. Only when the map actually has water.
				}
			}
			else if (AILLMNavyDecision == LLM_NAVY_GROUND) {
				AIDetectedNavalWar = false;
				AIDetectHumanGroundWar = true;
				if (Rule.AILLMApplyStrategy && Rule.AIStrategyMode == 0
					&& (AIPersonalStrategyMode == 2 || AIPersonalStrategyMode == 3)) {
					AIPersonalStrategyMode = 1;
				}
			}
		}
		if (old_strategy_mode != AIPersonalStrategyMode) {
			char logbuf[160];
			sprintf_s(logbuf, sizeof(logbuf), "house %d: useNavy changed AIPersonalStrategyMode %d -> %d", (int)ID, old_strategy_mode, AIPersonalStrategyMode);
			LLMStrategy_Log(logbuf);
		}

		if (!AIDetectedNavalWar) {
			//No Naval, so it must be ground war
			AIDetectHumanGroundWar = true;
		}

		//Check if the last yard is built to increase limit by x2(only one time)
		if (IncreaseLimitDone) {
			IncreaseLimit = 2;
		}

		//Set minimals depending on IsNavalWar && KeepGroundWarGoing
		if (!AIDetectedNavalWar) {
			AIMaxConYardsAndMCVs = (Rule.AIMaxConYardsAndMCVsBasic * IncreaseLimit);
			AIDogKennelLimit = (Rule.AIDogHouseLimitBasic * IncreaseLimit);
			AIBarracksLimit = (Rule.AIBarracksLimitBasic * IncreaseLimit);
			AIWarFactoryLimit = (Rule.AIWarFactoryLimitBasic * IncreaseLimit);
			AINavalLimit = (Rule.AINavalLimitBasic * IncreaseLimit);
			AIHelipadAlliedLimit = (Rule.AIHelipadAlliedLimitBasic * IncreaseLimit);
			AIHelipadSovietLimit = (Rule.AIHelipadSovietLimitBasic * IncreaseLimit);
			AIAirstripLimit = (Rule.AIAirstripLimitBasic * IncreaseLimit);
			AIAirdefenseLimit = (Rule.AIAirdefenseLimitBasic * IncreaseLimit);
			AIPillBoxLimit = (Rule.AIPillBoxLimitBasic * IncreaseLimit);
			AICamoPillBoxLimit = (Rule.AICamoPillBoxLimitBasic * IncreaseLimit);
			AIFlameTurretLimit = (Rule.AIFlameTurretLimitBasic * IncreaseLimit);
			AITurretGunLimit = (Rule.AITurretGunLimitBasic * IncreaseLimit);
			AITeslaGunLimit = (Rule.AITeslaLimitBasic * IncreaseLimit);
			AIGapLimit = (Rule.AIGapLimitBasic * IncreaseLimit);
			AINukeLimit = (Rule.AINukeLimitBasic * IncreaseLimit);
			AIChronosphereLimit = (Rule.AIChronosphereLimitBasic * IncreaseLimit);
			AIIronCurtainLimit = (Rule.AIIronCurtainLimitBasic * IncreaseLimit);
			AIRepairBayLimit = (Rule.AIRepairBayLimitBasic * IncreaseLimit);
			AIMaxBuildings = Rule.AIMaxBuildingsBasic;
			AIMaxTanksNr = Rule.AIMaxTanksBasic;
			AIMaxNavalNr = Rule.AIMaxNavalBasic;
			AIMaxInfantryNr = Rule.AIMaxInfantryBasic;
			AIMaxAirNr = Rule.AIMaxAirBasic;
		}
		else {
			//Naval war or mixed
			if (AIDetectHumanGroundWar) {
				//naval war and ground war, focus on everything
				AIMaxConYardsAndMCVs = (Rule.AIMaxConYardsAndMCVsMix * IncreaseLimit);
				AIDogKennelLimit = (Rule.AIDogHouseLimitMix * IncreaseLimit);
				AIBarracksLimit = (Rule.AIBarracksLimitMix * IncreaseLimit);
				AIWarFactoryLimit = (Rule.AIWarFactoryLimitMix * IncreaseLimit);
				AINavalLimit = (Rule.AINavalLimitMix * IncreaseLimit);
				AIHelipadAlliedLimit = (Rule.AIHelipadAlliedLimitMix * IncreaseLimit);
				AIHelipadSovietLimit = (Rule.AIHelipadSovietLimitMix * IncreaseLimit);
				AIAirdefenseLimit = (Rule.AIAirdefenseLimitMix * IncreaseLimit);
				AIPillBoxLimit = (Rule.AIPillBoxLimitMix * IncreaseLimit);
				AITurretGunLimit = (Rule.AITurretGunLimitMix * IncreaseLimit);
				AIFlameTurretLimit = (Rule.AIFlameTurretLimitMix * IncreaseLimit);
				AITeslaGunLimit = (Rule.AITeslaLimitMix * IncreaseLimit);
				AIGapLimit = (Rule.AIGapLimitMix * IncreaseLimit);
				AINukeLimit = (Rule.AINukeLimitMix * IncreaseLimit);
				AIChronosphereLimit = (Rule.AIChronosphereLimitMix * IncreaseLimit);
				AIIronCurtainLimit = (Rule.AIIronCurtainLimitMix * IncreaseLimit);
				AIRepairBayLimit = (Rule.AIRepairBayLimitMix * IncreaseLimit);
				AIMaxBuildings = Rule.AIMaxBuildingsMix;
				AIMaxTanksNr = Rule.AIMaxTanksMix;
				AIMaxNavalNr = Rule.AIMaxNavalMix;
				AIMaxInfantryNr = Rule.AIMaxInfantryMix;
				AIMaxAirNr = Rule.AIMaxAirMix;
			}
			else {
				//naval war but no ground war, focus on naval and air only
				AIMaxConYardsAndMCVs = (Rule.AIMaxConYardsAndMCVsNaval * IncreaseLimit);
				AIDogKennelLimit = (Rule.AIDogHouseLimitNaval * IncreaseLimit);
				AIBarracksLimit = (Rule.AIBarracksLimitNaval * IncreaseLimit);
				AIWarFactoryLimit = (Rule.AIWarFactoryLimitNaval * IncreaseLimit);
				AINavalLimit = (Rule.AINavalLimitNaval * IncreaseLimit);
				AIHelipadAlliedLimit = (Rule.AIHelipadAlliedLimitNaval * IncreaseLimit);
				AIHelipadSovietLimit = (Rule.AIHelipadSovietLimitNaval * IncreaseLimit);
				AIAirdefenseLimit = (Rule.AIAirdefenseLimitNaval * IncreaseLimit);
				AIPillBoxLimit = (Rule.AIPillBoxLimitNaval * IncreaseLimit);
				AITurretGunLimit = (Rule.AITurretGunLimitNaval * IncreaseLimit);
				AIFlameTurretLimit = (Rule.AIFlameTurretLimitNaval * IncreaseLimit);
				AITeslaGunLimit = (Rule.AITeslaLimitNaval * IncreaseLimit);
				AIGapLimit = (Rule.AIGapLimitNaval * IncreaseLimit);
				AINukeLimit = (Rule.AINukeLimitNaval * IncreaseLimit);
				AIChronosphereLimit = (Rule.AIChronosphereLimitNaval * IncreaseLimit);
				AIIronCurtainLimit = (Rule.AIIronCurtainLimitNaval * IncreaseLimit);
				AIRepairBayLimit = (Rule.AIRepairBayLimitNaval * IncreaseLimit);
				AIMaxBuildings = Rule.AIMaxBuildingsNaval;
				AIMaxTanksNr = Rule.AIMaxTanksNaval;
				AIMaxNavalNr = Rule.AIMaxNavalNaval;
				AIMaxInfantryNr = Rule.AIMaxInfantryNaval;
				AIMaxAirNr = Rule.AIMaxAirNaval;
			}
		}

		// AIBOOST 30.12 (user): hard-cap MCV+Construction-Yard assets at 3. The user
		// wants "3-4 main buildings is enough" and chose 3; this limit must NOT be
		// doubled by IncreaseLimit (the x2 at 7250/12983 pushed 4->8 and the bot spammed
		// 8 MCVs, stalling tank production - 30.12 game, house=13 built 8 MCV in ~6 min).
		// Clamp after the basic/mix/naval recompute so no branch exceeds 3; the later
		// strategy overrides only lower it (Defender=2, rush=1), so this dominates all.
		if (AIMaxConYardsAndMCVs > 3) AIMaxConYardsAndMCVs = 3;

		//LLM strategist air/tanya demand: guarantee enough air production
		//buildings and aircraft headroom so air is not capped at 1-2 planes.
		if (LLMStrategist_DirectiveActive() &&
			(LLMStrategist_WantsAirCombat() || LLMStrategist_WantsChinookTanya() || LLMStrategist_WantsTanyaDrop())) {
			if (AIHelipadAlliedLimit < 3) AIHelipadAlliedLimit = 3;
			if (AIHelipadSovietLimit < 3) AIHelipadSovietLimit = 3;
			if (AIAirstripLimit < 3) AIAirstripLimit = 3;
			if (AIMaxAirNr < 12) AIMaxAirNr = 12;
		}

		//Set AI refinery limit before dynamic code
		AIRefineryLimit = Rule.AIRefineryLimitOverwrite * IncreaseLimit;

		//Dynamic stuff
		if (Rule.AIAllowDynamicBaseGrow) {
			// AIBOOST 31.12 (crash fix): CountEnemiesForThisAI counts only houses with
			// CurBuildings > 0; at game end the enemy house is defeated (0 buildings) while
			// the 'enemy' pointer stays set, so the (x * N) / N scalings below divided by zero
			// (INT_DIVIDE_BY_ZERO in AI_CalcDynamics, aiboost-crash.log 31.12 12:56, EIP +0x6C82E).
			// N == 0 -> no living enemy infrastructure to scale against; skip the whole block.
			if (enemy != NULL && CountEnemiesForThisAI > 0) {
				// Note we do always '1 +' to be sure the value is never a 0
				//Refineries
				TempCalculation = (int)((enemy->BQuantity[STRUCT_REFINERY] * CountEnemiesForThisAI) / CountEnemiesForThisAI);
				if (TempCalculation > AIRefineryLimit) {
					AIRefineryLimit = TempCalculation;
				}
				//Allied air units
				TempCalculation = (int)((airthreat_quantity * CountEnemiesForThisAI) / CountEnemiesForThisAI);
				if (TempCalculation > AIHelipadAlliedLimit) {
					AIHelipadAlliedLimit = TempCalculation;
				}
				//Soviet air units
				TempCalculation = (int)((airthreat_quantity * CountEnemiesForThisAI) / CountEnemiesForThisAI);
				if (TempCalculation > AIHelipadSovietLimit + AIAirstripLimit) {
					AIHelipadSovietLimit = (int)(TempCalculation / 2);
					AIAirstripLimit = (int)(TempCalculation / 2);
				}
				//Air defenses
				TempCalculation = (int)((airthreat_quantity * CountEnemiesForThisAI) / CountEnemiesForThisAI);
				if (TempCalculation > AIAirdefenseLimit) {
					AIAirdefenseLimit = TempCalculation;
				}
				//Pillbox & Camo Pillbox
				TempCalculation = (int)(((enemy->BQuantity[STRUCT_PILLBOX] + enemy->BQuantity[STRUCT_CAMOPILLBOX] + enemy->BQuantity[STRUCT_FLAME_TURRET]) * CountEnemiesForThisAI) / CountEnemiesForThisAI);
				if (AIPillBoxLimit + AICamoPillBoxLimit < TempCalculation) {
					AIPillBoxLimit = (int)(TempCalculation / 2);
					AICamoPillBoxLimit = (int)(TempCalculation / 2);
				}
				//Flame turret
				TempCalculation = (int)(((enemy->BQuantity[STRUCT_PILLBOX] + enemy->BQuantity[STRUCT_CAMOPILLBOX] + enemy->BQuantity[STRUCT_FLAME_TURRET]) * CountEnemiesForThisAI) / CountEnemiesForThisAI);
				if (AIFlameTurretLimit < TempCalculation) {
					AIFlameTurretLimit = TempCalculation;
				}
				//Tesla & Turretgun
				TempCalculation = (int)(((enemy->BQuantity[STRUCT_TURRET] + enemy->BQuantity[STRUCT_TESLA]) * CountEnemiesForThisAI) / CountEnemiesForThisAI);
				if (AITurretGunLimit + (AITeslaGunLimit * 2) < TempCalculation) {
					AITurretGunLimit = (int)(TempCalculation / 2);
					AITeslaGunLimit = (int)(TempCalculation / 4);
				}
			}
		}

		//Switch from infantry rush to tank/air/naval rush?
		if (AIDetectedNavalWar) {
			//naval & air
			Rule.InfantryReserve = 999000; //Build unlimited infantry if more cash than this
			Rule.InfantryBaseMult = 1; // nr of infantry * nr of buildings
			if (AIDetectHumanGroundWar) {
				//naval & air & ground units
				Rule.InfantryReserve = 12000;
				Rule.InfantryBaseMult = 3;
			}
		}
		else if (BQuantity[STRUCT_WEAP] > 1) {
			//ground & air unit
			Rule.InfantryReserve = 12000; //Build unlimited infantry if more cash than this
			Rule.InfantryBaseMult = 4; // nr of infantry * nr of buildings
		}
		else {
			//infantry rush
			Rule.InfantryReserve = 100; //Build unlimited infantry if more cash than this
			Rule.InfantryBaseMult = 1000; // nr of infantry * nr of buildings
		}

		if (BQuantity[STRUCT_RADAR] > 0)
		{
			AIPowerPlus = Rule.AIPowerPlusExtra;
		}
		else {
			AIPowerPlus = Rule.AIPowerPlusMinimal;
		}
		if (BQuantity[STRUCT_REFINERY] < 2) {
			AIPowerPlus = 5;
		}

		/***
		0: Not set, the AI is allowed to select a random one
		1: Default dynamic strategy like we always have/had
		2: Default dynamic strategy like we always have/had but with naval allowed not to wait for human
		3: Naval rush. Build naval, no barracks/tents, warfactories or air stuff
		4: Air rush. Helipads/airfields only
		5: Infantry rush, just barracks/tents
		6: Tank rush, warfactories only
		7: Defender, all factories max 1, but 3x defense buildings like turrets, teslacoils, etc.

		***/
		// SPEC 2027-01-01 (strategy pipeline): mode-5 release ("tank fallback как
		// сейчас + разблокировка по триггеру"). The dice-rolled infantry-rush
		// doctrine used to be a life-long lock (barracks-only; WF / helipads /
		// defences = 0). Once the rush has sent its waves (AIB_TankFallback:
		// 3 waves -> the tank pivot) AND the radar is up, the house returns to the
		// full dynamic game: second war factory, late-game air wing (2nd WF +
		// radar trigger), superweapons and the LLM strategy layer.
		if (AIPersonalStrategyMode == 5 && LLMStrategy_RushApplied((int)ID)
			&& AIB_TankFallback(this) && BQuantity[STRUCT_RADAR] > 0) {
			if (!aibRushReleased[ID]) {
				aibRushReleased[ID] = true;
				AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE,
					"AI_CalcDynamics: house=%d infantry-rush RELEASED (tank fallback + radar) -> mode 1 dynamic game (WF2 / air wing / superweapons / LLM open)",
					(int)ID);
			}
			AIPersonalStrategyMode = 1;
		}

		//We overwrite the limits depending on the strategy the house has:

		//Default dynamic game like we always have/had
		if (AIPersonalStrategyMode == 1 || AIPersonalStrategyMode == 2) {			
			if (BQuantity[STRUCT_RADAR] == 0) {//On really low tech, set defense limits at half, to tech up faster
				AIAirdefenseLimit = (int)(AIAirdefenseLimit * 0.5);
				AIPillBoxLimit = (int)(AIPillBoxLimit * 0.5);
				AITurretGunLimit = (int)(AITurretGunLimit * 0.5);
				AIFlameTurretLimit = (int)(AIFlameTurretLimit * 0.5);
				AITeslaGunLimit = (int)(AITeslaGunLimit * 0.5);
			}
		}

		//Naval rush
		if (AIPersonalStrategyMode == 3) {
			//AIMaxConYardsAndMCVs = 1;
			AIDogKennelLimit = 0;
			AIRefineryLimit = 5;
			AIBarracksLimit = 0;
			AIWarFactoryLimit = 0;
			AINavalLimit = 5;
			AIHelipadAlliedLimit = 0;
			AIHelipadSovietLimit = 0;
			AIAirdefenseLimit = 0;
			AIPillBoxLimit = 0;
			AITurretGunLimit = 0;
			AIFlameTurretLimit = 0;
			AITeslaGunLimit = 0;
			AIGapLimit = 0;
			AINukeLimit = 0;
			AIRepairBayLimit = 0;
			AIMaxBuildings = 20; // constr yard, some refs and power and the required building
			AIMaxTanksNr = 0;
			AIMaxNavalNr = 200;
			AIMaxInfantryNr = 0;
			AIMaxAirNr = 0;
		}

		//Air rush
		if (AIPersonalStrategyMode == 4) {
			//AIMaxConYardsAndMCVs = 1;
			AIDogKennelLimit = 0;
			AIRefineryLimit = 5;
			AIBarracksLimit = 0;
			AIWarFactoryLimit = 0;
			AINavalLimit = 0;
			AIHelipadAlliedLimit = 16;
			AIHelipadSovietLimit = 16;
			AIAirdefenseLimit = 0;
			AIPillBoxLimit = 0;
			AITurretGunLimit = 0;
			AIFlameTurretLimit = 0;
			AITeslaGunLimit = 0;
			AIGapLimit = 0;
			AINukeLimit = 0;
			AIRepairBayLimit = 0;
			AIMaxBuildings = 40; // constr yard, some refs and power and the required building
			AIMaxTanksNr = 0;
			AIMaxNavalNr = 0;
			AIMaxInfantryNr = 0;
			AIMaxAirNr = 200;
		}

		//Infantry rush
		if (AIPersonalStrategyMode == 5) {
			//AIMaxConYardsAndMCVs = 1;
			// AIBOOST 30.12 (user): tight rush caps - at most TWO barracks (the
			// 30.12 23:38 game spent time on 3+), ONE support kennel (the gate
			// in AI_BuildOrderBlocked queues it only after the power -> barracks
			// -> refinery chain, i.e. once the infantry wave is under way) and
			// two refineries (the rush lives on infantry, not on an ore empire).
			// The strict order itself runs through AI_Build_Order_Phase /
			// AI_BuildOrderBlocked - mode 5 no longer bypasses the gate.
			AIDogKennelLimit = 1;
			AIRefineryLimit = 2;
			AIBarracksLimit = 2;
			AIWarFactoryLimit = 0;
			AINavalLimit = 0;
			AIHelipadAlliedLimit = 0;
			AIHelipadSovietLimit = 0;
			AIAirdefenseLimit = 0;
			AIPillBoxLimit = 0;
			AITurretGunLimit = 0;
			AIFlameTurretLimit = 0;
			AITeslaGunLimit = 0;
			AIGapLimit = 0;
			AINukeLimit = 0;
			// AIBOOST 31.12 (user): NO repair bay in the infantry rush - every
			// credit goes into infantry ("не спускать деньги, а он уже поставил
			// ремонтный завод"). The 31.12 00:12 game built FIX at 00:13:55.
			AIRepairBayLimit = 0;
			AIMaxBuildings = 20; // constr yard, some refs and power and the required building
			AIMaxTanksNr = 0;
			AIMaxNavalNr = 0;
			AIMaxInfantryNr = 200;
			AIMaxAirNr = 0;
			Rule.InfantryReserve = 100; //Build unlimited infantry if more cash than this
			Rule.InfantryBaseMult = 5000; // nr of infantry * nr of buildings
			// AIBOOST 31.12 (user): TANK FALLBACK - "если 2-3 волны пехоты
			// не победили надо переходить в танки". Once AIB_TANK_FALLBACK_WAVES
			// waves went out without breaking the enemy: the war factory
			// unlocks (limit 1), the tank cap unlocks (30), and the barracks
			// goes QUIET - the huge infantry reserve + zero base multiplier
			// kill BOTH vanilla infantry gates (AI_Infantry ~10014: money >
			// reserve OR infantry < buildings * mult), so every credit flows
			// into the AI_Unit main-battle-tank stream. The rest stays locked
			// (no naval / heli / defence). Existing infantry keeps fighting -
			// the HouseClass::AI hammer still sends it every tick.
			if (AIB_TankFallback(this)) {
				AIWarFactoryLimit = 1;
				AIMaxTanksNr = 30;
				Rule.InfantryReserve = 999999;
				Rule.InfantryBaseMult = 0;
			}
		}

		//Tank rush
		if (AIPersonalStrategyMode == 6) {
			//AIMaxConYardsAndMCVs = 1;
			AIDogKennelLimit = 0;
			AIRefineryLimit = 5;
			AIBarracksLimit = 0;
			AIWarFactoryLimit = 5;
			AINavalLimit = 0;
			AIHelipadAlliedLimit = 0;
			AIHelipadSovietLimit = 0;
			AIAirdefenseLimit = 0;
			AIPillBoxLimit = 0;
			AITurretGunLimit = 0;
			AIFlameTurretLimit = 0;
			AITeslaGunLimit = 0;
			AIGapLimit = 0;
			AINukeLimit = 0;
			AIRepairBayLimit = 1;
			AIMaxBuildings = 20; // constr yard, some refs and power and the required building
			AIMaxTanksNr = 200;
			AIMaxNavalNr = 0;
			AIMaxInfantryNr = 0;
			AIMaxAirNr = 0;
		}

		//Defender
		if (AIPersonalStrategyMode == 7) {
			AIMaxConYardsAndMCVs = 2;
			AIDogKennelLimit = 1;
			AIRefineryLimit = 5;
			AIBarracksLimit = 1;
			AIWarFactoryLimit = 1;
			AINavalLimit = 1;
			AIHelipadAlliedLimit = 1;
			AIHelipadSovietLimit = 1;
			AIAirdefenseLimit = 50;
			AIPillBoxLimit = 50;
			AITurretGunLimit = 50;
			AIFlameTurretLimit = 100;
			AITeslaGunLimit = 50;
			AIGapLimit = 5;
			AINukeLimit = 1;
			AIRepairBayLimit = 1;
			AIMaxBuildings = 500; // constr yard, some refs and power and the required building
			AIMaxTanksNr = 50;
			AIMaxNavalNr = 10;
			AIMaxInfantryNr = 20;
			AIMaxAirNr = 10;
		}

		if (Rule.AISpeedRush == 1) {
			AIDogKennelLimit = Rule.AIDogHouseSpeed;
			AIBarracksLimit = Rule.AIBarracksSpeed;
			AIWarFactoryLimit = Rule.AIWarFactorySpeed;
			AINavalLimit = Rule.AINavalSpeed;
			AIHelipadAlliedLimit = Rule.AIHelipadSpeed;
			AIHelipadSovietLimit = Rule.AIHelipadSpeed;
			AIAirstripLimit = Rule.AIAirStripSpeed;
			AIAirdefenseLimit = Rule.AIAirdefenseSpeed;
			AIPillBoxLimit = Rule.AIFlameTurretSpeed;
			AITurretGunLimit = Rule.AIGunTeslaSpeed;
			AIGapLimit = Rule.AIGapSpeed;
			AINukeLimit = Rule.AINukeSpeed;
			AIRepairBayLimit = Rule.AIRepairBaySpeed;
			AIMaxBuildings = Rule.AIMaxBuildingsSpeed;
			AIMaxConYardsAndMCVs = 1;
			AIMaxTanksNr = Rule.AIMaxTanksSpeed;
			AIMaxNavalNr = Rule.AIMaxNavalSpeed;
			AIMaxInfantryNr = Rule.AIMaxInfantrySpeed;
			AIMaxAirNr = Rule.AIMaxAirSpeed;
			Rule.AIRefineryLimitOverwrite = Rule.AIRefinerySpeed;
			AIDetectHumanGroundWar = true;
			AIDetectedNavalWar = true;
		}
	}
	
	// Log final calculated values
	if (AILog.IsEnabled()) {
		AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
			"AI_CalcDynamics DONE: house=%d, TotalBoost=%d, DynamicBoost=%d, strategy=%d, naval_war=%d, ground_war=%d, buildings=%d, units=%d",
			(int)ID, TotalBoost, DynamicBoost, AIPersonalStrategyMode,
			AIDetectedNavalWar, AIDetectHumanGroundWar, CurBuildings, CurUnits);
	}

}

void HouseClass::DoMyDebugStuff(void) {
	assert(Houses.ID(this) == ID);

	// Some debug stuff by Bast75
	if (Rule.AIBoostDebug == true) {
		FILE *MyFile;
		MyFile = fopen("aiboost-debug.log", "a+");
		if (MyFile) {
			fprintf(MyFile, "------------------\n"); // %d for decimal
			fprintf(MyFile, "Game: DynamicBoostIQAllowed: %d\n", Rule.AIDynamicBoostIQLevelAllowed); // %d for decimal
			fprintf(MyFile, "Game: FFA-game: %d\n", (int)FFAgame); // %d for decimal
			fprintf(MyFile, "Game: Naval War: %d\n", (int)AIDetectedNavalWar); // %d for decimal
			fprintf(MyFile, "Game: Ground War: %d\n", (int)AIDetectHumanGroundWar); // %d for decimal
			fprintf(MyFile, "Game: Nr of Human Tanks: %d\n", (int)NrOfHumanTanks); // %d for decimal
			fprintf(MyFile, "Game: AI Human Ground War Tank Trigger: %d\n", (int)Rule.AIHumanGroundWarTankTrigger); // %d for decimal

			fprintf(MyFile, "Game: Attack First Time: %d\n", (int)Rule.AIAttackFirstTime);
			fprintf(MyFile, "Game: Attack Interval: %d\n", (int)Rule.AIAttackInterval);
			fprintf(MyFile, "Game: SpeedRush: %d\n", (int)Rule.AISpeedRush); // %d for decimal
			fprintf(MyFile, "Game: Aftermath Fast Build: %d\n", (int)Rule.AIAftermathfastbuild); // %d for decimal
			//fprintf(MyFile, "ID: %d\n", ID); // %d for decimal
			fprintf(MyFile, "Player: %s %d\n", IniName, ID - 12); // %s for strings (multi-player starts at ID=12 -> human. First AI is 13, 14, etc.

			//fprintf(MyFile, "Player Strategy mode (.ini): %d\n", (int)Rule.AIStrategyMode);
			//fprintf(MyFile, "Player Strategy mode (Real): %d\n", (int)AIPersonalStrategyMode);

			if (Buildings.Count() == 0) {
				fprintf(MyFile, "Is defeated: 1\n"); // %s for strings 
			}
			else {
				fprintf(MyFile, "Is defeated: 0\n"); // %s for strings 
				// error, doesn't work:   fprintf(MyFile, "Color: %c\n", RemapColor); // %c for chars
				// error, doesn't work:   fprintf(MyFile, "IniName: %c\n", IniName); // %c for chars
				//fprintf(MyFile, "Name: %s\n", Name); // %s for strings  --> Name doesn't work?!?
				fprintf(MyFile, "IQ: %d\n", (int)IQ); // %d for decimal
				//fprintf(MyFile, "IsHuman: %d\n", IsHuman); // %d for decimal
				fprintf(MyFile, "Tiberium: %d\n", (int)Tiberium); // %d for decimal
				fprintf(MyFile, "Tiberium Capacity: %d\n", (int)Capacity); // %d for decimal
				fprintf(MyFile, "Power produced: %d\n", (int)Power); // %d for decimal
				fprintf(MyFile, "Power drain: %d\n", (int)Drain); // %d for decimal
				fprintf(MyFile, "Power plus: %d\n", (int)AIPowerPlus); // %d for decimal
				fprintf(MyFile, "Power sell value: %d\n", (int)Rule.AIPowerPlusSellValue); // %d for decimal
				fprintf(MyFile, "Friendlies for this AI: %d\n", (int)CountFriendliesForThisAI); // %d for decimal
				fprintf(MyFile, "Is Human Friend: %d\n", (int)IsHumanFriend); // %d for decimal
				fprintf(MyFile, "Enemies for this AI: %d\n", (int)CountEnemiesForThisAI); // %d for decimal

				fprintf(MyFile, "AIBoostIQLevel (.ini file): %d\n", (int)Rule.AIBoostIQLevel); // %d for decimal
				fprintf(MyFile, "AIBoostIQLevelForAllies (.ini file): %d\n", (int)Rule.AIBoostIQLevelForAllies); // %d for decimal
				if (FFAgame) {
					fprintf(MyFile, "DynamicBoost: 0 (Not used, FFA game)\n"); // %d for decimal
				}
				else {
					if (Rule.AIDynamicBoostIQLevelAllowed == 1) {
						fprintf(MyFile, "DynamicBoost: %d (Active)\n", (int)DynamicBoost); // %d for decimal
					}
					else {
						if (IsHumanFriend == 1) {
							fprintf(MyFile, "DynamicBoost: 0 (Non-dynamic by .ini, teams and human friend)\n"); // %d for decimal
						}
						else {
							fprintf(MyFile, "DynamicBoost: 0 (Non-dynamic by .ini, teams and human enemy)\n"); // %d for decimal
						}
					}
				}
				fprintf(MyFile, "TotalBoost: %d\n", (int)TotalBoost); // %d for decimal

				//Personal limits:
				fprintf(MyFile, "AIPersonalStrategyMode: %d\n", (int)AIPersonalStrategyMode); // %d for decimal
				fprintf(MyFile, "AILLMNavyDecision: %d (0=use_navy, 1=only_navy, 2=ground_only, -1=none)\n", (int)AILLMNavyDecision); // %d for decimal
				fprintf(MyFile, "AIPersonal AIDogKennelLimit: %d\n", (int)AIDogKennelLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AIBarracksLimit: %d\n", (int)AIBarracksLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AIWarFactoryLimit: %d\n", (int)AIWarFactoryLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AINavalLimit: %d\n", (int)AINavalLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AIHelipadAlliedLimit: %d\n", (int)AIHelipadAlliedLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AIHelipadSovietLimit: %d\n", (int)AIHelipadSovietLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AIAirstripLimit: %d\n", (int)AIAirstripLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AIAirdefenseLimit: %d\n", (int)AIAirdefenseLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AIPillBoxLimit: %d\n", (int)AIPillBoxLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AICamoPillBoxLimit: %d\n", (int)AICamoPillBoxLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AITurretGunLimit: %d\n", (int)AITurretGunLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AIFlameTurretLimit: %d\n", (int)AIFlameTurretLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AITeslaGunLimit: %d\n", (int)AITeslaGunLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AIRefineryLimit: %d\n", (int)AIRefineryLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AINukeLimit: %d\n", (int)AINukeLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AIChronosphereLimit: %d\n", (int)AIChronosphereLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AIIronCurtainLimit: %d\n", (int)AIIronCurtainLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AIRepairBayLimit: %d\n", (int)AIRepairBayLimit); // %d for decimal
				fprintf(MyFile, "AIPersonal AIDetectedNavalWar: %d\n", (int)AIDetectedNavalWar); // %d for decimal
				fprintf(MyFile, "AIPersonal AIDetectHumanGroundWar: %d\n", (int)AIDetectHumanGroundWar); // %d for decimal
				fprintf(MyFile, "AIPersonal AIGapLimit: %d\n", (int)AIGapLimit); // %d for decimal

				fprintf(MyFile, "Buildings: Construction Yards: %d\n", (int)BQuantity[STRUCT_CONST]); // %d for decimal
				fprintf(MyFile, "Buildings: Power Plants: %d\n", (int)BQuantity[STRUCT_POWER]); // %d for decimal
				fprintf(MyFile, "Buildings: Adv. Power Plants: %d\n", (int)BQuantity[STRUCT_ADVANCED_POWER]); // %d for decimal
				fprintf(MyFile, "Buildings: Refineries: %d\n", (int)BQuantity[STRUCT_REFINERY]); // %d for decimal
				fprintf(MyFile, "Buildings: Kennels: %d\n", (int)BQuantity[STRUCT_KENNEL]); // %d for decimal
				fprintf(MyFile, "Buildings: Storage Silo's: %d\n", (int)BQuantity[STRUCT_STORAGE]); // %d for decimal
				fprintf(MyFile, "Buildings: Barracks & Tents: %d\n", (int)BQuantity[STRUCT_TENT] + (int)BQuantity[STRUCT_BARRACKS]); // %d for decimal
				fprintf(MyFile, "Buildings: War Factories: %d\n", (int)BQuantity[STRUCT_WEAP]); // %d for decimal
				fprintf(MyFile, "Buildings: Ship Yards: %d\n", (int)BQuantity[STRUCT_SHIP_YARD]); // %d for decimal
				fprintf(MyFile, "Buildings: Sub Pen's: %d\n", (int)BQuantity[STRUCT_SUB_PEN]); // %d for decimal
				fprintf(MyFile, "Buildings: Pillboxes: %d\n", (int)BQuantity[STRUCT_PILLBOX]); // %d for decimal
				fprintf(MyFile, "Buildings: Camo Pillboxes: %d\n", (int)BQuantity[STRUCT_CAMOPILLBOX]); // %d for decimal
				fprintf(MyFile, "Buildings: Turrets: %d\n", (int)BQuantity[STRUCT_TURRET]); // %d for decimal
				fprintf(MyFile, "Buildings: Flame Turrets: %d\n", (int)BQuantity[STRUCT_FLAME_TURRET]); // %d for decimal
				fprintf(MyFile, "Buildings: Tesla's: %d\n", (int)BQuantity[STRUCT_TESLA]); // %d for decimal
				fprintf(MyFile, "Buildings: Radars: %d\n", (int)BQuantity[STRUCT_RADAR]); // %d for decimal
				fprintf(MyFile, "Buildings: Repair Bays: %d\n", (int)BQuantity[STRUCT_REPAIR]); // %d for decimal
				fprintf(MyFile, "Buildings: Adv. Tech Centres: %d\n", (int)BQuantity[STRUCT_ADVANCED_TECH]); // %d for decimal
				fprintf(MyFile, "Buildings: Soviet Tech Centres: %d\n", (int)BQuantity[STRUCT_SOVIET_TECH]); // %d for decimal
				fprintf(MyFile, "Buildings: Airstrips: %d\n", (int)BQuantity[STRUCT_AIRSTRIP]); // %d for decimal
				fprintf(MyFile, "Buildings: Helipads: %d\n", (int)BQuantity[STRUCT_HELIPAD]); // %d for decimal
				fprintf(MyFile, "Buildings: SAMs: %d\n", (int)BQuantity[STRUCT_SAM]); // %d for decimal
				fprintf(MyFile, "Buildings: AAGuns: %d\n", (int)BQuantity[STRUCT_AAGUN]); // %d for decimal
				fprintf(MyFile, "Buildings: Missile Silo: %d\n", (int)BQuantity[STRUCT_MSLO]); // %d for decimal
				fprintf(MyFile, "Buildings: Gap Generators: %d\n", (int)BQuantity[STRUCT_GAP]); // %d for decimal
				fprintf(MyFile, "Buildings: Total: %d\n", (int)Buildings.Count()); // %d for decimal

				fprintf(MyFile, "Units: MCVs: %d\n", (int)UQuantity[UNIT_MCV]); // %d for decimal
				fprintf(MyFile, "Units: Harvesters: %d\n", (int)UQuantity[UNIT_HARVESTER]); // %d for decimal
				fprintf(MyFile, "Units: Chronotanks: %d\n", (int)UQuantity[UNIT_CHRONOTANK]); // %d for decimal
				fprintf(MyFile, "Units: MAD-Tanks: %d\n", (int)UQuantity[UNIT_MAD]); // %d for decimal
				fprintf(MyFile, "Units: Demo Trucks: %d\n", (int)UQuantity[UNIT_DEMOTRUCK]); // %d for decimal
				fprintf(MyFile, "Units: Total: %d\n", (int)Units.Count()); // %d for decimal

				fprintf(MyFile, "Aircrafts: Total: %d\n", (int)Aircraft.Count()); // %d for decimal

				fprintf(MyFile, "Infantry: Rifle soldier: %d\n", (int)IQuantity[INFANTRY_E1]); // %d for decimal
				fprintf(MyFile, "Infantry: Grenadiers: %d\n", (int)IQuantity[INFANTRY_E2]); // %d for decimal
				fprintf(MyFile, "Infantry: Rocket soldiers: %d\n", (int)IQuantity[INFANTRY_E3]); // %d for decimal
				fprintf(MyFile, "Infantry: Flamethrowers: %d\n", (int)IQuantity[INFANTRY_E4]); // %d for decimal
				fprintf(MyFile, "Infantry: Shocktroopers: %d\n", (int)IQuantity[INFANTRY_SHOCK]); // %d for decimal
				fprintf(MyFile, "Infantry: Engineers: %d\n", (int)IQuantity[INFANTRY_RENOVATOR]); // %d for decimal
				fprintf(MyFile, "Infantry: Tanya's: %d\n", (int)IQuantity[INFANTRY_TANYA]); // %d for decimal
				fprintf(MyFile, "Infantry: Medics: %d\n", (int)IQuantity[INFANTRY_MEDIC]); // %d for decimal
				fprintf(MyFile, "Infantry: Dogs: %d\n", (int)IQuantity[INFANTRY_DOG]); // %d for decimal
				fprintf(MyFile, "Infantry: Medics: %d\n", (int)IQuantity[INFANTRY_MEDIC]); // %d for decimal
				fprintf(MyFile, "Infantry: Mechanics: %d\n", (int)IQuantity[INFANTRY_MECHANIC]); // %d for decimal
				fprintf(MyFile, "Infantry: Thiefs: %d\n", (int)IQuantity[INFANTRY_THIEF]); // %d for decimal
				fprintf(MyFile, "Infantry: Spies: %d\n", (int)IQuantity[INFANTRY_SPY]); // %d for decimal
				fprintf(MyFile, "Infantry: Total: %d\n", (int)Infantry.Count()); // %d for decimal
				fprintf(MyFile, "Vessels: Total: %d\n", (int)Vessels.Count()); // %d for decimal
			}

			fclose(MyFile);
		}
	}
	// End of debugging stuff.


}

void HouseClass::AI_Calc2ndBaseLocations(void)
{
	assert(Houses.ID(this) == ID);

	if (AllowExtraBaseAtWaypoint) {
		for (int i = 0; i < WAYPT_COUNT; i++) {
			AI_Interesting_Waypoints[i] = -1; // we flush all scanned waypoints, the situation can be different now
		}
		PersonalCounter = 0;
		for (int i = 0; i < WAYPT_COUNT; i++) {
			if (Scen.Waypoint[i] != -1) {
				int DistanceFromClosestBuildingToWaypoint = -1;
				for (int buildingindex = 0; buildingindex < Buildings.Count(); buildingindex++) {
					BuildingClass * building = Buildings.Ptr(buildingindex);
					if (building) {
						int centdist = ::Distance(building->Center_Coord(), Cell_Coord(Scen.Waypoint[i]));
						if (DistanceFromClosestBuildingToWaypoint == -1 || centdist < DistanceFromClosestBuildingToWaypoint) {
							DistanceFromClosestBuildingToWaypoint = centdist;
						}
					}
				}
				//We have found the closest building to the selected Waypoint...
				//Make the distance more readable:
				DistanceFromClosestBuildingToWaypoint = (int)(DistanceFromClosestBuildingToWaypoint / 265);

				//Check if there are buildings to close to this waypoint. If not then we can send the MCV here.
				if (DistanceFromClosestBuildingToWaypoint > Rule.AIMCVWaypointFreeRadius) {
					//No building close, we can use this waypoint
					AI_Interesting_Waypoints[PersonalCounter] = i;
					PersonalCounter++;
				}
				else {
					//We found a building to close, we try new random....
				}
			}
		}
		
		if (AILog.IsEnabled()) {
			AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
				"AI_Calc2ndBaseLocations: house=%d, valid_waypoints=%d, allow_extra=%d",
				(int)ID, PersonalCounter, AllowExtraBaseAtWaypoint);
		}
	}
}

void HouseClass::AI_StrategySwitcher(void)
{
	assert(Houses.ID(this) == ID);

	/*
	This allowes the AI to select a random strategy to use for a house.
	0: Not set - SPEC 2027-01-01 (strategy pipeline): the DEFAULT is mode 1
	   ("всегда танковый раш стратегия": dynamic build with the phase order
	   power -> barracks -> refinery -> war factory; the barracks ALWAYS exist
	   and the support infantry shields the base "без нагрузки на экономику",
	   while the LLM TANK_RUSH directive drives the tank stream). The old
	   Random_Pick(1,7) lottery is GONE - the hard doctrines (3/4/5/6/7) are
	   reachable only via the INI pin, the dice infantry-rush (mode 5, AIInfantryRushChance)
	   or the LLM navy pick (useNavy -> mode 3).
	1: Default dynamic strategy like we always have/had
	2: Default dynamic strategy like we always have/had but with naval allowed not to wait for human
	3: Naval rush. Build naval, no barracks/tents, warfactories or air stuff
	4: Air rush. Helipads/airfields only
	5: Infantry rush, just barracks/tents
	6: Tank rush, warfactories only
	7: Defender, all factories max 1, but 3x defense buildings like turrets, teslacoils, etc.
	*/
	int old_strategy = AIPersonalStrategyMode;
	
	// SPEC 2026-12-30: the ForceInfantryRush test flag is a hammer - it bypasses
	// the rules-INI strategy pin so the forced infantry-rush doctrine (mode 5,
	// latched via LLMStrategy_MarkRushApplied) survives; a locked house is also
	// exempt from the naval-war re-roll below.
	if (Rule.AIStrategyMode > 0 && !Rule.AITestForceInfantryRush) { //In the .ini we have forced a value, so use this one always
		if (AIPersonalStrategyMode != Rule.AIStrategyMode) { //Only change if not set
			AIPersonalStrategyMode = Rule.AIStrategyMode; 
		}
	}
	else {
		bool SetOtherStrategy = true;
		while (SetOtherStrategy) {
			if (Rule.AIStrategyMode == 0 && AIPersonalStrategyMode == 0) { //default selection didn't run yet
				SetOtherStrategy = true;
				// SPEC 2027-01-01 (strategy pipeline): default mode 1 (dynamic
				// tank-rush opening via the LLM directive), NOT Random_Pick(1,7).
				AIPersonalStrategyMode = 1;
			}
			else if (AIDetectedNavalWar && (AIPersonalStrategyMode == 5 || AIPersonalStrategyMode == 6)
				&& !LLMStrategy_RushApplied((int)ID)) { // ground rushes don't combine with naval wars because of possible islands, re-random selection (SPEC 2026-12-30: an APPLIED infantry-rush doctrine is locked and must survive)
				SetOtherStrategy = true;
				// SPEC 2027-01-01: the re-roll lands on the same default (mode 1).
				AIPersonalStrategyMode = 1;
			}
			else if (!AIDetectedNavalWar && AIPersonalStrategyMode == 3) {
				//AI uses naval rush, but human currently not.
				// Naval rush is a valid standalone choice - ACCEPT it and leave the
				// loop. FIX 2026-12-30: this branch used to be EMPTY, so with
				// AIStrategyMode=0 a random mode-3 pick (1/7 per house) spun this
				// while-loop forever on the first AI_Building run -> game hang.
				SetOtherStrategy = false;
			}
			else {
				SetOtherStrategy = false; // We have a valid strategy
			}
		}
	}
	
	// Log strategy selection
	if (AILog.IsEnabled() && old_strategy != AIPersonalStrategyMode) {
		const char* strategy_names[] = {
			"UNKNOWN", "DEFAULT", "DEFAULT_NAVAL", "NAVAL_RUSH", 
			"AIR_RUSH", "INFANTRY_RUSH", "TANK_RUSH", "DEFENDER"
		};
		const char* name = "UNKNOWN";
		if (AIPersonalStrategyMode >= 1 && AIPersonalStrategyMode <= 7) {
			name = strategy_names[AIPersonalStrategyMode];
		}
		AILog.Log(AI_LOG_INFO, AI_MOD_HOUSE, 
			"AI_StrategySwitcher: house=%d, strategy changed %d -> %d (%s), naval_war=%d, ini_forced=%d",
			(int)ID, old_strategy, AIPersonalStrategyMode, name,
			AIDetectedNavalWar, (Rule.AIStrategyMode > 0 ? 1 : 0));
	}
}

