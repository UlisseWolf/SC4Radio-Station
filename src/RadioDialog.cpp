#include "RadioDialog.h"
#include "AudioSettings.h"
#include "Logger.h"
#include "RadioController.h"
#include "RadioHook.h"
#include "StationCatalog.h"
#include "StationLogo.h"
#include "Localization.h"
#include "SongInfo.h"

#include "cGZMessage.h"
#include "cGZPersistResourceKey.h"
#include "cIGZWin.h"
#include "cIGZWinBtn.h"
#include "cIGZWinCombo.h"
#include "cIGZWinSlider.h"
#include "cIGZWinText.h"
#include "cRZAutoRefCount.h"
#include "cRZBaseString.h"
#include "SC4UI.h"
#include "ScriptedDialogWinProcBase.h"

#include <vector>
#include <windows.h>

namespace
{
	// ui/RadioStation.ui in SC4RadioStation.dat
	constexpr uint32_t kUIType = 0x00000000;
	constexpr uint32_t kUIGroup = 0x96A006B0;
	constexpr uint32_t kUIInstance = 0x5AD10C60;

	// Window IDs used in the script.
	constexpr uint32_t kDialogID = 0x5AD10C60;
	constexpr uint32_t kStationCombo = 0x5AD10C61;
	constexpr uint32_t kPrevButton = 0x5AD10C62;
	constexpr uint32_t kNextButton = 0x5AD10C63;
	constexpr uint32_t kSkipButton = 0x5AD10C64;
	constexpr uint32_t kNowPlayingText = 0x5AD10C65;
	constexpr uint32_t kMusicCheck = 0x5AD10C66;
	constexpr uint32_t kMusicSlider = 0x5AD10C67;
	constexpr uint32_t kSoundCheck = 0x5AD10C68;
	constexpr uint32_t kSoundSlider = 0x5AD10C69;
	constexpr uint32_t kAcceptButton = 0x5AD10C6A;
	constexpr uint32_t kCancelButton = 0x5AD10C6B;
	constexpr uint32_t kLogoBitmap = 0x5AD10C6C;
	constexpr uint32_t kSongText = 0x5AD10C6D;
	constexpr uint32_t kStationText = 0x5AD10C6E;

	// The song line is refreshed by a Win32 timer: its callback is dispatched
	// by the game thread's message loop, also while the modal dialog runs.
	constexpr UINT kSongRefreshMs = 1000;

	// Command codes (cGZMessage type 3, dwData1), as handled by the game's
	// Audio Options window procedure (0x4F4280). dwData2 = control id, dwData3 = value.
	constexpr uint32_t kCmdButtonActivated = 0x287259F6;
	constexpr uint32_t kCmdButtonToggled = 0x287259F7;
	constexpr uint32_t kCmdButtonToggled2 = 0x287259F8;
	constexpr uint32_t kCmdSliderChanged = 0x887113A3;
	constexpr uint32_t kCmdComboSelectionChanged = 0xE8711255;

	class RadioDialogWinProc;
	RadioDialogWinProc* g_active = nullptr;
	UINT_PTR g_timer = 0;
	void CALLBACK OnSongTimer(HWND, UINT, UINT_PTR, DWORD);

	class RadioDialogWinProc : public ScriptedDialogWinProcBase
	{
	public:
		void RefreshSong()
		{
			std::string path;
			if (!RadioHook::GetCurrentSong(path)) path.clear();
			if (songShown && path == shownSong) return;
			shownSong = path;
			songShown = true;
			SetText(kSongText, path.empty() ? Localization::Get(Localization::Text::NoSong) : SongInfo::Describe(path));
		}

	protected:
		void OnAttach() override
		{
			CenterDialogInParentWindow();
			LocalizeControls();

			hadLock = RadioController::GetLocked(originalLock);
			audioReady = AudioSettings::Get(originalAudio);

			FillStations();
			ShowNowPlaying();

			if (audioReady) {
				SetChecked(kMusicCheck, originalAudio.musicEnabled);
				SetChecked(kSoundCheck, originalAudio.soundEnabled);
				InitSlider(kMusicSlider, originalAudio.musicSlider);
				InitSlider(kSoundSlider, originalAudio.soundSlider);
			}
			else {
				for (uint32_t id : { kMusicCheck, kMusicSlider, kSoundCheck, kSoundSlider }) Enable(id, false);
			}

			RefreshSong();
			g_active = this;
			if (!g_timer) g_timer = SetTimer(nullptr, 0, kSongRefreshMs, OnSongTimer);
		}

