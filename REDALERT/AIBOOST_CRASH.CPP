//
// AIBoost crash reporter - implementation.
//
// IMPORTANT: the project is compiled with /Zp1 (StructMemberAlignment=1Byte).
// Every structure that is handed to dbghelp must therefore be declared inside
// "#pragma pack(push, 8)" - otherwise the field offsets differ from what
// dbghelp.dll expects and the stack walk returns garbage (or corrupts memory).
//
// HARDENING (26.12): after the 2026-12-26 second-instance crash the engine
// recorded an EIP in its own CrashLog.txt but this reporter wrote NOTHING.
// The most likely reason is that the fault corrupts the heap (the EIP sat in
// an inlined strcpy loop fed by a dangling filename), so the old CRT-based
// report path (fopen_s/fprintf, partly outside any __try) died inside the
// exception handler before flushing anything. The reporter therefore now:
//   - writes exclusively through raw Win32 (CreateFileA + WriteFile, no CRT
//     streams, no heap-allocated buffers),
//   - wraps the ENTIRE handler body in __try/__except,
//   - logs a rate-limited first-chance probe for EVERY exception code
//     (including the ones AI_Is_Fatal_Code filters out, e.g. 0xE06D7363),
//   - logs the AddVectoredExceptionHandler result + GetLastError at install
//     time together with a version marker, so the log proves which binary
//     ran and whether the handler is alive at all.
//

#include "AIBOOST_CRASH.H"

#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cstring>
#include <cstdarg>

#define AI_CRASH_REPORTER_VERSION	"v2 (26.12 hardened)"

// ---------------------------------------------------------------------------
// dbghelp structures (standard 8-byte packing)
// ---------------------------------------------------------------------------

#pragma pack(push, 8)

typedef struct AI_ADDRESS64 {
	DWORD64			Offset;
	WORD			Segment;
	DWORD			Mode;			// ADDRESS_MODE
} AI_ADDRESS64;

typedef struct AI_STACKFRAME64 {
	AI_ADDRESS64	AddrPC;
	AI_ADDRESS64	AddrReturn;
	AI_ADDRESS64	AddrFrame;
	AI_ADDRESS64	AddrStack;
	AI_ADDRESS64	AddrBStore;
	PVOID			FuncTableEntry;
	DWORD64			Params[4];
	BOOL			Far;
	BOOL			Virtual;
	DWORD64			Reserved[3];
	BYTE			KdHelp[512];	// oversized KDHELP64: dbghelp only writes inside it
} AI_STACKFRAME64;

typedef struct AI_SYMBOL_INFO {
	ULONG			SizeOfStruct;
	ULONG			TypeIndex;
	DWORD64			Reserved[2];
	ULONG			Index;
	ULONG			Size;
	DWORD64			ModBase;
	ULONG			Flags;
	DWORD64			Value;
	DWORD64			Address;
	ULONG			Register;
	ULONG			Scope;
	ULONG			Tag;
	ULONG			NameLen;
	ULONG			MaxNameLen;
	CHAR			Name[512];
} AI_SYMBOL_INFO;

typedef struct AI_LINE64 {
	DWORD			SizeOfStruct;
	PVOID			Key;
	DWORD			LineNumber;
	PCHAR			FileName;
	DWORD64			Address;
} AI_LINE64;

#pragma pack(pop)

typedef BOOL  (WINAPI *PFN_SymInitialize)(HANDLE, PCSTR, BOOL);
typedef DWORD (WINAPI *PFN_SymSetOptions)(DWORD);
typedef DWORD64 (WINAPI *PFN_SymLoadModuleEx)(HANDLE, HANDLE, PCSTR, PCSTR, DWORD64, DWORD, PVOID, DWORD);
typedef BOOL  (WINAPI *PFN_SymFromAddr)(HANDLE, DWORD64, PDWORD64, AI_SYMBOL_INFO*);
typedef BOOL  (WINAPI *PFN_SymGetLineFromAddr64)(HANDLE, DWORD64, PDWORD, AI_LINE64*);
typedef PVOID (WINAPI *PFN_SymFunctionTableAccess64)(HANDLE, DWORD64);
typedef DWORD64 (WINAPI *PFN_SymGetModuleBase64)(HANDLE, DWORD64);
typedef BOOL  (WINAPI *PFN_StackWalk64)(DWORD, HANDLE, HANDLE, AI_STACKFRAME64*, PVOID,
										PVOID, PFN_SymFunctionTableAccess64,
										PFN_SymGetModuleBase64, PVOID);
