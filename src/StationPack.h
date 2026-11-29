// SC4Radio-Station - stations packed in one file.
//
// A custom station is a folder below Plugins with a .sc4radio file (more
// .sc4radio files, or .dat files with songs, in the same folder add to it). The
// file is a DBPF archive:
//
//   type kTypeSong,       group kGroup, instance 1..n : the music, MP3 files stored uncompressed
//   type kTypeDJ,         group kGroup, instance 1..n : DJ announcements (the game's DJ\ folder)
//   type kTypeJingle,     group kGroup, instance 1..n : jingles (Jingle\)
//   type kTypeCommercial, group kGroup, instance 1..n : commercials (Commercials\)
//   type kTypeSongList,   group kGroup, instance 0    : UTF-8 text, one line per file:
//                                                       "<instance in hex>\t<file name>"
//   (instances are unique across the four kinds)
//   type kTypeLogo,     group kGroup, instance 0    : the logo image (PNG, JPEG, ...)
//   type kTypeStationName, group kGroup, instance 0 : UTF-8 station name (optional; used for
//                                                      packs installed by sc4pac, whose folder
//                                                      name is not the station name)
//
// The game's radio only plays files, so each song gets a virtual path:
//
//   <pack path>\<instance as 8 hex digits>\<file name>
//
// The plugin writes these paths in hidden playlists, which the radio reads
// like any .m3u playlist: the music in the station folder, the DJ, jingle and
// commercial clips in the folders the game built for them when it loaded the
// station (<station>\DJ\<language>\ ...), created hidden when needed; Mp3Bridge answers the radio's
// existence checks for them and serves their bytes to the game's MP3 reader.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace StationPack
{
	constexpr uint32_t kTypeSong = 0x5AD10CA0;
	constexpr uint32_t kTypeSongList = 0x5AD10CA1;
	constexpr uint32_t kTypeLogo = 0x5AD10CA2;
	constexpr uint32_t kGroup = 0x5AD10CA3;
	constexpr uint32_t kTypeDJ = 0x5AD10CA4;
	constexpr uint32_t kTypeJingle = 0x5AD10CA5;
	constexpr uint32_t kTypeCommercial = 0x5AD10CA6;
	constexpr uint32_t kTypeStationName = 0x5AD10CA7;

	// Name of the hidden playlist the plugin writes in a station folder.
	constexpr const char* kPlaylistName = "_sc4radio-station.m3u";

	enum class Kind { Music, DJ, Jingle, Commercial };

	struct Song
	{
		Kind kind;
		uint32_t instance;
		std::string name;    // file name in the Windows ANSI code page
		uint32_t offset;
		uint32_t size;
	};

	// Reads the packs of a station folder (*.sc4radio, and *.dat files that
	// contain songs), registers them and writes or removes the hidden playlist.
	// Returns the number of songs found.
	int PrepareStation(const std::string& stationDir, const std::string& stationName);

	// Writes the hidden playlists of the stations' DJ announcements, jingles
	// and commercials in the folders the game reads them from (see
	// RadioHook::GetClipFolders). The commercial folder is shared by the
	// custom stations, so its playlist holds the commercials of every pack.
	struct ClipFolders
	{
		std::string stationDir;
		std::string stationName;
		std::string folders[3]; // DJ, jingles, commercials
	};
	void PrepareClips(const std::vector<ClipFolders>& stations);

	// True if a station folder has a pack (call PrepareStation first).
	bool HasPack(const std::string& stationDir);

	// Station name stored in the station's packs (Windows ANSI code page;
	// empty if none). Call PrepareStation first.
	std::string StationName(const std::string& stationDir);

	// Removes the commercial playlist that versions up to 1.3.0 wrote in the
	// shared <085-radio-stations>\Commercials\<language>\ folders.
	void RemoveSharedCommercials(const std::string& customDir);

	// Logo image of the station's packs (empty if none).
	std::vector<uint8_t> LogoBytes(const std::string& stationDir);

	// Resolves a virtual path. pack receives the pack's path.
	bool Resolve(const char* path, std::string* packPath = nullptr, Song* song = nullptr);
	inline bool IsVirtual(const char* path) { return Resolve(path); }

	// Reads a whole song (empty on failure).
	std::vector<uint8_t> ReadSong(const char* virtualPath);

	// Opens the pack that holds a song for reading (INVALID_HANDLE_VALUE on
	// failure); offset and size locate the song in it. Close with CloseHandle.
	void* OpenSong(const char* virtualPath, uint32_t& offset, uint32_t& size);

	// Modification time of the pack that holds a virtual path (0 if none).
	uint64_t ModifiedTime(const char* virtualPath);
}
