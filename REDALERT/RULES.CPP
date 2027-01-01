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

/* $Header: /CounterStrike/RULES.CPP 1     3/03/97 10:25a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S               ***
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer                                            *
 *                                                                                             *
 *                    File Name : RULES.CPP                                                    *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic                                                *
 *                                                                                             *
 *                   Start Date : 05/12/96                                                     *
 *                                                                                             *
 *                  Last Update : September 10, 1996 [JLB]                                     *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 *   Difficulty_Get -- Fetch the difficulty bias values.                                       *
 *   RulesClass::AI -- Processes the AI control constants from the database.                   *
 *   RulesClass::General -- Process the general main game rules.                               *
 *   RulesClass::Heap_Maximums -- Fetch and process the heap override values.                  *
 *   RulesClass::IQ -- Fetches the IQ control values from the INI database.                    *
 *   RulesClass::Land_Types -- Inits the land type values.                                     *
 *   RulesClass::MPlayer -- Fetch and process the multiplayer default settings.                *
 *   RulesClass::Powerups -- Process the powerup values from the database.                     *
 *   RulesClass::Process -- Fetch the bulk of the rule data from the control file.             *
 *   RulesClass::Recharge -- Process the super weapon recharge statistics.                     *
 *   RulesClass::RulesClass -- Default constructor for rules class object.                     *
 *   RulesClass::Themes -- Fetches the theme control values from the INI database.             *
 *   Techno_Get -- Get rule data common for all techno type objects.                           *
 *   _Scale_To_256 -- Scales a 1..100 number into a 1..255 number.                             *
 *   RulesClass::Difficulty -- Fetch the various difficulty group settings.                    *
 *   RulesClass::Objects -- Fetch all the object characteristic values.                        *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */


#include	"function.h"
#include	"vortex.h"
#include	"AIBOOST_LOG.H"


/***********************************************************************************************
 * _Scale_To_256 -- Scales a 1..100 number into a 1..255 number.                               *
 *                                                                                             *
 *    This is a helper routine that will take a decimal percentage number and convert it       *
 *    into a game based fixed point number.                                                    *
 *                                                                                             *
 * INPUT:   val   -- Decimal percent number to convert.                                        *
 *                                                                                             *
 * OUTPUT:  Returns with the decimal percent number converted to a game fixed point number.    *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   06/17/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
static inline int _Scale_To_256(int val)
{
	val = fixed(100, 256) * val;
	val = min(val, 255);
	return(val);
}


/***********************************************************************************************
 * RulesClass::RulesClass -- Default constructor for rules class object.                       *
 *                                                                                             *
 *    This is the default constructor for the rules class object. Although it initializes the  *
 *    rule data with default values, it is expected that they will all be overridden by the    *
 *    rules control file.                                                                      *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   06/17/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
RulesClass::RulesClass(void) :
	TurboBoost("1.5"),
	AttackInterval(3),
	AttackDelay(5),
	PowerEmergencyFraction(fixed::_3_4),
	BadgerBombCount(1),
	AirstripRatio(".12"),
	AirstripLimit(5),
	HelipadRatio(".12"),
	HelipadLimit(5),
	TeslaRatio(".16"),
	TeslaLimit(10),
	AARatio(".14"),
	AALimit(10),
	DefenseRatio(".5"),
	DefenseLimit(40),
	WarRatio(".1"),
	WarLimit(2),
	BarracksRatio(".16"),
	BarracksLimit(2),
	RefineryLimit(4),
	RefineryRatio(".16"),
	BaseSizeAdd(3),
	PowerSurplus(50),
	InfantryReserve(2000), //Bast75, was 2000, less means more tanks
	InfantryBaseMult(2), //Bast75, was 2
	ChronoDuration(3),
	WaterCrateChance(".2"),
	SoloCrateMoney(2000),
	GPSTechLevel(0),
	UnitCrateType(UNIT_NONE),
	PatrolTime(".016"),
	TeamDelay(".6"),
	CloakDelay(0),
	GameSpeedBias(1),
	NervousBias(1),
	VortexRange(10*CELL_LEPTON_W),
	VortexSpeed((MPHType)10),
	VortexDamage(200),
	VortexChance(".2"),
	ExplosionSpread(fixed::_1_2),
	SupressRadius(CELL_LEPTON_W),
	ParaInfantryTechLevel(10),
	SpyPlaneTechLevel(10),
	ParaBombTechLevel(10),
	MaxIQ(5),
	IQSuperWeapons(5),
	IQProduction(5),
	IQGuardArea(5),
	IQRepairSell(5),
	IQCrush(5),
	IQScatter(5),
	IQContentScan(5),
	IQAircraft(5),
	IQHarvester(5),
	IQSellBack(5),
	SilverCrate(CRATE_HEAL_BASE),
	WoodCrate(CRATE_MONEY),
	WaterCrate(CRATE_MONEY),
	CrateMinimum(1),
	CrateMaximum(255),
	LZScanRadius(16*CELL_LEPTON_W),
	MPDefaultMoney(3000),
	MPMaxMoney(10000),
	IsMPShadowGrow(true),
	IsMPBasesOn(true),
	IsMPTiberiumGrow(true),
	IsMPCrates(true),
	IsMPAIPlayers(false),
	IsMPCaptureTheFlag(false),
	DropZoneRadius(4*CELL_LEPTON_W),
	MessageDelay(".6"),
	SavourDelay(".03"),
	AVMineDamage(1200),
	APMineDamage(1000),
	MaxPlayers(8),
	BaseDefenseDelay(fixed::_1_4),
	SuspendPriority(20),
	SuspendDelay(2),
	SurvivorFraction(fixed::_1_2),
	ReloadRate(".05"),
	AutocreateTime(5),
	BuildupTime(".05"),
	OreDumpRate(2),
	AtomDamage(1000),
	IsComputerParanoid(true),
	IsCurleyShuffle(false),
	IsFlashLowPower(true),
	IsCompEasyBonus(true),
	IsFineDifficulty(false),
	IsExplosiveHarvester(false),
	IsMCVDeploy(false),
	IsAllyReveal(true),
	IsSeparate(false),
	IsTreeTarget(false),
	IsMineAware(true),
	IsTGrowth(true),
	IsTSpread(true),
	IsNamed(false),
	IsAutoCrush(false),
	IsSmartDefense(false),
	IsScatter(false),
	IsChronoKill(true),
	ProneDamageBias(fixed::_1_2),
	QuakeDamagePercent(".33"),
	QuakeChance(".2"),
	GrowthRate(2),
	ShroudRate(4),
	CrateTime(10),
	TimerWarning(2),
	ChronoTechLevel(1),
	SonarTime(14),
	ChronoTime(3),
	ParaBombTime(14),
	ParaInfantryTime(2),
	ParaSaboteurTime(14),
	SpyTime(2),
	IronCurtainTime(14),
	GPSTime(1),
	NukeTime(14),
	SpeakDelay(2),
	DamageDelay(1),
	Gravity(3),
	GapShroudRadius(10),
	GapRegenInterval(".1"),
	RadarJamRadius(10*CELL_LEPTON_W),
	Incoming(MPH_IMMOBILE),
	MinDamage(1),
	MaxDamage(1000),
	RepairStep(5),
	RepairPercent(fixed::_1_4),
	URepairStep(5),
	URepairPercent(fixed::_1_4),
	RepairRate(".016"),
	ConditionGreen(1),
	ConditionYellow(fixed::_1_2),
	ConditionRed(fixed::_1_4),
	RandomAnimateTime(".083"),
	BailCount(28),
	GoldValue(35),
	GemValue(110),
	AircraftMax(100),
	AnimMax(100),
	BuildingMax(500),
	BulletMax(40),
	FactoryMax(20),
	InfantryMax(500),
	OverlayMax(1),
	SmudgeMax(1),
	TeamMax(60),
	TeamTypeMax(60),
	TemplateMax(1),
	TerrainMax(500),
	TriggerMax(60),
	UnitMax(500),
	VesselMax(100),
	ProjectileMax(20),
	WeaponMax(20),
	WarheadMax(20),
	TrigTypeMax(80),
	CloseEnoughDistance(0x0280),
	StrayDistance(0x0200),
	CrushDistance(0x0180),
	CrateRadius(0x0280),
	HomingScatter(0x0200),
	BallisticScatter(0x0100),
	RefundPercent(fixed::_1_2),
	IronCurtainDuration(fixed::_1_2),
	BridgeStrength(1000),
	BuildSpeedBias(1),
	C4Delay(".03"),
	RepairThreshhold(1000),
	PathDelay(".016"),
	MovieTime(fixed::_1_4),
	TiberiumShortScan(0x0600),
	TiberiumLongScan(0x2000),
	HealthBarDisplayMode(HB_SELECTED),
	ResourceBarDisplayMode(RB_SELECTED)
{
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
	NewUnitsEnabled = SecretUnitsEnabled = 0;
	MTankDistance = 30;
	QuakeUnitDamage = 0x080;
	QuakeBuildingDamage = 0x040;
	QuakeInfantryDamage = 0;
	QuakeDelay      = 120;
	ChronoTankDuration = 0x300;
#ifdef FIXIT_ENGINEER	//	checked - ajw 9/28/98
	EngineerDamage=(fixed)1 / (fixed)3;	// Amount of damage an engineer does
	EngineerCaptureLevel=ConditionRed;	// Building damage level before engineer can capture
#endif
#ifdef FIXIT_CARRIER	//	checked - ajw 9/28/98
	CarrierLaunchDelay = 60;
#endif
#endif
}


/***********************************************************************************************
 * Difficulty_Get -- Fetch the difficulty bias values.                                         *
 *                                                                                             *
 *    This will fetch the difficulty bias values for the section specified.                    *
 *                                                                                             *
 * INPUT:   ini   -- Reference the INI database to fetch the values from.                      *
 *                                                                                             *
 *          diff  -- Reference to the difficulty class object to fill in with the values.      *
 *                                                                                             *
 *          section  -- The section identifier to lift the values from.                        *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   07/11/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
static void Difficulty_Get(CCINIClass & ini, DifficultyClass & diff, char const * section)
{
	if (ini.Is_Present(section)) {
		diff.FirepowerBias = ini.Get_Fixed(section, "FirePower", 1);
		diff.GroundspeedBias = ini.Get_Fixed(section, "Groundspeed", 1);
		diff.AirspeedBias = ini.Get_Fixed(section, "Airspeed", 1);
		diff.ArmorBias = ini.Get_Fixed(section, "Armor", 1);
		diff.ROFBias = ini.Get_Fixed(section, "ROF", 1);
		diff.CostBias = ini.Get_Fixed(section, "Cost", 1);
		diff.RepairDelay = ini.Get_Fixed(section, "RepairDelay", ".02");
		diff.BuildDelay = ini.Get_Fixed(section, "BuildDelay", ".03");
		diff.IsBuildSlowdown = ini.Get_Bool(section, "BuildSlowdown", false);
		diff.BuildSpeedBias = ini.Get_Fixed(section, "BuildTime", 1);
		diff.IsWallDestroyer = ini.Get_Bool(section, "DestroyWalls", true);
		diff.IsContentScan = ini.Get_Bool(section, "ContentScan", false);
	}
}


/***********************************************************************************************
 * RulesClass::Process -- Fetch the bulk of the rule data from the control file.               *
 *                                                                                             *
 *    This routine will fetch the rule data from the control file.                             *
 *                                                                                             *
 * INPUT:   file  -- Reference to the rule file to process.                                    *
 *                                                                                             *
 * OUTPUT:  bool; Was the rule file processed?                                                 *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   06/17/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool RulesClass::Process(CCINIClass & ini)
{
	BStart(BENCH_RULES);

	General(ini);
	MPlayer(ini);
	Recharge(ini);
	Heap_Maximums(ini);
	AI(ini);
	Powerups(ini);
	Land_Types(ini);
	Themes(ini);
	IQ(ini);
	Objects(ini);
	Difficulty(ini);

	BEnd(BENCH_RULES);

	return(true);
}


/***********************************************************************************************
 * RulesClass::LoadTestFlags -- Process the optional AI test-flag file.                         *
 *                                                                                             *
 *    This routine reads the [AITestFlags] section of the OPTIONAL, separate STRATEGY_SETTINGS  *
 *    file (formerly AITESTFLAGS.INI, renamed AIBOOST 31.12 - the same file also carries the   *
 *    [StrategySettings] section read by ProcessStrategySettings). The file is a testing aid:   *
 *    each key DISABLES one AI feature. When the file (or the section, or a single key) is      *
 *    absent the flags keep their compiled defaults (false = feature ENABLED), so "no file"     *
 *    means "everything is on".                                                                 *
 *                                                                                             *
 * INPUT:   ini  -- Reference to the (possibly empty) test-flag INI database.                   *
 * OUTPUT:  bool; Was the [AITestFlags] section found and applied?                              *
 * WARNINGS:   none                                                                            *
 *=============================================================================================*/
