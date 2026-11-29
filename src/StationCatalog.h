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
	bool game = false;       // one of the game's own stations (<SC4>\Radio\Stations\)
	// Name shown in the dialog and the log: the folder name, or Genesis Wave FM /
	// City Hall FM for the game's Region / Mayor stations (GameStationNames=true).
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
	// Also finds the station packs installed by sc4pac
	// (<Plugins>\<NNN-folder>\<package>.sc4pac\*.sc4radio): the package folder
	// gets the .id file and the playlists. Returns the number of custom stations.
	int Scan(const std::string& gameRadioDir, const std::string& customDir);

	// Folders the game's loader must read the custom stations from (see
	// RadioHook::LoadStationsFrom): 085-radio-stations and the NNN folders
	// that hold sc4pac station packages.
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
