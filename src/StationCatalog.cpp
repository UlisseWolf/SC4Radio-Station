#include "StationCatalog.h"
#include "Logger.h"
#include "StationLogo.h"
#include "StationPack.h"
#include "Resources.h"
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <set>

namespace
{
	struct FolderEntry
	{
		std::string folder;
		std::string idName; // basename of the *.id file, the game uses its first 4 chars
		std::string dir;    // full path with a trailing backslash
		bool game = false;  // one of the game's own stations (<SC4>\Radio\Stations)
	};

	std::vector<FolderEntry> g_folders;
	bool g_gameStationNames = true;

	// The game's two stations, with the names and logos SC4Radio-Station gives them
	// (logos built into the DLL, see src/Resources.rc and tools/make_station_logos.py).
	struct GameStation { const char* key; const char* name; int logoResource; };
	constexpr GameStation kGameStations[] = {
		{ "krgn", "Genesis Wave FM", IDR_LOGO_GENESIS_WAVE },
		{ "kmay", "City Hall FM", IDR_LOGO_CITY_HALL },
	};

	const GameStation* FindGameStation(const StationInfo& s)
	{
		if (!s.game) return nullptr;
		for (const GameStation& g : kGameStations) {
			if (std::memcmp(s.key.c, g.key, 4) == 0) return &g;
		}
		return nullptr;
	}

	// Bytes of a PNG built into the DLL (RCDATA), empty if missing.
	std::vector<uint8_t> ResourceBytes(int id)
	{
		HMODULE module = nullptr;
		GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<LPCSTR>(&ResourceBytes), &module);
		HRSRC info = module ? FindResourceA(module, MAKEINTRESOURCEA(id), MAKEINTRESOURCEA(10)) : nullptr; // RT_RCDATA
		HGLOBAL data = info ? LoadResource(module, info) : nullptr;
		const void* bytes = data ? LockResource(data) : nullptr;
		const DWORD size = info ? SizeofResource(module, info) : 0;
		if (!bytes || size == 0) return {};
		const uint8_t* p = static_cast<const uint8_t*>(bytes);
		return std::vector<uint8_t>(p, p + size);
	}

	std::string Lower(std::string s)
	{
		std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return s;
	}

	std::string Trim(const std::string& s)
	{
		size_t b = s.find_first_not_of(" \t\"");
		if (b == std::string::npos) return std::string();
		size_t e = s.find_last_not_of(" \t\"");
		return s.substr(b, e - b + 1);
	}

	std::string WithSlash(std::string dir)
	{
		if (!dir.empty() && dir.back() != '\\' && dir.back() != '/') dir += '\\';
		return dir;
	}

	bool DirExists(const std::string& path)
	{
		DWORD a = GetFileAttributesA(path.c_str());
		return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
	}

	std::string FirstMatch(const std::string& pattern)
	{
		WIN32_FIND_DATAA fd;
		HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
		if (h == INVALID_HANDLE_VALUE) return std::string();
		std::string name;
		do {
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
				name = fd.cFileName;
				break;
			}
		} while (FindNextFileA(h, &fd));
		FindClose(h);
		return name;
	}

	std::vector<std::string> SubFolders(const std::string& dir)
	{
		std::vector<std::string> out;
		WIN32_FIND_DATAA fd;
		HANDLE h = FindFirstFileA((dir + "*").c_str(), &fd);
		if (h == INVALID_HANDLE_VALUE) return out;
		do {
			// Hidden folders are skipped: the plugin's own (the shared Commercials\ of station packs).
			if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) &&
				std::strcmp(fd.cFileName, ".") && std::strcmp(fd.cFileName, "..")) {
				out.push_back(fd.cFileName);
			}
		} while (FindNextFileA(h, &fd));
		FindClose(h);
		return out;
	}

	// The audio types the game's radio plays (0xB16064).
	bool HasAudio(const std::string& dir)
	{
		for (const char* pattern : { "*.mp3", "*.wav", "*.xa", "*.m3u", "*.pls" }) {
			if (!FirstMatch(dir + pattern).empty()) return true;
		}
		return false;
	}

	// Same rule as the game: the first 4 characters of the .id file name.
	bool KeyMatches(const std::string& idName, const RadioHook::StationKey& key)
	{
		if (idName.empty()) return false;
		size_t n = std::min<size_t>(idName.size(), 4);
		return std::memcmp(idName.data(), key.c, n) == 0;
	}

	std::string MakeUniqueKey(const std::string& folder, const std::set<std::string>& used)
	{
		std::string base;
		for (unsigned char c : folder) {
			if (std::isalnum(c)) base += static_cast<char>(std::tolower(c));
		}
		while (base.size() < 4) base += 'x';
		base.resize(4);

		std::string key = base;
		for (int i = 0; used.count(key) && i < 100; ++i) {
			key = base.substr(0, i < 10 ? 3 : 2) + std::to_string(i);
		}
		return key;
	}
}