bool RulesClass::LoadTestFlags(CCINIClass & ini)
{
	static char const * const AITESTFLAGS = "AITestFlags";

	// No file loaded, or the file has no [AITestFlags] section -> defaults win.
	// Reset explicitly so a stale value can never survive: absent file == enabled.
	if (!ini.Is_Present(AITESTFLAGS)) {
		AITestDisableTanyaDrop = false;
		AITestDisableAlliedHelicopters = false;
		AITestDisableSovietPlanes = false;
		AITestForceInfantryRush = false;
		AITestDisableInfantryRush = false;
		AILog.Log(AI_LOG_INFO, AI_MOD_RULES,
			"RulesClass::LoadTestFlags: STRATEGY_SETTINGS.INI [AITestFlags] not found - all AI test features ENABLED (defaults)");
		return(false);
	}

	AITestDisableTanyaDrop         = ini.Get_Bool(AITESTFLAGS, "DisableTanyaDrop", false);
	AITestDisableAlliedHelicopters = ini.Get_Bool(AITESTFLAGS, "DisableAlliedHelicopters", false);
	AITestDisableSovietPlanes      = ini.Get_Bool(AITESTFLAGS, "DisableSovietPlanes", false);
	// SPEC 2026-12-30: hard test flags for the start-of-match infantry rush.
	AITestForceInfantryRush        = ini.Get_Bool(AITESTFLAGS, "ForceInfantryRush", false);
	AITestDisableInfantryRush     = ini.Get_Bool(AITESTFLAGS, "DisableInfantryRush", false);

	AILog.Log(AI_LOG_INFO, AI_MOD_RULES,
		"RulesClass::LoadTestFlags: STRATEGY_SETTINGS.INI loaded -> DisableTanyaDrop=%d DisableAlliedHelicopters=%d DisableSovietPlanes=%d ForceInfantryRush=%d DisableInfantryRush=%d (1=feature disabled / rush forced)",
		AITestDisableTanyaDrop ? 1 : 0, AITestDisableAlliedHelicopters ? 1 : 0, AITestDisableSovietPlanes ? 1 : 0,
		AITestForceInfantryRush ? 1 : 0, AITestDisableInfantryRush ? 1 : 0);
	if (AITestForceInfantryRush && AITestDisableInfantryRush) {
		AILog.Log(AI_LOG_WARN, AI_MOD_RULES,
			"RulesClass::LoadTestFlags: BOTH ForceInfantryRush and DisableInfantryRush are set - FORCE wins (infantry rush hard-enabled)");
	}
	return(true);
}


/***********************************************************************************************
 * RulesClass::ProcessStrategySettings -- Process the mod's strategy / LLM settings file.       *
 *                                                                                             *
 *    STRATEGY_SETTINGS.INI (formerly AITESTFLAGS.INI, renamed AIBOOST 31.12) collects every    *
 *    strategy and LM Studio (LLM) knob that this fork added on top of the original AI-Boost    *
 *    3.2: the [StrategySettings] section (infantry / tank rush doctrine, strike waves,         *
 *    harvester gem priority, small-map doctrine, truck-hunt radii, tank-rush economy gates,    *
 *    AIUseLLM + the whole AILLM* block) plus the [AITestFlags] section (LoadTestFlags). These  *
 *    keys used to live in AIBOOST.INI [AIBoost]; AIBOOST.INI keeps only the original 3.2       *
 *    settings. The file is OPTIONAL: when it (or the section) is absent every key keeps its    *
 *    compiled default, i.e. the mod behaves exactly as coded (LM Studio off, all features on). *
 *                                                                                             *
 * INPUT:   ini  -- Reference to the (possibly empty) strategy-settings INI database.           *
 * OUTPUT:  bool; Was the [StrategySettings] section found and applied?                        *
 * WARNINGS:   none                                                                            *
 *=============================================================================================*/
bool RulesClass::ProcessStrategySettings(CCINIClass & ini)
{
	static char const * const STRATEGY = "StrategySettings";

	// No file loaded, or the file has no [StrategySettings] section -> compiled defaults win.
	// Reset explicitly so a stale value can never survive: absent file == defaults (LLM off).
	if (!ini.Is_Present(STRATEGY)) {
		AIHarvesterGemPriority = 1;
		AIHarvesterGemDistanceFactor = 99;
		AIHarvesterGemNearRadius = 12;
		AIHarvesterScoutSplit = 1;
		AISmallMapMaxCells = 9216;
		AITruckHuntContestRadius = 6;
		AITruckHuntBaseRadius = 10;
		AIInfantryRush = false;
		AITankWaveMin = 4;
		AIStrikeWaveMin = 6;
		AIStrikeSamMarginPerSite = 2;
		AITankRushReservePercent = 100;
		AITankRushMinTanksBeforeExpansion = 3;
		AIDropAirMaxDist = 30;
		AIDropAirMinDefenses = 2;
		AIUseLLM = false;
		AILLMDebug = false;
		AILLMSendMapImage = true;
		AILLMApplyStrategy = true;
		AILLMTimeoutMs = 60000;
		AILLMMaxTokens = 8192;
		AILLMOnlyNavyMinWaterPercent = 10;
		AILLMInfantryRushMaxBaseDist = 40;
		AIInfantryRushChance = 50;
		AITankFallbackWaves = 2;
		AILLMEndpoint[0] = 0;
		AILLMModel[0] = 0;
		AILLMApiKey[0] = 0;
		AILog.Log(AI_LOG_INFO, AI_MOD_RULES,
			"RulesClass::ProcessStrategySettings: STRATEGY_SETTINGS.INI [StrategySettings] not found - compiled defaults (LM Studio OFF)");
		return(false);
	}

	// --- strategy knobs (moved from AIBOOST.INI [AIBoost], AIBOOST 31.12) ---
	AIHarvesterGemPriority = ini.Get_Int(STRATEGY, "AIHarvesterGemPriority", 1);
	AIHarvesterGemDistanceFactor = ini.Get_Int(STRATEGY, "AIHarvesterGemDistanceFactor", 99);
	// AIBoost 01.01 (user): "один прям рядом с базой, второй чуть дальше" -
	// HOME/SCOUT harvester cohorts; gem-priority radius of the scouts.
	AIHarvesterGemNearRadius = ini.Get_Int(STRATEGY, "AIHarvesterGemNearRadius", 12);
	AIHarvesterScoutSplit = ini.Get_Int(STRATEGY, "AIHarvesterScoutSplit", 1);
	AISmallMapMaxCells = ini.Get_Int(STRATEGY, "AISmallMapMaxCells", 9216);
	// AIBoost 31.12 (user): truck-hunt threat gate - radii in cells for
	// "the truck occupies the resources the bot mines / is close to its base".
	AITruckHuntContestRadius = ini.Get_Int(STRATEGY, "AITruckHuntContestRadius", 6);
	AITruckHuntBaseRadius = ini.Get_Int(STRATEGY, "AITruckHuntBaseRadius", 10);
	AIInfantryRush = ini.Get_Bool(STRATEGY, "AIInfantryRush", false);
	AITankWaveMin = ini.Get_Int(STRATEGY, "AITankWaveMin", 4);
	AIStrikeWaveMin = ini.Get_Int(STRATEGY, "AIStrikeWaveMin", 6);
	AIStrikeSamMarginPerSite = ini.Get_Int(STRATEGY, "AIStrikeSamMarginPerSite", 2);
	// AIBOOST 31.12 (SPEC 2026-12-31-rush-tank-queue-economy): tank cash reserve knob.
	AITankRushReservePercent = ini.Get_Int(STRATEGY, "AITankRushReservePercent", 100);
	// AIBOOST 31.12 (user follow-up): FIX->MCV deferral tank threshold.
	AITankRushMinTanksBeforeExpansion = ini.Get_Int(STRATEGY, "AITankRushMinTanksBeforeExpansion", 3);
	// SPEC 2027-01-01 (user: "сократи до 2х волн, потом танковый раш" +
	// "AIB_TANK_FALLBACK_WAVES вынеси в ini"): the number of infantry waves
	// before the mode-5 tank fallback arms. Clamped to >= 1 (0 waves would
	// pivot to armor before a single wave leaves).
	AITankFallbackWaves = ini.Get_Int(STRATEGY, "AITankFallbackWaves", 2);
	if (AITankFallbackWaves < 1) {
		AILog.Log(AI_LOG_WARN, AI_MOD_RULES,
			"RulesClass::ProcessStrategySettings: AITankFallbackWaves=%d invalid - clamped to 1",
			AITankFallbackWaves);
		AITankFallbackWaves = 1;
	}
	// SPEC 2027-01-01 (strategy pipeline): the deterministic Tanya-drop delivery
	// algorithm (no LLM): AIR when the bases are farther apart than
	// AIDropAirMaxDist cells OR the enemy holds >= AIDropAirMinDefenses defensive
	// structures; GROUND (Tanya walks with the wave) otherwise.
	AIDropAirMaxDist = ini.Get_Int(STRATEGY, "AIDropAirMaxDist", 30);
	AIDropAirMinDefenses = ini.Get_Int(STRATEGY, "AIDropAirMinDefenses", 2);

	// --- LM Studio (LLM) strategy analysis (moved from AIBOOST.INI [AIBoost]) ---
	AIUseLLM = ini.Get_Bool(STRATEGY, "AIUseLLM", false);
	AILLMDebug = ini.Get_Bool(STRATEGY, "AILLMDebug", false);
	AILLMSendMapImage = ini.Get_Bool(STRATEGY, "AILLMSendMapImage", true);
	AILLMApplyStrategy = ini.Get_Bool(STRATEGY, "AILLMApplyStrategy", true);
	AILLMTimeoutMs = ini.Get_Int(STRATEGY, "AILLMTimeoutMs", 60000);
	AILLMMaxTokens = ini.Get_Int(STRATEGY, "AILLMMaxTokens", 8192);
	AILLMOnlyNavyMinWaterPercent = ini.Get_Int(STRATEGY, "AILLMOnlyNavyMinWaterPercent", 10);
	AILLMInfantryRushMaxBaseDist = ini.Get_Int(STRATEGY, "AILLMInfantryRushMaxBaseDist", 40);
	// AIBOOST 31.12 (user): deterministic start-of-match infantry-rush
	// chance (percent, no LLM). 0 = never, 100 = always.
	AIInfantryRushChance = ini.Get_Int(STRATEGY, "AIInfantryRushChance", 50);
	ini.Get_String(STRATEGY, "AILLMEndpoint", "http://localhost:1234/v1/chat/completions", AILLMEndpoint, sizeof(AILLMEndpoint));
	ini.Get_String(STRATEGY, "AILLMModel", "local-model", AILLMModel, sizeof(AILLMModel));
	ini.Get_String(STRATEGY, "AILLMApiKey", "lm-studio", AILLMApiKey, sizeof(AILLMApiKey));

	// Dump the effective LM Studio configuration so the action log shows exactly
	// what the mod will use (and whether AIUseLLM ended up enabled).
	AILog.Log(AI_LOG_INFO, AI_MOD_LLM,
		"RulesClass::ProcessStrategySettings: LLM config -> AIUseLLM=%d AILLMDebug=%d AILLMSendMapImage=%d AILLMApplyStrategy=%d",
		AIUseLLM ? 1 : 0, AILLMDebug ? 1 : 0, AILLMSendMapImage ? 1 : 0, AILLMApplyStrategy ? 1 : 0);
	AILog.Log(AI_LOG_INFO, AI_MOD_LLM,
		"RulesClass::ProcessStrategySettings: LLM config -> endpoint='%s' model='%s' apikey_set=%d",
		AILLMEndpoint[0] ? AILLMEndpoint : "(empty)",
		AILLMModel[0] ? AILLMModel : "(empty)",
		AILLMApiKey[0] ? 1 : 0);
	AILog.Log(AI_LOG_INFO, AI_MOD_LLM,
		"RulesClass::ProcessStrategySettings: LLM config -> timeout_ms=%d max_tokens=%d only_navy_min_water=%d%% infantry_rush_max_base_dist=%d infantry_rush_chance=%d%% AIStrategyMode=%d AIInfantryRush=%d AITankWaveMin=%d drop_air_max_dist=%d drop_air_min_defenses=%d tank_fallback_waves=%d (navy + infantry-rush analyses are ONE-TIME at map start)",
		AILLMTimeoutMs, AILLMMaxTokens, AILLMOnlyNavyMinWaterPercent, AILLMInfantryRushMaxBaseDist, AIInfantryRushChance, AIStrategyMode, AIInfantryRush ? 1 : 0, AITankWaveMin, AIDropAirMaxDist, AIDropAirMinDefenses, AITankFallbackWaves);

	if (!AIUseLLM) {
		AILog.Log(AI_LOG_WARN, AI_MOD_LLM,
			"RulesClass::ProcessStrategySettings: AIUseLLM is FALSE - LM Studio will NOT be contacted");
	}
	return(true);
}


