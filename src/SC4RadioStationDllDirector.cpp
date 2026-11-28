// SC4Radio-Station - choose a radio station in SimCity 4 and hear only its music.
//
// Cheats (open the cheat box with Ctrl+X):
//   Radio              list the stations
//   Radio <station>    lock a station (number, folder name or 4-char id)
//   Radio auto         back to the game's default (Region/Mayor switching)
//   RadioNext / RadioPrev   cycle through the stations
//   RadioSkip          skip to the next song
#include "Logger.h"
#include "RadioHook.h"
#include "Settings.h"
#include "StationCatalog.h"
#include "Version.h"

#include "cIGZApp.h"
#include "cIGZCheatCodeManager.h"
#include "cIGZFrameWork.h"
#include "cIGZMessage2Standard.h"
#include "cIGZMessageTarget2.h"
#include "cIGZString.h"
#include "cISC4App.h"
#include "cRZBaseString.h"
#include "cRZCOMDllDirector.h"
#include "GZCLSIDDefs.h"

#include <windows.h>
#include <string>

namespace
{
	constexpr uint32_t kDirectorID = 0x5AD10C4E;

	constexpr uint32_t kGZIID_cISC4App = 0x26CE01C0;
	constexpr uint32_t kGZIID_cIGZCheatCodeManager = 0xA1085722;
	constexpr uint32_t kGZMSG_CheatIssued = 0x230E27AC;

	constexpr uint32_t kCheatRadio = 0x5AD10C50;
	constexpr uint32_t kCheatRadioNext = 0x5AD10C51;
	constexpr uint32_t kCheatRadioPrev = 0x5AD10C52;
	constexpr uint32_t kCheatRadioSkip = 0x5AD10C53;

	constexpr const char* kTitle = "SC4Radio-Station";

	std::string ModuleDirectory()
	{
		char path[MAX_PATH] = {};
		HMODULE self = nullptr;
		GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<LPCSTR>(&ModuleDirectory), &self);
		GetModuleFileNameA(self, path, MAX_PATH);
		std::string s(path);
		return s.substr(0, s.find_last_of("\\/") + 1);
	}

	std::string ExeDirectory()
	{
		char path[MAX_PATH] = {};
		GetModuleFileNameA(nullptr, path, MAX_PATH);
		std::string s(path);
		return s.substr(0, s.find_last_of("\\/") + 1);
	}

	void ShowMessage(const std::string& text, UINT icon = MB_ICONINFORMATION)
	{
		MessageBoxA(GetActiveWindow(), text.c_str(), kTitle, MB_OK | MB_TOPMOST | icon);
	}
}

class SC4RadioStationDllDirector : public cRZCOMDllDirector, public cIGZMessageTarget2
{
public:
	bool QueryInterface(uint32_t riid, void** ppvObj) override
	{
		if (riid == GZCLSID::kcIGZMessageTarget2) {
			*ppvObj = static_cast<cIGZMessageTarget2*>(this);
			AddRef();
			return true;
		}
		return cRZCOMDllDirector::QueryInterface(riid, ppvObj);
	}

	uint32_t AddRef() override { return cRZCOMDllDirector::AddRef(); }
	uint32_t Release() override { return cRZCOMDllDirector::Release(); }
	uint32_t GetDirectorID() const override { return kDirectorID; }

	bool OnStart(cIGZCOM* pCOM) override
	{
		const std::string dir = ModuleDirectory();
		iniPath = dir + "SC4RadioStation.ini";
		Logger::Init(dir + "SC4RadioStation.log");
		Logger::Write("SC4Radio-Station %s", kModVersion);
		RZGetFrameWork()->AddHook(this);
		return true;
	}

	bool PostAppInit() override
	{
		settings.Load(iniPath);

		cIGZFrameWork* framework = RZGetFrameWork();
		if (!RadioHook::Init(framework)) {
			Logger::Write("Radio not available: the mod is disabled.");
			return true;
		}

		std::string radioDir = RadioHook::GetRadioDirectory();
		if (radioDir.empty()) radioDir = ExeDirectory() + "Radio\\";
		Logger::Write("Radio directory: %s", radioDir.c_str());

		if (StationCatalog::Scan(radioDir, settings.autoCreateIdFiles) > 0) {
			Logger::Write(RadioHook::ReloadStations() ? "Stations reloaded" : "Station reload failed");
		}

		if (!RadioHook::InstallHook()) {
			Logger::Write("Hook installation failed: the mod is disabled.");
			return true;
		}

		for (const StationInfo& s : StationCatalog::List()) {
			Logger::Write("Station %u: '%s' (id %s)", s.index + 1, s.DisplayName().c_str(), s.key.Str().c_str());
		}

		if (!settings.station.empty()) {
			StationInfo s;
			if (StationCatalog::Resolve(settings.station, s)) {
				RadioHook::SetLockedStation(&s.key);
				Logger::Write("Saved station locked: '%s'", s.DisplayName().c_str());
			}
			else {
				Logger::Write("Saved station '%s' not found, using the game default", settings.station.c_str());
			}
		}

		RegisterCheats(framework);
		return true;
	}