typedef BOOL  (WINAPI *PFN_SymCleanup)(HANDLE);

// dbghelp.h is not included (it would be packed to 1 byte by /Zp1), so the
// option flags are declared here.
#define AI_SYMOPT_UNDNAME			0x00000002
#define AI_SYMOPT_DEFERRED_LOADS	0x00000004
#define AI_SYMOPT_LOAD_LINES		0x00000010
#define AI_SYMOPT_NO_PROMPTS		0x00080000

// ---------------------------------------------------------------------------
// Module table (also used as the symbol search source)
// ---------------------------------------------------------------------------

#define AI_MAX_MODULES	256

struct AI_ModuleInfo {
	DWORD64	Base;
	DWORD	Size;
	char	Name[MAX_PATH];
	char	Path[MAX_PATH];
};

static AI_ModuleInfo	g_modules[AI_MAX_MODULES];
static int				g_module_count = 0;

static const char*		g_log_directory = NULL;
static char				g_crash_path[MAX_PATH * 2] = { 0 };
static PVOID			g_veh_handle = NULL;
static volatile LONG	g_report_count = 0;
static volatile LONG	g_in_handler = 0;
static volatile LONG	g_installed = 0;

// First-chance probe: log the FIRST occurrence of every exception code that
// AI_Is_Fatal_Code filters out (C++ exceptions, debug strings, ...). If the
// fatal crash never produces a CRASH REPORT but these probe lines appear, the
// handler is alive and the faulting code is being filtered somewhere else; if
// even these are missing, the handler was never called / died instantly.
#define AI_PROBE_MAX_CODES	64
#define AI_PROBE_MAX_LINES	256

static struct {
	DWORD			Code;
	LONG			Seen;
} g_probe_codes[AI_PROBE_MAX_CODES];
static volatile LONG g_probe_lines = 0;

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

static void AI_Copy(char* dst, size_t capacity, const char* src)
{
	if (dst == NULL || capacity == 0) return;
	if (src == NULL) src = "";
	strncpy_s(dst, capacity, src, _TRUNCATE);
}

static void AI_Print64(char* buffer, size_t capacity, DWORD64 value)
{
	_snprintf_s(buffer, capacity, _TRUNCATE, "0x%08lX%08lX",
		(DWORD)(value >> 32), (DWORD)(value & 0xFFFFFFFF));
}

static const AI_ModuleInfo* AI_Find_Module(DWORD64 address)
{
	for (int i = 0; i < g_module_count; i++) {
		DWORD64 base = g_modules[i].Base;
		DWORD size = g_modules[i].Size;
		if (address >= base && address < base + (DWORD64)size) {
			return &g_modules[i];
		}
	}
	return NULL;
}

static void AI_Format_Address(char* buffer, size_t capacity, DWORD64 address)
{
	const AI_ModuleInfo* mod = AI_Find_Module(address);
	if (mod != NULL) {
		_snprintf_s(buffer, capacity, _TRUNCATE, "%s+0x%lX",
			mod->Name, (DWORD)(address - mod->Base));
	} else {
		_snprintf_s(buffer, capacity, _TRUNCATE, "0x%08lX%08lX (unknown module)",
			(DWORD)(address >> 32), (DWORD)(address & 0xFFFFFFFF));
	}
}

