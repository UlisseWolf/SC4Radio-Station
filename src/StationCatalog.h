// SC4Radio-Station - maps the game's 4-character station names to folders:
// the game's own stations in <SC4>\Radio\Stations\ and the custom stations,
// the folders of <Plugins>\160-radio-stations\ with a .sc4radio pack
// (installed by hand or by sc4pac).
#pragma once
#include "RadioHook.h"
#include <string>
#include <vector>

struct StationInfo
{
	uint32_t index;          // index in the game's radio
	RadioHook::StationKey key;
	std::string folder;      // folder name ("" if unknown)
	bool game = false;       // one of the game's own stations (<SC4>\Radio\Stations\)
	// Name shown in the dialog and the log: the folder name, or Genesis Wave FM /
	// City Hall FM for the game's Region / Mayor stations (GameStationNames=true).
	std::string DisplayName() const;
};

namespace StationCatalog
{
	// The only folder of Plugins the custom stations are read from (even number:
	// sc4pac can install station packages there; files put there by hand stay).
	constexpr const char* kStationsFolderName = "160-radio-stations";
	// Also read, but only for station packages installed by sc4pac
	// (150-mods\<group>.<name>.<version>.sc4pac\*.sc4radio).
	constexpr const char* kSc4pacModsFolderName = "150-mods";


	// Reads the folder names of the game's stations (<gameRadioDir>\Stations\*)
	// and finds the custom stations: every folder of
	// <pluginsDir>\160-radio-stations\ with a .sc4radio pack (see StationPack),
	// such as 160-radio-stations\Jazz FM\ or 160-radio-stations\<package>.sc4pac\,
	// and the sc4pac package folders of <pluginsDir>\150-mods\ with a pack.
	// Each gets a hidden 4-character .id file and the hidden playlists. The
	// station is named after the name stored in the pack, else the .sc4radio
	// file. Returns the number of custom stations.
	int Scan(const std::string& gameRadioDir, const std::string& pluginsDir);

	// Folders the game's loader must read the custom stations from (see
	// RadioHook::LoadStationsFrom): the parent folders of the station folders.
	const std::vector<std::string>& LoaderDirs();

	// Stations currently loaded by the game, in radio order.
	std::vector<StationInfo> List();

	// Writes the DJ, jingle and commercial playlists of the loaded stations
	// that have a pack (call after the game has loaded the custom stations).
	void PrepareClipPlaylists();

	// Prepares the logo of every loaded station (see StationLogo): an image in
	// the station folder (or its Music subfolder), the pack's logo, the logo built
	// into the DLL for Genesis Wave FM and City Hall FM, else the initials.
	void PrepareLogos();

	// GameStationNames: show the game's Region and Mayor stations as Genesis Wave FM
	// and City Hall FM, with their own logos (default), or with their folder names.
	void SetGameStationNames(bool enabled);

	// Accepts a 1-based number from List(), a shown name, a folder name or a
	// 4-character id (case-insensitive).
	bool Resolve(const std::string& text, StationInfo& out);
}
