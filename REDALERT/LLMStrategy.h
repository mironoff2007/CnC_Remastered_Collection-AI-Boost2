#ifndef LLMSTRATEGY_H
#define LLMSTRATEGY_H

#include <string>
#include <vector>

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

// SPEC 2026-12-30: one-shot start-of-match "infantryRush" analysis. The game
// asks (only when the two starting bases are close) whether the house should
// open with a fast infantry rush instead of the normal build order.
#define LLM_RUSH_UNKNOWN	(-1)
#define LLM_RUSH_NO		0
#define LLM_RUSH_YES		1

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

// SPEC 2026-12-30: one-shot start-of-match infantry-rush analysis (mirrors the
// navy analysis: async worker, one request per house per match, generation-
// tagged results). base_dist_cells is the Chebyshev distance between the two
// starting construction yards, computed by the caller (HOUSE.CPP).
bool LLMStrategy_RequestRushAnalysis(int house_id, int faction_is_soviet, int base_dist_cells);

// Last received rush decision for the house (LLM_RUSH_*), or LLM_RUSH_UNKNOWN.
int LLMStrategy_GetRushDecision(int house_id);

// "Infantry rush doctrine applied" latch for the house. Set by HOUSE.CPP when
// the doctrine goes active (LLM decision OR ForceInfantryRush test flag);
// consulted by AI_Infantry (full infantry weights) and AI_StrategySwitcher
// (the random re-roll must not undo the doctrine). Reset every match.
bool LLMStrategy_RushApplied(int house_id);
void LLMStrategy_MarkRushApplied(int house_id);

// "This house's rush resolution is closed" flag (decision received / applied,
// hard-disabled, bases far, or not eligible). HOUSE.CPP stops polling the
// house once set. Reset every match.
bool LLMStrategy_RushProcessed(int house_id);
void LLMStrategy_MarkRushProcessed(int house_id);

// Throttle helper for the rush poll/request loop: returns true when at least
// 5 s passed since the last recorded attempt for this house and records
// now_ms as the attempt time. Reset every match.
bool LLMStrategy_RushThrottleOK(int house_id, unsigned long now_ms);

// Water percentage of the last rendered map (0..100), or -1.
int LLMStrategy_GetLastWaterPercent(void);

// Appends a message to aiboost-llm.log when AILLMDebug is enabled.
void LLMStrategy_Log(const char* text);
// Appends a message to aiboost-transport.log (always on): the dedicated
// trace of transport boarding / unloading lifecycle events.
void LLMStrategy_LogTransport(const char* text);

// Low-level transport helpers shared with LLMStrategist.cpp (the async
// macro-strategist layer). They wrap the static implementations in
// LLMStrategy.cpp so the HTTP / Base64 / JSON parsing code is not duplicated.
std::string LLMStrategy_BuildChatBody(const std::string& model,
	const std::string& system_prompt,
	const std::string& user_text,
	const std::vector<unsigned char>& png,
	bool send_image);

bool LLMStrategy_HttpPost(const std::string& endpoint,
	const std::string& api_key,
	const std::string& body,
	int timeout_ms,
	std::string& response,
	std::string& error);

bool LLMStrategy_ExtractAssistantContent(const std::string& body,
	std::string& content);

#endif