/***********************************************************************************************
 * RulesClass::General -- Process the general main game rules.                                 *
 *                                                                                             *
 *    This fetches the control constants uses for regular game processing. Any game behavior   *
 *    controlling values that don't properly fit in any of the other catagories will be        *
 *    stored here.                                                                             *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the database to fetch the values from.                       *
 *                                                                                             *
 * OUTPUT:  bool; Was the general section found and processed?                                 *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   08/08/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool RulesClass::General(CCINIClass & ini)
{
	static char const * const GENERAL = "General";
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
	static char const * const AFTERMATH = "Aftermath";
	static char const * const MOREQOL = "AIBoost";

	if(ini.Is_Present(AFTERMATH)) {
//debugprint( "NewUnitsEnabled previously %i\n", NewUnitsEnabled );
		NewUnitsEnabled = ini.Get_Int(AFTERMATH, "NewUnitsEnabled", 0);
//debugprint( "NewUnitsEnabled set to %i by Rules\n", NewUnitsEnabled );
		MTankDistance = ini.Get_Int(AFTERMATH,"MTankDistance",MTankDistance);
		QuakeUnitDamage = ini.Get_Fixed(AFTERMATH, "QuakeUnitDamage", QuakeUnitDamage);
		QuakeBuildingDamage = ini.Get_Fixed(AFTERMATH, "QuakeBuildingDamage", QuakeBuildingDamage);
		QuakeInfantryDamage = ini.Get_Int(AFTERMATH,"QuakeInfantryDamage",QuakeInfantryDamage);
		QuakeDelay      = ini.Get_Int(AFTERMATH,"QuakeDelay",QuakeDelay);
		ChronoTankDuration = ini.Get_Fixed(AFTERMATH, "ChronoTankDuration", ChronoTankDuration);
//Mono_Set_Cursor(0,0);Mono_Printf("Chrono duration: %08x \n",ChronoTankDuration);Keyboard->Get();Keyboard->Get();
#ifdef FIXIT_CARRIER	//	checked - ajw 9/28/98
		CarrierLaunchDelay = ini.Get_Int(AFTERMATH,"CarrierLaunchDelay",120);
#endif
#ifdef FIXIT_ENGINEER	//	checked - ajw 9/28/98
		//	Engineer changing fields were specifically left out of Aftrmath.ini, thus these values are not found to set. ajw
		//	Implies interesting security hole if user creates a separate Aftrmath.ini file!
		EngineerDamage = ini.Get_Fixed(AFTERMATH, "EngineerDamage", EngineerDamage);	// Amount of damage an engineer does
		EngineerCaptureLevel = ini.Get_Fixed(AFTERMATH, "EngineerCaptureLevel", EngineerCaptureLevel);	// Building damage level before engineer can capture
#endif
	}

#endif

	bool GeneralDone = false; //By Bast75, it is set when general.ini is loaded successful.

	if (ini.Is_Present(GENERAL)) {
		TurboBoost = ini.Get_Fixed(GENERAL, "TurboBoost", TurboBoost);
		BadgerBombCount = ini.Get_Int(GENERAL, "BadgerBombCount", BadgerBombCount);
		IsCurleyShuffle = ini.Get_Bool(GENERAL, "CurleyShuffle", IsCurleyShuffle);
		IsFlashLowPower = ini.Get_Bool(GENERAL, "FlashLowPower", IsFlashLowPower);
		IsChronoKill = ini.Get_Bool(GENERAL, "ChronoKillCargo", IsChronoKill);
		ChronoDuration = ini.Get_Fixed(GENERAL, "ChronoDuration", ChronoDuration);
		IsFineDifficulty = ini.Get_Bool(GENERAL, "FineDiffControl", IsFineDifficulty);
		WaterCrateChance = ini.Get_Fixed(GENERAL, "WaterCrateChance", WaterCrateChance);
		SoloCrateMoney = ini.Get_Int(GENERAL, "SoloCrateMoney", SoloCrateMoney);
		ParaBombTechLevel = ini.Get_Int(GENERAL, "ParabombTech", ParaBombTechLevel);
		GPSTechLevel = ini.Get_Int(GENERAL, "GPSTechLevel", GPSTechLevel);
		UnitCrateType = ini.Get_UnitType(GENERAL, "UnitCrateType", UnitCrateType);
		IsExplosiveHarvester = ini.Get_Fixed(GENERAL, "OreExplosive", IsExplosiveHarvester);
		GapRegenInterval = ini.Get_Fixed(GENERAL, "GapRegenInterval", GapRegenInterval);
		TeamDelay = ini.Get_Fixed(GENERAL, "TeamDelay", TeamDelay);
		CloakDelay = ini.Get_Fixed(GENERAL, "SubmergeDelay", CloakDelay);
		GameSpeedBias = ini.Get_Fixed(GENERAL, "GameSpeedBias", GameSpeedBias);
		NervousBias = ini.Get_Fixed(GENERAL, "BaseBias", NervousBias);
		ExplosionSpread = ini.Get_Fixed(GENERAL, "ExpSpread", ExplosionSpread);
		SupressRadius = ini.Get_Lepton(GENERAL, "FireSupress", SupressRadius);
		ParaInfantryTechLevel = ini.Get_Int(GENERAL, "ParaTech", ParaInfantryTechLevel);
		SpyPlaneTechLevel = ini.Get_Int(GENERAL, "SpyPlaneTech", SpyPlaneTechLevel);
		SilverCrate = ini.Get_CrateType(GENERAL, "SilverCrate", SilverCrate);
		WoodCrate = ini.Get_CrateType(GENERAL, "WoodCrate", WoodCrate);
		WaterCrate = ini.Get_CrateType(GENERAL, "WaterCrate", WaterCrate);
		CrateMinimum = ini.Get_Int(GENERAL, "CrateMinimum", CrateMinimum);
		CrateMaximum = ini.Get_Int(GENERAL, "CrateMaximum", CrateMaximum);
		IsScatter = ini.Get_Bool(GENERAL, "PlayerScatter", IsScatter);
		IsSmartDefense = ini.Get_Bool(GENERAL, "PlayerReturnFire", IsSmartDefense);
		IsAutoCrush = ini.Get_Bool(GENERAL, "PlayerAutoCrush", IsAutoCrush);
		IsNamed = ini.Get_Bool(GENERAL, "NamedCivilians", IsNamed);
		IsTGrowth = ini.Get_Bool(GENERAL, "OreGrows", IsTGrowth);
		IsTSpread = ini.Get_Bool(GENERAL, "OreSpreads", IsTSpread);
		IsMineAware = ini.Get_Bool(GENERAL, "MineAware", IsMineAware);
		IsTreeTarget = ini.Get_Bool(GENERAL, "TreeTargeting", IsTreeTarget);
		IsSeparate = ini.Get_Bool(GENERAL, "SeparateAircraft", IsSeparate);
		DropZoneRadius = ini.Get_Lepton(GENERAL, "DropZoneRadius", DropZoneRadius);
		MessageDelay = ini.Get_Fixed(GENERAL, "MessageDelay", MessageDelay);
		SavourDelay = ini.Get_Fixed(GENERAL, "SavourDelay", SavourDelay);
		AVMineDamage = ini.Get_Int(GENERAL, "AVMineDamage", AVMineDamage);
		APMineDamage = ini.Get_Int(GENERAL, "APMineDamage", APMineDamage);
		BaseDefenseDelay = ini.Get_Fixed(GENERAL, "BaseDefenseDelay", BaseDefenseDelay);
		SuspendPriority = ini.Get_Int(GENERAL, "SuspendPriority", SuspendPriority);
		SuspendDelay = ini.Get_Fixed(GENERAL, "SuspendDelay", SuspendDelay);
		SurvivorFraction = ini.Get_Fixed(GENERAL, "SurvivorRate", SurvivorFraction);
		RadarJamRadius = ini.Get_Lepton(GENERAL, "RadarJamRadius", RadarJamRadius);
		ReloadRate = ini.Get_Fixed(GENERAL, "ReloadRate", ReloadRate);
		RandomAnimateTime = ini.Get_Fixed(GENERAL, "IdleActionFrequency", RandomAnimateTime);
		BuildupTime = ini.Get_Fixed(GENERAL, "BuildupTime", BuildupTime);
		OreDumpRate = ini.Get_Int(GENERAL, "OreTruckRate", OreDumpRate);
		AtomDamage = ini.Get_Int(GENERAL, "AtomDamage", AtomDamage);
		BailCount = ini.Get_Int(GENERAL, "BailCount", BailCount);
		BallisticScatter = ini.Get_Lepton(GENERAL, "BallisticScatter", BallisticScatter);
		BridgeStrength = ini.Get_Int(GENERAL, "BridgeStrength", BridgeStrength);
		BuildSpeedBias = ini.Get_Fixed(GENERAL, "BuildSpeed", BuildSpeedBias);
		ConditionGreen = 1;
		ConditionRed = ini.Get_Fixed(GENERAL, "ConditionRed", ConditionRed);
		ConditionYellow = ini.Get_Fixed(GENERAL, "ConditionYellow", ConditionYellow);
		CrateRadius = ini.Get_Lepton(GENERAL, "CrateRadius", CrateRadius);
		CrushDistance = ini.Get_Lepton(GENERAL, "Crush", CrushDistance);
		DamageDelay = ini.Get_Fixed(GENERAL, "DamageDelay", DamageDelay);
		GapShroudRadius = ini.Get_Int(GENERAL, "GapRadius", GapShroudRadius);
		GemValue = ini.Get_Int(GENERAL, "GemValue", GemValue);
		GoldValue = ini.Get_Int(GENERAL, "GoldValue", GoldValue);
		Gravity = ini.Get_Int(GENERAL, "Gravity", Gravity);
		GrowthRate = ini.Get_Fixed(GENERAL, "GrowthRate", GrowthRate);
		HomingScatter = ini.Get_Lepton(GENERAL, "HomingScatter", HomingScatter);
		Incoming = ini.Get_MPHType(GENERAL, "Incoming", MPH_IMMOBILE);
		IronCurtainDuration = ini.Get_Fixed(GENERAL, "IronCurtain", IronCurtainDuration);
		IsAllyReveal = ini.Get_Bool(GENERAL, "AllyReveal", IsAllyReveal);
		IsMCVDeploy = ini.Get_Bool(GENERAL, "MCVUndeploy", IsMCVDeploy);
		MaxDamage = ini.Get_Int(GENERAL, "MaxDamage", MaxDamage);
		MinDamage = ini.Get_Int(GENERAL, "MinDamage", MinDamage);
		ProneDamageBias = ini.Get_Fixed(GENERAL, "ProneDamage", ProneDamageBias);
		QuakeDamagePercent = ini.Get_Fixed(GENERAL, "QuakeDamage", QuakeDamagePercent);
		QuakeChance = ini.Get_Fixed(GENERAL, "QuakeChance", QuakeChance);
		RefundPercent = ini.Get_Fixed(GENERAL, "RefundPercent", RefundPercent);
		RepairPercent = ini.Get_Fixed(GENERAL, "RepairPercent", RepairPercent);
		RepairStep = ini.Get_Int(GENERAL, "RepairStep", RepairStep);
		URepairPercent = ini.Get_Fixed(GENERAL, "URepairPercent", URepairPercent);
		URepairStep = ini.Get_Int(GENERAL, "URepairStep", URepairStep);
		RepairRate = ini.Get_Fixed(GENERAL, "RepairRate", RepairRate);
		ShroudRate = ini.Get_Fixed(GENERAL, "ShroudRate", ShroudRate);
		SpeakDelay = ini.Get_Fixed(GENERAL, "SpeakDelay", SpeakDelay);
		StrayDistance = ini.Get_Lepton(GENERAL, "Stray", StrayDistance);
		CloseEnoughDistance = ini.Get_Lepton(GENERAL, "CloseEnough", CloseEnoughDistance);
		TimerWarning = ini.Get_Fixed(GENERAL, "TimerWarning", TimerWarning);
		MovieTime = ini.Get_Fixed(GENERAL, "MovieTime", MovieTime);
		C4Delay = ini.Get_Fixed(GENERAL, "C4Delay", C4Delay);
		ChronoTechLevel = ini.Get_Int(GENERAL, "ChronoTechLevel", ChronoTechLevel);
		CrateTime = ini.Get_Fixed(GENERAL, "CrateRegen", CrateTime);
		VortexRange = ini.Get_Lepton(GENERAL, "VortexRange", VortexRange);
		VortexSpeed = MPHType(_Scale_To_256(ini.Get_Int(GENERAL, "VortexSpeed", VortexSpeed)));
		VortexDamage = ini.Get_Int(GENERAL, "VortexDamage", VortexDamage);
		VortexChance = ini.Get_Fixed(GENERAL, "VortexChance", VortexChance);

		ChronalVortex.Set_Range(VortexRange / CELL_LEPTON_W);
		ChronalVortex.Set_Speed(VortexSpeed);
		ChronalVortex.Set_Damage(VortexDamage);

		//ChronalVortex.Set_Range ( ini.Get_Int (GENERAL, "VortexRange", ChronalVortex.Get_Range() ) );
		//ChronalVortex.Set_Speed ( ini.Get_Int (GENERAL, "VortexSpeed", ChronalVortex.Get_Speed() ) );
		//ChronalVortex.Set_Damage ( ini.Get_Int (GENERAL, "VortexDamage", ChronalVortex.Get_Damage() ) );

		GeneralDone = true; //By Bast75
		//return(true);
	}

	// Diagnostic: tell whether the mod's [AIBoost] section was found at all. When it
	// is missing every AIBOOST.INI value keeps its compiled default. (AIBOOST 31.12:
	// the strategy / LM Studio keys moved to STRATEGY_SETTINGS.INI [StrategySettings]
	// and are dumped by ProcessStrategySettings, so an absent [AIBoost] here no
	// longer implies "LLM silently disabled".)
	// AIBOOST 26.12: General() runs three times per load (RULES.INI, AFTRMATH.INI,
	// AIBOOST.INI) and only the last file carries [AIBoost], so a per-file MISSING
	// is normal noise, not a misconfiguration - log it at INFO with that note.
	// AIBOOST 31.12: the LLM config dump moved to ProcessStrategySettings
	// (STRATEGY_SETTINGS.INI [StrategySettings]), so it no longer follows this line.
	bool moreqol_present = ini.Is_Present(MOREQOL);
	AILog.Log(AI_LOG_INFO, AI_MOD_RULES,
		"RulesClass::General: [%s] section %s in rules INI",
		MOREQOL, moreqol_present ? "FOUND" : "MISSING (normal for RULES/AFTRMATH; mod settings come from AIBOOST.INI)");

	if (ini.Is_Present(MOREQOL)) {
		AIBoostDebug = ini.Get_Bool(MOREQOL, "AIBoostDebug", false);
		ChronoKillsCargo = ini.Get_Bool(MOREQOL, "ChronoKillsCargo", false);
		AIAllowDynamicBaseGrow = ini.Get_Bool(MOREQOL, "AIAllowDynamicBaseGrow", true);
		EngineerInstantCapture = ini.Get_Bool(MOREQOL, "EngineerInstantCapture", true);
		AIHarvesterMultiplier = ini.Get_Fixed(MOREQOL, "AIHarvesterMultiplier", "1,2");
		AIHarvesterMaxLimit = ini.Get_Int(MOREQOL, "AIHarvesterMaxLimit", 10);
		AIHarvesterHuntMadness = ini.Get_Int(MOREQOL, "AIHarvesterHuntMadness", 5);
		AIBuildingsMultiplier = ini.Get_Fixed(MOREQOL, "AIBuildingsMultiplier", 3);
		AIAftermathfastbuild = ini.Get_Bool(MOREQOL, "AIAftermathfastbuild", true);
		AIMaxEngineers = ini.Get_Int(MOREQOL, "AIMaxEngineers", 20);
		NoShroud = ini.Get_Bool(MOREQOL, "NoShroud", false);
		AIMaxChronotanks = ini.Get_Int(MOREQOL, "AIMaxChronotanks", 5);
		AIAllowChronotanksGroupShifting = ini.Get_Bool(MOREQOL, "AIAllowChronotanksGroupShifting", true);
		AIAllowLastMCVToDoSecondBase = ini.Get_Bool(MOREQOL, "AIAllowLastMCVToDoAnOtherBase", true);
		AIAllowMoreMCVsToExtraBase = ini.Get_Bool(MOREQOL, "AIAllowMoreMCVsToExtraBase", false);
		AIMaxMCVOrConYardsInMainBase = ini.Get_Int(MOREQOL, "AIMaxMCVOrConYardsInMainBase", 2);
		AIMCVWaypointFreeRadius = ini.Get_Int(MOREQOL, "AIMCVWaypointFreeRadius", 20);
		AIProductionAggressiveness = ini.Get_Int(MOREQOL, "AIProductionAggressiveness", 3);

		AllowTechStealing = ini.Get_Bool(MOREQOL, "AllowTechStealing", true);
		AIHarvesterMemoryValue = ini.Get_Int(MOREQOL, "AIHarvesterMemoryValue", 50);
		// AIBOOST 31.12: AIHarvesterGemPriority / AIHarvesterGemDistanceFactor /
		// AISmallMapMaxCells / AITruckHuntContestRadius / AITruckHuntBaseRadius moved
		// to STRATEGY_SETTINGS.INI [StrategySettings] (RulesClass::ProcessStrategySettings).

		InfantryGroupSize = ini.Get_Int(MOREQOL, "InfantryGroupSize", 5);
		AIBoostIQLevel = ini.Get_Int(MOREQOL, "AIBoostIQLevel", 3);
		AIBoostIQLevelForAllies = ini.Get_Int(MOREQOL, "AIBoostIQLevelForAllies", 3);
		AIDynamicBoostIQLevelAllowed = ini.Get_Bool(MOREQOL, "AIDynamicBoostIQLevelAllowed", true);
		AIDynamicBoostIQMax = ini.Get_Int(MOREQOL, "AIDynamicBoostIQMax", 5);
		AIDynamicBoostIQMin = ini.Get_Int(MOREQOL, "AIDynamicBoostIQMin", 2);
		AIMoreStartingCash = ini.Get_Int(MOREQOL, "AIMoreStartingCash", 0);
		AIMoreStartingUnits = ini.Get_Int(MOREQOL, "AIMoreStartingUnits", 0);
		AIStrategyMode = ini.Get_Int(MOREQOL, "AIStrategyMode", 1); // default no random strategy (in case .ini file not found or corrupt)
		// AIBOOST 31.12: AIInfantryRush / AITankWaveMin / AIUseLLM + the whole AILLM*
		// block / AIInfantryRushChance / AIStrikeWave* moved to STRATEGY_SETTINGS.INI
		// [StrategySettings] - RulesClass::ProcessStrategySettings runs right after
		// Rule.Process(MoreQoLINI) in INIT.CPP and dumps the effective LLM config.
		//AIBOostIQLevelMCVFallback = ini.Get_Int(MOREQOL, "AIBOostIQLevelMCVFallback", 2);
		AIAttackInterval = ini.Get_Int(MOREQOL, "AIAttackInterval", 5);
		AIAttackFirstTime = ini.Get_Int(MOREQOL, "AIAttackFirstTime", 5);
		AIAttackMinimaldefenseSendUnitsPrecentageLow = ini.Get_Int(MOREQOL, "AIAttackMinimaldefenseSendUnitsPrecentageLow", 80);
		AIAttackMinimaldefenseSendUnitsPrecentageHigh = ini.Get_Int(MOREQOL, "AIAttackMinimaldefenseSendUnitsPrecentageHigh", 95);
		AIAttackMinimaldefenseSendUnitsSwitchLow2High = ini.Get_Int(MOREQOL, "AIAttackMinimaldefenseSendUnitsSwitchLow2High", 4);
		AIAttackMinimaldefenseSendUnitsSwitchHigh2All = ini.Get_Int(MOREQOL, "AIAttackMinimaldefenseSendUnitsSwitchHigh2All", 8);
		AIMadTankSafeToDeployDistance = ini.Get_Int(MOREQOL, "AIMadTankSafeToDeployDistance", 22);
		AIMadTankCloseEnoughToEnemyDistance = ini.Get_Int(MOREQOL, "AIMadTankCloseEnoughToEnemyDistance", 18);
		AIMadTankWriteDebugInfoToFile = ini.Get_Bool(MOREQOL, "AIMadTankWriteDebugInfoToFile", false);
		
		AIVesselMultiLimit = ini.Get_Int(MOREQOL, "AIVesselMultiLimit", 1);
		AIVesselBonus = ini.Get_Int(MOREQOL, "AIVesselBonus", 5);
		AISovietVesselSubPercentage = ini.Get_Int(MOREQOL, "AISovietVesselSubPercentage", 50);
		AIAlliesVesselPTPercentage = ini.Get_Int(MOREQOL, "AIAlliesVesselPTPercentage", 33);
		AIAlliesVesselDDPercentage = ini.Get_Int(MOREQOL, "AIAlliesVesselDDPercentage", 66);
		AIHumanGroundWarTankTrigger = ini.Get_Int(MOREQOL, "AIHumanGroundWarTankTrigger", 15);
		AIPowerPlusMinimal = ini.Get_Int(MOREQOL, "AIPowerPlusMinimal", 50);
		AIPowerPlusExtra = ini.Get_Int(MOREQOL, "AIPowerPlusExtra", 150);
		AIPowerPlusSellValue = ini.Get_Int(MOREQOL, "AIPowerPlusSellValue", 500);
		AIMaxConYardsAndMCVsBasic = ini.Get_Int(MOREQOL, "AIMaxConYardsAndMCVsBasic", 2);
		AIMaxConYardsAndMCVsMix = ini.Get_Int(MOREQOL, "AIMaxConYardsAndMCVsMix", 2);
		AIMaxConYardsAndMCVsNaval = ini.Get_Int(MOREQOL, "AIMaxConYardsAndMCVsNaval", 2);
		AIDogHouseLimitBasic = ini.Get_Int(MOREQOL, "AIDogHouseLimitBasic", 2);
		AIDogHouseLimitMix = ini.Get_Int(MOREQOL, "AIDogHouseLimitMix", 2);
		AIDogHouseLimitNaval = ini.Get_Int(MOREQOL, "AIDogHouseLimitNaval", 2);
		AIBarracksLimitBasic = ini.Get_Int(MOREQOL, "AIBarracksLimitBasic", 2);
		AIBarracksLimitMix = ini.Get_Int(MOREQOL, "AIBarracksLimitMix", 2);
		AIBarracksLimitNaval = ini.Get_Int(MOREQOL, "AIBarracksLimitNaval", 2);
		AIWarFactoryLimitBasic = ini.Get_Int(MOREQOL, "AIWarFactoryLimitBasic", 2);
		AIWarFactoryLimitMix = ini.Get_Int(MOREQOL, "AIWarFactoryLimitMix", 2);
		AIWarFactoryLimitNaval = ini.Get_Int(MOREQOL, "AIWarFactoryLimitNaval", 2);
		AINavalLimitBasic = ini.Get_Int(MOREQOL, "AINavalLimitBasic", 2);
		AINavalLimitMix = ini.Get_Int(MOREQOL, "AINavalLimitMix", 2);
		AINavalLimitNaval = ini.Get_Int(MOREQOL, "AINavalLimitNaval", 2);
		AIHelipadAlliedLimitBasic = ini.Get_Int(MOREQOL, "AIHelipadAlliedLimitBasic", 2);
		AIHelipadAlliedLimitMix = ini.Get_Int(MOREQOL, "AIHelipadAlliedLimitMix", 2);
		AIHelipadAlliedLimitNaval = ini.Get_Int(MOREQOL, "AIHelipadAlliedLimitNaval", 2);
		AIHelipadSovietLimitBasic = ini.Get_Int(MOREQOL, "AIHelipadSovietLimitBasic", 2);
		AIHelipadSovietLimitMix = ini.Get_Int(MOREQOL, "AIHelipadSovietLimitMix", 2);
		AIHelipadSovietLimitNaval = ini.Get_Int(MOREQOL, "AIHelipadSovietLimitNaval", 2);
		AIAirstripLimitBasic = ini.Get_Int(MOREQOL, "AIAirstripLimitBasic", 2);
		AIAirstripLimitMix = ini.Get_Int(MOREQOL, "AIAirstripLimitMix", 2);
		AIAirstripLimitNaval = ini.Get_Int(MOREQOL, "AIAirstripLimitNaval", 2);

		AIAirdefenseLimitBasic = ini.Get_Int(MOREQOL, "AIAirdefenseLimitBasic", 2);
		AIAirdefenseLimitMix = ini.Get_Int(MOREQOL, "AIAirdefenseLimitMix", 2);
		AIAirdefenseLimitNaval = ini.Get_Int(MOREQOL, "AIAirdefenseLimitNaval", 2);
		AIPillBoxLimitBasic = ini.Get_Int(MOREQOL, "AIPillBoxLimitBasic", 2);
		AIPillBoxLimitMix = ini.Get_Int(MOREQOL, "AIPillBoxLimitMix", 2);
		AIPillBoxLimitNaval = ini.Get_Int(MOREQOL, "AIPillBoxLimitNaval", 2);
		AICamoPillBoxLimitBasic = ini.Get_Int(MOREQOL, "AICamoPillBoxLimitBasic", 2);
		AICamoPillBoxLimitMix = ini.Get_Int(MOREQOL, "AICamoPillBoxLimitMix", 2);
		AICamoPillBoxLimitNaval = ini.Get_Int(MOREQOL, "AICamoPillBoxLimitNaval", 2);
		AITurretGunLimitBasic = ini.Get_Int(MOREQOL, "AITurretGunLimitBasic", 2);
		AITurretGunLimitMix = ini.Get_Int(MOREQOL, "AITurretGunLimitMix", 2);
		AITurretGunLimitNaval = ini.Get_Int(MOREQOL, "AITurretGunLimitNaval", 2);
		AIFlameTurretLimitBasic = ini.Get_Int(MOREQOL, "AITurretGunLimitNaval", 2);
		AIFlameTurretLimitMix = ini.Get_Int(MOREQOL, "AIFlameTurretLimitMix", 2);
		AIFlameTurretLimitNaval = ini.Get_Int(MOREQOL, "AIFlameTurretLimitNaval", 2);

		AITeslaLimitBasic = ini.Get_Int(MOREQOL, "AITeslaLimitBasic", 2);
		AITeslaLimitMix = ini.Get_Int(MOREQOL, "AITeslaLimitMix", 2);
		AITeslaLimitNaval = ini.Get_Int(MOREQOL, "AITeslaLimitNaval", 2);

		AIGapLimitBasic = ini.Get_Int(MOREQOL, "AIGapLimitBasic", 1);
		AIGapLimitMix = ini.Get_Int(MOREQOL, "AIGapLimitMix", 1);
		AIGapLimitNaval = ini.Get_Int(MOREQOL, "AIGapLimitNaval", 1);
		AINukeLimitBasic = ini.Get_Int(MOREQOL, "AINukeLimitBasic", 1);
		AINukeLimitMix = ini.Get_Int(MOREQOL, "AINukeLimitMix", 1);
		AINukeLimitNaval = ini.Get_Int(MOREQOL, "AINukeLimitNaval", 1);
		AIChronosphereLimitBasic = ini.Get_Int(MOREQOL, "AIChronosphereLimitBasic", 1);
		AIChronosphereLimitMix = ini.Get_Int(MOREQOL, "AIChronosphereLimitMix", 1);
		AIChronosphereLimitNaval = ini.Get_Int(MOREQOL, "AIChronosphereLimitNaval", 1);
		AIIronCurtainLimitBasic = ini.Get_Int(MOREQOL, "AIIronCurtainLimitBasic", 1);
		AIIronCurtainLimitMix = ini.Get_Int(MOREQOL, "AIIronCurtainLimitMix", 1);
		AIIronCurtainLimitNaval = ini.Get_Int(MOREQOL, "AIIronCurtainLimitNaval", 1);
		AIRepairBayLimitBasic = ini.Get_Int(MOREQOL, "AIRepairBayLimitBasic", 1);
		AIRepairBayLimitMix = ini.Get_Int(MOREQOL, "AIRepairBayLimitMix", 1);
		AIRepairBayLimitNaval = ini.Get_Int(MOREQOL, "AIRepairBayLimitNaval", 1);
		AIMaxBuildingsBasic = ini.Get_Int(MOREQOL, "AIMaxBuildingsBasic", 75);
		AIMaxBuildingsMix = ini.Get_Int(MOREQOL, "AIMaxBuildingsMix", 75);
		AIMaxBuildingsNaval = ini.Get_Int(MOREQOL, "AIMaxBuildingsNaval", 75);
		AIMaxTanksBasic = ini.Get_Int(MOREQOL, "AIMaxTanksBasic", 75);
		AIMaxTanksMix = ini.Get_Int(MOREQOL, "AIMaxTanksMix", 75);
		AIMaxTanksNaval = ini.Get_Int(MOREQOL, "AIMaxTanksNaval", 75);
		AIMaxNavalBasic = ini.Get_Int(MOREQOL, "AIMaxNavalBasic", 75);
		AIMaxNavalMix = ini.Get_Int(MOREQOL, "AIMaxNavalMix", 75);
		AIMaxNavalNaval = ini.Get_Int(MOREQOL, "AIMaxNavalNaval", 75);
		AIMaxInfantryBasic = ini.Get_Int(MOREQOL, "AIMaxInfantryBasic", 75);
		AIMaxInfantryMix = ini.Get_Int(MOREQOL, "AIMaxInfantryMix", 75);
		AIMaxAirBasic = ini.Get_Int(MOREQOL, "AIMaxAirBasic", 75);
		AIMaxAirMix = ini.Get_Int(MOREQOL, "AIMaxAirMix", 75);
		AIMaxAirNaval = ini.Get_Int(MOREQOL, "AIMaxAirNaval", 75);
		AIGroundUnitSlowDown = ini.Get_Int(MOREQOL, "AIGroundUnitSlowDown", 98);
		AIRefineryLimitOverwrite = ini.Get_Int(MOREQOL, "AIRefineryLimitOverwrite", 10);
		// AIBOOST 31.12: AITankRushReservePercent / AITankRushMinTanksBeforeExpansion
		// moved to STRATEGY_SETTINGS.INI [StrategySettings].

		AISpeedRush = ini.Get_Int(MOREQOL, "AISpeedRush", 0);
		AIDogHouseSpeed = ini.Get_Int(MOREQOL, "AIDogHouseSpeed", 1);
		AIBarracksSpeed = ini.Get_Int(MOREQOL, "AIBarracksSpeed", 1);
		AIWarFactorySpeed = ini.Get_Int(MOREQOL, "AIWarFactorySpeed", 1);
		AINavalSpeed = ini.Get_Int(MOREQOL, "AINavalSpeed", 1);
		AIHelipadSpeed = ini.Get_Int(MOREQOL, "AIHelipadSpeed", 4);
		AIAirStripSpeed = ini.Get_Int(MOREQOL, "AIAirStripSpeed", 4);
		AIAirdefenseSpeed = ini.Get_Int(MOREQOL, "AIAirdefenseSpeed", 12);
		AIFlameTurretSpeed = ini.Get_Int(MOREQOL, "AIFlameTurretSpeed", 16);
		AIGunTeslaSpeed =  ini.Get_Int(MOREQOL, "AIGunTeslaSpeed", 16);
		AIRepairBaySpeed = ini.Get_Int(MOREQOL, "AIRepairBaySpeed", 0);
		AIGapSpeed = ini.Get_Int(MOREQOL, "AIGapSpeed", 0);
		AINukeSpeed = ini.Get_Int(MOREQOL, "AINukeSpeed", 1);
		AIChronosphereSpeed = ini.Get_Int(MOREQOL, "AIChronosphereSpeed", 1);
		AIIronCurtainSpeed = ini.Get_Int(MOREQOL, "AIIronCurtainSpeed", 1);
		AIMaxBuildingsSpeed = ini.Get_Int(MOREQOL, "AIMaxBuildingsSpeed", 90);
		AIMaxTanksSpeed = ini.Get_Int(MOREQOL, "AIMaxTanksSpeed", 100);
		AIMaxNavalSpeed = ini.Get_Int(MOREQOL, "AIMaxNavalSpeed", 125);
		AIMaxInfantrySpeed = ini.Get_Int(MOREQOL, "AIMaxInfantrySpeed", 10);
		AIMaxAirSpeed = ini.Get_Int(MOREQOL, "AIMaxAirSpeed", 100);
		AIRefinerySpeed = ini.Get_Int(MOREQOL, "AIRefinerySpeed", 1);

		//Set all AI stuff to max
		IQSuperWeapons = 5;
		IQProduction = 5;
		IQGuardArea = 5;
		IQRepairSell = 5; 
		IQCrush = 5;
		IQScatter = 5;
		IQContentScan = 5;
		IQAircraft = 5;
		IQHarvester = 5;
		IQSellBack = 5;
		
		//This is a distance value on which a unit tries to find a alternate route.
		//If blocked area is closer then he tries to go around it.
		//If if bocked areda is further and its an unit that blocks it, we expect its gone when we are there.
		AStarImpassableCloseEnough = ini.Get_Int(MOREQOL, "AStarImpassableCloseEnough", 3);
		if (AStarImpassableCloseEnough < 1) { AStarImpassableCloseEnough = 1; }
		else if (AStarImpassableCloseEnough > 100) { AStarImpassableCloseEnough = 100; }
		else { AStarImpassableCloseEnough = 3; }

		//CFE stuff:
		AstarPathFindingEnabled = ini.Get_Int(MOREQOL, "AstarPathFindingEnabled", 1); // should not be in the .ini, pathfinding should not be disabled
		OOM_REPAIR = ini.Get_Int(MOREQOL, "OOM_REPAIR", 1);
		RallyPointsEnabled = ini.Get_Int(MOREQOL, "RallyPointsEnabled", 1);
		HarvesterQueueJumpingEnabled = ini.Get_Int(MOREQOL, "HarvesterQueueJumpingEnabled", 1);
		HarvesterLoadBalancing = ini.Get_Int(MOREQOL, "HarvesterLoadBalancing", 0);
		HarvesterOptimizeEnabled = ini.Get_Int(MOREQOL, "HarvesterOptimizeEnabled", 1);
		AttackMoveCommandAllowed = ini.Get_Int(MOREQOL, "AttackMoveCommandAllowed", 1);
		ChronoTankAttackMoveCommandAllowed = ini.Get_Int(MOREQOL, "ChronoTankAttackMoveCommandAllowed", 1);
		QmoveLoopsAllowed = ini.Get_Int(MOREQOL, "QmoveLoopsAllowed", 1);
		AirQMoveAllowed = ini.Get_Int(MOREQOL, "AirQMoveAllowed", 1);
		AirQRecallAllowed = ini.Get_Int(MOREQOL, "AirQRecallAllowed", 1);
		SmarterAircraftsEnabled = ini.Get_Int(MOREQOL, "SmarterAircraftsEnabled", 1);
		SmarterRepairBaysEnabled = ini.Get_Int(MOREQOL, "SmarterRepairBaysEnabled", 1);
		BetterOreGrowthEnabled = ini.Get_Int(MOREQOL, "BetterOreGrowthEnabled", 1);
		OreIndexBugFixEnabled = ini.Get_Int(MOREQOL, "OreIndexBugFixEnabled", 1);
		GemOverLoadFixEnabled = ini.Get_Int(MOREQOL, "GemOverLoadFixEnabled", 1);
		EnableInaccuracyBugfix = ini.Get_Int(MOREQOL, "EnableInaccuracyBugfix", 1);
		EnableWideSupers = ini.Get_Int(MOREQOL, "EnableWideSupers", 0);
		EnableQuickSupers = ini.Get_Int(MOREQOL, "EnableQuickSupers", 0);
		EnableSmarterChrono = ini.Get_Int(MOREQOL, "EnableSmarterChrono", 0);
		EnableTimeQuakeFix = ini.Get_Int(MOREQOL, "EnableTimeQuakeFix", 0);
		EnableSharedChronoDisasterOdds = ini.Get_Int(MOREQOL, "EnableSharedChronoDisasterOdds", 0);
		WallsAlwaysHaveFullCost = ini.Get_Int(MOREQOL, "WallsAlwaysHaveFullCost", 1);
		EnableCumulativeTimelineDamage = ini.Get_Int(MOREQOL, "EnableCumulativeTimelineDamage", 1);
		EnableLongGapFix = ini.Get_Int(MOREQOL, "EnableLongGapFix", 1);
		EnableMIGAmmoFudge = ini.Get_Int(MOREQOL, "EnableMIGAmmoFudge", 1);
		EnableBuildingCaptureAnnouncements = ini.Get_Int(MOREQOL, "EnableBuildingCaptureAnnouncements", 1);
		EnableSmarterSonar = ini.Get_Int(MOREQOL, "EnableSmarterSonar", 1);
		EnableNewSkirmishAI = ini.Get_Int(MOREQOL, "EnableNewSkirmishAI", 0);
		EnableVeterancy = ini.Get_Int(MOREQOL, "EnableVeterancy", 2);
		EnableTanyaGuard = ini.Get_Int(MOREQOL, "EnableTanyaGuard", 1);
		SafeSabotage = ini.Get_Int(MOREQOL, "SafeSabotage", 1);
		HarvyQueueJumpCutoff = ini.Get_Int(MOREQOL, "HarvyQueueJumpCutoff", 4);
		HarvyOptimizeUnloadWaitWeight = ini.Get_Int(MOREQOL, "HarvyOptimizeUnloadWaitWeight", 6);
		HarvyOptimizeThrashingCutoff = ini.Get_Int(MOREQOL, "HarvyOptimizeThrashingCutoff", 5);
		HarvyOptimizeThrashingNumerator = ini.Get_Int(MOREQOL, "HarvyOptimizeThrashingNumerator", 2);
		HarvyOptimizeThrashingDenominator = ini.Get_Int(MOREQOL, "HarvyOptimizeThrashingDenominator", 3);
		HarvyOptimizeThrashingWeight = ini.Get_Int(MOREQOL, "HarvyOptimizeThrashingWeight", 4);
		HarvyOptimizeCommunalismNumerator = ini.Get_Int(MOREQOL, "HarvyOptimizeCommunalismNumerator", 9);
		HarvyOptimizeCommunalismDenominator = ini.Get_Int(MOREQOL, "HarvyOptimizeCommunalismDenominator", 4);
		HarvyOptimizeCommunalismWeight = ini.Get_Int(MOREQOL, "HarvyOptimizeCommunalismWeight", 13);
		OreGrowthScale = ini.Get_Int(MOREQOL, "OreGrowthScale", 1);
		OreToGemPromotionSlowFactor = ini.Get_Int(MOREQOL, "OreToGemPromotionSlowFactor", 8);
		WallBuildLength = ini.Get_Int(MOREQOL, "WallBuildLength", 5);
		if (WallBuildLength > 9) {
			WallBuildLength = 9;
		}
		if (WallBuildLength < 1) {
			WallBuildLength = 1;
		}
		InverseBuildingPreviewMode = ini.Get_Int(MOREQOL, "InverseBuildingPreviewMode", 2);
		if (InverseBuildingPreviewMode < 1 || InverseBuildingPreviewMode > 2) {
			InverseBuildingPreviewMode = 0;
		}
		BuildingGapOffset = ini.Get_Int(MOREQOL, "BuildingGapOffset", 0);
		OreCapacityOffset = ini.Get_Int(MOREQOL, "OreCapacityOffset", 0);
		SharedChronoDisasterOdds = ini.Get_Int(MOREQOL, "SharedChronoDisasterOdds", 20);

	}

	//By Bast75, make sure its not overwritten
	if (EngineerInstantCapture) {
		EngineerDamage = 0;
		EngineerCaptureLevel = 100;
	} else {
		// AIBoost 25.12: EngineerInstantCapture=false must really restore the vanilla
		// engineer rules. General() runs for RULES.INI/AFTRMATH.INI before AIBOOST.INI
		// while the compiled default (true) is still in effect, which zeroes
		// EngineerDamage and sets EngineerCaptureLevel=100 above. Without this else
		// the flag in AIBOOST.INI would have no effect (capture stays instant).
		EngineerDamage = (fixed)1 / (fixed)3;
		EngineerCaptureLevel = ConditionRed;
	}
	IsChronoKill = ChronoKillsCargo; //also overwrite with AIBoost settings.

	return(GeneralDone);
	//return(false);
}


/***********************************************************************************************
 * RulesClass::MPlayer -- Fetch and process the multiplayer default settings.                  *
 *                                                                                             *
 *    This is used to set the default settings for the multiplayer system.                     *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the INI database.                                            *
 *                                                                                             *
 * OUTPUT:  bool; Was the multiplayer default override section found and processed?            *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   08/08/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool RulesClass::MPlayer(CCINIClass & ini)
{
	static char const * const MPLAYER = "MultiplayerDefaults";
	if (ini.Is_Present(MPLAYER)) {
		MPDefaultMoney = ini.Get_Int(MPLAYER, "Money", MPDefaultMoney);
		MPMaxMoney = ini.Get_Int(MPLAYER, "MaxMoney", MPMaxMoney);
		IsMPShadowGrow = ini.Get_Bool(MPLAYER, "ShadowGrow", IsMPShadowGrow);
		IsMPBasesOn = ini.Get_Bool(MPLAYER, "Bases", IsMPBasesOn);
		IsMPTiberiumGrow = ini.Get_Bool(MPLAYER, "OreGrows", IsMPTiberiumGrow);
		IsMPCrates = ini.Get_Bool(MPLAYER, "Crates", IsMPCrates);
		IsMPCaptureTheFlag = ini.Get_Bool(MPLAYER, "CaptureTheFlag", IsMPCaptureTheFlag);
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * RulesClass::Recharge -- Process the super weapon recharge statistics.                       *
 *                                                                                             *
 *    Use this to set the recharge times for the various super weapons available.              *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the database.                                                *
 *                                                                                             *
 * OUTPUT:  bool; Was the recharge section found and processed?                                *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   08/08/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool RulesClass::Recharge(CCINIClass & ini)
{
	static char const * const RECHARGE = "Recharge";
	if (ini.Is_Present(RECHARGE)) {
		SonarTime = ini.Get_Fixed(RECHARGE, "Sonar", SonarTime);
		ChronoTime = ini.Get_Fixed(RECHARGE, "Chrono", ChronoTime);
		ParaBombTime = ini.Get_Fixed(RECHARGE, "ParaBomb", ParaBombTime);
		ParaInfantryTime = ini.Get_Fixed(RECHARGE, "Paratrooper", ParaInfantryTime);
		SpyTime = ini.Get_Fixed(RECHARGE, "SpyPlane", SpyTime);
		IronCurtainTime = ini.Get_Fixed(RECHARGE, "IronCurtain", IronCurtainTime);
		GPSTime = ini.Get_Fixed(RECHARGE, "GPS", GPSTime);
		NukeTime = ini.Get_Fixed(RECHARGE, "Nuke", NukeTime);
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * RulesClass::Heap_Maximums -- Fetch and process the heap override values.                    *
 *                                                                                             *
 *    This fetches the maximum heap sizes from the database specified. The heaps will be       *
 *    initialized by this routine as indicated.                                                *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the INI database.                                            *
 *                                                                                             *
 * OUTPUT:  bool; Was the maximum section found and processed?                                 *
 *                                                                                             *
 * WARNINGS:   This process is catastrophic to any data currently existing in the heaps        *
 *             modified. This should only be processed during the game initialization stage.   *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   08/08/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool RulesClass::Heap_Maximums(CCINIClass & ini)
{
	/*
	**	Heap maximum values.
	*/
	static char const * const MAXIMUMS = "Maximums";
	if (ini.Is_Present(MAXIMUMS)) {
		MaxPlayers = ini.Get_Int(MAXIMUMS, "Players", MaxPlayers);
		AircraftMax = ini.Get_Int(MAXIMUMS, "Aircraft", AircraftMax);
		AnimMax = ini.Get_Int(MAXIMUMS, "Anim", AnimMax);
		BuildingMax = ini.Get_Int(MAXIMUMS, "Building", BuildingMax);
		BulletMax = ini.Get_Int(MAXIMUMS, "Bullet", BulletMax);
		FactoryMax = ini.Get_Int(MAXIMUMS, "Factory", FactoryMax);
		InfantryMax = ini.Get_Int(MAXIMUMS, "Infantry", InfantryMax);
		OverlayMax = ini.Get_Int(MAXIMUMS, "Overlay", OverlayMax);
		SmudgeMax = ini.Get_Int(MAXIMUMS, "Smudge", SmudgeMax);
		TeamMax = ini.Get_Int(MAXIMUMS, "Team", TeamMax);
		TeamTypeMax = ini.Get_Int(MAXIMUMS, "TeamType", TeamTypeMax);
		TemplateMax = ini.Get_Int(MAXIMUMS, "Template", TemplateMax);
		TerrainMax = ini.Get_Int(MAXIMUMS, "Terrain", TerrainMax);
		TriggerMax = ini.Get_Int(MAXIMUMS, "Trigger", TriggerMax);
		UnitMax = ini.Get_Int(MAXIMUMS, "Unit", UnitMax);
		VesselMax = ini.Get_Int(MAXIMUMS, "Vessel", VesselMax);
		ProjectileMax = ini.Get_Int(MAXIMUMS, "Projectile", ProjectileMax);
		WeaponMax = ini.Get_Int(MAXIMUMS, "Weapon", WeaponMax);
		WarheadMax = ini.Get_Int(MAXIMUMS, "Warhead", WarheadMax);
		TrigTypeMax = ini.Get_Int(MAXIMUMS, "TrigType", TrigTypeMax);
	}

	/*
	**	Special case: double maximum animations to accomodate lots of action
	*/
	AnimMax = max(AnimMax, 200);

	/*
	**	Any heaps that use the maximums that were just loaded, must
	**	be initialized as necessary.
	*/
	Warheads.Set_Heap(WarheadMax);
	new WarheadTypeClass("SA");
	new WarheadTypeClass("HE");
	new WarheadTypeClass("AP");
	new WarheadTypeClass("Fire");
	new WarheadTypeClass("HollowPoint");
	new WarheadTypeClass("Super");
	new WarheadTypeClass("Organic");
	new WarheadTypeClass("Nuke");
