/*
**	LM Studio strategy analysis integration for AI-Boost.
**
**	Sends a text prompt + rendered map PNG to a local LM Studio server
**	(OpenAI compatible /v1/chat/completions endpoint) and parses the
**	returned strategy decision.
**
**	Network work happens on a background Win32 thread so the game loop
**	never blocks. Only the game thread touches Map / Rule / House data.
*/

#include "function.h"
#include "LLMStrategy.h"
#include "AIBOOST_LOG.H"

#include <winsock.h>
#include <process.h>
#include <string>
#include <vector>
#include <cerrno>

// ============================================================================
// AIBoost Logger integration for LLMStrategy
// ============================================================================

// Helper to log LLM events with AILog
#define LLM_LOG(level, ...) AILog.Log(level, AI_MOD_LLM, __VA_ARGS__)
#define LLM_LOG_RAW(level, msg) AILog.LogRaw(level, AI_MOD_LLM, msg)

// Initialize AILog when LLM module loads
static bool g_aiboost_log_initialized = false;

static void LLM_Ensure_AILog(void) {
    if (!g_aiboost_log_initialized) {
        AILog.Initialize(NULL);
        AILog.SetLogLevel(AI_LOG_DEBUG);
        // NOTE: keep the module filter wide (AI_MOD_MAX) so the action log also
        // contains HOUSE / RULES / DLL actions around the LLM calls.
        g_aiboost_log_initialized = true;

        char dir[600];
        AILog.GetLogDirectory(dir, sizeof(dir));
        AILog.Log(AI_LOG_INFO, AI_MOD_LLM, "LLM module: logger ready, log directory: %s", dir[0] ? dir : "(unknown)");
    }
}

// Absolute path for auxiliary LLM files (log / png / raw response) so they land
// next to aiboost-action.log instead of an arbitrary current directory.
static void LLM_Aux_Path(const char* file_name, char* buffer, size_t capacity) {
    if (!AILog.ResolvePath(file_name, buffer, capacity)) {
        strncpy_s(buffer, capacity, file_name, _TRUNCATE);
    }
}

// ---------------------------------------------------------------------------
// Module state (shared between game thread and worker thread)
// ---------------------------------------------------------------------------

static volatile LONG g_busy = 0;
static volatile LONG g_generation = 0;
static volatile LONG g_decisions[HOUSE_COUNT];
static volatile LONG g_last_water_pct = -1;
static volatile LONG g_cooldown_until = 0;
static bool g_state_initialized = false;

// SPEC 2026-12-30: one-shot start-of-match infantry-rush analysis. Separate
// busy/cooldown/decision state from the navy analysis so the two one-shot
// queries never block each other (LLM_Http_Post uses a socket per call, so
// concurrent workers are safe). All state is module-level: HouseClass is
// raw-copied by saves and its layout is frozen (commit fbe62084).
static volatile LONG g_rush_busy = 0;
static volatile LONG g_rush_cooldown_until = 0;
static volatile LONG g_rush_decisions[HOUSE_COUNT];   // LLM_RUSH_UNKNOWN/NO/YES
static volatile LONG g_rush_applied[HOUSE_COUNT];     // doctrine latch (HOUSE.CPP writes)
static volatile LONG g_rush_processed[HOUSE_COUNT];   // house's rush resolution closed
static volatile LONG g_rush_attempt_ms[HOUSE_COUNT];  // 5 s poll/request throttle

static void Ensure_State_Initialized(void)
{
	if (!g_state_initialized) {
		for (int i = 0; i < HOUSE_COUNT; i++) {
			InterlockedExchange(&g_decisions[i], (LONG)LLM_NAVY_UNKNOWN);
			InterlockedExchange(&g_rush_decisions[i], (LONG)LLM_RUSH_UNKNOWN);
			InterlockedExchange(&g_rush_applied[i], 0);
			InterlockedExchange(&g_rush_processed[i], 0);
			InterlockedExchange(&g_rush_attempt_ms[i], 0);
		}
		g_state_initialized = true;
	}
}

void LLMStrategy_Reset(void)
{
	// Ensure AILog is initialized
	LLM_Ensure_AILog();
	
	Ensure_State_Initialized();
	InterlockedIncrement(&g_generation);
	for (int i = 0; i < HOUSE_COUNT; i++) {
		InterlockedExchange(&g_decisions[i], (LONG)LLM_NAVY_UNKNOWN);
		InterlockedExchange(&g_rush_decisions[i], (LONG)LLM_RUSH_UNKNOWN);
		InterlockedExchange(&g_rush_applied[i], 0);
		InterlockedExchange(&g_rush_processed[i], 0);
		InterlockedExchange(&g_rush_attempt_ms[i], 0);
	}
	InterlockedExchange(&g_last_water_pct, -1);
	InterlockedExchange(&g_cooldown_until, 0);
	// SPEC 2026-12-30: rush analysis state reset with the rest. g_rush_busy is
	// NOT touched: an in-flight worker from the previous match clears itself on
	// exit and its generation-guarded store is dropped (same as the navy slot).
	InterlockedExchange(&g_rush_cooldown_until, 0);
	
	LLMStrategy_Log("=== LLMStrategy_Reset: new game/scenario ===");
	LLM_LOG(AI_LOG_INFO, "Reset called - generation incremented, all decisions cleared (navy + infantry rush)");
}

int LLMStrategy_GetNavyDecision(int house_id)
{
	if (house_id < 0 || house_id >= HOUSE_COUNT) {
		LLM_LOG(AI_LOG_WARN, "GetNavyDecision: invalid house_id=%d", house_id);
		return LLM_NAVY_UNKNOWN;
	}
	Ensure_State_Initialized();
	int decision = (int)InterlockedCompareExchange(&g_decisions[house_id], 0, 0);
	return decision;
}

int LLMStrategy_GetLastWaterPercent(void)
{
	Ensure_State_Initialized();
	return (int)InterlockedCompareExchange(&g_last_water_pct, 0, 0);
}

//----------------------------------------------------------------------------
// SPEC 2026-12-30: infantry-rush analysis accessors (game-thread side).
//----------------------------------------------------------------------------

int LLMStrategy_GetRushDecision(int house_id)
{
	if (house_id < 0 || house_id >= HOUSE_COUNT) {
		LLM_LOG(AI_LOG_WARN, "GetRushDecision: invalid house_id=%d", house_id);
		return LLM_RUSH_UNKNOWN;
	}
	Ensure_State_Initialized();
	return (int)InterlockedCompareExchange(&g_rush_decisions[house_id], 0, 0);
}

bool LLMStrategy_RushApplied(int house_id)
{
	if (house_id < 0 || house_id >= HOUSE_COUNT) return false;
	Ensure_State_Initialized();
	return InterlockedCompareExchange(&g_rush_applied[house_id], 0, 0) != 0;
}

void LLMStrategy_MarkRushApplied(int house_id)
{
	if (house_id < 0 || house_id >= HOUSE_COUNT) return;
	Ensure_State_Initialized();
	InterlockedExchange(&g_rush_applied[house_id], 1);
}

bool LLMStrategy_RushProcessed(int house_id)
{
	if (house_id < 0 || house_id >= HOUSE_COUNT) return true;
	Ensure_State_Initialized();
	return InterlockedCompareExchange(&g_rush_processed[house_id], 0, 0) != 0;
}

void LLMStrategy_MarkRushProcessed(int house_id)
{
	if (house_id < 0 || house_id >= HOUSE_COUNT) return;
	Ensure_State_Initialized();
	InterlockedExchange(&g_rush_processed[house_id], 1);
}

bool LLMStrategy_RushThrottleOK(int house_id, unsigned long now_ms)
{
	if (house_id < 0 || house_id >= HOUSE_COUNT) return false;
	Ensure_State_Initialized();
	LONG last = InterlockedCompareExchange(&g_rush_attempt_ms[house_id], 0, 0);
	if (last != 0 && (long)(now_ms - (unsigned long)last) < 5000L) {
		return false;
	}
	InterlockedExchange(&g_rush_attempt_ms[house_id], (LONG)now_ms);
	return true;
}

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

