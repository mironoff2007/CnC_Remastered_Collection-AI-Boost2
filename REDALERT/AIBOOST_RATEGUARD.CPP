//
// AIBoost service-rate guard - implementation.
//
// Hooks three InstanceServerG.exe functions (x86, fixed image base 0x400000):
//
//   RVA 0x5107D0  Set_Current_Service_Rate(int rate)  __cdecl
//       Clamps a bad request (0 / negative / > 1000) before the engine stores
//       it in the pacing globals.
//
//   RVA 0x510670  Get_Current_Service_Rate()           __cdecl
//       Returns the global rate, but never 0. Engine startup can set the global
//       to 0 before this DLL is loaded; every constructor that snapshots the
//       getter (this+0xC40) would otherwise cache that 0.
//
//   RVA 0x1C6A30  PacingTicks(...)                     __thiscall
//       First thing it does (when this+0x1BB1 is set) is
//           idiv 1000  / [this+0xC40]
//           div  [this+0xC18] / quotient
//       and 30000 / [this+0xC40] a few instructions later. Repair a stale
//       zero snapshot in place before calling the original.
//
// Each hook is a 5-byte E9 jump over the first complete instructions; the
// trampoline replays those instructions and returns with an absolute
// push/ret jump (no +-2GB restriction on the trampoline address).
//

#include "AIBOOST_RATEGUARD.H"
#include "AIBOOST_LOG.H"

#include <windows.h>
#include <cstring>

