// SC4Radio-Station - the "Radio Station" dialog (ui/RadioStation.ui, packed in
// SC4RadioStation.dat): station selection, previous/next/skip, and the music
// and sound effect volumes.
#pragma once

namespace RadioDialog
{
	// Shows the dialog modally. Returns false if it could not be created
	// (for example when SC4RadioStation.dat is not installed).
	bool Show();
}