#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
	new WarheadTypeClass("Mechanical");
#endif

	Weapons.Set_Heap(WeaponMax);
	new WeaponTypeClass("Colt45");
	new WeaponTypeClass("ZSU-23");
	new WeaponTypeClass("Vulcan");
	new WeaponTypeClass("Maverick");
	new WeaponTypeClass("Camera");
	new WeaponTypeClass("FireballLauncher");
	new WeaponTypeClass("Sniper");
	new WeaponTypeClass("ChainGun");
	new WeaponTypeClass("Pistol");
	new WeaponTypeClass("M1Carbine");
	new WeaponTypeClass("Dragon");
	new WeaponTypeClass("Hellfire");
	new WeaponTypeClass("Grenade");
	new WeaponTypeClass("75mm");
	new WeaponTypeClass("90mm");
	new WeaponTypeClass("105mm");
	new WeaponTypeClass("120mm");
	new WeaponTypeClass("TurretGun");
	new WeaponTypeClass("MammothTusk");
	new WeaponTypeClass("155mm");
	new WeaponTypeClass("M60mg");
	new WeaponTypeClass("Napalm");
	new WeaponTypeClass("TeslaZap");
	new WeaponTypeClass("Nike");
	new WeaponTypeClass("8Inch");
	new WeaponTypeClass("Stinger");
	new WeaponTypeClass("TorpTube");
	new WeaponTypeClass("2Inch");
	new WeaponTypeClass("DepthCharge");
	new WeaponTypeClass("ParaBomb");
	new WeaponTypeClass("DogJaw");
	new WeaponTypeClass("Heal");
	new WeaponTypeClass("SCUD");
	new WeaponTypeClass("Flamer");
	new WeaponTypeClass("RedEye");