		void OnDetach() override
		{
			if (g_timer) {
				KillTimer(nullptr, g_timer);
				g_timer = 0;
			}
			g_active = nullptr;
		}

		bool OnCommand(cGZMessage& msg) override
		{
			const uint32_t code = msg.dwData1;
			const uint32_t id = msg.dwData2;

			switch (code) {
			case kCmdButtonActivated:
			case kCmdButtonToggled:
			case kCmdButtonToggled2:
				if (id == kMusicCheck || id == kSoundCheck) {
					ApplyAudio();
					return true;
				}
				if (code != kCmdButtonActivated) return false;
				OnButton(id);
				return true;

			case kCmdSliderChanged:
				if (id == kMusicSlider || id == kSoundSlider) {
					ApplyAudio();
					return true;
				}
				return false;

			case kCmdComboSelectionChanged:
				if (id == kStationCombo) {
					OnStationSelected();
					return true;
				}
				return false;
			}
			return false;
		}

	private:
		void OnButton(uint32_t id)
		{
			switch (id) {
			case kPrevButton: RadioController::Cycle(-1); stationChanged = true; SelectLockedInCombo(); ShowNowPlaying(); break;
			case kNextButton: RadioController::Cycle(+1); stationChanged = true; SelectLockedInCombo(); ShowNowPlaying(); break;
			case kSkipButton: RadioController::SkipSong(); break; // the timer shows the new song
			case kAcceptButton: EndDialog(kAcceptButton); break;
			case kCancelButton: Restore(); EndDialog(kCancelButton); break;
			}
		}

		void FillStations()
		{
			stations = StationCatalog::List();
			cRZAutoRefCount<cIGZWinCombo> combo;
			if (!pWin->GetChildAsRecursive(kStationCombo, GZIID_cIGZWinCombo, combo.AsPPVoid())) return;

			combo->RemoveAllStrings();
			combo->InsertString(cRZBaseString(Localization::Get(Localization::Text::Automatic).c_str()), 0);
			for (size_t i = 0; i < stations.size(); ++i) {
				combo->InsertString(cRZBaseString(SongInfo::AnsiToUtf8(stations[i].DisplayName()).c_str()), static_cast<int32_t>(i + 1));
			}
			SelectLockedInCombo();
		}

		void SelectLockedInCombo()
		{
			cRZAutoRefCount<cIGZWinCombo> combo;
			if (!pWin->GetChildAsRecursive(kStationCombo, GZIID_cIGZWinCombo, combo.AsPPVoid())) return;

			int32_t selection = 0;
			StationInfo locked;
			if (RadioController::GetLocked(locked)) {
				for (size_t i = 0; i < stations.size(); ++i) {
					if (stations[i].key == locked.key) selection = static_cast<int32_t>(i + 1);
				}
			}
			combo->SetSelection(selection, false);
		}

		void OnStationSelected()
		{
			cRZAutoRefCount<cIGZWinCombo> combo;
			if (!pWin->GetChildAsRecursive(kStationCombo, GZIID_cIGZWinCombo, combo.AsPPVoid())) return;

			const int32_t selection = combo->GetSelection();
			if (selection == 0) RadioController::SetAutomatic();
			else if (selection > 0 && static_cast<size_t>(selection) <= stations.size()) RadioController::Lock(stations[selection - 1]);
			else return;
			stationChanged = true;
			ShowNowPlaying();
		}

		void ShowNowPlaying()
		{
			cRZAutoRefCount<cIGZWinText> text;
			if (!pWin->GetChildAsRecursive(kNowPlayingText, GZIID_cIGZWinText, text.AsPPVoid())) return;

			std::string caption = Localization::Get(Localization::Text::NowPlaying) + " ";
			uint32_t current;
			bool found = false;
			if (RadioHook::GetCurrentStation(current)) {
				for (const StationInfo& s : stations) {
					if (s.index == current) {
						caption += SongInfo::AnsiToUtf8(s.DisplayName());
						StationLogo::Show(pWin, kLogoBitmap, s.key.Str());
						found = true;
					}
				}
			}
			if (!found) caption += Localization::Get(Localization::Text::NoSong);
			text->SetCaption(cRZBaseString(caption.c_str()));
		}

