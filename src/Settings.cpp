#include "Settings.h"
#include <windows.h>
#include <cstdlib>

namespace
{
	constexpr const char* kSection = "RadioStation";

	bool ReadBool(const char* key, bool def, const std::string& ini)
	{
		char buf[16];
		GetPrivateProfileStringA(kSection, key, def ? "true" : "false", buf, sizeof(buf), ini.c_str());
		return buf[0] == '1' || buf[0] == 't' || buf[0] == 'T' || buf[0] == 'y' || buf[0] == 'Y';
	}

	// 0-100, or -1 when the key is missing, empty or "default".
	int ReadChance(const char* key, const std::string& ini)
	{
		char buf[16];
		GetPrivateProfileStringA(kSection, key, "", buf, sizeof(buf), ini.c_str());
		if (buf[0] < '0' || buf[0] > '9') return -1;
		int v = atoi(buf);
		return v < 0 ? 0 : v > 100 ? 100 : v;
	}
}

void Settings::Load(const std::string& iniPath)
{
	char buf[MAX_PATH];
	GetPrivateProfileStringA(kSection, "Station", "", buf, sizeof(buf), iniPath.c_str());
	station = buf;
	if (_stricmp(station.c_str(), "auto") == 0) station.clear();
	rememberStation = ReadBool("RememberStation", true, iniPath);
	iconVisible = ReadBool("ShowIcon", true, iniPath);
	debugCheats = ReadBool("DebugCheats", false, iniPath);
	debugLog = ReadBool("DebugLog", false, iniPath);
	gameStationNames = ReadBool("GameStationNames", true, iniPath);
	char order[32];
	GetPrivateProfileStringA(kSection, "SongOrder", "track", order, sizeof(order), iniPath.c_str());
	songOrder = _stricmp(order, "shuffle") == 0 ? SongOrder::Shuffle
		: _stricmp(order, "alphabetical") == 0 ? SongOrder::Alphabetical
		: SongOrder::Track;
	iconX = static_cast<int>(GetPrivateProfileIntA(kSection, "IconX", -8, iniPath.c_str()));
	iconY = static_cast<int>(GetPrivateProfileIntA(kSection, "IconY", 8, iniPath.c_str()));
	{
		char gap[16];
		GetPrivateProfileStringA(kSection, "SongGap", "0", gap, sizeof(gap), iniPath.c_str());
		if (_stricmp(gap, "default") == 0) songGapMs = 4000;
		else if (gap[0] >= '0' && gap[0] <= '9') songGapMs = atoi(gap) > 60000 ? 60000 : atoi(gap);
	}
	musicChance = ReadChance("MusicChance", iniPath);
	djChance = ReadChance("DJChance", iniPath);
	jingleChance = ReadChance("JingleChance", iniPath);
	commercialChance = ReadChance("CommercialChance", iniPath);
}

void Settings::SaveStation(const std::string& iniPath) const
{
	WritePrivateProfileStringA(kSection, "Station", station.empty() ? "auto" : station.c_str(), iniPath.c_str());
}
