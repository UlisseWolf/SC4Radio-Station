// SC4Radio-Station - plays the songs of station packs (StationPack) with the
// game's own MP3 reader, straight from the pack file.
//
// The radio passes each song to the game's sound system as a file path, and
// the MP3 reader (vtable 0xAD4ED8) reads it through an embedded cRZFile at
// +0x20 (vtable 0xABFED0). For a virtual path, the hook on the reader's Open
// (slot 7) gives that one cRZFile a copy of its vtable whose file functions
// read the song from memory; the other files of the game are not affected.
// The radio's existence checks (calls to 0x919E96 in the radio code) answer
// true for virtual paths.
#pragma once

namespace Mp3Bridge
{
	// Checks the game code and installs the hooks. Returns false (and changes
	// nothing) if the code is not the expected one.
	bool Install();
}