std::string StationInfo::DisplayName() const
{
	if (g_gameStationNames) {
		if (const GameStation* g = FindGameStation(*this)) return g->name;
	}
	if (!folder.empty()) return folder;
	std::string k = key.Str();
	k.erase(std::find(k.begin(), k.end(), '\0'), k.end());
	return k;
}

namespace
{
	std::vector<std::string> g_loaderDirs; // folders the game's loader reads custom stations from
	std::string g_customDir;

	bool EndsWithNoCase(const std::string& s, const char* suffix)
	{
		const size_t n = std::strlen(suffix);
		return s.size() >= n && _stricmp(s.c_str() + s.size() - n, suffix) == 0;
	}

	// The game names a station after the first 4 characters of its .id file, so
	// every custom station needs one with a unique name. Returns "" on failure.
	std::string EnsureId(const std::string& stationDir, const std::string& name, std::set<std::string>& usedKeys)
	{
		std::string id = FirstMatch(stationDir + "*.id");
		if (!id.empty()) id = id.substr(0, id.size() - 3);
		if (id.size() != 4 || usedKeys.count(Lower(id))) {
			const std::string key = MakeUniqueKey(name, usedKeys);
			const std::string newPath = stationDir + key + ".id";
			bool ok;
			if (id.empty()) {
				HANDLE f = CreateFileA(newPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_HIDDEN, nullptr);
				ok = f != INVALID_HANDLE_VALUE;
				if (ok) CloseHandle(f);
			}
			else {
				ok = MoveFileA((stationDir + id + ".id").c_str(), newPath.c_str()) != 0;
			}
			if (!ok) {
				Logger::Write("Station '%s': cannot write %s (error %lu)", name.c_str(), newPath.c_str(), GetLastError());
				return std::string();
			}
			SetFileAttributesA(newPath.c_str(), FILE_ATTRIBUTE_HIDDEN);
			id = key;
		}
		usedKeys.insert(Lower(id));
		return id;
	}

	// Removes the plugin's files from a folder that is no longer a station
	// (hidden .id files and the hidden playlist).
	void RemoveStationFiles(const std::string& dir)
	{
		WIN32_FIND_DATAA fd;
		HANDLE h = FindFirstFileA((dir + "*.id").c_str(), &fd);
		if (h != INVALID_HANDLE_VALUE) {
			do {
				if (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) {
					const std::string path = dir + fd.cFileName;
					SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_NORMAL);
					DeleteFileA(path.c_str());
				}
			} while (FindNextFileA(h, &fd));
			FindClose(h);
		}
		const std::string playlist = dir + StationPack::kPlaylistName;
		if (GetFileAttributesA(playlist.c_str()) != INVALID_FILE_ATTRIBUTES) {
			SetFileAttributesA(playlist.c_str(), FILE_ATTRIBUTE_NORMAL);
			DeleteFileA(playlist.c_str());
		}
	}

	bool NameTaken(const std::string& name)
	{
		for (const FolderEntry& e : g_folders) {
			if (!e.game && _stricmp(e.folder.c_str(), name.c_str()) == 0) return true;
		}
		return false;
	}
}

