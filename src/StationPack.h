// SC4Radio-Station - stations packed in one file.
//
// A station folder in Plugins\085-radio-stations can hold its songs in a
// .sc4radio file (or a .dat file with songs) instead of loose MP3 files. The
// file is a DBPF archive:
//
//   type kTypeSong,     group kGroup, instance 1..n : the MP3 files, uncompressed
//   type kTypeSongList, group kGroup, instance 0    : UTF-8 text, one line per song:
//                                                     "<instance in hex>\t<file name>"
//   type kTypeLogo,     group kGroup, instance 0    : the logo image (PNG, JPEG, ...)
//
// The game's radio only plays files, so each song gets a virtual path:
//
//   <pack path>\<instance as 8 hex digits>\<file name>
//
// The plugin writes these paths in a hidden playlist in the station folder,
// which the radio reads like any .m3u playlist; Mp3Bridge answers the radio's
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

	// Name of the hidden playlist the plugin writes in a station folder.
	constexpr const char* kPlaylistName = "_sc4radio-station.m3u";

	struct Song
	{
		uint32_t instance;
		std::string name;    // file name in the Windows ANSI code page
		uint32_t offset;
		uint32_t size;
	};

	// Reads the packs of a station folder (*.sc4radio, and *.dat files that
	// contain songs), registers them and writes or removes the hidden playlist.
	// Returns the number of songs found.
	int PrepareStation(const std::string& stationDir, const std::string& stationName);

	// True if a station folder has a pack (call PrepareStation first).
	bool HasPack(const std::string& stationDir);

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
