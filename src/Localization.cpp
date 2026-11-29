#include "Localization.h"
#include "cIGZString.h"
#include "cRZAutoRefCount.h"
#include "StringResourceKey.h"
#include "StringResourceManager.h"

namespace
{
	// Used when SC4RadioStation.dat is missing; keep in sync with tools/build_dat.py.
	const char* Fallback(Localization::Text id)
	{
		using T = Localization::Text;
		switch (id) {
		case T::Station: return "Station";
		case T::Previous: return "< Station";
		case T::Next: return "Station >";
		case T::SkipSong: return "Skip Song";
		case T::NowPlaying: return "Now playing:";
		case T::Automatic: return "Automatic (game default)";
		case T::IconTooltip: return "Radio Station|Choose the radio station and set the music and sound volumes.";
		case T::NoSong: return "-";
		}
		return "";
	}
}

std::string Localization::Get(Text id)
{
	cRZAutoRefCount<cIGZString> text;
	if (StringResourceManager::GetLocalizedString(StringResourceKey(kTextGroup, static_cast<uint32_t>(id)), text) && text) {
		return std::string(text->ToChar(), text->Strlen());
	}
	return Fallback(id);
}