// Append one timestamped line to an auxiliary log file next to the game exe
// (same location logic as aiboost-action.log via AILoggerClass::ResolvePath).
static void LLM_Append_Aux_Log(const char* file_name, const char* text)
{
	if (text == NULL) return;

	SYSTEMTIME st;
	GetLocalTime(&st);

	char path[600];
	LLM_Aux_Path(file_name, path, sizeof(path));

	FILE* f = fopen(path, "a+");
	if (f) {
		fprintf(f, "[%04d-%02d-%02d %02d:%02d:%02d] %s\n",
			(int)st.wYear, (int)st.wMonth, (int)st.wDay,
			(int)st.wHour, (int)st.wMinute, (int)st.wSecond, text);
		fclose(f);
	} else {
		int err = errno;
		LLM_LOG(AI_LOG_ERROR, "LLM aux log: cannot open %s (errno=%d)", path, err);
	}
}

static void LLM_Debug_Log(bool enabled, const char* text)
{
	if (!enabled) return;
	LLM_Append_Aux_Log("aiboost-llm.log", text);
}

void LLMStrategy_Log(const char* text)
{
	LLM_Debug_Log(Rule.AILLMDebug, text);
}

// AIBoost 28.12 (user): transport boarding / unloading lifecycle (Tanya ->
// Chinook, tanks -> LST, load / drop / discharge events) goes to its own file
// aiboost-transport.log, ALWAYS on (no debug-rule gate): the main action log
// interleaves hundreds of unrelated events per minute and the user asked for
// a dedicated, easy-to-grep trace of load/unload activity.
void LLMStrategy_LogTransport(const char* text)
{
	LLM_Append_Aux_Log("aiboost-transport.log", text);
}

static const char* LLM_Navy_Decision_Name(int decision)
{
	switch (decision) {
		case LLM_NAVY_USE:		return "use_navy";
		case LLM_NAVY_ONLY:		return "only_navy";
		case LLM_NAVY_GROUND:	return "ground_only";
		default:				return "unknown";
	}
}

// SPEC 2026-12-30: infantry-rush decision names (log / debug output).
static const char* LLM_Rush_Decision_Name(int decision)
{
	switch (decision) {
		case LLM_RUSH_YES:	return "infantry_rush";
		case LLM_RUSH_NO:	return "normal";
		default:			return "unknown";
	}
}

static std::string LLM_Num_To_String(long value)
{
	char buf[32];
	sprintf_s(buf, sizeof(buf), "%ld", value);
	return std::string(buf);
}

static std::string LLM_Json_Escape(const std::string& in)
{
	std::string out;
	out.reserve(in.size() + 16);
	for (size_t i = 0; i < in.size(); i++) {
		unsigned char c = (unsigned char)in[i];
		if (c == '"') {
			out += "\\\"";
		} else if (c == '\\') {
			out += "\\\\";
		} else if (c == '\n') {
			out += "\\n";
		} else if (c == '\r') {
			out += "\\r";
		} else if (c == '\t') {
			out += "\\t";
		} else if (c < 0x20) {
			char buf[8];
			sprintf_s(buf, sizeof(buf), "\\u%04x", (unsigned int)c);
			out += buf;
		} else {
			out += (char)c;
		}
	}
	return out;
}

static std::string LLM_Base64_Encode(const unsigned char* data, size_t len)
{
	static const char* table = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	out.reserve(((len + 2) / 3) * 4);
	size_t i = 0;
	while (i + 3 <= len) {
		unsigned int n = ((unsigned int)data[i] << 16) | ((unsigned int)data[i + 1] << 8) | (unsigned int)data[i + 2];
		out += table[(n >> 18) & 63];
		out += table[(n >> 12) & 63];
		out += table[(n >> 6) & 63];
		out += table[n & 63];
		i += 3;
	}
	size_t rem = len - i;
	if (rem == 1) {
		unsigned int n = (unsigned int)data[i] << 16;
		out += table[(n >> 18) & 63];
		out += table[(n >> 12) & 63];
		out += "==";
	} else if (rem == 2) {
		unsigned int n = ((unsigned int)data[i] << 16) | ((unsigned int)data[i + 1] << 8);
		out += table[(n >> 18) & 63];
		out += table[(n >> 12) & 63];
		out += table[(n >> 6) & 63];
		out += '=';
	}
	return out;
}

// ---------------------------------------------------------------------------
// Minimal PNG writer (uncompressed deflate blocks)
// ---------------------------------------------------------------------------

static unsigned long LLM_Crc32(unsigned long crc, const unsigned char* data, size_t len)
{
	crc ^= 0xFFFFFFFFUL;
	for (size_t i = 0; i < len; i++) {
		crc ^= (unsigned long)data[i];
		for (int k = 0; k < 8; k++) {
			if (crc & 1UL) {
				crc = (crc >> 1) ^ 0xEDB88320UL;
			} else {
				crc = (crc >> 1);
			}
		}
	}
	return crc ^ 0xFFFFFFFFUL;
}

static unsigned long LLM_Adler32(const unsigned char* data, size_t len)
{
	unsigned long a = 1;
	unsigned long b = 0;
	for (size_t i = 0; i < len; i++) {
		a = (a + (unsigned long)data[i]) % 65521UL;
		b = (b + a) % 65521UL;
	}
	return (b << 16) | a;
}

static void LLM_Put_BE32(std::vector<unsigned char>& out, unsigned long value)
{
	out.push_back((unsigned char)((value >> 24) & 0xFF));
	out.push_back((unsigned char)((value >> 16) & 0xFF));
	out.push_back((unsigned char)((value >> 8) & 0xFF));
	out.push_back((unsigned char)(value & 0xFF));
}

static void LLM_Png_Chunk(std::vector<unsigned char>& out, const char type[4], const std::vector<unsigned char>& data)
{
	LLM_Put_BE32(out, (unsigned long)data.size());
	size_t start = out.size();
	out.insert(out.end(), type, type + 4);
	out.insert(out.end(), data.begin(), data.end());
	unsigned long crc = LLM_Crc32(0, &out[start], 4 + data.size());
	LLM_Put_BE32(out, crc);
}

static bool LLM_Encode_Png(int width, int height, const std::vector<unsigned char>& rgb, std::vector<unsigned char>& png)
{
	if (width <= 0 || height <= 0) return false;
	if (rgb.size() < (size_t)width * (size_t)height * 3) return false;

	// Raw scanlines: filter byte (0) + RGB data.
	std::vector<unsigned char> raw;
	raw.reserve((size_t)height * ((size_t)width * 3 + 1));
	for (int y = 0; y < height; y++) {
		raw.push_back(0);
		size_t row = (size_t)y * (size_t)width * 3;
		raw.insert(raw.end(), rgb.begin() + row, rgb.begin() + row + (size_t)width * 3);
	}

	// Zlib stream with stored (uncompressed) deflate blocks.
	std::vector<unsigned char> z;
	z.reserve(raw.size() + 64);
	z.push_back(0x78);
	z.push_back(0x01);
	size_t pos = 0;
	while (pos < raw.size()) {
		size_t chunk = raw.size() - pos;
		if (chunk > 65535) chunk = 65535;
		bool final_block = (pos + chunk >= raw.size());
		z.push_back(final_block ? 0x01 : 0x00);
		z.push_back((unsigned char)(chunk & 0xFF));
		z.push_back((unsigned char)((chunk >> 8) & 0xFF));
		unsigned short nlen = (unsigned short)(~chunk);
		z.push_back((unsigned char)(nlen & 0xFF));
		z.push_back((unsigned char)((nlen >> 8) & 0xFF));
		z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + chunk);
		pos += chunk;
	}
	LLM_Put_BE32(z, LLM_Adler32(raw.data(), raw.size()));

	png.clear();
	static const unsigned char signature[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
	png.insert(png.end(), signature, signature + 8);

	std::vector<unsigned char> ihdr;
	LLM_Put_BE32(ihdr, (unsigned long)width);
	LLM_Put_BE32(ihdr, (unsigned long)height);
	ihdr.push_back(8); // bit depth
	ihdr.push_back(2); // color type: truecolor RGB
	ihdr.push_back(0); // compression
	ihdr.push_back(0); // filter
	ihdr.push_back(0); // interlace
	LLM_Png_Chunk(png, "IHDR", ihdr);
	LLM_Png_Chunk(png, "IDAT", z);
	std::vector<unsigned char> empty;
	LLM_Png_Chunk(png, "IEND", empty);
	return true;
}

