// SC4Radio-Station - choose a radio station in SimCity 4 and hear only its music.
//
// Cheats (open the cheat box with Ctrl+X):
//   Radio              open the Radio Station dialog (stations and volumes)
//   Radio <station>    lock a station (number, folder name or 4-char id)
//   Radio auto         back to the game's default (Region/Mayor switching)
//   RadioNext / RadioPrev   cycle through the stations
//   RadioSkip          skip to the next song
// Debug cheats (DebugCheats=true in the INI):
//   RadioClip DJ|Jingle|Commercial   play a clip of the current station now
//   RadioInfo          current station, song, list sizes and settings
#include "Mp3Bridge.h"
#include "AudioSettings.h"
#include "Logger.h"
#include "RadioController.h"
#include "RadioDialog.h"
#include "RadioIcon.h"
#include "RadioHook.h"
#include "Settings.h"
#include "StationCatalog.h"
#include "StationLogo.h"
#include "Version.h"

#include "cIGZApp.h"
#include "cIGZCheatCodeManager.h"
#include "cIGZFrameWork.h"
#include "cIGZMessage2Standard.h"
#include "cIGZMessageServer2.h"
#include "cIGZMessageTarget2.h"
#include "cIGZString.h"
#include "cISC4App.h"
#include "cRZBaseString.h"
#include "cRZCOMDllDirector.h"
#include "GZCLSIDDefs.h"
#include "GZServPtrs.h"

#include <windows.h>
#include <shlobj.h>
#include <string>

namespace
{
	constexpr uint32_t kDirectorID = 0x5AD10C4E;

	constexpr uint32_t kGZIID_cISC4App = 0x26CE01C0;
	constexpr uint32_t kGZIID_cIGZCheatCodeManager = 0xA1085722;
	constexpr uint32_t kGZMSG_CheatIssued = 0x230E27AC;
	// From the message name table of SimCity 4.exe 1.1.641 (0xB082B0, 0xB08680).
	constexpr uint32_t kSC4MessagePostCityInit = 0x26D31EC1;
	constexpr uint32_t kSC4MessagePostRegionInit = 0xCBB5BB45;

	constexpr uint32_t kCheatRadio = 0x5AD10C50;
	constexpr uint32_t kCheatRadioNext = 0x5AD10C51;
	constexpr uint32_t kCheatRadioPrev = 0x5AD10C52;
	constexpr uint32_t kCheatRadioSkip = 0x5AD10C53;
	constexpr uint32_t kCheatRadioClip = 0x5AD10C54;
	constexpr uint32_t kCheatRadioInfo = 0x5AD10C55;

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

	// <user>\Documents\SimCity 4\Plugins\ (or the -UserDir location)
	std::string UserPluginDirectory()
	{
		cISC4AppPtr app;
		cRZBaseString path;
		if (app && app->GetUserPluginDirectory(path) && path.Strlen() > 0) {
			std::string dir(path.ToChar(), path.Strlen());
			if (dir.back() != '\\' && dir.back() != '/') dir += '\\';
			return dir;
		}
		char docs[MAX_PATH] = {};
		SHGetFolderPathA(nullptr, CSIDL_PERSONAL, nullptr, 0, docs);
		return std::string(docs) + "\\SimCity 4\\Plugins\\";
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
		Logger::SetDebug(settings.debugLog);
		if (settings.debugLog) Logger::Write("Debug log: on (DebugLog=true)");
		RadioController::Init(iniPath, settings.rememberStation);
		StationCatalog::SetGameStationNames(settings.gameStationNames);

		cIGZFrameWork* framework = RZGetFrameWork();
		if (!RadioHook::Init(framework)) {
			Logger::Write("Radio not available: the mod is disabled.");
			return true;
		}

		// Before the stations are loaded: station packs (.sc4radio) play through the game's MP3 reader.
		if (Mp3Bridge::Install()) Logger::Write("Station packs (.sc4radio): enabled");

		std::string radioDir = RadioHook::GetRadioDirectory();
		if (radioDir.empty()) radioDir = ExeDirectory() + "Radio\\";
		Logger::Debug("Radio directory: %s", radioDir.c_str());

		const std::string pluginsDir = UserPluginDirectory();
		const int customCount = StationCatalog::Scan(radioDir, pluginsDir);
		// Always: it also drops the stations added to the game's Radio folder.
		const int loaded = RadioHook::LoadStationsFrom(StationCatalog::LoaderDirs());
		if (customCount > 0) {
			Logger::Write("Custom stations in %s\\ and %s\\ (sc4pac): %d found, %d loaded", StationCatalog::kStationsFolderName,
				StationCatalog::kSc4pacModsFolderName, customCount, loaded);
		}
		else {
			Logger::Write("No custom stations: put each .sc4radio pack in its own folder of %s%s\\", pluginsDir.c_str(), StationCatalog::kStationsFolderName);
		}

		StationCatalog::PrepareClipPlaylists();

		if (!RadioHook::InstallHook()) {
			Logger::Write("Hook installation failed: the mod is disabled.");
			return true;
		}

		for (const StationInfo& s : StationCatalog::List()) {
			Logger::Write("Station %u: '%s' (id %s)", s.index + 1, s.DisplayName().c_str(), s.key.Str().c_str());
		}
		if (RadioHook::ApplySongOrder(settings.songOrder)) {
			Logger::Write("Song order: %s", SongOrderName(settings.songOrder));
		}
		RadioHook::SetSongGap(settings.songGapMs);
		RadioHook::SetClipChances(settings.musicChance, settings.djChance, settings.jingleChance, settings.commercialChance);
		StationCatalog::PrepareLogos();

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

		AudioSettings::Init();
		RegisterCheats(framework);

		RadioIcon::Placement placement;
		placement.visible = settings.iconVisible;
		placement.x = settings.iconX;
		placement.y = settings.iconY;
		RadioIcon::Init(placement);

		cIGZMessageServer2Ptr msgServer;
		if (msgServer) {
			msgServer->AddNotification(this, kSC4MessagePostCityInit);
			msgServer->AddNotification(this, kSC4MessagePostRegionInit);
		}
		return true;
	}

