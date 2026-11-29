// SC4Radio-Station - low level access to the game's radio (cRZRadio).
//
// Everything here was verified against SimCity 4.exe 1.1.641 (Steam/Deluxe).
// The radio interface is called through explicit vtable slots instead of the
// gzcom-dll cIGZRadio header, because the header's overload order does not
// match the binary for every method. See docs/exe-analysis.md.
#pragma once
#include <cstdint>
#include <string>

class cIGZFrameWork;

namespace RadioHook
{
	// Station names are FourCC-like: the radio compares exactly 4 bytes.
	struct StationKey
	{
		char c[4];
		std::string Str() const { return std::string(c, 4); }
		bool operator==(const StationKey& o) const;
	};

	// Looks up the radio system service and checks that the game build matches
	// the analysed one. Must be called before anything else.
	bool Init(cIGZFrameWork* pFramework);
	bool IsReady();

	// Installs the hook on cIGZRadio::SetStation(index). Idempotent.
	bool InstallHook();

	// Locked station: while set, every station change requested by the game
	// (region view -> "krgn", city view -> "kmay") is redirected to it.
	void SetLockedStation(const StationKey* key); // nullptr = automatic (game default)
	bool GetLockedStation(StationKey& out);

	uint32_t GetStationCount();
	bool GetStationKey(uint32_t index, StationKey& out);
	bool FindStation(const StationKey& key, uint32_t& index);
	bool GetCurrentStation(uint32_t& index);
	// Last station the game asked for (krgn/kmay), used to restore automatic mode.
	bool GetLastGameRequest(uint32_t& index);

	// Switches immediately (bypasses the lock check).
	bool SwitchToStation(uint32_t index);
	bool PlayNextSong();
	// File of the song the radio is playing, as passed to the sound system
	// (cIGZRadio::GetCurrentSong). False when nothing is playing.
	bool GetCurrentSong(std::string& path);

	// Directory the radio scans: <...>\Radio\ (stations are in Stations\ below it).
	std::string GetRadioDirectory();

	// Re-runs the game's station loader (RemoveAllStations + rescan of
	// <radio>\Stations\*). Only safe before a city/region is playing music.
	bool ReloadStations();

	// Song order of every station. Alphabetical: songs are sorted by file name
	// (case-insensitive, numbers compared by value) and played in that order,
	// also after the list wraps around. Shuffle: the game's behaviour.
	bool ApplySongOrder(bool alphabetical);

	// Adds the stations in <dir>\<station>\ (audio files directly in the
	// station folder, a *.id file for the name) after the game's own stations,
	// using the game's loader. Returns the number of stations added.
	int LoadStationsFrom(const std::string& dir);
}
