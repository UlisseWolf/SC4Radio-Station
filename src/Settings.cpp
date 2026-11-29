#include "Settings.h"
#include <windows.h>

namespace
{
	constexpr const char* kSection = "RadioStation";

	bool ReadBool(const char* key, bool def, const std::string& ini)
	{
		char buf[16];
		GetPrivateProfileStringA(kSection, key, def ? "true" : "false", buf, sizeof(buf), ini.c_str());
		return buf[0] == '1' || buf[0] == 't' || buf[0] == 'T' || buf[0] == 'y' || buf[0] == 'Y';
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
	char order[32];
	GetPrivateProfileStringA(kSection, "SongOrder", "alphabetical", order, sizeof(order), iniPath.c_str());
	alphabeticalSongs = _stricmp(order, "shuffle") != 0;
	iconX = static_cast<int>(GetPrivateProfileIntA(kSection, "IconX", -8, iniPath.c_str()));
	iconY = static_cast<int>(GetPrivateProfileIntA(kSection, "IconY", 8, iniPath.c_str()));
}

void Settings::SaveStation(const std::string& iniPath) const
{
	WritePrivateProfileStringA(kSection, "Station", station.empty() ? "auto" : station.c_str(), iniPath.c_str());
}
