//
// AIBoost crash reporter - implementation.
//
// IMPORTANT: the project is compiled with /Zp1 (StructMemberAlignment=1Byte).
// Every structure that is handed to dbghelp must therefore be declared inside
// "#pragma pack(push, 8)" - otherwise the field offsets differ from what
// dbghelp.dll expects and the stack walk returns garbage (or corrupts memory).
//

#include "AIBOOST_CRASH.H"

#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cstring>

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

static FILE* AI_Open_Crash_Log(void)
{
	// Prefer the path prepared by AIBoostCrash_Install (the logger's directory),
	// fall back to the current directory.
	if (g_crash_path[0] != '\0') {
		FILE* f = NULL;
		if (fopen_s(&f, g_crash_path, "ab") == 0 && f != NULL) {
			return f;
		}
	}
	FILE* f = NULL;
	if (fopen_s(&f, "aiboost-crash.log", "ab") == 0 && f != NULL) {
		return f;
	}
	return NULL;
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

static void AI_Write_Symbolized_Stack(FILE* f, PCONTEXT ctx)
{
	HANDLE process = GetCurrentProcess();
	HANDLE thread = GetCurrentThread();

	HMODULE dbghelp = LoadLibraryA("dbghelp.dll");
	if (dbghelp == NULL) {
		fprintf(f, "  (dbghelp.dll not available - raw stack only)\n");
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
		fprintf(f, "  (dbghelp exports missing - raw stack only)\n");
		return;
	}

	if (SymSetOptions_ != NULL) {
		SymSetOptions_(AI_SYMOPT_LOAD_LINES | AI_SYMOPT_UNDNAME | AI_SYMOPT_DEFERRED_LOADS | AI_SYMOPT_NO_PROMPTS);
	}

	if (!SymInitialize_(process, g_log_directory, FALSE)) {
		fprintf(f, "  (SymInitialize failed, error %lu - raw stack only)\n", GetLastError());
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
			fprintf(f, "  #%02d %-40s %s+0x%IX%s\n", depth, address, symbol.Name,
				(INT_PTR)displacement, location);
		} else {
			fprintf(f, "  #%02d %-40s\n", depth, address);
		}
	}

	if (SymCleanup_ != NULL) {
		SymCleanup_(process);
	}
}

static void AI_Write_Raw_Stack(FILE* f, PCONTEXT ctx)
{
	fprintf(f, "--- raw stack (Esp=0x%08lX) ---\n", (unsigned long)ctx->Esp);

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
		fprintf(f, "  [esp+0x%03X] 0x%08lX  %s\n", i * 4, (unsigned long)value, address);
		dumped++;
		if (dumped >= 40) break;
	}

	if (dumped == 0) {
		fprintf(f, "  (no code pointers found on the stack)\n");
	}
}

static LONG WINAPI AIBoostCrash_Handler(EXCEPTION_POINTERS* pointers)
{
	if (pointers == NULL || pointers->ExceptionRecord == NULL || pointers->ContextRecord == NULL) {
		return EXCEPTION_CONTINUE_SEARCH;
	}

	DWORD code = pointers->ExceptionRecord->ExceptionCode;
	if (!AI_Is_Fatal_Code(code)) {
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

	FILE* f = AI_Open_Crash_Log();
	if (f == NULL) {
		InterlockedExchange(&g_in_handler, 0);
		return EXCEPTION_CONTINUE_SEARCH;
	}

	PCONTEXT ctx = pointers->ContextRecord;

	SYSTEMTIME st;
	GetLocalTime(&st);

	fprintf(f, "\n================ AIBoost CRASH REPORT ================\n");
	fprintf(f, "report      : #%ld (first-chance handler; the process may still continue)\n",
		(long)g_report_count);
	fprintf(f, "time        : %04d-%02d-%02d %02d:%02d:%02d.%03d\n",
		st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
	fprintf(f, "pid / tid   : %lu / %lu\n",
		(unsigned long)GetCurrentProcessId(), (unsigned long)GetCurrentThreadId());
	fprintf(f, "code        : 0x%08lX (%s)\n", (unsigned long)code, AI_Exception_Name(code));
	fprintf(f, "flags       : 0x%08lX\n", (unsigned long)pointers->ExceptionRecord->ExceptionFlags);

	char address[160];
	AI_Format_Address(address, sizeof(address), (DWORD64)(uintptr_t)pointers->ExceptionRecord->ExceptionAddress);
	fprintf(f, "fault addr  : 0x%08lX  %s\n",
		(unsigned long)(uintptr_t)pointers->ExceptionRecord->ExceptionAddress, address);

	if (pointers->ExceptionRecord->NumberParameters >= 2 &&
		(code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_IN_PAGE_ERROR)) {
		DWORD operation = (DWORD)pointers->ExceptionRecord->ExceptionInformation[0];
		DWORD64 target = (DWORD64)pointers->ExceptionRecord->ExceptionInformation[1];
		char target_text[160];
		AI_Format_Address(target_text, sizeof(target_text), target);
		fprintf(f, "access      : %s of 0x%08lX%08lX  %s\n",
			operation == 0 ? "READ" : (operation == 1 ? "WRITE" : "EXECUTE"),
			(DWORD)(target >> 32), (DWORD)(target & 0xFFFFFFFF), target_text);
	}

	fprintf(f, "registers   : EAX=%08lX EBX=%08lX ECX=%08lX EDX=%08lX\n",
		(unsigned long)ctx->Eax, (unsigned long)ctx->Ebx, (unsigned long)ctx->Ecx, (unsigned long)ctx->Edx);
	fprintf(f, "              ESI=%08lX EDI=%08lX EBP=%08lX ESP=%08lX EIP=%08lX\n",
		(unsigned long)ctx->Esi, (unsigned long)ctx->Edi, (unsigned long)ctx->Ebp,
		(unsigned long)ctx->Esp, (unsigned long)ctx->Eip);

	fprintf(f, "--- call stack ---\n");
	__try {
		AI_Write_Symbolized_Stack(f, ctx);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		fprintf(f, "  (symbolized stack walk failed)\n");
	}

	__try {
		AI_Write_Raw_Stack(f, ctx);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		fprintf(f, "  (raw stack dump failed)\n");
	}

	fprintf(f, "--- modules ---\n");
	for (int i = 0; i < g_module_count; i++) {
		fprintf(f, "  0x%08lX%08lX  %-24s %s\n",
			(DWORD)(g_modules[i].Base >> 32), (DWORD)(g_modules[i].Base & 0xFFFFFFFF),
			g_modules[i].Name, g_modules[i].Path);
	}
	fprintf(f, "================ END CRASH REPORT ================\n");

	fflush(f);
	fclose(f);

	InterlockedExchange(&g_in_handler, 0);
	return EXCEPTION_CONTINUE_SEARCH;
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
}

void AIBoostCrash_Checkpoint(const char* text)
{
	if (text == NULL) return;

	FILE* f = AI_Open_Crash_Log();
	if (f == NULL) return;

	SYSTEMTIME st;
	GetLocalTime(&st);

	fprintf(f, "[%04d-%02d-%02d %02d:%02d:%02d.%03d] [T%05lu] checkpoint: %s\n",
		st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
		(unsigned long)GetCurrentThreadId(), text);

	fflush(f);
	fclose(f);
}
