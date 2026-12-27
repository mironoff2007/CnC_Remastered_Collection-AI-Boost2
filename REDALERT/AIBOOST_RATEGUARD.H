//
// AIBoost service-rate guard
//
// InstanceServerG keeps the global "service rate" (ticks per second of the
// simulation pacing thread) in a pair of globals set by
// Set_Current_Service_Rate / read by Get_Current_Service_Rate.
//
// On 27.12 the engine requested service_rate = 0 during map start. Several
// game objects snapshot the getter into a field (this+0xC40) in their
// constructor and later compute 1000 / field and 30000 / field on the pacing
// thread, so a zero snapshot raises INT_DIVIDE_BY_ZERO (0xC0000094) at
// InstanceServerG.exe+0x1C6A4A right after INSTANCE START.
//
// The engine can call the setter with 0 BEFORE the mod DLL is loaded (so the
// global is already 0 when the object constructor runs). Therefore clamping
// only the setter is not enough: the getter must also never return 0, and the
// pacing tick itself repairs a stale zero snapshot before dividing.
//
// Installed once after the logger is ready (AIBOOST_LOG.CPP).
//

#ifndef AIBOOST_RATEGUARD_H
#define AIBOOST_RATEGUARD_H

// Installs the detours. Safe to call more than once; only the first call acts.
void AIBoostRateGuard_Install(void);

#endif // AIBOOST_RATEGUARD_H
