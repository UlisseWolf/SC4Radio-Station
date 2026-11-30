#include "AudioSettings.h"
#include "Logger.h"
#include <algorithm>
#include <cstring>

namespace
{
	// Global SC4Preferences* (cISC4App::GetPreferences returns the same object).
	constexpr uintptr_t kPreferencesPtr = 0x00B43CD8;
	// SC4Preferences::audioPreferences is at +0x04. Layout written by the Audio
	// Options handler (0x4F35F0):
	constexpr uint32_t kAudioOffset = 0x04;
	constexpr uint32_t kSoundEnabled = 0x00; // uint8_t
	constexpr uint32_t kSoundVolume = 0x04;  // uint32_t
	constexpr uint32_t kMusicVolume = 0x08;  // uint32_t
	constexpr uint32_t kMusicEnabled = 0x0C; // uint32_t

	// Volume ranges, loaded from the audio tuning exemplar by 0x4F22C0.
	constexpr uintptr_t kMusicMin = 0x00B21A3C;
	constexpr uintptr_t kMusicMax = 0x00B09884;
	constexpr uintptr_t kSoundMin = 0x00B21A40;
	constexpr uintptr_t kSoundMax = 0x00B09888;

	// void __thiscall ApplyAudioPreferences(dialog) - reads the preferences
	// pointer at dialog+0x10, sends the sound effect volume to the sound system
	// and the music volume/state message (0xAA650860).
	constexpr uintptr_t kApplyAudioPrefs = 0x004F2230;
	constexpr uint8_t kApplySignature[] = { 0x51, 0x56, 0x8B, 0xF1, 0xC7, 0x44, 0x24, 0x04, 0x00, 0x00, 0x00, 0x00 };
	// void LoadAudioTuning() - fills the four range globals.
	constexpr uintptr_t kLoadAudioTuning = 0x004F22C0;
	constexpr uint8_t kLoadSignature[] = { 0x83, 0xEC, 0x10, 0x8B, 0x0D, 0xA8, 0x3C, 0xB4, 0x00 };

	typedef void(__fastcall* ApplyFn)(void* self, void* edx);
	typedef void(__cdecl* LoadTuningFn)();

	// Stand-in for the Audio Options window procedure: the apply function only
	// uses the preferences pointer at +0x10.
	struct FakeAudioDialog
	{
		uint8_t unused[0x10];
		void* preferences;
	};

	bool g_ready = false;

	uint8_t* Audio()
	{
		uint8_t* prefs = *reinterpret_cast<uint8_t**>(kPreferencesPtr);
		return prefs ? prefs + kAudioOffset : nullptr;
	}

	template <typename T> T& Field(uint8_t* base, uint32_t offset) { return *reinterpret_cast<T*>(base + offset); }
	uint32_t Global(uintptr_t address) { return *reinterpret_cast<const uint32_t*>(address); }

	int32_t ToSlider(uint32_t volume, uint32_t min, uint32_t max)
	{
		if (max <= min) return 0;
		volume = std::clamp(volume, min, max);
		return static_cast<int32_t>((static_cast<uint64_t>(volume - min) * AudioSettings::kSliderMax + (max - min) / 2) / (max - min));
	}

	// Same formula as the game (0x4F1F90): min + (max - min) * slider / 1000.
	uint32_t ToVolume(int32_t slider, uint32_t min, uint32_t max)
	{
		slider = std::clamp(slider, 0, AudioSettings::kSliderMax);
		if (max <= min) return min;
		return min + static_cast<uint32_t>((static_cast<uint64_t>(max - min) * slider + AudioSettings::kSliderMax / 2) / AudioSettings::kSliderMax);
	}
}

bool AudioSettings::Init()
{
	if (g_ready) return true;
	if (std::memcmp(reinterpret_cast<const void*>(kApplyAudioPrefs), kApplySignature, sizeof(kApplySignature)) != 0 ||
		std::memcmp(reinterpret_cast<const void*>(kLoadAudioTuning), kLoadSignature, sizeof(kLoadSignature)) != 0) {
		Logger::Write("Volume controls disabled: unsupported game build");
		return false;
	}
	if (!Audio()) {
		Logger::Write("Volume controls disabled: preferences not available");
		return false;
	}
	reinterpret_cast<LoadTuningFn>(kLoadAudioTuning)();
	Logger::Debug("Volume ranges: music %u-%u, sound %u-%u",
		Global(kMusicMin), Global(kMusicMax), Global(kSoundMin), Global(kSoundMax));
	g_ready = true;
	return true;
}

bool AudioSettings::IsReady() { return g_ready; }

bool AudioSettings::Get(Values& out)
{
	uint8_t* audio = g_ready ? Audio() : nullptr;
	if (!audio) return false;
	out.musicEnabled = Field<uint32_t>(audio, kMusicEnabled) != 0;
	out.musicSlider = ToSlider(Field<uint32_t>(audio, kMusicVolume), Global(kMusicMin), Global(kMusicMax));
	out.soundEnabled = Field<uint8_t>(audio, kSoundEnabled) != 0;
	out.soundSlider = ToSlider(Field<uint32_t>(audio, kSoundVolume), Global(kSoundMin), Global(kSoundMax));
	return true;
}

bool AudioSettings::Set(const Values& v)
{
	uint8_t* audio = g_ready ? Audio() : nullptr;
	if (!audio) return false;
	Field<uint32_t>(audio, kMusicEnabled) = v.musicEnabled ? 1 : 0;
	Field<uint32_t>(audio, kMusicVolume) = ToVolume(v.musicSlider, Global(kMusicMin), Global(kMusicMax));
	Field<uint8_t>(audio, kSoundEnabled) = v.soundEnabled ? 1 : 0;
	Field<uint32_t>(audio, kSoundVolume) = ToVolume(v.soundSlider, Global(kSoundMin), Global(kSoundMax));

	FakeAudioDialog dialog{};
	dialog.preferences = *reinterpret_cast<void**>(kPreferencesPtr);
	reinterpret_cast<ApplyFn>(kApplyAudioPrefs)(&dialog, nullptr);
	return true;
}