namespace {

const DWORD kRvaSetRate    = 0x005107D0;
const DWORD kRvaGetRate    = 0x00510670;
const DWORD kRvaPacingTick = 0x001C6A30;

// Values the engine treats as "no usable rate" get replaced with this.
// 18 is what the earlier ad-hoc RateGuard experiment used; it is a valid
// divisor (1000/18 = 55, 30000/18 = 1666).
const int kDefaultRate = 18;
const int kMinRate     = 1;
const int kMaxRate     = 1000;	// 1000/rate would become 0 above this

// Field offsets inside the instance/session object.
const unsigned int kOffPacingEnabled = 0x1BB1;
const unsigned int kOffCachedRate    = 0x0C40;

typedef void (__cdecl *SetRateFn)(int rate);
typedef int  (__cdecl *GetRateFn)(void);
typedef int  (__thiscall *PacingTickFn)(void *self, int arg);

SetRateFn    s_origSetRate    = NULL;
GetRateFn    s_origGetRate    = NULL;
PacingTickFn s_origPacingTick = NULL;

volatile LONG s_installed = 0;
volatile LONG s_loggedSet = 0;
volatile LONG s_loggedGet = 0;
volatile LONG s_loggedPacing = 0;

int ClampRate(int rate)
{
	if (rate < kMinRate) return kDefaultRate;
	if (rate > kMaxRate) return kMaxRate;
	return rate;
}

void __cdecl DetourSetRate(int rate)
{
	int fixed = ClampRate(rate);
	if (fixed != rate) {
		if (InterlockedExchange(&s_loggedSet, 1) == 0) {
			AILog.Warn(AI_MOD_DLL,
				"RateGuard: Set_Current_Service_Rate(%d) -> %d (pacing computes 1000/rate and 30000/rate)",
				rate, fixed);
		}
	}
	if (s_origSetRate != NULL) {
		s_origSetRate(fixed);
	}
}

int __cdecl DetourGetRate(void)
{
	int rate = (s_origGetRate != NULL) ? s_origGetRate() : 0;
	if (rate < kMinRate || rate > kMaxRate) {
		int fixed = ClampRate(rate);
		if (InterlockedExchange(&s_loggedGet, 1) == 0) {
			AILog.Warn(AI_MOD_DLL,
				"RateGuard: Get_Current_Service_Rate() returned %d -> %d (constructor snapshot protected)",
				rate, fixed);
		}
		return fixed;
	}
	return rate;
}

// __fastcall mirrors __thiscall at the ABI level for this signature:
// ecx = this, (edx unused), third arg on the stack, callee pops the stack arg.
int __fastcall DetourPacingTick(void *self, void * /*unusedEdx*/, int arg)
{
	if (self != NULL &&
		*reinterpret_cast<volatile unsigned char *>(static_cast<char *>(self) + kOffPacingEnabled) != 0) {
		volatile int *cached = reinterpret_cast<volatile int *>(static_cast<char *>(self) + kOffCachedRate);
		if (*cached < kMinRate || *cached > kMaxRate) {
			int old = *cached;
			*cached = ClampRate(old);
			if (InterlockedExchange(&s_loggedPacing, 1) == 0) {
				AILog.Warn(AI_MOD_DLL,
					"RateGuard: pacing tick repaired stale cached service_rate %d -> %d (this=%p)",
					old, *cached, self);
			}
		}
	}
	if (s_origPacingTick == NULL) {
		return 0;
	}
	return s_origPacingTick(self, arg);
}

// ---------------------------------------------------------------------------
// Minimal x86 detour helper
// ---------------------------------------------------------------------------

// Writes an absolute jump (push imm32; ret) to 'destination'.
void EmitAbsJump(unsigned char *&out, void *destination)
{
	DWORD addr = reinterpret_cast<DWORD>(destination);
	*out++ = 0x68;						// push imm32
	memcpy(out, &addr, sizeof(addr));
	out += sizeof(addr);
	*out++ = 0xC3;						// ret
}

// Installs a jump from 'target' to 'detour', copying 'patchLen' complete
// original instruction bytes into a fresh executable trampoline.
bool InstallJumpHook(void *target, void *detour, size_t patchLen,
		const char *name, void **trampolineOut)
{
	if (target == NULL || detour == NULL || patchLen < 5) {
		return false;
	}

	unsigned char *trampoline = static_cast<unsigned char *>(
		VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
	if (trampoline == NULL) {
		AILog.Error(AI_MOD_DLL, "RateGuard: VirtualAlloc failed for %s trampoline (err=%lu)",
			name, (unsigned long)GetLastError());
		return false;
	}

	// Replay the overwritten bytes, then jump back to the instruction after them.
	unsigned char *out = trampoline;
	memcpy(out, target, patchLen);
	out += patchLen;
	EmitAbsJump(out, static_cast<unsigned char *>(target) + patchLen);

	// Patch the target with E9 rel32 + NOP padding.
	DWORD oldProtect = 0;
	if (!VirtualProtect(target, patchLen, PAGE_EXECUTE_READWRITE, &oldProtect)) {
		AILog.Error(AI_MOD_DLL, "RateGuard: VirtualProtect failed for %s target=%p (err=%lu)",
			name, target, (unsigned long)GetLastError());
		VirtualFree(trampoline, 0, MEM_RELEASE);
		return false;
	}

	unsigned char *t = static_cast<unsigned char *>(target);
	t[0] = 0xE9;
	DWORD rel = static_cast<DWORD>(reinterpret_cast<unsigned char *>(detour) - (t + 5));
	memcpy(t + 1, &rel, sizeof(rel));
	for (size_t i = 5; i < patchLen; ++i) {
		t[i] = 0x90;
	}

	DWORD dummy = 0;
	VirtualProtect(target, patchLen, oldProtect, &dummy);
	FlushInstructionCache(GetCurrentProcess(), target, patchLen);

	*trampolineOut = trampoline;
	return true;
}

void LogBytes(const char *what, const unsigned char *p, size_t n)
{
	char buf[3 * 16 + 1];
	size_t pos = 0;
	for (size_t i = 0; i < n && pos + 3 < sizeof(buf); ++i) {
		pos += (size_t)_snprintf_s(buf + pos, sizeof(buf) - pos, _TRUNCATE, "%02X ", p[i]);
	}
	AILog.Error(AI_MOD_DLL, "RateGuard: %s signature mismatch: %s", what, buf);
}

} // namespace

void AIBoostRateGuard_Install(void)
{
	if (InterlockedExchange(&s_installed, 1) != 0) {
		return;
	}

	unsigned char *base = reinterpret_cast<unsigned char *>(GetModuleHandleA(NULL));
	if (base == NULL) {
		AILog.Error(AI_MOD_DLL, "RateGuard: GetModuleHandle(NULL) failed");
		return;
	}

	unsigned char *setRate    = base + kRvaSetRate;
	unsigned char *getRate    = base + kRvaGetRate;
	unsigned char *pacingTick = base + kRvaPacingTick;

	// Verify the expected prologues before patching (guards against a different
	// game build; fixed image base means RVAs stay valid).
	//   Set : 55 8B EC 83 EC 20            push ebp; mov ebp,esp; sub esp,20h
	//   Get : A1 xx xx xx xx C3            mov eax,[global]; ret
	//   Tick: 55 8B EC 83 EC 20 53 57      push ebp; mov ebp,esp; sub esp,20h; push ebx; push edi
	static const unsigned char kSetSig[]  = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x20 };
	static const unsigned char kGetSig[]  = { 0xA1, 0x00, 0x00, 0x00, 0x00, 0xC3 };
	static const unsigned char kTickSig[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x20, 0x53, 0x57 };

