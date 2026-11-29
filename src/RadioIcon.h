// SC4Radio-Station - the radio button shown over the game (ui/RadioIcon.ui,
// packed in SC4RadioStation.dat). A click opens the Radio Station dialog.
#pragma once
#include <cstdint>

namespace RadioIcon
{
	struct Placement
	{
		bool visible = true;
		// Distance from the left/top edge of the game window; a negative value
		// is measured from the right/bottom edge instead.
		int32_t x = -8;
		int32_t y = 8;
	};

	void Init(const Placement& placement);

	// Creates the button if needed, places it and brings it to the front.
	// Called after the region and city views are created.
	void Refresh();

	// Releases the button; called before the game shuts down.
	void Shutdown();
}