#ifdef FIXIT_ANTS
	new WeaponTypeClass("Mandible");
#endif

#ifdef FIXIT_CSII	//	checked - ajw 9/28/98
	new WeaponTypeClass("PortaTesla");
	new WeaponTypeClass("GoodWrench");
	new WeaponTypeClass("SubSCUD");
	new WeaponTypeClass("TTankZap");
	new WeaponTypeClass("APTusk");
	new WeaponTypeClass("Democharge");
#endif
#ifdef FIXIT_CARRIER	//	checked - ajw 9/28/98
	new WeaponTypeClass("AirAssault");
#endif

	return(true);
}


/***********************************************************************************************
 * RulesClass::AI -- Processes the AI control constants from the database.                     *
 *                                                                                             *
 *    This will examine the database specified and set the AI override values accordingly.     *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the INI database that holds the AI overrides.                *
 *                                                                                             *
 * OUTPUT:  bool; Was the AI section found and processed?                                      *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   08/08/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool RulesClass::AI(CCINIClass & ini)
{
	static char const * const AI = "AI";
	if (ini.Is_Present(AI)) {
		AttackInterval = ini.Get_Fixed(AI, "AttackInterval", AttackInterval);
		AttackDelay = ini.Get_Fixed(AI, "AttackDelay", AttackDelay);
		PatrolTime = ini.Get_Fixed(AI, "PatrolScan", PatrolTime);
		RepairThreshhold = ini.Get_Int(AI, "CreditReserve", RepairThreshhold);
		PathDelay = ini.Get_Fixed(AI, "PathDelay", PathDelay);
		TiberiumShortScan = ini.Get_Lepton(AI, "OreNearScan", TiberiumShortScan);
		TiberiumLongScan = ini.Get_Lepton(AI, "OreFarScan", TiberiumLongScan);
		AutocreateTime = ini.Get_Fixed(AI, "AutocreateTime", AutocreateTime);
		InfantryReserve = ini.Get_Int(AI, "InfantryReserve", InfantryReserve);
		InfantryBaseMult = ini.Get_Int(AI, "InfantryBaseMult", InfantryBaseMult);
		PowerSurplus = ini.Get_Int(AI, "PowerSurplus", PowerSurplus);
		BaseSizeAdd = ini.Get_Int(AI, "BaseSizeAdd", BaseSizeAdd);
		RefineryRatio = ini.Get_Fixed(AI, "RefineryRatio", RefineryRatio);
		RefineryLimit = ini.Get_Int(AI, "RefineryLimit", RefineryLimit);
		BarracksRatio = ini.Get_Fixed(AI, "BarracksRatio", BarracksRatio);
		BarracksLimit = ini.Get_Int(AI, "BarracksLimit", BarracksLimit);
		WarRatio = ini.Get_Fixed(AI, "WarRatio", WarRatio);
		WarLimit = ini.Get_Int(AI, "WarLimit", WarLimit);
		DefenseRatio = ini.Get_Fixed(AI, "DefenseRatio", DefenseRatio);
		DefenseLimit = ini.Get_Int(AI, "DefenseLimit", DefenseLimit);
		AARatio = ini.Get_Fixed(AI, "AARatio", AARatio);
		AALimit = ini.Get_Int(AI, "AALimit", AALimit);
		TeslaRatio = ini.Get_Fixed(AI, "TeslaRatio", TeslaRatio);
		TeslaLimit = ini.Get_Int(AI, "TeslaLimit", TeslaLimit);
		HelipadRatio = ini.Get_Fixed(AI, "HelipadRatio", HelipadRatio);
		HelipadLimit = ini.Get_Int(AI, "HelipadLimit", HelipadLimit);
		AirstripRatio = ini.Get_Fixed(AI, "AirstripRatio", AirstripRatio);
		AirstripLimit = ini.Get_Int(AI, "AirstripLimit", AirstripLimit);
		IsCompEasyBonus = ini.Get_Bool(AI, "CompEasyBonus", IsCompEasyBonus);
		IsComputerParanoid = ini.Get_Bool(AI, "Paranoid", IsComputerParanoid);
		PowerEmergencyFraction = ini.Get_Fixed(AI, "PowerEmergency", PowerEmergencyFraction);
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * RulesClass::Powerups -- Process the powerup values from the database.                       *
 *                                                                                             *
 *    This will examine the database and initialize the powerup override values accordingly.   *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the INI database the the powerup values are to be            *
 *                   initialized from.                                                         *
 *                                                                                             *
 * OUTPUT:  bool; Was the powerup section found and processed?                                 *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   08/08/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool RulesClass::Powerups(CCINIClass & ini)
{
	static char const * const POWERUPS = "Powerups";
	if (ini.Is_Present(POWERUPS)) {
		for (CrateType crate = CRATE_FIRST; crate < CRATE_COUNT; crate++) {
			char buffer[128];
			if (ini.Get_String(POWERUPS, CrateNames[crate], "0,NONE", buffer, sizeof(buffer))) {

				/*
				**	Share odds.
				*/
				char * token = strtok(buffer, ",");
				if (token) {
					strtrim(token);
					CrateShares[crate] = atoi(token);
				}

				/*
				**	Animation to use.
				*/
				token = strtok(NULL, ",");
				if (token) {
					strtrim(token);
					CrateAnims[crate] = Anim_From_Name(token);
				}

				/*
				**	Optional data number.
				*/
				token = strtok(NULL, ",");
				if (token != NULL) {
					if (strpbrk(token, ".%") != NULL) {
						CrateData[crate] = fixed(token) * 256;
					} else {
						strtrim(token);
						CrateData[crate] = atoi(token);
					}
				}
			}
		}
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * RulesClass::Land_Types -- Inits the land type values.                                       *
 *                                                                                             *
 *    This will set the land movement attributes from the database specified.                  *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the database that has the land value overrides.              *
 *                                                                                             *
 * OUTPUT:  bool; Was the land type sections found and processed?                              *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   08/08/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool RulesClass::Land_Types(CCINIClass & ini)
{
	/*
	**	Fetch the movement characteristic data for terrain types.
	*/
	for (LandType land = LAND_FIRST; land < LAND_COUNT; land++) {
		static char const * _lands[LAND_COUNT] = {
			"Clear",
			"Road",
			"Water",
			"Rock",
			"Wall",
			"Ore",
			"Beach",
			"Rough",
			"River"
		};

		GroundType * gptr = &Ground[land];

		if (ini.Is_Present(_lands[land])) {
			gptr->Cost[SPEED_FOOT] = ini.Get_Fixed(_lands[land], "Foot", 1);
			gptr->Cost[SPEED_TRACK] = ini.Get_Fixed(_lands[land], "Track", 1);
			gptr->Cost[SPEED_WHEEL] = ini.Get_Fixed(_lands[land], "Wheel", 1);
			gptr->Cost[SPEED_WINGED] = fixed(1);
			gptr->Cost[SPEED_FLOAT] = ini.Get_Fixed(_lands[land], "Float", 1);
			gptr->Build = ini.Get_Bool(_lands[land], "Buildable", false);
		}
	}
	return(true);
}


