#pragma once
#include <string>

struct Settings
{
	std::string station;        // folder name or 4-char id; empty = game default
	bool rememberStation = true;
	bool autoCreateIdFiles = true;

	void Load(const std::string& iniPath);
	void SaveStation(const std::string& iniPath) const;
};
