//
// AIBoost crash reporter
//
// Installs a first-chance vectored exception handler that writes the faulting
// instruction, the accessed address, the register state and a symbolized call
// stack into <log dir>\aiboost-crash.log. The handler never swallows the
// exception - it always returns EXCEPTION_CONTINUE_SEARCH so the game's own
// crash handling still runs.
//
// Symbols come from the PDB that sits next to RedAlert.dll (dbghelp is loaded
// dynamically, no import library needed).
//

#ifndef AIBOOST_CRASH_H
#define AIBOOST_CRASH_H

#include <windows.h>

// Installs the handler once. 'logDirectory' is the absolute directory that
// receives aiboost-crash.log (may be NULL to use the current directory).
void AIBoostCrash_Install(const char* logDirectory);

// Writes a single line into the crash log without an exception (used for
// "checkpoints" so the crash report shows how far the game got).
void AIBoostCrash_Checkpoint(const char* text);

#endif // AIBOOST_CRASH_H
