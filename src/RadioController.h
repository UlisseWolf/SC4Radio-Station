// SC4Radio-Station - station selection shared by the cheats and the dialog.
#pragma once
#include "StationCatalog.h"
#include <string>

namespace RadioController
{
	void Init(const std::string& iniPath, bool rememberStation);

	// Locks a station: the game's Region/Mayor switching is redirected to it.
	void Lock(const StationInfo& station);
	// Back to the game's default behaviour.
	void SetAutomatic();
	// Locks the next (+1) or previous (-1) station.
	void Cycle(int step);
	void SkipSong();

	// Locked station, if any (false = automatic mode).
	bool GetLocked(StationInfo& out);
}