/***********************************************************************************************
 * RulesClass::Themes -- Fetches the theme control values from the INI database.               *
 *                                                                                             *
 *    The musical theme availability is controlled by the scenario and the player's house      *
 *    choice. These controls can be specified in the theme control section of the INI          *
 *    database.                                                                                *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the INI database to process.                                 *
 *                                                                                             *
 * OUTPUT:  bool; Was the theme section found and processed?                                   *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   08/11/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool RulesClass::Themes(CCINIClass & ini)
{
	static char const * const THEMECONTROL = "ThemeControl";

	if (ini.Is_Present(THEMECONTROL)) {
		for (ThemeType theme = THEME_FIRST; theme < THEME_COUNT; theme++) {
			if (ini.Is_Present(THEMECONTROL, Theme.Base_Name(theme))) {

				char buffer[128];
				int scen = 1;
				int owners = HOUSEF_ALLIES | HOUSEF_SOVIET | HOUSEF_OTHERS;

				ini.Get_String(THEMECONTROL, Theme.Base_Name(theme), "", buffer, sizeof(buffer));
				char const * token = strtok(buffer, ",");
				if (token != NULL) {
					scen = atoi(token);
				}

				token = strtok(NULL, ",");
				if (token != NULL) {
					owners = Owner_From_Name(token);
				}

				Theme.Set_Theme_Data(theme, scen, owners);
			}
		}
		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * RulesClass::IQ -- Fetches the IQ control values from the INI database.                      *
 *                                                                                             *
 *    This will scan the database specified and retrieve the IQ control values from it. These  *
 *    IQ control values are what gives the IQ rating meaning. It fundimentally controls how    *
 *    the computer behaves.                                                                    *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the INI database to read the IQ controls from.               *
 *                                                                                             *
 * OUTPUT:  bool; Was the IQ section found and processed?                                      *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   08/11/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool RulesClass::IQ(CCINIClass & ini)
{
	static char const * const IQCONTROL = "IQ";
	if (ini.Is_Present(IQCONTROL)) {
		MaxIQ = ini.Get_Int(IQCONTROL, "MaxIQLevels", MaxIQ);
		IQSuperWeapons = ini.Get_Int(IQCONTROL, "SuperWeapons", IQSuperWeapons);
		IQProduction = ini.Get_Int(IQCONTROL, "Production", IQProduction);
		IQGuardArea = ini.Get_Int(IQCONTROL, "GuardArea", IQGuardArea);
		IQRepairSell = ini.Get_Int(IQCONTROL, "RepairSell", IQRepairSell);
		IQCrush = ini.Get_Int(IQCONTROL, "AutoCrush", IQCrush);
		IQScatter = ini.Get_Int(IQCONTROL, "Scatter", IQScatter);
		IQContentScan = ini.Get_Int(IQCONTROL, "ContentScan", IQContentScan);
		IQAircraft = ini.Get_Int(IQCONTROL, "Aircraft", IQAircraft);
		IQHarvester = ini.Get_Int(IQCONTROL, "Harvester", IQHarvester);
		IQSellBack = ini.Get_Int(IQCONTROL, "SellBack", IQSellBack);

		return(true);
	}
	return(false);
}


/***********************************************************************************************
 * RulesClass::Objects -- Fetch all the object characteristic values.                          *
 *                                                                                             *
 *    This will parse the specified INI database and fetch all the object characteristic       *
 *    values specified therein.                                                                *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the ini database to scan.                                    *
 *                                                                                             *
 * OUTPUT:  none                                                                               *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/10/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool RulesClass::Objects(CCINIClass & ini)
{
	/*
	**	Fetch the game object values from the rules file.
	*/
	for (int index = 0; index < Warheads.Count(); index++) {
		Warheads.Ptr(index)->Read_INI(ini);
	}

	for (int proj = 0; proj < BulletTypes.Count(); proj++) {
		BulletTypes.Ptr(proj)->Read_INI(ini);
	}

	for (int windex = 0; windex < Weapons.Count(); windex++) {
		Weapons.Ptr(windex)->Read_INI(ini);
	}

	for (int uindex = 0; uindex < UnitTypes.Count(); uindex++) {
		UnitTypes.Ptr(uindex)->Read_INI(ini);
	}

	for (int iindex = 0; iindex < InfantryTypes.Count(); iindex++) {
		InfantryTypes.Ptr(iindex)->Read_INI(ini);
	}

	for (int vindex = 0; vindex < VesselTypes.Count(); vindex++) {
		VesselTypes.Ptr(vindex)->Read_INI(ini);
	}

	for (int aindex = 0; aindex < AircraftTypes.Count(); aindex++) {
		AircraftTypes.Ptr(aindex)->Read_INI(ini);
	}

	for (int bindex = 0; bindex < BuildingTypes.Count(); bindex++) {
		BuildingTypes.Ptr(bindex)->Read_INI(ini);
	}

	/*
	**	Fetch the house attribute override values.
	*/
	for (HousesType house = HOUSE_FIRST; house < HOUSE_COUNT; house++) {
		HouseTypeClass::As_Reference(house).Read_INI(ini);
	}

	/*
	**	Fetch the mission control values.
	*/
	for (MissionType mission = MISSION_FIRST; mission < MISSION_COUNT; mission++) {
		MissionControlClass * miss = &MissionControl[mission];
		miss->Mission = mission;
		miss->Read_INI(ini);
	}

	return(true);
}


