#include "StationCatalog.h"
#include "Logger.h"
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
	};

	std::vector<FolderEntry> g_folders;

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
	if (!folder.empty()) return folder;
	std::string k = key.Str();
	k.erase(std::find(k.begin(), k.end(), '\0'), k.end());
	return k;
}

int StationCatalog::Scan(const std::string& radioDir, bool createMissingIds)
{
	g_folders.clear();
	const std::string stationsDir = WithSlash(radioDir) + "Stations\\";

	std::vector<std::string> folders;
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((stationsDir + "*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) {
		Logger::Write("Stations folder not found: %s", stationsDir.c_str());
		return 0;
	}
	do {
		if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && std::strcmp(fd.cFileName, ".") && std::strcmp(fd.cFileName, "..")) {
			folders.push_back(fd.cFileName);
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);

	std::set<std::string> usedKeys;
	for (const std::string& folder : folders) {
		std::string id = FirstMatch(stationsDir + folder + "\\*.id");
		if (!id.empty()) {
			id = id.substr(0, id.size() - 3);
			usedKeys.insert(Lower(id.substr(0, 4)));
		}
		g_folders.push_back({ folder, id });
	}

	int created = 0;
	for (FolderEntry& e : g_folders) {
		if (!e.idName.empty()) continue;
		if (!createMissingIds || !DirExists(stationsDir + e.folder + "\\Music")) {
			Logger::Write("Folder '%s' has no .id file: ignored by the game", e.folder.c_str());
			continue;
		}
		std::string key = MakeUniqueKey(e.folder, usedKeys);
		std::string path = stationsDir + e.folder + "\\" + key + ".id";
		HANDLE f = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (f == INVALID_HANDLE_VALUE) {
			Logger::Write("Cannot create %s (error %lu)", path.c_str(), GetLastError());
			continue;
		}
		CloseHandle(f);
		usedKeys.insert(key);
		e.idName = key;
		++created;
		Logger::Write("Created %s for new station '%s'", path.c_str(), e.folder.c_str());
	}

	for (const FolderEntry& e : g_folders) {
		if (!e.idName.empty() && e.idName.size() < 4) {
			Logger::Write("Warning: '%s\\%s.id' is shorter than 4 characters; use a 4-character name", e.folder.c_str(), e.idName.c_str());
		}
	}
	return created;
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
		if (Lower(s.folder) == wanted) { out = s; return true; }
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