	bool PreAppShutdown() override
	{
		cIGZMessageServer2Ptr msgServer;
		if (msgServer) {
			msgServer->RemoveNotification(this, kSC4MessagePostCityInit);
			msgServer->RemoveNotification(this, kSC4MessagePostRegionInit);
		}
		RadioIcon::Shutdown();
		StationLogo::Shutdown();
		return true;
	}

	bool DoMessage(cIGZMessage2* pMessage) override
	{
		const uint32_t type = pMessage->GetType();
		if (type == kSC4MessagePostCityInit || type == kSC4MessagePostRegionInit) {
			RadioIcon::Refresh();
		}
		else if (type == kGZMSG_CheatIssued) {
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
			if (settings.debugCheats) {
				cheats->RegisterCheatCode(kCheatRadioClip, cRZBaseString("RadioClip"));
				cheats->RegisterCheatCode(kCheatRadioInfo, cRZBaseString("RadioInfo"));
				Logger::Write("Debug cheats enabled: RadioClip, RadioInfo");
			}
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

		// With arguments the game matches the cheat by prefix, so "RadioClip Commercial"
		// arrives as the "Radio" cheat. Pick the cheat from the first word instead.
		std::string word(line ? line : "");
		word = word.substr(0, word.find_first_of(" \t"));
		const struct { const char* name; uint32_t id; } byName[] = {
			{ "Radio", kCheatRadio }, { "RadioNext", kCheatRadioNext }, { "RadioPrev", kCheatRadioPrev },
			{ "RadioSkip", kCheatRadioSkip }, { "RadioClip", kCheatRadioClip }, { "RadioInfo", kCheatRadioInfo },
		};
		for (const auto& c : byName) {
			if (_stricmp(word.c_str(), c.name) == 0) { id = c.id; break; }
		}

		switch (id) {
		case kCheatRadio:
			if (args.empty()) {
				if (!RadioDialog::Show()) ShowStationList();
			}
			else if (_stricmp(args.c_str(), "auto") == 0) RadioController::SetAutomatic();
			else SelectByName(args);
			break;
		case kCheatRadioNext: RadioController::Cycle(+1); break;
		case kCheatRadioPrev: RadioController::Cycle(-1); break;
		case kCheatRadioSkip: RadioController::SkipSong(); break;
		case kCheatRadioClip: if (settings.debugCheats) PlayClip(args); break;
		case kCheatRadioInfo: if (settings.debugCheats) ShowInfo(); break;
		}
	}

	void PlayClip(const std::string& what)
	{
		int kind = 0;
		const char* names[] = { "", "DJ", "jingle", "commercial" };
		if (_stricmp(what.c_str(), "dj") == 0) kind = 1;
		else if (_strnicmp(what.c_str(), "jingle", 6) == 0) kind = 2;
		else if (_strnicmp(what.c_str(), "commercial", 10) == 0 || _strnicmp(what.c_str(), "ad", 2) == 0) kind = 3;
		if (kind == 0) {
			ShowMessage("RadioClip DJ | Jingle | Commercial", MB_ICONINFORMATION);
			return;
		}
		if (RadioHook::PlayClipNow(kind)) Logger::Write("Debug: RadioClip %s", names[kind]);
		else {
			Logger::Write("Debug: RadioClip %s - the current station has none", names[kind]);
			ShowMessage(std::string("The current station has no ") + names[kind] + " clips.", MB_ICONWARNING);
		}
	}

	void ShowInfo()
	{
		std::string text;
		uint32_t current = 0;
		if (RadioHook::GetCurrentStation(current)) {
			for (const StationInfo& s : StationCatalog::List()) {
				if (s.index == current) text += "Station: " + s.DisplayName() + " (id " + s.key.Str() + ")\n";
			}
			size_t sizes[4];
			if (RadioHook::GetListSizes(current, sizes)) {
				text += "Lists: " + std::to_string(sizes[0]) + " songs, " + std::to_string(sizes[1]) + " DJ, " +
					std::to_string(sizes[2]) + " jingles, " + std::to_string(sizes[3]) + " commercials\n";
			}
		}
		std::string song;
		if (RadioHook::GetCurrentSong(song)) text += "Playing: " + song + "\n";
		auto chance = [](int v) { return v < 0 ? std::string("default") : std::to_string(v) + "%"; };
		text += "SongGap: " + std::to_string(settings.songGapMs) + " ms\n";
		text += "Chances: music " + chance(settings.musicChance) + ", DJ " + chance(settings.djChance) + ", jingles " +
			chance(settings.jingleChance) + ", commercials " + chance(settings.commercialChance);
		Logger::Write("Debug: RadioInfo\n%s", text.c_str());
		ShowMessage(text, MB_ICONINFORMATION);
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
		RadioController::Lock(s);
	}

	std::string iniPath;
	Settings settings;
};

cRZCOMDllDirector* RZGetCOMDllDirector()
{
	static SC4RadioStationDllDirector director;
	return &director;
}