	bool haveSet  = (memcmp(setRate, kSetSig, sizeof(kSetSig)) == 0);
	bool haveGet  = (getRate[0] == kGetSig[0] && getRate[5] == 0xC3);
	bool haveTick = (memcmp(pacingTick, kTickSig, sizeof(kTickSig)) == 0);

	if (!haveSet)  LogBytes("Set_Current_Service_Rate", setRate, sizeof(kSetSig));
	if (!haveGet)  LogBytes("Get_Current_Service_Rate", getRate, 6);
	if (!haveTick) LogBytes("PacingTick", pacingTick, sizeof(kTickSig));

	int currentRate = haveGet ? reinterpret_cast<GetRateFn>(getRate)() : -1;
	AILog.Info(AI_MOD_DLL,
		"RateGuard: installing on base=%p set=%p(get=%d) get=%p tick=%p sigs=%d%d%d",
		base, setRate, currentRate, getRate, pacingTick,
		haveSet ? 1 : 0, haveGet ? 1 : 0, haveTick ? 1 : 0);

	void *trampSet  = NULL;
	void *trampGet  = NULL;
	void *trampTick = NULL;

	bool okSet = false;
	bool okGet = false;
	bool okTick = false;

	if (haveSet) {
		okSet = InstallJumpHook(setRate, reinterpret_cast<void *>(&DetourSetRate),
			sizeof(kSetSig), "Set_Current_Service_Rate", &trampSet);
		if (okSet) {
			s_origSetRate = reinterpret_cast<SetRateFn>(trampSet);
		}
	}
	if (haveGet) {
		okGet = InstallJumpHook(getRate, reinterpret_cast<void *>(&DetourGetRate),
			sizeof(kGetSig), "Get_Current_Service_Rate", &trampGet);
		if (okGet) {
			s_origGetRate = reinterpret_cast<GetRateFn>(trampGet);
		}
	}
	if (haveTick) {
		okTick = InstallJumpHook(pacingTick, reinterpret_cast<void *>(&DetourPacingTick),
			sizeof(kTickSig), "PacingTick", &trampTick);
		if (okTick) {
			s_origPacingTick = reinterpret_cast<PacingTickFn>(trampTick);
		}
	}

	AILog.Info(AI_MOD_DLL,
		"RateGuard: installed set=%d tramp=%p, get=%d tramp=%p, tick=%d tramp=%p; initial rate=%d",
		okSet ? 1 : 0, trampSet, okGet ? 1 : 0, trampGet, okTick ? 1 : 0, trampTick, currentRate);
}
