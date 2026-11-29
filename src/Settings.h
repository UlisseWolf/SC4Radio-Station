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

	void Load(const std::string& iniPath);
	void SaveStation(const std::string& iniPath) const;
};