// ---------------------------------------------------------------------------
// Map rendering: build a small top-down PNG from the game map cells
// ---------------------------------------------------------------------------

static bool LLM_Build_Map_Png(std::vector<unsigned char>& png, int& water_pct, int& tib_pct, int& ore_pct, int& gem_pct, int& out_w, int& out_h)
{
	LLM_LOG(AI_LOG_DEBUG, "Build_Map_Png: starting map rendering");
	
	int cells_w = Map.MapCellWidth;
	int cells_h = Map.MapCellHeight;
	int off_x = Map.MapCellX;
	int off_y = Map.MapCellY;

	LLM_LOG(AI_LOG_DEBUG, "Map bounds: cells_w=%d cells_h=%d off_x=%d off_y=%d", 
		cells_w, cells_h, off_x, off_y);

	if (cells_w <= 0 || cells_h <= 0) {
		LLM_LOG(AI_LOG_WARN, "Invalid map dimensions, using defaults");
		cells_w = MAP_CELL_W;
		cells_h = MAP_CELL_H;
		off_x = 0;
		off_y = 0;
	}
	if (off_x < 0) off_x = 0;
	if (off_y < 0) off_y = 0;
	if (cells_w > MAP_CELL_W - off_x) cells_w = MAP_CELL_W - off_x;
	if (cells_h > MAP_CELL_H - off_y) cells_h = MAP_CELL_H - off_y;
	if (cells_w <= 0 || cells_h <= 0) {
		LLM_LOG(AI_LOG_ERROR, "Build_Map_Png: failed - invalid cell dimensions after clamping");
		return false;
	}

	int max_dim = (cells_w > cells_h) ? cells_w : cells_h;
	int scale = 256 / max_dim;
	if (scale < 1) scale = 1;
	if (scale > 4) scale = 4;

	out_w = cells_w * scale;
	out_h = cells_h * scale;

	LLM_LOG(AI_LOG_INFO, "Map PNG: %dx%d cells, scale=%d, output=%dx%d", 
		cells_w, cells_h, scale, out_w, out_h);

	// Check for potential overflow
	size_t rgb_size = (size_t)out_w * (size_t)out_h * 3;
	if (rgb_size > 100 * 1024 * 1024) {  // > 100MB
		LLM_LOG(AI_LOG_ERROR, "Build_Map_Png: RGB buffer too large %zu bytes, aborting", rgb_size);
		return false;
	}

	std::vector<unsigned char> rgb((size_t)out_w * (size_t)out_h * 3, 0);

	long water_count = 0;
	long tib_count = 0;
	long ore_count = 0;
	long gem_count = 0;
	long total_count = (long)cells_w * (long)cells_h;

	for (int y = 0; y < cells_h; y++) {
		for (int x = 0; x < cells_w; x++) {
			CELL cell = XY_Cell(off_x + x, off_y + y);
			LandType land = Map[cell].Land_Type();

			unsigned char r = 40, g = 40, b = 40;
			switch (land) {
				case LAND_CLEAR:	r = 60;  g = 150; b = 60;  break;
				case LAND_ROAD:		r = 150; g = 150; b = 150; break;
				case LAND_WATER:	r = 30;  g = 90;  b = 210; break;
				case LAND_ROCK:		r = 90;  g = 90;  b = 90;  break;
				case LAND_WALL:		r = 190; g = 190; b = 190; break;
				case LAND_TIBERIUM:	r = 235; g = 205; b = 40;  break;
				case LAND_BEACH:	r = 225; g = 210; b = 150; break;
				case LAND_ROUGH:	r = 130; g = 105; b = 70;  break;
				case LAND_RIVER:	r = 20;  g = 60;  b = 150; break;
				default:			r = 40;  g = 40;  b = 40;  break;
			}

			/*
			**	AIBoost 31.12 (user): the map must tell expensive gems (crystals)
			**	apart from cheap gold ore. LandType lumps them together as
			**	LAND_TIBERIUM - only CellClass::Overlay distinguishes them
			**	(OVERLAY_GEMS1..4 vs OVERLAY_GOLD1..4). Gems are drawn icy
			**	white-blue so the LLM can spot the valuable fields; the prompt
			**	legend explains the two colors.
			*/
			bool is_gem = false;
			if (land == LAND_TIBERIUM) {
				OverlayType ov = Map[cell].Overlay;
				is_gem = (ov >= OVERLAY_GEMS1 && ov <= OVERLAY_GEMS4);
				if (is_gem) {
					r = 225; g = 245; b = 255;
				}
			}

			if (land == LAND_WATER || land == LAND_RIVER) water_count++;
			if (land == LAND_TIBERIUM) {
				tib_count++;
				if (is_gem) gem_count++;
				else ore_count++;
			}

			for (int sy = 0; sy < scale; sy++) {
				int py = y * scale + sy;
				for (int sx = 0; sx < scale; sx++) {
					int px = x * scale + sx;
					size_t idx = ((size_t)py * (size_t)out_w + (size_t)px) * 3;
					rgb[idx] = r;
					rgb[idx + 1] = g;
					rgb[idx + 2] = b;
				}
			}
		}
	}

	water_pct = (int)((water_count * 100) / total_count);
	tib_pct = (int)((tib_count * 100) / total_count);
	ore_pct = (int)((ore_count * 100) / total_count);
	gem_pct = (int)((gem_count * 100) / total_count);
	
	LLM_LOG(AI_LOG_INFO, "Map stats: water=%d%%, tiberium=%d%% (ore=%d%%, gems=%d%%), total_cells=%ld", 
		water_pct, tib_pct, ore_pct, gem_pct, total_count);
	
	bool result = LLM_Encode_Png(out_w, out_h, rgb, png);
	LLM_LOG(AI_LOG_INFO, "Build_Map_Png: PNG encoding %s, size=%zu bytes", 
		result ? "succeeded" : "FAILED", png.size());
	
	return result;
}

// ---------------------------------------------------------------------------
// Prompt building
// ---------------------------------------------------------------------------

static std::string LLM_Build_Navy_Prompt(int faction_is_soviet, int map_w, int map_h, int water_pct, int ore_pct, int gem_pct, bool send_image)
{
	std::string p;
	p += "You are an expert strategy analyst for Command & Conquer: Red Alert (Remastered).\n";
	p += "Faction: ";
	p += (faction_is_soviet ? "ussr" : "allies");
	p += "\n";
	if (send_image) {
		p += "The attached image is a top-down map of the battlefield.\n";
		p += "Legend: blue = water, green = land, yellow = cheap ore (gold tiberium), ice-white = valuable gems (crystals, worth ~3x more per load - the AI economy prioritizes gem fields), gray = rock, tan = beach, dark = impassable.\n";
	}
	p += "Task (useNavy): analyze the prospects of naval warfare on this map for the ";
	p += (faction_is_soviet ? "ussr" : "allies");
	p += " faction.\n";
	p += "Map data: ";
	p += LLM_Num_To_String((long)map_w);
	p += "x";
	p += LLM_Num_To_String((long)map_h);
	p += " cells; water ";
	p += LLM_Num_To_String((long)water_pct);
	p += "%; ore ";
	p += LLM_Num_To_String((long)ore_pct);
	p += "%; gems ";
	p += LLM_Num_To_String((long)gem_pct);
	p += "%.\n";
	p += "Consider: total and connected water area, islands, chokepoints, whether enemy bases can be reached by sea, safe shipyard/sub-pen locations, and whether ground-only play is sufficient.\n";
	p += "IMPORTANT: rivers, straits or any blue channel that splits the map into separate land regions are NAVIGABLE - ships travel them to cross between separated areas. A waterway dividing the map NEVER means 'no navy'.\n";
	p += "Decision rules:\n";
	p += "- Connected water separates bases/landmasses (river, strait, islands) -> use_navy at minimum; only_navy when ground routes are blocked or most of the map is sea/islands.\n";
	p += "- ground_only ONLY if there is essentially no navigable water on the map, or all enemies share one continuous landmass with direct overland paths and a navy would add nothing.\n";
	p += "Return ONLY one of these exact tokens (enum useNavy):\n";
	p += "- use_navy: a navy is useful alongside ground forces (mixed approach)\n";
	p += "- only_navy: naval warfare is the main or only viable way to win (islands, separated bases)\n";
	p += "- ground_only: water is absent or irrelevant; do not build a navy\n";
	p += "Answer with the token only, no explanation.";
	return p;
}

