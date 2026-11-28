// SC4Radio-Station - maps the game's 4-character station names to the
// folders in <SC4>\Radio\Stations\ so the player can pick stations by name.
#pragma once
#include "RadioHook.h"
#include <string>
#include <vector>

struct StationInfo
{
	uint32_t index;          // index in the game's radio
	RadioHook::StationKey key;
	std::string folder;      // folder name in Radio\Stations ("" if unknown)
	std::string DisplayName() const;
};

namespace StationCatalog
{
	// Scans <radioDir>\Stations\*. With createMissingIds, every folder that has
	// a Music\ subfolder but no *.id file gets one, so that the game loads it
	// as a station. Returns the number of .id files created.
	int Scan(const std::string& radioDir, bool createMissingIds);

	// Stations currently loaded by the game, in radio order.
	std::vector<StationInfo> List();

	// Accepts a 1-based number from List(), a 4-character station name or a
	// folder name (case-insensitive).
	bool Resolve(const std::string& text, StationInfo& out);
}