	bool DoMessage(cIGZMessage2* pMessage) override
	{
		if (pMessage->GetType() == kGZMSG_CheatIssued) {
			auto* msg = static_cast<cIGZMessage2Standard*>(pMessage);
			auto* text = static_cast<cIGZString*>(msg->GetVoid2());
			OnCheat(msg->GetData1(), text ? text->ToChar() : "");
		}
		return true;
	}

private:
	void RegisterCheats(cIGZFrameWork* framework)
	{
		cIGZApp* app = framework->Application();
		cISC4App* sc4App = nullptr;
		if (!app || !app->QueryInterface(kGZIID_cISC4App, reinterpret_cast<void**>(&sc4App))) return;

		cIGZCheatCodeManager* cheats = sc4App->GetCheatCodeManager();
		if (cheats && cheats->QueryInterface(kGZIID_cIGZCheatCodeManager, reinterpret_cast<void**>(&cheats))) {
			cheats->AddNotification2(this, 0);
			cheats->RegisterCheatCode(kCheatRadio, cRZBaseString("Radio"));
			cheats->RegisterCheatCode(kCheatRadioNext, cRZBaseString("RadioNext"));
			cheats->RegisterCheatCode(kCheatRadioPrev, cRZBaseString("RadioPrev"));
			cheats->RegisterCheatCode(kCheatRadioSkip, cRZBaseString("RadioSkip"));
			cheats->Release();
		}
		sc4App->Release();
	}

	void OnCheat(uint32_t id, const char* line)
	{
		std::string args(line ? line : "");
		size_t space = args.find_first_of(" \t");
		args = space == std::string::npos ? std::string() : args.substr(space + 1);
		args.erase(0, args.find_first_not_of(" \t"));
		args.erase(args.find_last_not_of(" \t") + 1);

		switch (id) {
		case kCheatRadio:
			if (args.empty()) ShowStationList();
			else if (_stricmp(args.c_str(), "auto") == 0) SetAutomatic();
			else SelectByName(args);
			break;
		case kCheatRadioNext: Cycle(+1); break;
		case kCheatRadioPrev: Cycle(-1); break;
		case kCheatRadioSkip: RadioHook::PlayNextSong(); break;
		}
	}

	void ShowStationList()
	{
		RadioHook::StationKey locked{};
		const bool hasLock = RadioHook::GetLockedStation(locked);
		uint32_t current = 0;
		const bool hasCurrent = RadioHook::GetCurrentStation(current);

		std::string text = hasLock ? "Station locked.\n\n" : "Automatic mode (game default).\n\n";
		for (const StationInfo& s : StationCatalog::List()) {
			text += (hasCurrent && s.index == current) ? "> " : "   ";
			text += std::to_string(s.index + 1) + ". " + s.DisplayName();
			if (hasLock && s.key == locked) text += "  [locked]";
			text += "\n";
		}
		text += "\nRadio <number|name> = lock station, Radio auto = game default\n"
		        "RadioNext / RadioPrev / RadioSkip";
		ShowMessage(text);
	}

	void SelectByName(const std::string& name)
	{
		StationInfo s;
		if (!StationCatalog::Resolve(name, s)) {
			ShowMessage("Station not found: " + name + "\nType \"Radio\" for the list.", MB_ICONWARNING);
			return;
		}
		Lock(s);
	}

	void Cycle(int step)
	{
		const std::vector<StationInfo> stations = StationCatalog::List();
		if (stations.empty()) return;

		uint32_t current = 0;
		RadioHook::GetCurrentStation(current);
		size_t pos = 0;
		for (size_t i = 0; i < stations.size(); ++i) {
			if (stations[i].index == current) pos = i;
		}
		const size_t n = stations.size();
		Lock(stations[(pos + n + step) % n]);
	}

	void Lock(const StationInfo& s)
	{
		RadioHook::SetLockedStation(&s.key);
		uint32_t index;
		if (RadioHook::FindStation(s.key, index)) RadioHook::SwitchToStation(index);
		Logger::Write("Station locked by the player: '%s'", s.DisplayName().c_str());
		Save(s.DisplayName());
	}

	void SetAutomatic()
	{
		RadioHook::SetLockedStation(nullptr);
		uint32_t gameStation;
		if (RadioHook::GetLastGameRequest(gameStation)) RadioHook::SwitchToStation(gameStation);
		Logger::Write("Automatic mode");
		Save(std::string());
	}

	void Save(const std::string& station)
	{
		settings.station = station;
		if (settings.rememberStation) settings.SaveStation(iniPath);
	}

	std::string iniPath;
	Settings settings;
};

cRZCOMDllDirector* RZGetCOMDllDirector()
{
	static SC4RadioStationDllDirector director;
	return &director;
}
