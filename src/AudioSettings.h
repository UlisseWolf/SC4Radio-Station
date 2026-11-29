// SC4Radio-Station - music and sound effect volumes, through the same
// preferences and apply function as the game's Audio Options dialog.
// Addresses: SimCity 4.exe 1.1.641, see docs/exe-analysis.md.
#pragma once
#include <cstdint>

namespace AudioSettings
{
	// Slider scale used by the game's Audio Options dialog.
	constexpr int32_t kSliderMax = 1000;

	struct Values
	{
		bool musicEnabled;
		int32_t musicSlider;  // 0..kSliderMax
		bool soundEnabled;
		int32_t soundSlider;  // 0..kSliderMax
	};

	// Checks the game build and loads the volume ranges from the audio tuning exemplar.
	bool Init();
	bool IsReady();

	bool Get(Values& out);
	// Writes the preferences and applies them at once, like moving a slider in Audio Options.
	bool Set(const Values& values);
}