static void AI_Snapshot_Modules(void)
{
	g_module_count = 0;

	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
	if (snapshot == INVALID_HANDLE_VALUE) {
		snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE32, GetCurrentProcessId());
	}
	if (snapshot == INVALID_HANDLE_VALUE) return;

	MODULEENTRY32W entry;
	memset(&entry, 0, sizeof(entry));
	entry.dwSize = sizeof(entry);

	if (Module32FirstW(snapshot, &entry)) {
		do {
			if (g_module_count >= AI_MAX_MODULES) break;

			AI_ModuleInfo* info = &g_modules[g_module_count];
			memset(info, 0, sizeof(*info));
			info->Base = (DWORD64)(uintptr_t)entry.modBaseAddr;
			info->Size = entry.modBaseSize;

			// Module name without directory.
			WideCharToMultiByte(CP_ACP, 0, entry.szModule, -1, info->Name, sizeof(info->Name), NULL, NULL);
			WideCharToMultiByte(CP_ACP, 0, entry.szExePath, -1, info->Path, sizeof(info->Path), NULL, NULL);

			g_module_count++;
		} while (Module32NextW(snapshot, &entry));
	}

	CloseHandle(snapshot);
}

// ---------------------------------------------------------------------------
// Raw Win32 report writer (NO CRT streams, NO heap buffers)
// ---------------------------------------------------------------------------