int StationCatalog::Scan(const std::string& gameRadioDir, const std::string& customDir)
{
	g_folders.clear();
	g_loaderDirs.clear();
	std::set<std::string> usedKeys;

	// The game's stations: read only, the game loads them itself.
	const std::string gameStations = WithSlash(gameRadioDir) + "Stations\\";
	for (const std::string& folder : SubFolders(gameStations)) {
		std::string id = FirstMatch(gameStations + folder + "\\*.id");
		if (id.empty()) continue;
		id = id.substr(0, id.size() - 3);
		usedKeys.insert(Lower(id.substr(0, 4)));
		g_folders.push_back({ folder, id, gameStations + folder + "\\", true });
	}

	// Custom stations installed by hand: <Plugins>\085-radio-stations\<station>\*.mp3
	const std::string custom = WithSlash(customDir);
	g_customDir = custom;
	int count = 0;
	if (!DirExists(custom)) {
		if (CreateDirectoryA(custom.c_str(), nullptr)) Logger::Write("Created %s for custom stations", custom.c_str());
	}
	for (const std::string& folder : SubFolders(custom)) {
		const std::string stationDir = custom + folder + "\\";
		// Songs in a .sc4radio pack: the hidden playlist makes the folder a station.
		StationPack::PrepareStation(stationDir, folder);
		if (!HasAudio(stationDir)) {
			if (DirExists(stationDir + "Music") && HasAudio(stationDir + "Music\\")) {
				Logger::Write("Station '%s': move the audio files from Music\\ up into the station folder", folder.c_str());
			}
			else {
				Logger::Write("Folder '%s' has no audio files: ignored", folder.c_str());
			}
			continue;
		}
		const std::string id = EnsureId(stationDir, folder, usedKeys);
		if (id.empty()) continue;
		g_folders.push_back({ folder, id, stationDir });
		++count;
	}
	if (count > 0) g_loaderDirs.push_back(custom);

	// Station packs installed by sc4pac: <Plugins>\<NNN-folder>\<package>.sc4pac\*.sc4radio.
	// The package folder is the station folder; the station is named after the
	// name stored in the pack, else the .sc4radio file. Stations installed by
	// hand win over sc4pac ones with the same name.
	std::string plugins = custom;
	if (!plugins.empty()) plugins.pop_back();
	plugins.resize(plugins.find_last_of('\\') + 1);
	for (const std::string& sub : SubFolders(plugins)) {
		const std::string base = plugins + sub + "\\";
		if (_stricmp(base.c_str(), custom.c_str()) == 0) continue;
		int here = 0;
		for (const std::string& pkg : SubFolders(base)) {
			if (!EndsWithNoCase(pkg, ".sc4pac")) continue;
			const std::string stationDir = base + pkg + "\\";
			const std::string packFile = FirstMatch(stationDir + "*.sc4radio");
			if (packFile.empty()) continue;
			std::string name = packFile.substr(0, packFile.size() - 9);
			if (StationPack::PrepareStation(stationDir, name) == 0) {
				RemoveStationFiles(stationDir);
				continue;
			}
			const std::string stored = StationPack::StationName(stationDir);
			if (!stored.empty()) name = stored;
			if (NameTaken(name)) {
				Logger::Write("Station '%s' from sc4pac (%s): a station with this name is already installed, ignored", name.c_str(), pkg.c_str());
				RemoveStationFiles(stationDir);
				continue;
			}
			const std::string id = EnsureId(stationDir, name, usedKeys);
			if (id.empty()) continue;
			Logger::Write("Station '%s' from sc4pac: %s%s", name.c_str(), stationDir.c_str(), packFile.c_str());
			g_folders.push_back({ name, id, stationDir });
			++here;
		}
		if (here > 0) g_loaderDirs.push_back(base);
		count += here;
	}
	return count;
}

const std::vector<std::string>& StationCatalog::LoaderDirs()
{
	return g_loaderDirs;
}