static int LLM_Parse_Navy_Decision(const std::string& text)
{
	std::string low;
	low.reserve(text.size());
	for (size_t i = 0; i < text.size(); i++) {
		char c = text[i];
		if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
		low += c;
	}

	const char* tokens[3] = { "use_navy", "only_navy", "ground_only" };
	const int values[3] = { LLM_NAVY_USE, LLM_NAVY_ONLY, LLM_NAVY_GROUND };
	const char* alt[3] = { "use navy", "only navy", "ground only" };

	int result = LLM_NAVY_UNKNOWN;
	size_t best = (size_t)-1;
	for (int i = 0; i < 3; i++) {
		size_t pos = low.find(tokens[i]);
		if (pos != std::string::npos && pos < best) {
			best = pos;
			result = values[i];
		}
	}
	if (result == LLM_NAVY_UNKNOWN) {
		for (int i = 0; i < 3; i++) {
			size_t pos = low.find(alt[i]);
			if (pos != std::string::npos && pos < best) {
				best = pos;
				result = values[i];
			}
		}
	}
	return result;
}

// ---------------------------------------------------------------------------
// SPEC 2026-12-30: infantry-rush prompt + parser (one-shot at match start).
// ---------------------------------------------------------------------------

static std::string LLM_Build_Rush_Prompt(int faction_is_soviet, int base_dist_cells,
	int map_w, int map_h, int water_pct, int ore_pct, int gem_pct, bool send_image)
{
	std::string p;
	p += "You are an expert strategy analyst for Command & Conquer: Red Alert (Remastered).\n";
	p += "Faction: ";
	p += (faction_is_soviet ? "ussr" : "allies");
	p += "\n";
	if (send_image) {
		p += "The attached image is a top-down map of the battlefield.\n";
		p += "Legend: blue = water, green = land, yellow = cheap ore (gold tiberium), ice-white = valuable gems (crystals, worth ~3x more per load - the AI economy prioritizes gem fields), gray = rock, tan = beach, dark = impassable.\n";
	}
	p += "Task (infantryRush): both starting bases are already placed. The distance between our construction yard and the nearest enemy construction yard is ";
	p += LLM_Num_To_String((long)base_dist_cells);
	p += " cells (Chebyshev distance; map is ";
	p += LLM_Num_To_String((long)map_w);
	p += "x";
	p += LLM_Num_To_String((long)map_h);
	p += " cells, water ";
	p += LLM_Num_To_String((long)water_pct);
	p += "%, ore ";
	p += LLM_Num_To_String((long)ore_pct);
	p += "%, gems ";
	p += LLM_Num_To_String((long)gem_pct);
	p += "%).\n";
	p += "Decide whether this faction should open with a FAST INFANTRY RUSH: barracks first, mass infantry, and pressure the enemy base early, instead of the normal economy/tank build order.\n";
	p += "Consider: the short base distance (a rush is only viable when the bases are close), the terrain between the bases (water channels, cliffs or chokepoints can block a foot attack even at short distance), the faction's infantry, and the attached map image.\n";
	p += "Return ONLY one of these exact tokens:\n";
	p += "- infantry_rush: the bases are close and a land attack is feasible - rush with infantry now\n";
	p += "- normal: do NOT rush - play the normal build order\n";
	p += "Answer with the token only, no explanation.";
	return p;
}

static int LLM_Parse_Rush_Decision(const std::string& text)
{
	std::string low;
	low.reserve(text.size());
	for (size_t i = 0; i < text.size(); i++) {
		char c = text[i];
		if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
		low += c;
	}

	const char* tokens[2] = { "infantry_rush", "normal" };
	const int values[2] = { LLM_RUSH_YES, LLM_RUSH_NO };
	const char* alt[2] = { "infantry rush", "no rush" };

	int result = LLM_RUSH_UNKNOWN;
	size_t best = (size_t)-1;
	for (int i = 0; i < 2; i++) {
		size_t pos = low.find(tokens[i]);
		if (pos != std::string::npos && pos < best) {
			best = pos;
			result = values[i];
		}
	}
	if (result == LLM_RUSH_UNKNOWN) {
		for (int i = 0; i < 2; i++) {
			size_t pos = low.find(alt[i]);
			if (pos != std::string::npos && pos < best) {
				best = pos;
				result = values[i];
			}
		}
	}
	return result;
}

// ---------------------------------------------------------------------------
// Minimal HTTP/1.1 client over Winsock (plain HTTP, local network only)
// ---------------------------------------------------------------------------

struct LLM_Parsed_Url {
	std::string host;
	int port;
	std::string path;
};

static bool LLM_Parse_Url(const std::string& url, LLM_Parsed_Url& out)
{
	const std::string prefix = "http://";
	if (url.size() <= prefix.size() || url.compare(0, prefix.size(), prefix) != 0) {
		return false;
	}
	size_t start = prefix.size();
	size_t slash = url.find('/', start);
	std::string hostport = (slash == std::string::npos) ? url.substr(start) : url.substr(start, slash - start);
	out.path = (slash == std::string::npos) ? "/" : url.substr(slash);
	out.port = 80;
	size_t colon = hostport.rfind(':');
	if (colon != std::string::npos) {
		out.host = hostport.substr(0, colon);
		int port = 0;
		for (size_t i = colon + 1; i < hostport.size(); i++) {
			char c = hostport[i];
			if (c < '0' || c > '9') return false;
			port = port * 10 + (c - '0');
			if (port > 65535) return false;
		}
		if (port > 0) out.port = port;
	} else {
		out.host = hostport;
	}
	return !out.host.empty();
}

static bool LLM_Resolve_Host(const std::string& host, unsigned long& addr)
{
	unsigned long a = inet_addr(host.c_str());
	if (a != INADDR_NONE) {
		addr = a;
		return true;
	}
	struct hostent* he = gethostbyname(host.c_str());
	if (he == NULL || he->h_addr_list[0] == NULL) {
		return false;
	}
	memcpy(&addr, he->h_addr_list[0], 4);
	return true;
}

static std::string LLM_Decode_Chunked(const std::string& data)
{
	std::string out;
	size_t pos = 0;
	while (pos < data.size()) {
		size_t line_end = data.find("\r\n", pos);
		if (line_end == std::string::npos) break;
		size_t semi = data.find(';', pos);
		if (semi == std::string::npos || semi > line_end) semi = line_end;
		unsigned long chunk_len = 0;
		bool valid = true;
		for (size_t i = pos; i < semi; i++) {
			char c = data[i];
			int v = -1;
			if (c >= '0' && c <= '9') v = c - '0';
			else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
			else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
			else if (c == ' ' || c == '\t') continue;
			else { valid = false; break; }
			chunk_len = chunk_len * 16 + (unsigned long)v;
		}
		if (!valid || chunk_len == 0) break;
		pos = line_end + 2;
		if (pos + chunk_len > data.size()) {
			out.append(data, pos, data.size() - pos);
			break;
		}
		out.append(data, pos, (size_t)chunk_len);
		pos += (size_t)chunk_len;
		if (pos + 2 <= data.size() && data[pos] == '\r' && data[pos + 1] == '\n') {
			pos += 2;
		}
	}
	return out;
}

