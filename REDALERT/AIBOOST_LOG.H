//
// AIBoost Logger - Win32 WriteFile version
//
// Two sinks are written on every log call:
//   aiboost-action.log  - EVERY action of the mod (all levels, all modules).
//                         This is the main trace used to follow what the mod does.
//   aiboost-crash.log   - only WARN / ERROR / FATAL plus start/stop markers,
//                         kept for crash analysis.
//
// Both files are created next to the game executable (falling back to the current
// directory and then %APPDATA%\AIBoost), so their absolute location is known and
// printed into the log header at startup.
//

#ifndef AIBOOST_LOG_H
#define AIBOOST_LOG_H

#include <windows.h>
#include <cstdio>
#include <cstdarg>

enum AILogLevel {
    AI_LOG_DEBUG = 0,
    AI_LOG_INFO = 1,
    AI_LOG_WARN = 2,
    AI_LOG_ERROR = 3,
    AI_LOG_FATAL = 4
};

enum AILogModule {
    AI_MOD_GENERAL = 0,
    AI_MOD_RULES = 1,
    AI_MOD_HOUSE = 2,
    AI_MOD_LOGIC = 3,
    AI_MOD_BUILDING = 4,
    AI_MOD_UNIT = 5,
    AI_MOD_AIRCRAFT = 6,
    AI_MOD_VESSEL = 7,
    AI_MOD_TEAM = 8,
    AI_MOD_TEAMTYPE = 9,
    AI_MOD_FACTORY = 10,
    AI_MOD_DISPLAY = 11,
    AI_MOD_MAP = 12,
    AI_MOD_TRIGGER = 13,
    AI_MOD_TECHNO = 14,
    AI_MOD_CARGO = 15,
    AI_MOD_FOOT = 16,
    AI_MOD_OBJECT = 17,
    AI_MOD_BASE = 18,
    AI_MOD_SESSION = 19,
    AI_MOD_DLL = 20,
    AI_MOD_LLM = 21,
    AI_MOD_PATHFIND = 22,
    AI_MOD_AI_NAVY = 23,
    AI_MOD_INI = 24,
    AI_MOD_MAX = 25
};

class AILoggerClass {
public:
    void Initialize(const char* logPath = NULL);
    void Shutdown(void);

    void Log(AILogLevel level, AILogModule module, const char* format, ...);
    void LogRaw(AILogLevel level, AILogModule module, const char* message);

    inline void Debug(AILogModule module, const char* format, ...) {
        va_list args;
        va_start(args, format);
        LogV(AI_LOG_DEBUG, module, format, args);
        va_end(args);
    }

    inline void Info(AILogModule module, const char* format, ...) {
        va_list args;
        va_start(args, format);
        LogV(AI_LOG_INFO, module, format, args);
        va_end(args);
    }

    inline void Warn(AILogModule module, const char* format, ...) {
        va_list args;
        va_start(args, format);
        LogV(AI_LOG_WARN, module, format, args);
        va_end(args);
    }

    inline void Error(AILogModule module, const char* format, ...) {
        va_list args;
        va_start(args, format);
        LogV(AI_LOG_ERROR, module, format, args);
        va_end(args);
    }

    inline void Fatal(AILogModule module, const char* format, ...) {
        va_list args;
        va_start(args, format);
        LogV(AI_LOG_FATAL, module, format, args);
        va_end(args);
    }

    void SetExceptionFilter(void);
    bool IsEnabled(void) const { return initialized_ && (actionFileHandle_ != INVALID_HANDLE_VALUE || crashFileHandle_ != INVALID_HANDLE_VALUE); }
    void Flush(void);
    void SetLogLevel(AILogLevel level) { level_ = level; }
    AILogLevel GetLogLevel(void) const { return level_; }
    void SetModuleFilter(AILogModule module) { moduleFilter_ = module; }
    AILogModule GetModuleFilter(void) const { return moduleFilter_; }
    bool IsModuleEnabled(AILogModule module) const {
        return moduleFilter_ == AI_MOD_MAX || moduleFilter_ == module;
    }

    // Absolute directory the log files were opened in ("" when not initialized).
    // Use this to place auxiliary debug files (PNG dumps, raw responses, ...)
    // next to the main logs instead of relying on the process current directory.
    void GetLogDirectory(char* buffer, size_t capacity) const;

    // Absolute path of a file inside the log directory. Returns false when the
    // logger is not initialized or the path does not fit into 'buffer'.
    bool ResolvePath(const char* fileName, char* buffer, size_t capacity) const;

private:
    void LogV(AILogLevel level, AILogModule module, const char* format, va_list args);
    void WriteEntry(AILogLevel level, AILogModule module, const char* message);
    bool OpenSink(const char* fileName, HANDLE& handle, char* resolvedPath, size_t pathCapacity, DWORD lastErrorOut[2]);
    void Ensure_Sinks(void);
    static const char* LevelToString(AILogLevel level);
    static const char* ModuleToString(AILogModule module);

    HANDLE actionFileHandle_;
    HANDLE crashFileHandle_;
    AILogLevel level_;
    AILogModule moduleFilter_;
    bool initialized_;
    char logPath_[512];      // directory of the opened logs (absolute)
    char actionPath_[600];   // absolute path of aiboost-action.log
    char crashPath_[600];    // absolute path of aiboost-crash.log
    DWORD lastThreadId_;
    bool crashDetected_;
    volatile LONG openAttempts_;
    CRITICAL_SECTION lock_;
};

extern AILoggerClass AILog;
extern const char* AILog_GetModuleName(AILogModule module);

#endif
