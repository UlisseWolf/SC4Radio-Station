// SC4Radio-Station - title of the song that is playing, from its tags.
#pragma once
#include <string>

namespace SongInfo
{
	// "Title - Artist" (UTF-8) for an audio file: ID3v2 (TIT2/TPE1, or
	// TT2/TP1 in v2.2), then ID3v1, then the file name without extension.
	std::string Describe(const std::string& path);

	// Position of the song in its album, from the ID3v2 track number (TRCK /
	// TRK, "3" or "3/14") and disc number (TPOS / TPA), or the ID3v1.1 track
	// byte: disc * 1000 + track. 0 when the file has no track number.
	int TrackNumber(const std::string& path);

	// Converts text in the Windows ANSI code page (file and folder names) to
	// UTF-8 for the game's UI.
	std::string AnsiToUtf8(const std::string& text);
}
