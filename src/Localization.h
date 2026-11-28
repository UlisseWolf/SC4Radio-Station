// SC4Radio-Station - texts of the dialog and the radio button.
//
// The plugin's LTEXT resources (SC4RadioStation.dat) use group kTextGroup for
// English and kTextGroup + language ID for translations (Italian = 5), the
// convention of the game's own localized string loader (0x603300): it asks
// for group + cIGZLanguageManager::GetCurrentLanguage() first, then the base
// group. Texts the game already has (Music, Sound, Volume, Accept, ...) are
// taken from the game's LTEXT with captionres in the UI scripts instead.
#pragma once
#include <cstdint>
#include <string>

namespace Localization
{
	constexpr uint32_t kTextGroup = 0x5AD10C80;

	enum class Text : uint32_t
	{
		Station = 1,
		Previous = 2,
		Next = 3,
		SkipSong = 4,
		NowPlaying = 5,     // "Now playing:" (followed by the station name)
		Automatic = 6,      // first entry of the station list
		IconTooltip = 7,    // "Title|Description"
		NoSong = 8,         // shown when no song is playing
	};

	// UTF-8 text in the game's language, English when there is no translation.
	std::string Get(Text id);
}