static HANDLE AI_Open_Crash_Log_Raw(void)
{
	// GENERIC_WRITE | FILE_APPEND_DATA + OPEN_ALWAYS: concurrent writers
	// (client + instance server) interleave at the end instead of tearing
	// each other's content. Share R|W so a second opener never fails.
	if (g_crash_path[0] != '\0') {
		HANDLE h = CreateFileA(g_crash_path,
			GENERIC_WRITE | FILE_APPEND_DATA,
			FILE_SHARE_READ | FILE_SHARE_WRITE,
			NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
		if (h != INVALID_HANDLE_VALUE) return h;
	}
	return CreateFileA("aiboost-crash.log",
		GENERIC_WRITE | FILE_APPEND_DATA,
		FILE_SHARE_READ | FILE_SHARE_WRITE,
		NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
}

// Formats into a stack buffer and writes it with a single WriteFile call.
// _vsnprintf_s does not allocate for narrow formats, so this stays usable
// even with a corrupted heap (and the caller is inside __try anyway).
static void AI_Report_Write(HANDLE h, const char* fmt, ...)
{
	if (h == NULL || h == INVALID_HANDLE_VALUE || fmt == NULL) return;

	char buffer[2048];
	va_list args;
	va_start(args, fmt);
	int len = _vsnprintf_s(buffer, sizeof(buffer), _TRUNCATE, fmt, args);
	va_end(args);

	if (len <= 0) return;
	if (len >= (int)sizeof(buffer)) len = (int)sizeof(buffer) - 1;

	DWORD written = 0;
	WriteFile(h, buffer, (DWORD)len, &written, NULL);
}

static void AI_Report_Close(HANDLE h)
{
	if (h != NULL && h != INVALID_HANDLE_VALUE) CloseHandle(h);
}

// ---------------------------------------------------------------------------
// Exception handler
// ---------------------------------------------------------------------------

static const char* AI_Exception_Name(DWORD code)
{
	switch (code) {
		case EXCEPTION_ACCESS_VIOLATION:		return "ACCESS_VIOLATION";
		case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:	return "ARRAY_BOUNDS_EXCEEDED";
		case EXCEPTION_DATATYPE_MISALIGNMENT:	return "DATATYPE_MISALIGNMENT";
		case EXCEPTION_FLT_DIVIDE_BY_ZERO:		return "FLT_DIVIDE_BY_ZERO";
		case EXCEPTION_ILLEGAL_INSTRUCTION:		return "ILLEGAL_INSTRUCTION";
		case EXCEPTION_INT_DIVIDE_BY_ZERO:		return "INT_DIVIDE_BY_ZERO";
		case EXCEPTION_PRIV_INSTRUCTION:		return "PRIV_INSTRUCTION";
		case EXCEPTION_STACK_OVERFLOW:			return "STACK_OVERFLOW";
		case EXCEPTION_IN_PAGE_ERROR:			return "IN_PAGE_ERROR";
		case 0xC0000409L:						return "STACK_BUFFER_OVERRUN";
		case 0xC0000374L:						return "HEAP_CORRUPTION";
		case 0xE06D7363L:						return "CPP_EXCEPTION";
		case 0x40010006L:						return "DBGUI_OUTPUT_DEBUG_STRING";
		default:								return "UNKNOWN";
	}
}

static bool AI_Is_Fatal_Code(DWORD code)
{
	// Ignore the exceptions that are part of normal control flow.
	switch (code) {
		case 0x80000003L:	// breakpoint
		case 0x80000004L:	// single step
		case 0xE06D7363L:	// C++ exception
		case 0x406D1388L:	// SetThreadName
		case 0x40010006L:	// output debug string
			return false;
		default:
			return true;
	}
}

// Logs the first occurrence of a filtered (non-fatal) exception code.
static void AI_Probe_Non_Fatal(DWORD code, PEXCEPTION_POINTERS pointers)
{
	if (InterlockedIncrement(&g_probe_lines) > AI_PROBE_MAX_LINES) return;

	for (int i = 0; i < AI_PROBE_MAX_CODES; i++) {
		if (g_probe_codes[i].Code == code) {
			InterlockedDecrement(&g_probe_lines);
			return;					// already probed this code
		}
		if (g_probe_codes[i].Code == 0 &&
			InterlockedCompareExchange(&g_probe_codes[i].Seen, 1, 0) == 0) {
			g_probe_codes[i].Code = code;

			SYSTEMTIME st;
			GetLocalTime(&st);
			HANDLE h = AI_Open_Crash_Log_Raw();
			if (h != INVALID_HANDLE_VALUE) {
				AI_Report_Write(h,
					"[%04d-%02d-%02d %02d:%02d:%02d.%03d] [T%05lu] PROBE code=0x%08lX (%s) addr=0x%08lX (filtered as non-fatal; handler alive)\n",
					st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
					(unsigned long)GetCurrentThreadId(), (unsigned long)code, AI_Exception_Name(code),
					(unsigned long)(uintptr_t)(pointers != NULL && pointers->ExceptionRecord != NULL ?
						pointers->ExceptionRecord->ExceptionAddress : 0));
				AI_Report_Close(h);
			}
			return;
		}
	}
	InterlockedDecrement(&g_probe_lines);	// table full
}

static void AI_Write_Symbolized_Stack(HANDLE h, PCONTEXT ctx)
{
	HANDLE process = GetCurrentProcess();
	HANDLE thread = GetCurrentThread();

	HMODULE dbghelp = LoadLibraryA("dbghelp.dll");
	if (dbghelp == NULL) {
		AI_Report_Write(h, "  (dbghelp.dll not available - raw stack only)\n");
		return;
	}

	PFN_SymInitialize					SymInitialize_					= (PFN_SymInitialize)GetProcAddress(dbghelp, "SymInitialize");
	PFN_SymSetOptions					SymSetOptions_					= (PFN_SymSetOptions)GetProcAddress(dbghelp, "SymSetOptions");
	PFN_SymLoadModuleEx					SymLoadModuleEx_				= (PFN_SymLoadModuleEx)GetProcAddress(dbghelp, "SymLoadModuleEx");
	PFN_SymFromAddr						SymFromAddr_					= (PFN_SymFromAddr)GetProcAddress(dbghelp, "SymFromAddr");
	PFN_SymGetLineFromAddr64			SymGetLineFromAddr64_			= (PFN_SymGetLineFromAddr64)GetProcAddress(dbghelp, "SymGetLineFromAddr64");
	PFN_SymFunctionTableAccess64		SymFunctionTableAccess64_		= (PFN_SymFunctionTableAccess64)GetProcAddress(dbghelp, "SymFunctionTableAccess64");
	PFN_SymGetModuleBase64				SymGetModuleBase64_				= (PFN_SymGetModuleBase64)GetProcAddress(dbghelp, "SymGetModuleBase64");
	PFN_StackWalk64						StackWalk64_					= (PFN_StackWalk64)GetProcAddress(dbghelp, "StackWalk64");
	PFN_SymCleanup						SymCleanup_						= (PFN_SymCleanup)GetProcAddress(dbghelp, "SymCleanup");

	if (SymInitialize_ == NULL || SymLoadModuleEx_ == NULL || SymFromAddr_ == NULL ||
		StackWalk64_ == NULL || SymFunctionTableAccess64_ == NULL || SymGetModuleBase64_ == NULL) {
		AI_Report_Write(h, "  (dbghelp exports missing - raw stack only)\n");
		return;
	}

	if (SymSetOptions_ != NULL) {
		SymSetOptions_(AI_SYMOPT_LOAD_LINES | AI_SYMOPT_UNDNAME | AI_SYMOPT_DEFERRED_LOADS | AI_SYMOPT_NO_PROMPTS);
	}

	if (!SymInitialize_(process, g_log_directory, FALSE)) {
		AI_Report_Write(h, "  (SymInitialize failed, error %lu - raw stack only)\n", GetLastError());
		return;
	}

	for (int i = 0; i < g_module_count; i++) {
		SymLoadModuleEx_(process, NULL, g_modules[i].Path, g_modules[i].Name,
			g_modules[i].Base, g_modules[i].Size, NULL, 0);
	}

	AI_STACKFRAME64 frame;
	memset(&frame, 0, sizeof(frame));
	frame.AddrPC.Offset		= (DWORD64)ctx->Eip;
	frame.AddrPC.Mode		= 3;	// AddrModeFlat
	frame.AddrStack.Offset	= (DWORD64)ctx->Esp;
	frame.AddrStack.Mode	= 3;
	frame.AddrFrame.Offset	= (DWORD64)ctx->Ebp;
	frame.AddrFrame.Mode	= 3;

	AI_SYMBOL_INFO symbol;
	AI_LINE64 line;
	CONTEXT walk_context = *ctx;

	for (int depth = 0; depth < 48; depth++) {
		if (!StackWalk64_(IMAGE_FILE_MACHINE_I386, process, thread, &frame, &walk_context,
				NULL, SymFunctionTableAccess64_, SymGetModuleBase64_, NULL)) {
			break;
		}
		if (frame.AddrPC.Offset == 0) break;

		char address[128];
		AI_Format_Address(address, sizeof(address), frame.AddrPC.Offset);

		memset(&symbol, 0, sizeof(symbol));
		symbol.SizeOfStruct = sizeof(symbol);
		symbol.MaxNameLen = sizeof(symbol.Name) - 1;

		char location[320];
		location[0] = '\0';

		DWORD64 displacement = 0;
		if (SymFromAddr_(process, frame.AddrPC.Offset, &displacement, &symbol)) {
			if (SymGetLineFromAddr64_ != NULL) {
				memset(&line, 0, sizeof(line));
				line.SizeOfStruct = sizeof(line);
				DWORD line_displacement = 0;
				if (SymGetLineFromAddr64_(process, frame.AddrPC.Offset, &line_displacement, &line) &&
					line.FileName != NULL) {
					const char* file = line.FileName;
					const char* slash = strrchr(file, '\\');
					if (slash != NULL) file = slash + 1;
					_snprintf_s(location, sizeof(location), _TRUNCATE, " %s:%lu", file, (unsigned long)line.LineNumber);
				}
			}
			AI_Report_Write(h, "  #%02d %-40s %s+0x%IX%s\n", depth, address, symbol.Name,
				(INT_PTR)displacement, location);
		} else {
			AI_Report_Write(h, "  #%02d %-40s\n", depth, address);
		}
	}

	if (SymCleanup_ != NULL) {
		SymCleanup_(process);
	}
}

static void AI_Write_Raw_Stack(HANDLE h, PCONTEXT ctx)
{
	AI_Report_Write(h, "--- raw stack (Esp=0x%08lX) ---\n", (unsigned long)ctx->Esp);

	const DWORD* stack = (const DWORD*)(uintptr_t)ctx->Esp;
	int dumped = 0;
	for (int i = 0; i < 128; i++) {
		DWORD value = 0;
		if (IsBadReadPtr(&stack[i], sizeof(DWORD))) break;
		value = stack[i];
		if (value == 0) continue;

		// Only show values that look like code addresses inside a loaded module,
		// that is what matters when reconstructing a call chain.
		const AI_ModuleInfo* mod = AI_Find_Module((DWORD64)value);
		if (mod == NULL) continue;

		char address[128];
		AI_Format_Address(address, sizeof(address), (DWORD64)value);
		AI_Report_Write(h, "  [esp+0x%03X] 0x%08lX  %s\n", i * 4, (unsigned long)value, address);
		dumped++;
		if (dumped >= 40) break;
	}

	if (dumped == 0) {
		AI_Report_Write(h, "  (no code pointers found on the stack)\n");
	}
}

static LONG AI_Handler_Core(EXCEPTION_POINTERS* pointers)
{
	if (pointers == NULL || pointers->ExceptionRecord == NULL || pointers->ContextRecord == NULL) {
		return EXCEPTION_CONTINUE_SEARCH;
	}

	DWORD code = pointers->ExceptionRecord->ExceptionCode;

	// First-chance probe for the codes we deliberately ignore: proves the
	// handler is installed and running even when no fatal fault follows.
	if (!AI_Is_Fatal_Code(code)) {
		AI_Probe_Non_Fatal(code, pointers);
		return EXCEPTION_CONTINUE_SEARCH;
	}

	// Report at most a handful of exceptions: this handler is first-chance, so
	// the game may handle a fault itself. A re-entrancy guard keeps a fault
	// inside the reporter from looping.
	if (InterlockedExchange(&g_in_handler, 1) != 0) {
		return EXCEPTION_CONTINUE_SEARCH;
	}
	if (InterlockedIncrement(&g_report_count) > 10) {
		InterlockedExchange(&g_in_handler, 0);
		return EXCEPTION_CONTINUE_SEARCH;
	}

	HANDLE h = AI_Open_Crash_Log_Raw();
	if (h == INVALID_HANDLE_VALUE) {
		InterlockedExchange(&g_in_handler, 0);
		return EXCEPTION_CONTINUE_SEARCH;
	}

	PCONTEXT ctx = pointers->ContextRecord;

	SYSTEMTIME st;
	GetLocalTime(&st);

	AI_Report_Write(h, "\n================ AIBoost CRASH REPORT ================\n");
	AI_Report_Write(h, "report      : #%ld (first-chance handler; the process may still continue)\n",
		(long)g_report_count);
	AI_Report_Write(h, "reporter    : %s\n", AI_CRASH_REPORTER_VERSION);
	AI_Report_Write(h, "time        : %04d-%02d-%02d %02d:%02d:%02d.%03d\n",
		st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
	AI_Report_Write(h, "pid / tid   : %lu / %lu\n",
		(unsigned long)GetCurrentProcessId(), (unsigned long)GetCurrentThreadId());
	AI_Report_Write(h, "code        : 0x%08lX (%s)\n", (unsigned long)code, AI_Exception_Name(code));
	AI_Report_Write(h, "flags       : 0x%08lX\n", (unsigned long)pointers->ExceptionRecord->ExceptionFlags);

	char address[160];
	AI_Format_Address(address, sizeof(address), (DWORD64)(uintptr_t)pointers->ExceptionRecord->ExceptionAddress);
	AI_Report_Write(h, "fault addr  : 0x%08lX  %s\n",
		(unsigned long)(uintptr_t)pointers->ExceptionRecord->ExceptionAddress, address);

	if (pointers->ExceptionRecord->NumberParameters >= 2 &&
		(code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_IN_PAGE_ERROR)) {
		DWORD operation = (DWORD)pointers->ExceptionRecord->ExceptionInformation[0];
		DWORD64 target = (DWORD64)pointers->ExceptionRecord->ExceptionInformation[1];
		char target_text[160];
		AI_Format_Address(target_text, sizeof(target_text), target);
		AI_Report_Write(h, "access      : %s of 0x%08lX%08lX  %s\n",
			operation == 0 ? "READ" : (operation == 1 ? "WRITE" : "EXECUTE"),
			(DWORD)(target >> 32), (DWORD)(target & 0xFFFFFFFF), target_text);
	}

	AI_Report_Write(h, "registers   : EAX=%08lX EBX=%08lX ECX=%08lX EDX=%08lX\n",
		(unsigned long)ctx->Eax, (unsigned long)ctx->Ebx, (unsigned long)ctx->Ecx, (unsigned long)ctx->Edx);
	AI_Report_Write(h, "              ESI=%08lX EDI=%08lX EBP=%08lX ESP=%08lX EIP=%08lX\n",
		(unsigned long)ctx->Esi, (unsigned long)ctx->Edi, (unsigned long)ctx->Ebp,
		(unsigned long)ctx->Esp, (unsigned long)ctx->Eip);

	AI_Report_Write(h, "--- call stack ---\n");
	__try {
		AI_Write_Symbolized_Stack(h, ctx);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		AI_Report_Write(h, "  (symbolized stack walk failed)\n");
	}

	__try {
		AI_Write_Raw_Stack(h, ctx);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		AI_Report_Write(h, "  (raw stack dump failed)\n");
	}

	AI_Report_Write(h, "--- modules ---\n");
	for (int i = 0; i < g_module_count; i++) {
		AI_Report_Write(h, "  0x%08lX%08lX  %-24s %s\n",
			(DWORD)(g_modules[i].Base >> 32), (DWORD)(g_modules[i].Base & 0xFFFFFFFF),
			g_modules[i].Name, g_modules[i].Path);
	}
	AI_Report_Write(h, "================ END CRASH REPORT ================\n");

	AI_Report_Close(h);

	InterlockedExchange(&g_in_handler, 0);
	return EXCEPTION_CONTINUE_SEARCH;
}

static LONG WINAPI AIBoostCrash_Handler(EXCEPTION_POINTERS* pointers)
{
	// The ENTIRE handler body runs under __try: with a heap corrupted by the
	// fault itself (the 26.12 crash sat in an inlined strcpy fed by a dangling
	// filename), any part of the report - even the header - can fault. Without
	// this guard the handler died silently and no report reached disk.
	__try {
		return AI_Handler_Core(pointers);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		// Make sure a fault mid-report does not wedge the re-entrancy guard.
		InterlockedExchange(&g_in_handler, 0);
		return EXCEPTION_CONTINUE_SEARCH;
	}
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void AIBoostCrash_Install(const char* logDirectory)
{
	if (InterlockedExchange(&g_installed, 1) != 0) {
		return;
	}

	g_log_directory = logDirectory;

	if (logDirectory != NULL && logDirectory[0] != '\0') {
		_snprintf_s(g_crash_path, sizeof(g_crash_path), _TRUNCATE, "%s\\aiboost-crash.log", logDirectory);
	} else {
		g_crash_path[0] = '\0';
	}

	AI_Snapshot_Modules();

	g_veh_handle = AddVectoredExceptionHandler(1 /* first */, AIBoostCrash_Handler);
	DWORD veh_error = GetLastError();

	// Prove the install actually happened: handle + GetLastError + version
	// marker land in the crash log at startup (heap is still healthy here,
	// but the raw writer keeps the code path identical to the handler's).
	{
		HANDLE h = AI_Open_Crash_Log_Raw();
		if (h != INVALID_HANDLE_VALUE) {
			SYSTEMTIME st;
			GetLocalTime(&st);
			AI_Report_Write(h,
				"[%04d-%02d-%02d %02d:%02d:%02d.%03d] [T%05lu] install: AIBoost crash reporter %s - VEH handle=%p, GetLastError=%lu, modules=%d, path=%s\n",
				st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
				(unsigned long)GetCurrentThreadId(), AI_CRASH_REPORTER_VERSION,
				g_veh_handle, (unsigned long)veh_error, g_module_count,
				g_crash_path[0] != '\0' ? g_crash_path : "(current dir)");
			AI_Report_Close(h);
		}
	}
}

void AIBoostCrash_Checkpoint(const char* text)
{
	if (text == NULL) return;

	HANDLE h = AI_Open_Crash_Log_Raw();
	if (h == INVALID_HANDLE_VALUE) return;

	SYSTEMTIME st;
	GetLocalTime(&st);

	AI_Report_Write(h, "[%04d-%02d-%02d %02d:%02d:%02d.%03d] [T%05lu] checkpoint: %s\n",
		st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
		(unsigned long)GetCurrentThreadId(), text);

	AI_Report_Close(h);
}