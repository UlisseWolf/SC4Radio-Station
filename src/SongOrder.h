// SC4Radio-Station - order in which each station plays its songs.
#pragma once

enum class SongOrder
{
	Shuffle,      // the game's random order
	Alphabetical, // by file name
	Track,        // by ID3 track number, else by the number at the start of the file name
};

inline const char* SongOrderName(SongOrder o)
{
	return o == SongOrder::Track ? "track" : o == SongOrder::Alphabetical ? "alphabetical" : "shuffle (game default)";
}