/***********************************************************************************************
 * RulesClass::Difficulty -- Fetch the various difficulty group settings.                      *
 *                                                                                             *
 *    This routine is used to fetch the various group settings for the difficulty levels.      *
 *                                                                                             *
 * INPUT:   ini   -- Reference to the INI database that has the difficulty setting values.     *
 *                                                                                             *
 * OUTPUT:  bool; Was the difficulty section found and processed.                              *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   09/10/1996 JLB : Created.                                                                 *
 *=============================================================================================*/
bool RulesClass::Difficulty(CCINIClass & ini)
{
#if 0
	Difficulty_Get(ini, Diff[DIFF_EASY], "Easy");
	Difficulty_Get(ini, Diff[DIFF_NORMAL], "Normal");
	Difficulty_Get(ini, Diff[DIFF_HARD], "Difficult");
#endif
	return(true);
}


/***********************************************************************************************
 * Is_MCV_Deploy -- Check if MCV can be deployed.                                              *
 *                                                                                             *
 *    This routine is used to check if the Construction Yard can revert back into an MCV.      *
 *    It allows the special variables to override anything set by the rules.                   *
 *                                                                                             *
 * INPUT:   none                                                                               *
 *                                                                                             *
 * OUTPUT:  bool; Can the Construction Yard revert back into an MCV.                           *
 *                                                                                             *
 * WARNINGS:   none                                                                            *
 *                                                                                             *
 * HISTORY:                                                                                    *
 *   10/24/2019 SKY : Created.                                                                 *
 *=============================================================================================*/
bool Is_MCV_Deploy()
{
	return Special.UseMCVDeploy ? Special.IsMCVDeploy : Rule.IsMCVDeploy;
}