static bool LLM_Http_Post(const std::string& endpoint, const std::string& api_key, const std::string& body, int timeout_ms, std::string& response, std::string& error)
{
	LLM_LOG(AI_LOG_DEBUG, "HTTP POST to: %s (body_size=%zu, timeout=%dms)", 
		endpoint.c_str(), body.size(), timeout_ms);
	
	response.clear();
	error.clear();

	LLM_Parsed_Url url;
	if (!LLM_Parse_Url(endpoint, url)) {
		LLM_LOG(AI_LOG_ERROR, "HTTP Parse_Url FAILED for: %s", endpoint.c_str());
		error = "unsupported or invalid endpoint URL (only http://host:port/path is supported)";
		return false;
	}
	
	LLM_LOG(AI_LOG_DEBUG, "Parsed URL: host=%s port=%d path=%s", 
		url.host.c_str(), url.port, url.path.c_str());

	WSADATA wsa;
	if (WSAStartup(MAKEWORD(1, 1), &wsa) != 0) {
		int err = WSAGetLastError();
		LLM_LOG(AI_LOG_ERROR, "WSAStartup failed, error=%d", err);
		error = "WSAStartup failed";
		return false;
	}
	LLM_LOG(AI_LOG_DEBUG, "WSAStartup OK, wsa.wVersion=%d", wsa.wVersion);

	unsigned long ip = 0;
	if (!LLM_Resolve_Host(url.host, ip)) {
		LLM_LOG(AI_LOG_ERROR, "Host resolution FAILED: %s", url.host.c_str());
		WSACleanup();
		return false;
	}
	LLM_LOG(AI_LOG_DEBUG, "Host resolved: %s -> %lu", url.host.c_str(), ip);

	SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (sock == INVALID_SOCKET) {
		int err = WSAGetLastError();
		LLM_LOG(AI_LOG_ERROR, "socket() failed, error=%d", err);
		error = "socket() failed";
		WSACleanup();
		return false;
	}
	LLM_LOG(AI_LOG_DEBUG, "Socket created: %d", (int)sock);

	DWORD timeout = (timeout_ms > 0) ? (DWORD)timeout_ms : 60000UL;
	setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
	setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout));
	LLM_LOG(AI_LOG_DEBUG, "Socket timeout set to %lu ms", timeout);

	struct sockaddr_in sa;
	memset(&sa, 0, sizeof(sa));
	sa.sin_family = AF_INET;
	sa.sin_port = htons((u_short)url.port);
	sa.sin_addr.s_addr = ip;

	if (connect(sock, (struct sockaddr*)&sa, sizeof(sa)) == SOCKET_ERROR) {
		int err = WSAGetLastError();
		LLM_LOG(AI_LOG_ERROR, "connect() FAILED, error=%d (is LM Studio server running?)", err);
		error = "connect() failed (is LM Studio server running?)";
		closesocket(sock);
		WSACleanup();
		return false;
	}
	LLM_LOG(AI_LOG_INFO, "Connected to server successfully");

	std::string request;
	request += "POST " + url.path + " HTTP/1.1\r\n";
	request += "Host: " + url.host + ":" + LLM_Num_To_String((long)url.port) + "\r\n";
	request += "Content-Type: application/json\r\n";
	request += "Accept: application/json\r\n";
	if (!api_key.empty()) {
		request += "Authorization: Bearer " + api_key + "\r\n";
	}
	request += "Content-Length: " + LLM_Num_To_String((long)body.size()) + "\r\n";
	request += "Connection: close\r\n\r\n";
	request += body;

	size_t sent_total = 0;
	int send_attempts = 0;
	while (sent_total < request.size()) {
		send_attempts++;
		int sent = send(sock, request.c_str() + sent_total, (int)(request.size() - sent_total), 0);
		if (sent <= 0) {
			int err = WSAGetLastError();
			LLM_LOG(AI_LOG_ERROR, "send() FAILED on attempt %d, sent=%d/%zu, error=%d", 
				send_attempts, sent, sent_total, err);
			error = "send() failed";
			closesocket(sock);
			WSACleanup();
			return false;
		}
		sent_total += (size_t)sent;
	}
	LLM_LOG(AI_LOG_DEBUG, "Request sent successfully: %zu bytes in %d attempts", 
		sent_total, send_attempts);

	std::string raw;
	char buffer[8192];
	bool read_error = false;
	int recv_attempts = 0;
	while (true) {
		recv_attempts++;
		int received = recv(sock, buffer, (int)sizeof(buffer), 0);
		if (received > 0) {
			raw.append(buffer, (size_t)received);
			if (raw.size() > 8 * 1024 * 1024) {
				LLM_LOG(AI_LOG_WARN, "Response exceeds 8MB limit, stopping read after %d attempts", recv_attempts);
				break;
			}
		} else if (received == 0) {
			LLM_LOG(AI_LOG_DEBUG, "Connection closed by server after %d recv attempts, received %zu bytes", 
				recv_attempts, raw.size());
			break;
		} else {
			int err = WSAGetLastError();
			LLM_LOG(AI_LOG_ERROR, "recv() failed on attempt %d, error=%d", recv_attempts, err);
			read_error = true;
			break;
		}
	}

	closesocket(sock);
	WSACleanup();

	if (raw.empty()) {
		LLM_LOG(AI_LOG_ERROR, "Empty HTTP response received");
		error = read_error ? "recv() failed or timed out" : "empty HTTP response";
		return false;
	}
	LLM_LOG(AI_LOG_DEBUG, "Response received: %zu bytes total", raw.size());

	size_t header_end = raw.find("\r\n\r\n");
	if (header_end == std::string::npos) {
		error = "malformed HTTP response (no header terminator)";
		return false;
	}

	std::string headers = raw.substr(0, header_end);
	std::string body_out = raw.substr(header_end + 4);

	// Check HTTP status.
	size_t sp = headers.find(' ');
	if (sp != std::string::npos) {
		int status = 0;
		for (size_t i = sp + 1; i < headers.size() && headers[i] >= '0' && headers[i] <= '9'; i++) {
			status = status * 10 + (headers[i] - '0');
		}
		if (status != 200) {
			error = "HTTP status ";
			error += LLM_Num_To_String((long)status);
		}
	}

	// Lowercase headers for simple checks.
	std::string low_headers;
	low_headers.reserve(headers.size());
	for (size_t i = 0; i < headers.size(); i++) {
		char c = headers[i];
		if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
		low_headers += c;
	}

	if (low_headers.find("transfer-encoding: chunked") != std::string::npos) {
		body_out = LLM_Decode_Chunked(body_out);
	} else {
		size_t cl_pos = low_headers.find("content-length:");
		if (cl_pos != std::string::npos) {
			size_t p = cl_pos + 15;
			size_t content_len = 0;
			while (p < low_headers.size() && low_headers[p] >= '0' && low_headers[p] <= '9') {
				content_len = content_len * 10 + (size_t)(low_headers[p] - '0');
				p++;
			}
			if (content_len > 0 && body_out.size() > content_len) {
				body_out.resize(content_len);
			}
		}
	}

	response = body_out;
	return error.empty();
}

// ---------------------------------------------------------------------------
// Parse assistant content out of the chat completion JSON
// ---------------------------------------------------------------------------

static bool LLM_Extract_Assistant_Content(const std::string& body, std::string& content)
{
	const std::string key = "\"content\"";
	size_t pos = 0;
	while (true) {
		pos = body.find(key, pos);
		if (pos == std::string::npos) return false;

		size_t p = pos + key.size();
		while (p < body.size() && (body[p] == ' ' || body[p] == '\t' || body[p] == '\r' || body[p] == '\n' || body[p] == ':')) {
			p++;
		}
		if (p >= body.size()) return false;
		if (body[p] == '"') {
			p++;
			std::string s;
			while (p < body.size()) {
				char c = body[p++];
				if (c == '\\') {
					if (p >= body.size()) break;
					char e = body[p++];
					if (e == 'n') s += '\n';
					else if (e == 'r') s += '\r';
					else if (e == 't') s += '\t';
					else if (e == 'u') {
						if (p + 4 <= body.size()) {
							unsigned int cp = 0;
							for (int k = 0; k < 4; k++) {
								char h = body[p + k];
								int v = 0;
								if (h >= '0' && h <= '9') v = h - '0';
								else if (h >= 'a' && h <= 'f') v = h - 'a' + 10;
								else if (h >= 'A' && h <= 'F') v = h - 'A' + 10;
								cp = cp * 16 + (unsigned int)v;
							}
							p += 4;
							if (cp < 128) s += (char)cp;
							else s += '?';
						}
					} else {
						s += e;
					}
				} else if (c == '"') {
					content = s;
					return true;
				} else {
					s += c;
				}
			}
		}
		pos += key.size();
	}
}