std::vector<StationInfo> StationCatalog::List()
{
	std::vector<StationInfo> out;
	const uint32_t count = RadioHook::GetStationCount();
	for (uint32_t i = 0; i < count; ++i) {
		StationInfo info{ i, {}, std::string() };
		if (!RadioHook::GetStationKey(i, info.key)) continue;
		for (const FolderEntry& e : g_folders) {
			if (KeyMatches(e.idName, info.key)) {
				info.folder = e.folder;
				info.game = e.game;
				break;
			}
		}
		out.push_back(info);
	}
	return out;
}

bool StationCatalog::Resolve(const std::string& rawText, StationInfo& out)
{
	const std::string text = Trim(rawText);
	if (text.empty()) return false;
	const std::vector<StationInfo> stations = List();

	if (std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isdigit(c); })) {
		size_t n = std::stoul(text);
		if (n >= 1 && n <= stations.size()) {
			out = stations[n - 1];
			return true;
		}
		return false;
	}

	const std::string wanted = Lower(text);
	for (const StationInfo& s : stations) {
		if (Lower(s.DisplayName()) == wanted || Lower(s.folder) == wanted) { out = s; return true; }
	}
	for (const StationInfo& s : stations) {
		std::string k = s.key.Str();
		k.erase(std::find(k.begin(), k.end(), '\0'), k.end());
		if (Lower(k) == wanted) { out = s; return true; }
	}

	// Not loaded (yet): fall back to the folders on disk. The lock works by
	// key, so it applies as soon as the game loads the station.
	for (const FolderEntry& e : g_folders) {
		if (e.idName.empty()) continue;
		if (Lower(e.folder) == wanted || Lower(e.idName.substr(0, 4)) == wanted) {
			out = StationInfo{ UINT32_MAX, {}, e.folder };
			std::memcpy(out.key.c, e.idName.data(), std::min<size_t>(e.idName.size(), 4));
			return true;
		}
	}
	return false;
}

void StationCatalog::PrepareClipPlaylists()
{
	// Every custom station takes part, with or without a pack, so that an
	// emptied pack loses its old playlists. Each custom station reads its own
	// commercials (<station>\Commercials\), not the loader's shared folder.
	StationPack::RemoveSharedCommercials(g_customDir);
	std::vector<StationPack::ClipFolders> stations;
	for (const StationInfo& s : List()) {
		for (const FolderEntry& e : g_folders) {
			if (!KeyMatches(e.idName, s.key)) continue;
			if (e.game) break; // the game's own stations
			if (!RadioHook::UseStationCommercials(s.index)) {
				Logger::Write("Station '%s': cannot give it its own commercials folder", e.folder.c_str());
			}
			StationPack::ClipFolders c;
			c.stationDir = e.dir;
			c.stationName = e.folder;
			if (RadioHook::GetClipFolders(s.index, c.folders)) stations.push_back(c);
			break;
		}
	}
	StationPack::PrepareClips(stations);
}

void StationCatalog::SetGameStationNames(bool enabled)
{
	g_gameStationNames = enabled;
}

void StationCatalog::PrepareLogos()
{
	for (const StationInfo& s : List()) {
		std::string image;
		std::vector<uint8_t> packLogo;
		for (const FolderEntry& e : g_folders) {
			if (KeyMatches(e.idName, s.key)) {
				image = StationLogo::FindImage(e.dir);
				if (image.empty() && StationPack::HasPack(e.dir)) packLogo = StationPack::LogoBytes(e.dir);
				break;
			}
		}
		if (image.empty() && packLogo.empty() && g_gameStationNames) {
			if (const GameStation* g = FindGameStation(s)) {
				packLogo = ResourceBytes(g->logoResource);
				Logger::Write(packLogo.empty() ? "Station '%s': built-in logo missing" : "Station '%s': built-in logo", s.DisplayName().c_str());
			}
		}
		if (!image.empty()) Logger::Write("Station '%s': logo %s", s.DisplayName().c_str(), image.c_str());
		StationLogo::Prepare(s.key.Str(), image, s.DisplayName(), packLogo.empty() ? nullptr : &packLogo);
	}
}
