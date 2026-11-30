// SC4Radio-Station - low level access to the game's radio (cRZRadio).
//
// Everything here was verified against SimCity 4.exe 1.1.641 (Steam/Deluxe).
// The radio interface is called through explicit vtable slots instead of the
// gzcom-dll cIGZRadio header, because the header's overload order does not
// match the binary for every method. See docs/exe-analysis.md.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "SongOrder.h"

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
	// Switches to a station and starts its next song at once.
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

	// Song order of every station, played from the first song and repeated in
	// the same order after the list wraps around.
	// Track: by ID3 track number (disc, then track); files without one by the
	// number at the start of the file name ("01 - Intro.mp3"); the rest after
	// them by file name. Ties by file name.
	// Alphabetical: by file name (case-insensitive, numbers by value).
	// Shuffle: the game's behaviour.
	bool ApplySongOrder(SongOrder order);

	// Chances (0-100 %, -1 = keep the game's) that a station plays another
	// song before moving on to its next turn (75), and a DJ announcement, a
	// jingle or a commercial when its turn comes (50 / 10 / 10). They are
	// constants in the station's tick (0x8D2CFD: rand() % 100 < value).
	// Returns false if the code is not the expected one.
	bool SetClipChances(int music, int dj, int jingle, int commercial);

	// Pause between two songs: after a song ends, the station tick waits until
	// a stopwatch passes 4000 ms ("cmp eax, 0FA0h" at 0x8D2D45) before it
	// plays the next one. Returns false if the code is not the expected one.
	bool SetSongGap(int milliseconds);

	// Folders the game reads a station's DJ announcements, jingles and
	// commercials from, in that order (station +0xA0 / +0xD8 / +0xBC). The loader builds them
	// as <station>\DJ\ + a language folder, so they are read from the station
	// after it is loaded.
	bool GetClipFolders(uint32_t index, std::string folders[3]);

	// Debug: sizes of a station's lists: songs, DJ, jingles, commercials.
	bool GetListSizes(uint32_t index, size_t sizes[4]);

	// Debug: plays a clip of the current station now. kind: 1 = DJ,
	// 2 = jingle, 3 = commercial. Returns false if the station has none.
	bool PlayClipNow(int kind);

	// Keeps only the game's Region and Mayor stations (stations added to the
	// game's Radio\Stations folder are dropped) and adds the stations in
	// <dir>\<station>\ for each dir (a *.id file for the name) after them, using
	// the game's loader once per dir. Call it even with no dirs. Returns the
	// number of stations added.
	int LoadStationsFrom(const std::vector<std::string>& dirs);

	// Gives a custom station its own commercials: the game builds the
	// commercial folder from the loader's base folder, shared by every station
	// loaded from it; this sets it to <station>\Commercials\ plus the same
	// language folder as the station's DJ folder. The game re-reads the folder
	// when the station is activated.
	bool UseStationCommercials(uint32_t index);
}
