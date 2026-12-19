#ifndef LLMSTRATEGY_H
#define LLMSTRATEGY_H

/*
**	LM Studio (OpenAI compatible) strategy analysis integration.
**
**	The module sends a text prompt plus a rendered map image to a local
**	LM Studio server and returns a parsed strategy decision.
**
**	Currently implemented analysis:
**		useNavy (faction + map image) -> enum:
**			0 = use_navy
**			1 = only_navy
**			2 = ground_only
**
**	To add another tactic analysis, reuse BuildChatBody / HttpPost /
**	ExtractAssistantContent and add a new request type.
*/

#define LLM_NAVY_UNKNOWN	(-1)
#define LLM_NAVY_USE		0
#define LLM_NAVY_ONLY		1
#define LLM_NAVY_GROUND		2

// Clears all cached decisions for a new game / scenario.
void LLMStrategy_Reset(void);

// Requests an asynchronous "useNavy" analysis for the given house.
// faction_is_soviet: 1 = USSR/USSR sub-faction, 0 = Allies.
// Returns true when a request was started. The result is polled later
// through LLMStrategy_GetNavyDecision.
bool LLMStrategy_RequestNavyAnalysis(int house_id, int faction_is_soviet);

// Returns the last received decision for the house (LLM_NAVY_*),
// or LLM_NAVY_UNKNOWN when no result is available yet.
int LLMStrategy_GetNavyDecision(int house_id);

// Water percentage of the last rendered map (0..100), or -1.
int LLMStrategy_GetLastWaterPercent(void);

// Appends a message to aiboost-llm.log when AILLMDebug is enabled.
void LLMStrategy_Log(const char* text);

#endif
