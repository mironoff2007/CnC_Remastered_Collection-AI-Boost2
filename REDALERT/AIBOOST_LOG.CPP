//
// AIBoost Logger - Win32 WriteFile version
// Uses WriteFile instead of FILE* for reliability in game environment
//
// Writes every action into aiboost-action.log (full trace) and keeps
// WARN/ERROR/FATAL plus start/stop markers in aiboost-crash.log.
//

#include "AIBOOST_LOG.H"
#include "AIBOOST_CRASH.H"
#include "AIBOOST_RATEGUARD.H"
#include <cstdarg>
#include <cstring>
#include <shlobj.h>

// Global logger instance
AILoggerClass AILog;

const char* AILog_GetModuleName(AILogModule module) {
    switch (module) {
        case AI_MOD_GENERAL:    return "GENERAL";
        case AI_MOD_RULES:      return "RULES";
        case AI_MOD_HOUSE:      return "HOUSE";
        case AI_MOD_LOGIC:      return "LOGIC";
        case AI_MOD_BUILDING:   return "BUILDING";
        case AI_MOD_UNIT:       return "UNIT";
        case AI_MOD_AIRCRAFT:   return "AIRCRAFT";
        case AI_MOD_VESSEL:     return "VESSEL";
        case AI_MOD_TEAM:       return "TEAM";
        case AI_MOD_TEAMTYPE:   return "TEAMTYPE";
        case AI_MOD_FACTORY:    return "FACTORY";
        case AI_MOD_DISPLAY:    return "DISPLAY";
        case AI_MOD_MAP:        return "MAP";
        case AI_MOD_TRIGGER:    return "TRIGGER";
        case AI_MOD_TECHNO:     return "TECHNO";
        case AI_MOD_CARGO:      return "CARGO";
        case AI_MOD_FOOT:       return "FOOT";
        case AI_MOD_OBJECT:     return "OBJECT";
        case AI_MOD_BASE:       return "BASE";
        case AI_MOD_SESSION:    return "SESSION";
        case AI_MOD_DLL:        return "DLL";
        case AI_MOD_LLM:        return "LLM";
        case AI_MOD_PATHFIND:   return "PATHFIND";
        case AI_MOD_AI_NAVY:    return "AI_NAVY";
        case AI_MOD_INI:        return "INI";
        default:                return "UNKNOWN";
    }
}

static const char* AILog_ModuleName(AILogModule module) {
    return AILog_GetModuleName(module);
}

// ---------------------------------------------------------------------------
// Path helpers
// ---------------------------------------------------------------------------

// Directory of the running executable (the game folder). Logs are placed here so
// they end up next to ClientG.exe / InstanceServerG.exe instead of an arbitrary
// current directory.
static bool AILog_Executable_Directory(char* buffer, size_t capacity) {
    if (buffer == NULL || capacity == 0) return false;

    char path[MAX_PATH * 2];
    DWORD len = GetModuleFileNameA(NULL, path, MAX_PATH * 2);
    if (len == 0 || len >= MAX_PATH * 2) return false;

    // Strip the file name part.
    char* slash = strrchr(path, '\\');
    if (slash == NULL) {
        slash = strrchr(path, '/');
    }
    if (slash == NULL) return false;

    *slash = '\0';
    strncpy_s(buffer, capacity, path, _TRUNCATE);
    return true;
}

