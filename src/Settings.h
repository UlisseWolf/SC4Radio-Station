#pragma once
#include <string>
#include "SongOrder.h"

struct Settings
{
	std::string station;        // folder name or 4-char id; empty = game default
	bool rememberStation = true;
	SongOrder songOrder = SongOrder::Track; // SongOrder=track | alphabetical | shuffle
	bool iconVisible = true;
	int iconX = -8;   // negative: from the right edge
	int iconY = 8;    // negative: from the bottom edge
	// Chance (0-100 %) that a station plays a DJ announcement, a jingle or a
	// commercial when its turn comes between songs; -1 = the game's value
	// (50, 10, 10). DJChance / JingleChance / CommercialChance.
	// Pause between two songs in milliseconds (SongGap); the game waits 4000.
	int songGapMs = 0;
	bool debugCheats = false; // DebugCheats: RadioClip and RadioInfo
	bool debugLog = false;    // DebugLog: detailed log for bug reports
	bool gameStationNames = true; // GameStationNames: Region / Mayor as Genesis Wave FM / City Hall FM
	int musicChance = -1; // MusicChance: another song before the next turn (game: 75)
	int djChance = -1;
	int jingleChance = -1;
	int commercialChance = -1;

	void Load(const std::string& iniPath);
	void SaveStation(const std::string& iniPath) const;
};
