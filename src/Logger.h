#pragma once
#include <string>

namespace Logger
{
	void Init(const std::string& path);

	// Always written: startup summary, stations, songs played, choices, problems.
	void Write(const char* format, ...);

	// Written only with DebugLog=true in the INI: every file access of the MP3
	// bridge, playlists read by the game, list sizes, logo sources, ...
	void Debug(const char* format, ...);
	void SetDebug(bool enabled);
	bool IsDebug();
}