		void ApplyAudio()
		{
			if (!audioReady) return;
			AudioSettings::Values v{};
			v.musicEnabled = IsChecked(kMusicCheck);
			v.soundEnabled = IsChecked(kSoundCheck);
			v.musicSlider = SliderValue(kMusicSlider, originalAudio.musicSlider);
			v.soundSlider = SliderValue(kSoundSlider, originalAudio.soundSlider);
			AudioSettings::Set(v);
			audioChanged = true;
		}

		void Restore()
		{
			if (audioChanged && audioReady) AudioSettings::Set(originalAudio);
			if (stationChanged) {
				if (hadLock) RadioController::Lock(originalLock);
				else RadioController::SetAutomatic();
			}
		}

		// Texts that the game does not have: the rest comes from the game's
		// LTEXT through captionres in the script.
		void LocalizeControls()
		{
			using T = Localization::Text;
			SetText(kStationText, Localization::Get(T::Station));
			SetButtonCaption(kPrevButton, Localization::Get(T::Previous));
			SetButtonCaption(kNextButton, Localization::Get(T::Next));
			SetButtonCaption(kSkipButton, Localization::Get(T::SkipSong));
		}

		void SetText(uint32_t id, const std::string& utf8)
		{
			cRZAutoRefCount<cIGZWinText> text;
			if (pWin && pWin->GetChildAsRecursive(id, GZIID_cIGZWinText, text.AsPPVoid())) text->SetCaption(cRZBaseString(utf8.c_str()));
		}

		void SetButtonCaption(uint32_t id, const std::string& utf8)
		{
			cRZAutoRefCount<cIGZWinBtn> btn;
			if (pWin && pWin->GetChildAsRecursive(id, GZIID_cIGZWinBtn, btn.AsPPVoid())) btn->SetCaption(cRZBaseString(utf8.c_str()));
		}

		// Control helpers
		bool IsChecked(uint32_t id)
		{
			cRZAutoRefCount<cIGZWinBtn> btn;
			return pWin->GetChildAsRecursive(id, GZIID_cIGZWinBtn, btn.AsPPVoid()) && btn->IsChecked();
		}

		void SetChecked(uint32_t id, bool checked)
		{
			cRZAutoRefCount<cIGZWinBtn> btn;
			if (pWin->GetChildAsRecursive(id, GZIID_cIGZWinBtn, btn.AsPPVoid())) btn->SetChecked(checked);
		}

		void InitSlider(uint32_t id, int32_t value)
		{
			cRZAutoRefCount<cIGZWinSlider> slider;
			if (!pWin->GetChildAsRecursive(id, GZIID_cIGZWinSlider, slider.AsPPVoid())) return;
			slider->SetMinimumValue(0);
			slider->SetMaximumValue(AudioSettings::kSliderMax);
			slider->SetValue(value);
		}

		int32_t SliderValue(uint32_t id, int32_t fallback)
		{
			cRZAutoRefCount<cIGZWinSlider> slider;
			return pWin->GetChildAsRecursive(id, GZIID_cIGZWinSlider, slider.AsPPVoid()) ? slider->GetValue() : fallback;
		}

		void Enable(uint32_t id, bool enabled)
		{
			cIGZWin* child = nullptr;
			if (pWin->GetChildAsRecursive(id, GZIID_cIGZWin, reinterpret_cast<void**>(&child)) && child) {
				child->SetFlag(cIGZWin::WinFlag_Enabled, enabled);
				child->Release();
			}
		}

		std::vector<StationInfo> stations;
		StationInfo originalLock{};
		bool hadLock = false;
		AudioSettings::Values originalAudio{};
		bool audioReady = false;
		bool audioChanged = false;
		bool stationChanged = false;
		std::string shownSong;
		bool songShown = false;
	};

	void CALLBACK OnSongTimer(HWND, UINT, UINT_PTR, DWORD)
	{
		if (g_active) g_active->RefreshSong();
	}
}

bool RadioDialog::Show()
{
	cRZAutoRefCount<cIGZWinProc> winProc(new RadioDialogWinProc(), cRZAutoRefCount<cIGZWinProc>::kAddRef);
	const int32_t result = SC4UI::ShowScriptedModalDialog(cGZPersistResourceKey(kUIType, kUIGroup, kUIInstance), kDialogID, winProc);
	if (result == SC4UI::kModalDialogError) {
		Logger::Write("Cannot open the Radio Station dialog: is SC4RadioStation.dat in the Plugins folder?");
		return false;
	}
	return true;
}
