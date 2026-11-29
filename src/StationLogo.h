// SC4Radio-Station - station logos.
//
// The logo of a station is logo.png in its folder, or else the first image
// (.png, .jpg, .jpeg, .bmp, .gif) found there, or else the logo inside its
// station pack (StationPack); without one, a logo with the
// station's initials is drawn. The image is fitted into kSize x kSize on the
// dialog's background with Windows Imaging Component, cached as a PNG in the
// temp folder and loaded with the game's Gimex image loader, because a
// GZWinBMP window shows its buffer without scaling.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

class cIGZBuffer;
class cIGZWin;

namespace StationLogo
{
	constexpr int kSize = 96;

	// Path of the logo image of a station ("" if there is none): logo.png or the
	// first image in the station folder, else in its Music subfolder.
	std::string FindImage(const std::string& stationDir);

	// The same search in one folder only.
	std::string FindImageIn(const std::string& folder);

	// Prepares the logo of a station: key = 4-character station name,
	// image = FindImage result (may be empty), name = shown name; imageBytes,
	// if not empty, is an image in memory (the logo of a station pack) used
	// instead of the file.
	void Prepare(const std::string& key, const std::string& image, const std::string& name,
		const std::vector<uint8_t>* imageBytes = nullptr);

	// Shows the logo of a station in a GZWinBMP window (by window id, searched
	// in the children of parent). Returns false if it could not be shown.
	bool Show(cIGZWin* parent, uint32_t bmpWindowID, const std::string& key);

	// Releases the cached game buffers; called before the game shuts down.
	void Shutdown();
}