// ---------------------------------------------------------------------------
// Background worker
// ---------------------------------------------------------------------------

struct LLM_Navy_Request {
	int house_id;
	int generation;
	std::vector<unsigned char> png;
	std::string prompt;
	std::string endpoint;
	std::string model;
	std::string api_key;
	int timeout_ms;
	bool debug;
};

// SPEC 2026-12-30: one-shot infantry-rush analysis request (same shape as the
// navy request plus the base-to-base distance the prompt was built from).
struct LLM_Rush_Request {
	int house_id;
	int generation;
	int base_dist_cells;
	std::vector<unsigned char> png;
	std::string prompt;
	std::string endpoint;
	std::string model;
	std::string api_key;
	int timeout_ms;
	bool debug;
};

static std::string LLM_Build_Chat_Body(const std::string& model, const std::string& prompt, const std::vector<unsigned char>& png, bool send_image)
{
	std::string body;
	body.reserve(prompt.size() + png.size() * 2 + 512);
	body += "{\"model\":\"" + LLM_Json_Escape(model) + "\",";
	// Reasoning models burn the whole budget on reasoning_content unless max_tokens is generous.
	long navyMaxTokens = (Rule.AILLMMaxTokens > 0) ? Rule.AILLMMaxTokens : 512;
	body += "\"temperature\":0.1,\"max_tokens\":" + LLM_Num_To_String(navyMaxTokens) + ",\"stream\":false,";
	body += "\"messages\":[";
	body += "{\"role\":\"system\",\"content\":\"You are a concise military strategy analyst. Follow the output format strictly.\"},";
	body += "{\"role\":\"user\",\"content\":";
	if (send_image && !png.empty()) {
		std::string b64 = LLM_Base64_Encode(png.empty() ? NULL : &png[0], png.size());
		body += "[{\"type\":\"text\",\"text\":\"" + LLM_Json_Escape(prompt) + "\"},";
		body += "{\"type\":\"image_url\",\"image_url\":{\"url\":\"data:image/png;base64,";
		body += b64;
		body += "\"}}]";
	} else {
		body += "\"" + LLM_Json_Escape(prompt) + "\"";
	}
	body += "}]}";
	return body;
}

static unsigned __stdcall LLM_Navy_Thread_Proc(void* param)
{
	LLM_Navy_Request* req = (LLM_Navy_Request*)param;
	int decision = LLM_NAVY_UNKNOWN;
	bool success = false;
	DWORD started = GetTickCount();
	
	LLM_LOG(AI_LOG_INFO, "=== LLM Navy Thread START === house_id=%d, generation=%d, png_size=%zu", 
		req->house_id, req->generation, req->png.size());

	if (req->debug && !req->png.empty()) {
		char png_path[600];
		LLM_Aux_Path("aiboost-llm-map.png", png_path, sizeof(png_path));
		FILE* pf = fopen(png_path, "wb");
		if (pf) {
			fwrite(&req->png[0], 1, req->png.size(), pf);
			fclose(pf);
			LLM_LOG(AI_LOG_DEBUG, "Map PNG saved to %s (%zu bytes)", png_path, req->png.size());
		} else {
			int err = errno;
			LLM_LOG(AI_LOG_WARN, "Failed to save map PNG to %s (errno=%d)", png_path, err);
		}
	}

	std::string body = LLM_Build_Chat_Body(req->model, req->prompt, req->png, req->png.size() > 0);
	LLM_LOG(AI_LOG_DEBUG, "Chat body built: %zu bytes", body.size());
	
	std::string response;
	std::string error;
	bool http_ok = LLM_Http_Post(req->endpoint, req->api_key, body, req->timeout_ms, response, error);
	DWORD elapsed = GetTickCount() - started;
	
	LLM_LOG(AI_LOG_INFO, "HTTP request %s in %lu ms (body=%zu bytes, response=%zu bytes)", 
		http_ok ? "OK" : "FAILED", elapsed, body.size(), response.size());
	
	if (!error.empty()) {
		LLM_LOG(AI_LOG_ERROR, "HTTP error: %s", error.c_str());
	}

	std::string content;
	if (http_ok) {
		if (LLM_Extract_Assistant_Content(response, content)) {
			decision = LLM_Parse_Navy_Decision(content);
			if (decision != LLM_NAVY_UNKNOWN) success = true;
		}
	}

	if (req->debug) {
		std::string log = "----- useNavy response -----\n";
		log += "house: " + LLM_Num_To_String((long)req->house_id);
		log += " generation: " + LLM_Num_To_String((long)req->generation);
		log += " elapsed_ms: " + LLM_Num_To_String((long)elapsed) + "\n";
		log += "http_ok: ";
		log += (http_ok ? "yes" : "no");
		log += " request_body_bytes: " + LLM_Num_To_String((long)body.size()) + "\n";
		if (!error.empty()) log += "http error: " + error + "\n";
		log += "assistant content: ";
		log += content.empty() ? "(empty)" : content;
		log += "\n";
		log += "decision: " + LLM_Num_To_String((long)decision);
		log += " (" + std::string(LLM_Navy_Decision_Name(decision)) + ")";
		log += success ? " [ok]" : " [failed]";
		log += "\n";
		if (!response.empty()) {
			char resp_path[600];
			LLM_Aux_Path("aiboost-llm-response.json", resp_path, sizeof(resp_path));
			FILE* rf = fopen(resp_path, "wb");
			if (rf) {
				fwrite(response.data(), 1, response.size(), rf);
				fclose(rf);
			} else {
				int err = errno;
				LLM_LOG(AI_LOG_WARN, "Failed to save raw response to %s (errno=%d)", resp_path, err);
			}
			log += "raw_response_bytes: " + LLM_Num_To_String((long)response.size());
			log += " (saved to " + std::string(resp_path) + ")\n";
			log += "raw_response:\n" + response.substr(0, 16384) + "\n";
		}
		LLM_Debug_Log(true, log.c_str());
	}

	LONG current_gen = InterlockedCompareExchange(&g_generation, 0, 0);
	if (success && req->generation == (int)current_gen) {
		if (req->house_id >= 0 && req->house_id < HOUSE_COUNT) {
			InterlockedExchange(&g_decisions[req->house_id], (LONG)decision);
			LLM_LOG(AI_LOG_INFO, "Decision stored: house_id=%d, decision=%d (%s)", 
				req->house_id, decision, LLM_Navy_Decision_Name(decision));
		}
	} else if (!success) {
		// Avoid hammering a missing server every AI tick.
		InterlockedExchange(&g_cooldown_until, (LONG)(GetTickCount() + 15000UL));
		LLM_LOG(AI_LOG_WARN, "Request FAILED - cooldown set to 15s. Generation mismatch: req=%d curr=%d", 
			req->generation, (int)current_gen);
	}

	delete req;
	InterlockedExchange(&g_busy, 0);
	
	DWORD total_time = GetTickCount() - started;
	LLM_LOG(AI_LOG_INFO, "=== LLM Navy Thread END === total_time=%lu ms, success=%s", 
		total_time, success ? "YES" : "NO");
	
	return 0;
}