static bool AILog_Appdata_Directory(char* buffer, size_t capacity) {
    if (buffer == NULL || capacity == 0) return false;

    char appdata[MAX_PATH * 2];
    DWORD len = GetEnvironmentVariableA("APPDATA", appdata, MAX_PATH * 2);
    if (len == 0 || len >= MAX_PATH * 2) return false;

    strncpy_s(buffer, capacity, appdata, _TRUNCATE);
    size_t len_now = strlen(buffer);
    if (len_now + 10 < capacity) {
        strcat_s(buffer, capacity, "\\AIBoost");
    } else {
        return false;
    }

    // Make sure the directory exists.
    DWORD attr = GetFileAttributesA(buffer);
    if (attr == INVALID_FILE_ATTRIBUTES) {
        CreateDirectoryA(buffer, NULL);
        attr = GetFileAttributesA(buffer);
    }
    return (attr != INVALID_FILE_ATTRIBUTES) && ((attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
}

// Builds "<directory>\<fileName>" into buffer. The buffer is always fully
// constructed here (it must NOT be assumed to contain the directory already).
static void AILog_Join_Path(char* buffer, size_t capacity, const char* directory, const char* fileName) {
    if (buffer == NULL || capacity == 0 || fileName == NULL) return;

    buffer[0] = '\0';
    if (directory != NULL && directory[0] != '\0') {
        strncpy_s(buffer, capacity, directory, _TRUNCATE);
        size_t len = strlen(buffer);
        if (len > 0 && len + 1 < capacity && buffer[len - 1] != '\\' && buffer[len - 1] != '/') {
            strcat_s(buffer, capacity, "\\");
        }
    }
    strcat_s(buffer, capacity, fileName);
}

// Rotates <path> to <path>.old when it grows past a size limit, so a crash
// trace survives a restart but the log never grows without bound (the action
// log reached 48 MB). Threshold: 4 MB for the crash log, 32 MB for the action
// log. If the move fails (e.g. another process already rotated it) we simply
// proceed and keep appending to the existing file.
static void AILog_Rotate_If_Large(const char* path) {
    if (path == NULL || path[0] == '\0') return;

    ULONGLONG maxBytes = (strstr(path, "crash") != NULL)
        ? (4ull * 1024 * 1024)
        : (32ull * 1024 * 1024);

    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fad)) return;
    ULONGLONG size = ((ULONGLONG)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
    if (size <= maxBytes) return;

    char oldPath[MAX_PATH * 2];
    _snprintf_s(oldPath, sizeof(oldPath), _TRUNCATE, "%s.old", path);
    MoveFileExA(path, oldPath, MOVEFILE_REPLACE_EXISTING);
}

// Tries the executable directory first, then the current working directory and
// finally %APPDATA%\AIBoost. Returns true and fills 'handle' / 'resolvedPath'.
bool AILoggerClass::OpenSink(const char* fileName, HANDLE& handle, char* resolvedPath, size_t pathCapacity, DWORD lastErrorOut[2]) {
    handle = INVALID_HANDLE_VALUE;
    if (fileName == NULL || resolvedPath == NULL) return false;

    char candidates[3][600];
    int candidate_count = 0;

    char exe_dir[MAX_PATH * 2];
    if (AILog_Executable_Directory(exe_dir, sizeof(exe_dir))) {
        AILog_Join_Path(candidates[candidate_count], sizeof(candidates[candidate_count]), exe_dir, fileName);
        candidate_count++;
    }

    char cwd[MAX_PATH * 2];
    if (GetCurrentDirectoryA(MAX_PATH * 2, cwd) > 0) {
        AILog_Join_Path(candidates[candidate_count], sizeof(candidates[candidate_count]), cwd, fileName);
        candidate_count++;
    }

    char appdata_dir[MAX_PATH * 2];
    if (AILog_Appdata_Directory(appdata_dir, sizeof(appdata_dir))) {
        AILog_Join_Path(candidates[candidate_count], sizeof(candidates[candidate_count]), appdata_dir, fileName);
        candidate_count++;
    }

    DWORD first_error = ERROR_SUCCESS;
    for (int i = 0; i < candidate_count; i++) {
        wchar_t wpath[1024];
        int wlen = MultiByteToWideChar(CP_UTF8, 0, candidates[i], -1, wpath, ARRAYSIZE(wpath));
        if (wlen <= 0) continue;

        AILog_Rotate_If_Large(candidates[i]);

        // FILE_APPEND_DATA is REQUIRED here: with plain GENERIC_WRITE the file
        // pointer starts at offset 0 and every WriteFile overwrites the head of
        // the log, destroying previous sessions (observed 24.12: aiboost-action.log
        // grew to 48 MB with the old 15:37 session physically at the end, and
        // aiboost-crash.log was a shuffled mix of 4 sessions with a truncated line).
        // FILE_APPEND_DATA makes the OS move the pointer to EOF atomically per
        // WriteFile, so concurrent ClientG/InstanceServerG writers no longer clobber
        // each other's bytes.
        HANDLE h = CreateFileW(
            wpath,
            GENERIC_WRITE | FILE_APPEND_DATA,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            NULL,
            OPEN_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            NULL);

        if (h != INVALID_HANDLE_VALUE) {
            handle = h;
            strncpy_s(resolvedPath, pathCapacity, candidates[i], _TRUNCATE);
            return true;
        }

        DWORD err = GetLastError();
        if (i == 0) first_error = err;
    }

    if (lastErrorOut != NULL && candidate_count > 0) {
        lastErrorOut[0] = first_error;
        lastErrorOut[1] = (DWORD)candidate_count;
    }
    return false;
}

// Opens a fully qualified path (no candidate search).
static bool AILog_Open_Absolute(const char* fullPath, HANDLE& handle) {
    if (fullPath == NULL || fullPath[0] == '\0') return false;

    wchar_t wpath[1024];
    int wlen = MultiByteToWideChar(CP_UTF8, 0, fullPath, -1, wpath, ARRAYSIZE(wpath));
    if (wlen <= 0) return false;

    AILog_Rotate_If_Large(fullPath);

    // See OpenSink: FILE_APPEND_DATA prevents overwriting from offset 0.
    HANDLE h = CreateFileW(
        wpath,
        GENERIC_WRITE | FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL);

    handle = h;
    return (h != INVALID_HANDLE_VALUE);
}

void AILoggerClass::Ensure_Sinks(void) {
    if (actionFileHandle_ != INVALID_HANDLE_VALUE || crashFileHandle_ != INVALID_HANDLE_VALUE) {
        return;
    }
    // Throttled retries. The old code gave up permanently after 3 attempts: one
    // early failure (antivirus scanner holding the big action log, directory not
    // ready yet) silenced this sink for the ENTIRE process, so every later match
    // lost all diagnostics (24.12: the 15:55 match wrote nothing to
    // aiboost-action.log while aiboost-llm.log kept working). Retry every 5 s.
    static unsigned long s_lastOpenTryTick = 0;
    unsigned long tryNow = GetTickCount();
    if (s_lastOpenTryTick != 0 && (long)(tryNow - s_lastOpenTryTick) < 5000) {
        return;
    }
    s_lastOpenTryTick = tryNow;
    LONG attempts = InterlockedIncrement(&openAttempts_);

    bool have_dir = (logPath_[0] != '\0');
    if (have_dir) {
        char action_candidate[600];
        char crash_candidate[600];
        AILog_Join_Path(action_candidate, sizeof(action_candidate), logPath_, "aiboost-action.log");
        AILog_Join_Path(crash_candidate, sizeof(crash_candidate), logPath_, "aiboost-crash.log");

        if (AILog_Open_Absolute(action_candidate, actionFileHandle_)) {
            strncpy_s(actionPath_, sizeof(actionPath_), action_candidate, _TRUNCATE);
        }
        if (AILog_Open_Absolute(crash_candidate, crashFileHandle_)) {
            strncpy_s(crashPath_, sizeof(crashPath_), crash_candidate, _TRUNCATE);
        }
    }

    // Fall back to the automatic candidates when nothing could be opened yet.
    if (actionFileHandle_ == INVALID_HANDLE_VALUE) {
        OpenSink("aiboost-action.log", actionFileHandle_, actionPath_, sizeof(actionPath_), NULL);
    }
    if (crashFileHandle_ == INVALID_HANDLE_VALUE) {
        OpenSink("aiboost-crash.log", crashFileHandle_, crashPath_, sizeof(crashPath_), NULL);
    }

    if (actionFileHandle_ != INVALID_HANDLE_VALUE || crashFileHandle_ != INVALID_HANDLE_VALUE) {
        // Remember the directory for auxiliary files.
        char source[600];
        strncpy_s(source, sizeof(source), (actionPath_[0] != '\0') ? actionPath_ : crashPath_, _TRUNCATE);
        char* slash = strrchr(source, '\\');
        if (slash == NULL) slash = strrchr(source, '/');
        if (slash != NULL) {
            *slash = '\0';
            strncpy_s(logPath_, sizeof(logPath_), source, _TRUNCATE);
        }

        char header[1024];
        int hlen = _snprintf_s(header, sizeof(header), _TRUNCATE,
            "\n========================================\n"
            "AIBoost logger opened sinks on attempt %d\n"
            "Action log : %s\n"
            "Crash log  : %s\n"
            "========================================\n\n",
            openAttempts_,
            actionPath_[0] ? actionPath_ : "(unavailable)",
            crashPath_[0] ? crashPath_ : "(unavailable)");
        if (hlen > 0 && openAttempts_ > 1) {
            DWORD written;
            if (actionFileHandle_ != INVALID_HANDLE_VALUE) WriteFile(actionFileHandle_, header, (DWORD)hlen, &written, NULL);
            if (crashFileHandle_ != INVALID_HANDLE_VALUE) WriteFile(crashFileHandle_, header, (DWORD)hlen, &written, NULL);
        }
    }
}

void AILoggerClass::Initialize(const char* logPath) {
    if (initialized_) {
        return;
    }

    // Do not memset 'this': the object may live in static storage and wiping it
    // would also clear the critical section bookkeeping. Initialize fields here.
    actionFileHandle_ = INVALID_HANDLE_VALUE;
    crashFileHandle_ = INVALID_HANDLE_VALUE;
    level_ = AI_LOG_DEBUG;
    moduleFilter_ = AI_MOD_MAX;   // log every module by default
    crashDetected_ = false;
    lastThreadId_ = 0;
    InterlockedExchange(&openAttempts_, 0);
    logPath_[0] = '\0';
    actionPath_[0] = '\0';
    crashPath_[0] = '\0';

    InitializeCriticalSection(&lock_);

    // Optional explicit directory (used by tests / future INI option).
    if (logPath != NULL && logPath[0] != '\0') {
        strncpy_s(logPath_, sizeof(logPath_), logPath, _TRUNCATE);
    }

    Ensure_Sinks();

    if (actionFileHandle_ == INVALID_HANDLE_VALUE && crashFileHandle_ == INVALID_HANDLE_VALUE) {
        // Nothing could be opened yet. Keep the logger alive: WriteEntry retries
        // a few times so a late directory change does not kill all logging.
        initialized_ = true;
        return;
    }

    // Remember the directory for auxiliary files (PNG dumps, raw responses...).

    initialized_ = true;

    // Header: tells where the logs live and whether both sinks are usable.
    char header[2048];
    int hlen = _snprintf_s(header, sizeof(header), _TRUNCATE,
        "========================================\n"
        "AIBoost action log started\n"
        "PID: %lu  Thread: %lu\n"
        "Action log : %s\n"
        "Crash log  : %s\n"
        "Level      : DEBUG (all modules)\n"
        "========================================\n\n",
        (unsigned long)GetCurrentProcessId(),
        (unsigned long)GetCurrentThreadId(),
        actionPath_[0] ? actionPath_ : "(unavailable)",
        crashPath_[0] ? crashPath_ : "(unavailable)");

    if (hlen > 0) {
        DWORD written;
        if (actionFileHandle_ != INVALID_HANDLE_VALUE) {
            WriteFile(actionFileHandle_, header, (DWORD)hlen, &written, NULL);
        }
        if (crashFileHandle_ != INVALID_HANDLE_VALUE) {
            WriteFile(crashFileHandle_, header, (DWORD)hlen, &written, NULL);
        }
    }

    SetExceptionFilter();
}

void AILoggerClass::Shutdown(void) {
    if (!initialized_) {
        return;
    }

    const char* footer = "\n========================================\n"
                         "AIBoost logger shutting down\n"
                         "========================================\n";
    DWORD written;
    if (actionFileHandle_ != INVALID_HANDLE_VALUE) {
        WriteFile(actionFileHandle_, footer, (DWORD)strlen(footer), &written, NULL);
        FlushFileBuffers(actionFileHandle_);
        CloseHandle(actionFileHandle_);
        actionFileHandle_ = INVALID_HANDLE_VALUE;
    }
    if (crashFileHandle_ != INVALID_HANDLE_VALUE) {
        WriteFile(crashFileHandle_, footer, (DWORD)strlen(footer), &written, NULL);
        FlushFileBuffers(crashFileHandle_);
        CloseHandle(crashFileHandle_);
        crashFileHandle_ = INVALID_HANDLE_VALUE;
    }

    DeleteCriticalSection(&lock_);
    initialized_ = false;
}

void AILoggerClass::SetExceptionFilter(void) {
    crashDetected_ = false;

    // Install the vectored exception handler that dumps a symbolized stack into
    // aiboost-crash.log. Without it a crash leaves no usable trace: the game's
    // own crash log only records the EIP.
    AIBoostCrash_Install(logPath_);

    // Guard the engine's pacing service rate against 0 (INT_DIVIDE_BY_ZERO at
    // InstanceServerG+0x1C6A4A right after INSTANCE START).
    AIBoostRateGuard_Install();
}

void AILoggerClass::GetLogDirectory(char* buffer, size_t capacity) const {
    if (buffer == NULL || capacity == 0) return;
    strncpy_s(buffer, capacity, logPath_, _TRUNCATE);
}

bool AILoggerClass::ResolvePath(const char* fileName, char* buffer, size_t capacity) const {
    if (fileName == NULL || buffer == NULL || capacity == 0) return false;
    if (logPath_[0] == '\0') {
        strncpy_s(buffer, capacity, fileName, _TRUNCATE);
        return true;
    }
    AILog_Join_Path(buffer, capacity, logPath_, fileName);
    return true;
}

void AILoggerClass::WriteEntry(AILogLevel level, AILogModule module, const char* message) {
    if (!initialized_) return;

    // Retry opening whichever sink is missing (Ensure_Sinks only touches the
    // invalid handles). The old "both invalid" condition meant a single failed
    // open silently killed that sink for the rest of the process: the 24.12
    // 15:55 match wrote nothing to aiboost-action.log while the match ran.
    if (actionFileHandle_ == INVALID_HANDLE_VALUE || crashFileHandle_ == INVALID_HANDLE_VALUE) {
        Ensure_Sinks();
    }
    if (actionFileHandle_ == INVALID_HANDLE_VALUE && crashFileHandle_ == INVALID_HANDLE_VALUE) {
        return;
    }

    if (level < level_) return;
    if (!IsModuleEnabled(module)) return;

    EnterCriticalSection(&lock_);

    SYSTEMTIME st;
    GetLocalTime(&st);
    DWORD currentThread = GetCurrentThreadId();

    // Format the full line. The previous implementation used a 512 byte buffer
    // with sprintf_s, which silently dropped every longer message (and could
    // trip the invalid parameter handler). Use a large buffer and truncate.
    char line[8192];
    int len = _snprintf_s(line, sizeof(line), _TRUNCATE,
        "[%04d-%02d-%02d %02d:%02d:%02d.%03d] [T%05lu] [%s] [%s] %s\n",
        st.wYear, st.wMonth, st.wDay,
        st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
        (unsigned long)currentThread,
        LevelToString(level),
        ModuleToString(module),
        message != NULL ? message : "(null)");

    if (len > 0) {
        DWORD written;
        if (actionFileHandle_ != INVALID_HANDLE_VALUE) {
            WriteFile(actionFileHandle_, line, (DWORD)len, &written, NULL);
        }
        // Crash log keeps only the interesting stuff.
        if (crashFileHandle_ != INVALID_HANDLE_VALUE && level >= AI_LOG_WARN) {
            WriteFile(crashFileHandle_, line, (DWORD)len, &written, NULL);
        }
    }

    LeaveCriticalSection(&lock_);
}

void AILoggerClass::LogV(AILogLevel level, AILogModule module, const char* format, va_list args) {
    if (!initialized_) return;
    if (level < level_) return;
    if (!IsModuleEnabled(module)) return;

    char message[4096];
    _vsnprintf_s(message, sizeof(message), _TRUNCATE, format, args);
    message[sizeof(message) - 1] = '\0';

    WriteEntry(level, module, message);
}

void AILoggerClass::Log(AILogLevel level, AILogModule module, const char* format, ...) {
    va_list args;
    va_start(args, format);
    LogV(level, module, format, args);
    va_end(args);
}

void AILoggerClass::LogRaw(AILogLevel level, AILogModule module, const char* message) {
    WriteEntry(level, module, message);
}

void AILoggerClass::Flush(void) {
    if (actionFileHandle_ != INVALID_HANDLE_VALUE) {
        FlushFileBuffers(actionFileHandle_);
    }
    if (crashFileHandle_ != INVALID_HANDLE_VALUE) {
        FlushFileBuffers(crashFileHandle_);
    }
}

const char* AILoggerClass::LevelToString(AILogLevel level) {
    switch (level) {
        case AI_LOG_DEBUG:   return "DEBUG";
        case AI_LOG_INFO:    return "INFO ";
        case AI_LOG_WARN:    return "WARN ";
        case AI_LOG_ERROR:   return "ERROR";
        case AI_LOG_FATAL:   return "FATAL";
        default:             return "?????";
    }
}

const char* AILoggerClass::ModuleToString(AILogModule module) {
    return AILog_GetModuleName(module);
}
