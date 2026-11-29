// SC4Radio-Station - title of the song that is playing, from its tags.
#pragma once
#include <string>

namespace SongInfo
{
	// "Title - Artist" (UTF-8) for an audio file: ID3v2 (TIT2/TPE1, or
	// TT2/TP1 in v2.2), then ID3v1, then the file name without extension.
	std::string Describe(const std::string& path);

	// Converts text in the Windows ANSI code page (file and folder names) to
	// UTF-8 for the game's UI.
	std::string AnsiToUtf8(const std::string& text);
}