// SPEC 2026-12-30: infantry-rush worker thread (mirrors the navy thread; its
// own busy flag, its own cooldown, generation-guarded result store).
static unsigned __stdcall LLM_Rush_Thread_Proc(void* param)
{
	LLM_Rush_Request* req = (LLM_Rush_Request*)param;
	int decision = LLM_RUSH_UNKNOWN;
	bool success = false;
	DWORD started = GetTickCount();

	LLM_LOG(AI_LOG_INFO, "=== LLM Rush Thread START === house_id=%d, generation=%d, base_dist=%d, png_size=%zu",
		req->house_id, req->generation, req->base_dist_cells, req->png.size());

	std::string body = LLM_Build_Chat_Body(req->model, req->prompt, req->png, req->png.size() > 0);
	LLM_LOG(AI_LOG_DEBUG, "Rush chat body built: %zu bytes", body.size());

	std::string response;
	std::string error;
	bool http_ok = LLM_Http_Post(req->endpoint, req->api_key, body, req->timeout_ms, response, error);
	DWORD elapsed = GetTickCount() - started;

	LLM_LOG(AI_LOG_INFO, "Rush HTTP request %s in %lu ms (body=%zu bytes, response=%zu bytes)",
		http_ok ? "OK" : "FAILED", elapsed, body.size(), response.size());

	if (!error.empty()) {
		LLM_LOG(AI_LOG_ERROR, "Rush HTTP error: %s", error.c_str());
	}

	std::string content;
	if (http_ok) {
		if (LLM_Extract_Assistant_Content(response, content)) {
			decision = LLM_Parse_Rush_Decision(content);
			if (decision != LLM_RUSH_UNKNOWN) success = true;
		}
	}

	if (req->debug) {
		std::string log = "----- infantryRush response -----\n";
		log += "house: " + LLM_Num_To_String((long)req->house_id);
		log += " generation: " + LLM_Num_To_String((long)req->generation);
		log += " base_dist_cells: " + LLM_Num_To_String((long)req->base_dist_cells);
		log += " elapsed_ms: " + LLM_Num_To_String((long)elapsed) + "\n";
		log += "http_ok: ";
		log += (http_ok ? "yes" : "no");
		log += " request_body_bytes: " + LLM_Num_To_String((long)body.size()) + "\n";
		if (!error.empty()) log += "http error: " + error + "\n";
		log += "assistant content: ";
		log += content.empty() ? "(empty)" : content;
		log += "\n";
		log += "decision: " + LLM_Num_To_String((long)decision);
		log += " (" + std::string(LLM_Rush_Decision_Name(decision)) + ")";
		log += success ? " [ok]" : " [failed]";
		log += "\n";
		if (!response.empty()) {
			char resp_path[600];
			LLM_Aux_Path("aiboost-llm-rush-response.json", resp_path, sizeof(resp_path));
			FILE* rf = fopen(resp_path, "wb");
			if (rf) {
				fwrite(response.data(), 1, response.size(), rf);
				fclose(rf);
			} else {
				int err = errno;
				LLM_LOG(AI_LOG_WARN, "Failed to save rush raw response to %s (errno=%d)", resp_path, err);
			}
			log += "raw_response_bytes: " + LLM_Num_To_String((long)response.size());
			log += " (saved to " + std::string(resp_path) + ")\n";
			log += "raw_response:\n" + response.substr(0, 16384) + "\n";
		}
		LLM_Debug_Log(true, log.c_str());
	}

	LONG current_gen = InterlockedCompareExchange(&g_generation, 0, 0);
	if (success && req->generation == (int)current_gen) {
		if (req->house_id >= 0 && req->house_id < HOUSE_COUNT) {
			InterlockedExchange(&g_rush_decisions[req->house_id], (LONG)decision);
			LLM_LOG(AI_LOG_INFO, "Rush decision stored: house_id=%d, decision=%d (%s)",
				req->house_id, decision, LLM_Rush_Decision_Name(decision));
		}
	} else if (!success) {
		// Avoid hammering a missing server every poll window.
		InterlockedExchange(&g_rush_cooldown_until, (LONG)(GetTickCount() + 15000UL));
		LLM_LOG(AI_LOG_WARN, "Rush request FAILED - cooldown set to 15s. Generation mismatch: req=%d curr=%d",
			req->generation, (int)current_gen);
	}

	delete req;
	InterlockedExchange(&g_rush_busy, 0);

	DWORD total_time = GetTickCount() - started;
	LLM_LOG(AI_LOG_INFO, "=== LLM Rush Thread END === total_time=%lu ms, success=%s",
		total_time, success ? "YES" : "NO");

	return 0;
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

bool LLMStrategy_RequestNavyAnalysis(int house_id, int faction_is_soviet)
{
	// Ensure AILog is initialized
	LLM_Ensure_AILog();
	
	LLM_LOG(AI_LOG_INFO, "=== RequestNavyAnalysis START === house_id=%d, faction=%s", 
		house_id, faction_is_soviet ? "USSR" : "Allies");
	
	Ensure_State_Initialized();

	if (house_id < 0 || house_id >= HOUSE_COUNT) {
		LLM_LOG(AI_LOG_ERROR, "RequestNavyAnalysis: INVALID house_id=%d", house_id);
		return false;
	}
	if (!Rule.AIUseLLM) {
		LLM_LOG(AI_LOG_DEBUG, "RequestNavyAnalysis: AIUseLLM is disabled");
		return false;
	}

	DWORD now = GetTickCount();
	LONG cooldown = InterlockedCompareExchange(&g_cooldown_until, 0, 0);
	if ((LONG)now < cooldown) {
		LLM_LOG(AI_LOG_DEBUG, "RequestNavyAnalysis: IN COOLDOWN, %lu ms remaining", 
			(LONG)cooldown - now);
		return false;
	}

	// Only one request in flight at a time.
	if (InterlockedCompareExchange(&g_busy, 1, 0) != 0) {
		LLM_LOG(AI_LOG_WARN, "RequestNavyAnalysis: BUSY - previous request still in flight");
		return false;
	}

	std::vector<unsigned char> png;
	int water_pct = 0;
	int tib_pct = 0;
	int ore_pct = 0;
	int gem_pct = 0;
	int map_w = 0;
	int map_h = 0;
	
	LLM_LOG(AI_LOG_INFO, "Building map PNG for house %d...", house_id);
	if (!LLM_Build_Map_Png(png, water_pct, tib_pct, ore_pct, gem_pct, map_w, map_h)) {
		LLM_LOG(AI_LOG_ERROR, "RequestNavyAnalysis: FAILED to render map PNG");
		InterlockedExchange(&g_busy, 0);
		return false;
	}
	InterlockedExchange(&g_last_water_pct, (LONG)water_pct);

	LLM_Navy_Request* req = new LLM_Navy_Request();
	req->house_id = house_id;
	req->generation = (int)InterlockedCompareExchange(&g_generation, 0, 0);
	req->png.swap(png);
	req->prompt = LLM_Build_Navy_Prompt(faction_is_soviet, map_w, map_h, water_pct, ore_pct, gem_pct, Rule.AILLMSendMapImage);
	req->endpoint = (Rule.AILLMEndpoint[0] != 0) ? std::string(Rule.AILLMEndpoint) : std::string("http://localhost:1234/v1/chat/completions");
	req->model = (Rule.AILLMModel[0] != 0) ? std::string(Rule.AILLMModel) : std::string("local-model");
	req->api_key = (Rule.AILLMApiKey[0] != 0) ? std::string(Rule.AILLMApiKey) : std::string("lm-studio");
	req->timeout_ms = Rule.AILLMTimeoutMs;
	req->debug = Rule.AILLMDebug;

	bool image_sent = Rule.AILLMSendMapImage && !req->png.empty();
	if (!Rule.AILLMSendMapImage) {
		req->png.clear();
	}

	if (Rule.AILLMDebug) {
		std::string log;
		log += "=== useNavy analysis request ===\n";
		log += "house: " + LLM_Num_To_String((long)house_id);
		log += " faction: ";
		log += (faction_is_soviet ? "ussr" : "allies");
		log += "\nmap: " + LLM_Num_To_String((long)map_w);
		log += "x" + LLM_Num_To_String((long)map_h);
		log += " cells, water " + LLM_Num_To_String((long)water_pct);
		log += "%, tiberium " + LLM_Num_To_String((long)tib_pct);
		log += "% (ore " + LLM_Num_To_String((long)ore_pct);
		log += "%, gems " + LLM_Num_To_String((long)gem_pct) + "%)\n";
		log += "image_sent: ";
		log += (image_sent ? "yes" : "no");
		log += ", png_bytes: " + LLM_Num_To_String((long)req->png.size()) + "\n";
		log += "endpoint: " + req->endpoint + "\n";
		log += "model: " + req->model + "\n";
		log += "timeout_ms: " + LLM_Num_To_String((long)req->timeout_ms) + "\n";
		log += "prompt:\n" + req->prompt;
		LLM_Debug_Log(true, log.c_str());
	}

	unsigned thread_id = 0;
	uintptr_t h = _beginthreadex(NULL, 0, LLM_Navy_Thread_Proc, req, 0, &thread_id);
	if (h == 0) {
		LLM_LOG(AI_LOG_ERROR, "RequestNavyAnalysis: FAILED to create worker thread");
		delete req;
		InterlockedExchange(&g_busy, 0);
		return false;
	}
	CloseHandle((HANDLE)h);
	
	LLM_LOG(AI_LOG_INFO, "=== RequestNavyAnalysis END === thread_id=%u, thread_handle=%p", 
		thread_id, (void*)h);
	
	return true;
}

// SPEC 2026-12-30: start the one-shot infantry-rush analysis for a house.
// Mirrors LLMStrategy_RequestNavyAnalysis: gates on its OWN busy flag and
// cooldown (the navy worker may still be in flight), renders the map on the
// game thread, and hands everything to LLM_Rush_Thread_Proc.
bool LLMStrategy_RequestRushAnalysis(int house_id, int faction_is_soviet, int base_dist_cells)
{
	LLM_Ensure_AILog();

	LLM_LOG(AI_LOG_INFO, "=== RequestRushAnalysis START === house_id=%d, faction=%s, base_dist=%d",
		house_id, faction_is_soviet ? "USSR" : "Allies", base_dist_cells);

	Ensure_State_Initialized();

	if (house_id < 0 || house_id >= HOUSE_COUNT) {
		LLM_LOG(AI_LOG_ERROR, "RequestRushAnalysis: INVALID house_id=%d", house_id);
		return false;
	}
	if (!Rule.AIUseLLM) {
		LLM_LOG(AI_LOG_DEBUG, "RequestRushAnalysis: AIUseLLM is disabled");
		return false;
	}

	DWORD now = GetTickCount();
	LONG cooldown = InterlockedCompareExchange(&g_rush_cooldown_until, 0, 0);
	if ((LONG)now < cooldown) {
		LLM_LOG(AI_LOG_DEBUG, "RequestRushAnalysis: IN COOLDOWN, %lu ms remaining",
			(LONG)cooldown - now);
		return false;
	}

	// Only one rush request in flight at a time (separate slot from the navy
	// worker - the two one-shot queries may overlap safely).
	if (InterlockedCompareExchange(&g_rush_busy, 1, 0) != 0) {
		LLM_LOG(AI_LOG_DEBUG, "RequestRushAnalysis: BUSY - previous rush request still in flight");
		return false;
	}

	std::vector<unsigned char> png;
	int water_pct = 0;
	int tib_pct = 0;
	int ore_pct = 0;
	int gem_pct = 0;
	int map_w = 0;
	int map_h = 0;

	LLM_LOG(AI_LOG_INFO, "Building map PNG for rush analysis (house %d)...", house_id);
	if (!LLM_Build_Map_Png(png, water_pct, tib_pct, ore_pct, gem_pct, map_w, map_h)) {
		LLM_LOG(AI_LOG_ERROR, "RequestRushAnalysis: FAILED to render map PNG");
		InterlockedExchange(&g_rush_busy, 0);
		return false;
	}
	InterlockedExchange(&g_last_water_pct, (LONG)water_pct);

	LLM_Rush_Request* req = new LLM_Rush_Request();
	req->house_id = house_id;
	req->generation = (int)InterlockedCompareExchange(&g_generation, 0, 0);
	req->base_dist_cells = base_dist_cells;
	req->png.swap(png);
	req->prompt = LLM_Build_Rush_Prompt(faction_is_soviet, base_dist_cells, map_w, map_h,
		water_pct, ore_pct, gem_pct, Rule.AILLMSendMapImage);
	req->endpoint = (Rule.AILLMEndpoint[0] != 0) ? std::string(Rule.AILLMEndpoint) : std::string("http://localhost:1234/v1/chat/completions");
	req->model = (Rule.AILLMModel[0] != 0) ? std::string(Rule.AILLMModel) : std::string("local-model");
	req->api_key = (Rule.AILLMApiKey[0] != 0) ? std::string(Rule.AILLMApiKey) : std::string("lm-studio");
	req->timeout_ms = Rule.AILLMTimeoutMs;
	req->debug = Rule.AILLMDebug;

	bool image_sent = Rule.AILLMSendMapImage && !req->png.empty();
	if (!Rule.AILLMSendMapImage) {
		req->png.clear();
	}

	if (Rule.AILLMDebug) {
		std::string log;
		log += "=== infantryRush analysis request ===\n";
		log += "house: " + LLM_Num_To_String((long)house_id);
		log += " faction: ";
		log += (faction_is_soviet ? "ussr" : "allies");
		log += " base_dist_cells: " + LLM_Num_To_String((long)base_dist_cells);
		log += "\nmap: " + LLM_Num_To_String((long)map_w);
		log += "x" + LLM_Num_To_String((long)map_h);
		log += " cells, water " + LLM_Num_To_String((long)water_pct);
		log += "%, tiberium " + LLM_Num_To_String((long)tib_pct);
		log += "% (ore " + LLM_Num_To_String((long)ore_pct);
		log += "%, gems " + LLM_Num_To_String((long)gem_pct) + "%)\n";
		log += "image_sent: ";
		log += (image_sent ? "yes" : "no");
		log += ", png_bytes: " + LLM_Num_To_String((long)req->png.size()) + "\n";
		log += "endpoint: " + req->endpoint + "\n";
		log += "model: " + req->model + "\n";
		log += "timeout_ms: " + LLM_Num_To_String((long)req->timeout_ms) + "\n";
		log += "prompt:\n" + req->prompt;
		LLM_Debug_Log(true, log.c_str());
	}

	unsigned thread_id = 0;
	uintptr_t h = _beginthreadex(NULL, 0, LLM_Rush_Thread_Proc, req, 0, &thread_id);
	if (h == 0) {
		LLM_LOG(AI_LOG_ERROR, "RequestRushAnalysis: FAILED to create worker thread");
		delete req;
		InterlockedExchange(&g_rush_busy, 0);
		return false;
	}
	CloseHandle((HANDLE)h);

	LLM_LOG(AI_LOG_INFO, "=== RequestRushAnalysis END === thread_id=%u, thread_handle=%p",
		thread_id, (void*)h);

	return true;
}

// ---------------------------------------------------------------------------
// Shared helpers for LLMStrategist.cpp (async macro-strategist layer)
// ---------------------------------------------------------------------------

std::string LLMStrategy_BuildChatBody(const std::string& model,
	const std::string& system_prompt,
	const std::string& user_text,
	const std::vector<unsigned char>& png,
	bool send_image)
{
	std::string body;
	body.reserve(system_prompt.size() + user_text.size() + png.size() * 2 + 512);
	body += "{\"model\":\"" + LLM_Json_Escape(model) + "\",";
	// Reasoning models burn the whole budget on reasoning_content unless max_tokens is generous.
	long stratMaxTokens = (Rule.AILLMMaxTokens > 0) ? Rule.AILLMMaxTokens : 256;
	body += "\"temperature\":0.2,\"max_tokens\":" + LLM_Num_To_String(stratMaxTokens) + ",\"stream\":false,";
	body += "\"messages\":[";
	body += "{\"role\":\"system\",\"content\":\"" + LLM_Json_Escape(system_prompt) + "\"},";
	body += "{\"role\":\"user\",\"content\":";
	if (send_image && !png.empty()) {
		std::string b64 = LLM_Base64_Encode(&png[0], png.size());
		body += "[{\"type\":\"text\",\"text\":\"" + LLM_Json_Escape(user_text) + "\"},";
		body += "{\"type\":\"image_url\",\"image_url\":{\"url\":\"data:image/png;base64,";
		body += b64;
		body += "\"}}]";
	} else {
		body += "\"" + LLM_Json_Escape(user_text) + "\"";
	}
	body += "}]}";
	return body;
}

bool LLMStrategy_HttpPost(const std::string& endpoint,
	const std::string& api_key,
	const std::string& body,
	int timeout_ms,
	std::string& response,
	std::string& error)
{
	return LLM_Http_Post(endpoint, api_key, body, timeout_ms, response, error);
}

bool LLMStrategy_ExtractAssistantContent(const std::string& body,
	std::string& content)
{
	return LLM_Extract_Assistant_Content(body, content);
}
