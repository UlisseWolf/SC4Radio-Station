#include "RadioController.h"
#include "Logger.h"
#include "Settings.h"

namespace
{
	std::string g_iniPath;
	bool g_remember = true;

	void Save(const std::string& station)
	{
		if (!g_remember) return;
		Settings s;
		s.station = station;
		s.SaveStation(g_iniPath);
	}
}

void RadioController::Init(const std::string& iniPath, bool rememberStation)
{
	g_iniPath = iniPath;
	g_remember = rememberStation;
}

void RadioController::Lock(const StationInfo& s)
{
	RadioHook::SetLockedStation(&s.key);
	uint32_t index;
	if (RadioHook::FindStation(s.key, index)) RadioHook::SwitchToStation(index);
	Logger::Write("Station locked: '%s'", s.DisplayName().c_str());
	Save(s.DisplayName());
}

void RadioController::SetAutomatic()
{
	RadioHook::SetLockedStation(nullptr);
	uint32_t gameStation;
	if (RadioHook::GetLastGameRequest(gameStation)) RadioHook::SwitchToStation(gameStation);
	Logger::Write("Automatic mode");
	Save(std::string());
}

void RadioController::Cycle(int step)
{
	const std::vector<StationInfo> stations = StationCatalog::List();
	if (stations.empty()) return;

	uint32_t current = 0;
	RadioHook::GetCurrentStation(current);
	size_t pos = 0;
	for (size_t i = 0; i < stations.size(); ++i) {
		if (stations[i].index == current) pos = i;
	}
	const size_t n = stations.size();
	Lock(stations[(pos + n + (step % static_cast<int>(n))) % n]);
}

void RadioController::SkipSong()
{
	// Logged so that a song cut short by the player can be told from one skipped on purpose.
	Logger::Write("Skip song");
	RadioHook::PlayNextSong();
}

bool RadioController::GetLocked(StationInfo& out)
{
	RadioHook::StationKey key;
	if (!RadioHook::GetLockedStation(key)) return false;
	for (const StationInfo& s : StationCatalog::List()) {
		if (s.key == key) {
			out = s;
			return true;
		}
	}
	out = StationInfo{ UINT32_MAX, key, std::string() };
	return true;
}
