// SC4Radio-Station - maps the game's 4-character station names to folders:
// the game's own stations in <SC4>\Radio\Stations\ and the custom stations
// in <Plugins>\085-radio-stations\.
#pragma once
#include "RadioHook.h"
#include <string>
#include <vector>

struct StationInfo
{
	uint32_t index;          // index in the game's radio
	RadioHook::StationKey key;
	std::string folder;      // folder name ("" if unknown)
	std::string DisplayName() const;
};

namespace StationCatalog
{
	// Folder of the custom stations, inside the user's Plugins folder.
	constexpr const char* kCustomFolderName = "085-radio-stations";

	// Reads the folder names of the game's stations (<gameRadioDir>\Stations\*)
	// and prepares the custom stations: every subfolder of customDir with audio
	// files or a station pack (.sc4radio, see StationPack) in it gets a hidden
	// 4-character .id file (created, or renamed when
	// it clashes with another station). Returns the number of custom stations.
	int Scan(const std::string& gameRadioDir, const std::string& customDir);

	// Stations currently loaded by the game, in radio order.
	std::vector<StationInfo> List();

	// Writes the DJ, jingle and commercial playlists of the loaded stations
	// that have a pack (call after the game has loaded the custom stations).
	void PrepareClipPlaylists();

	// Prepares the logo of every loaded station (see StationLogo).
	void PrepareLogos();

	// Accepts a 1-based number from List(), a folder name or a 4-character id
	// (case-insensitive).
	bool Resolve(const std::string& text, StationInfo& out);
}
