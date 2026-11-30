#include "StationPack.h"
#include "Logger.h"
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>

namespace
{
	struct Pack
	{
		std::string path;      // full path
		std::string stationDir;
		uint64_t modified = 0;
		std::vector<StationPack::Song> songs;
		uint32_t logoOffset = 0, logoSize = 0;
		std::string stationName; // kTypeStationName, ANSI
	};

	// Filled at startup (PrepareStation), read-only afterwards: the game's
	// threads only read it.
	std::map<std::string, Pack> g_packs; // key: lower-case path

	constexpr uint32_t kTypeDirectory = 0xE86B1EEF; // DBPF list of compressed entries

	// The kinds of clips, their types and the subfolder the radio reads them from ("" = station folder, 0xACC1A0).
	struct KindInfo { StationPack::Kind kind; uint32_t type; const char* folder; const char* label; };
	constexpr KindInfo kKinds[] = {
		{ StationPack::Kind::Music, StationPack::kTypeSong, "", "songs" },
		{ StationPack::Kind::DJ, StationPack::kTypeDJ, "DJ\\", "DJ" },
		{ StationPack::Kind::Jingle, StationPack::kTypeJingle, "Jingle\\", "jingles" },
		{ StationPack::Kind::Commercial, StationPack::kTypeCommercial, "Commercials\\", "commercials" },
	};

	const KindInfo* KindOfType(uint32_t type)
	{
		for (const KindInfo& k : kKinds) if (k.type == type) return &k;
		return nullptr;
	}

	std::string Lower(std::string s)
	{
		std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return s;
	}

	std::string WithSlash(std::string dir)
	{
		if (!dir.empty() && dir.back() != '\\' && dir.back() != '/') dir += '\\';
		return dir;
	}

	std::string Utf8ToAnsi(const std::string& text)
	{
		if (text.empty()) return text;
		int n = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
		std::wstring w(n, L'\0');
		MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), &w[0], n);
		int m = WideCharToMultiByte(CP_ACP, 0, w.data(), n, nullptr, 0, nullptr, nullptr);
		std::string out(m, '\0');
		WideCharToMultiByte(CP_ACP, 0, w.data(), n, &out[0], m, nullptr, nullptr);
		return out;
	}

	// File names go into a path and a playlist line: no separators or control characters.
	std::string SafeName(std::string name)
	{
		for (char& c : name) {
			if (c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' ||
				static_cast<unsigned char>(c) < 32) c = '_';
		}
		while (!name.empty() && (name.back() == ' ' || name.back() == '.')) name.pop_back();
		if (name.empty()) name = "song";
		std::string lower = Lower(name);
		if (lower.size() < 4 || lower.compare(lower.size() - 4, 4, ".mp3") != 0) name += ".mp3";
		return name;
	}

	// A station name usable as a display name and in log lines: no path or
	// control characters, no trailing dots or spaces. (SafeName is for song file
	// names: it adds ".mp3".)
	std::string StationNameText(std::string name)
	{
		for (char& c : name) {
			if (c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' ||
				static_cast<unsigned char>(c) < 32) c = '_';
		}
		while (!name.empty() && (name.back() == ' ' || name.back() == '.')) name.pop_back();
		while (!name.empty() && name.front() == ' ') name.erase(0, 1);
		return name;
	}

	bool ReadAt(HANDLE file, uint32_t offset, void* out, uint32_t size)
	{
		LARGE_INTEGER pos;
		pos.QuadPart = offset;
		DWORD read = 0;
		return SetFilePointerEx(file, pos, nullptr, FILE_BEGIN) && ReadFile(file, out, size, &read, nullptr) && read == size;
	}

	uint32_t U32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24); }

	// Reads the index of a DBPF 1.x file (index 7.0 or 7.1).
	bool LoadPack(const std::string& path, Pack& pack)
	{
		HANDLE file = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file == INVALID_HANDLE_VALUE) {
			Logger::Write("Pack %s: cannot open (error %lu)", path.c_str(), GetLastError());
			return false;
		}
		bool ok = false;
		uint8_t header[0x60];
		LARGE_INTEGER fileSize{};
		GetFileSizeEx(file, &fileSize);
		FILETIME written{};
		GetFileTime(file, nullptr, nullptr, &written);
		pack.modified = (static_cast<uint64_t>(written.dwHighDateTime) << 32) | written.dwLowDateTime;

		do {
			if (!ReadAt(file, 0, header, sizeof(header)) || std::memcmp(header, "DBPF", 4) != 0) {
				Logger::Write("Pack %s: not a DBPF file", path.c_str());
				break;
			}
			if (U32(header + 4) != 1) {
				Logger::Write("Pack %s: DBPF version %u is not supported (use 1.0)", path.c_str(), U32(header + 4));
				break;
			}
			const uint32_t count = U32(header + 0x24);
			const uint32_t indexOffset = U32(header + 0x28);
			const uint32_t indexSize = U32(header + 0x2C);
			if (count == 0 || count > 100000 || indexSize % count != 0 ||
				static_cast<uint64_t>(indexOffset) + indexSize > static_cast<uint64_t>(fileSize.QuadPart)) {
				Logger::Write("Pack %s: invalid index", path.c_str());
				break;
			}
			const uint32_t entrySize = indexSize / count;
			if (entrySize != 20 && entrySize != 24) {
				Logger::Write("Pack %s: index entries of %u bytes are not supported", path.c_str(), entrySize);
				break;
			}
			std::vector<uint8_t> index(indexSize);
			if (!ReadAt(file, indexOffset, index.data(), indexSize)) break;

			struct Entry { uint32_t type, group, instance, offset, size; };
			std::vector<Entry> entries;
			for (uint32_t i = 0; i < count; ++i) {
				const uint8_t* e = index.data() + i * entrySize;
				const uint8_t* loc = e + (entrySize == 24 ? 16 : 12);
				Entry entry{ U32(e), U32(e + 4), U32(e + 8), U32(loc), U32(loc + 4) };
				if (static_cast<uint64_t>(entry.offset) + entry.size > static_cast<uint64_t>(fileSize.QuadPart)) continue;
				entries.push_back(entry);
			}

			// Compressed entries are listed in the DIR record: songs must be stored as they are.
			std::vector<uint32_t> compressed;
			for (const Entry& e : entries) {
				if (e.type != kTypeDirectory) continue;
				std::vector<uint8_t> dir(e.size);
				if (!ReadAt(file, e.offset, dir.data(), e.size)) continue;
				const size_t step = entrySize == 24 ? 20 : 16;
				for (size_t p = 0; p + step <= dir.size(); p += step) {
					if (KindOfType(U32(&dir[p]))) compressed.push_back(U32(&dir[p + 8])); // type, group, instance, ...
				}
			}

			std::map<uint32_t, std::string> names;
			for (const Entry& e : entries) {
				if (e.type == StationPack::kTypeSongList && e.group == StationPack::kGroup && e.size < 4 * 1024 * 1024) {
					std::string text(e.size, '\0');
					if (!ReadAt(file, e.offset, &text[0], e.size)) continue;
					if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF) text.erase(0, 3); // BOM
					size_t start = 0;
					while (start < text.size()) {
						size_t end = text.find('\n', start);
						if (end == std::string::npos) end = text.size();
						std::string line = text.substr(start, end - start);
						if (!line.empty() && line.back() == '\r') line.pop_back();
						const size_t tab = line.find('\t');
						if (tab != std::string::npos) {
							names[static_cast<uint32_t>(std::strtoul(line.substr(0, tab).c_str(), nullptr, 16))] = line.substr(tab + 1);
						}
						start = end + 1;
					}
				}
				else if (e.type == StationPack::kTypeStationName && e.group == StationPack::kGroup && e.size > 0 && e.size < 1024) {
					std::string text(e.size, '\0');
					if (!ReadAt(file, e.offset, &text[0], e.size)) continue;
					if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF) text.erase(0, 3); // BOM
					while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ' || text.back() == '\0')) text.pop_back();
					pack.stationName = StationNameText(Utf8ToAnsi(text));
				}
				else if (e.type == StationPack::kTypeLogo && e.group == StationPack::kGroup && e.size > 0 && pack.logoSize == 0) {
					pack.logoOffset = e.offset;
					pack.logoSize = e.size;
				}
			}

			for (const Entry& e : entries) {
				const KindInfo* kind = KindOfType(e.type);
				if (!kind || e.group != StationPack::kGroup || e.size == 0) continue;
				if (std::find(compressed.begin(), compressed.end(), e.instance) != compressed.end()) {
					Logger::Write("Pack %s: song %08X is compressed: ignored (store songs uncompressed)", path.c_str(), e.instance);
					continue;
				}
				std::string name;
				auto it = names.find(e.instance);
				if (it != names.end()) name = Utf8ToAnsi(it->second);
				else {
					char buf[32];
					std::snprintf(buf, sizeof(buf), "Song %u", e.instance);
					name = buf;
				}
				pack.songs.push_back({ kind->kind, e.instance, SafeName(name), e.offset, e.size });
			}
			std::sort(pack.songs.begin(), pack.songs.end(), [](const StationPack::Song& a, const StationPack::Song& b) { return a.instance < b.instance; });
			ok = true;
		} while (false);

		CloseHandle(file);
		pack.path = path;
		return ok;
	}

	std::vector<std::string> FindFiles(const std::string& pattern)
	{
		std::vector<std::string> out;
		WIN32_FIND_DATAA fd;
		HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
		if (h == INVALID_HANDLE_VALUE) return out;
		do {
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) out.push_back(fd.cFileName);
		} while (FindNextFileA(h, &fd));
		FindClose(h);
		std::sort(out.begin(), out.end());
		return out;
	}

	std::string VirtualPath(const Pack& pack, const StationPack::Song& song)
	{
		char hex[16];
		std::snprintf(hex, sizeof(hex), "%08X", song.instance);
		return pack.path + "\\" + hex + "\\" + song.name;
	}

	std::string ReadWholeFile(const std::string& path)
	{
		std::string out;
		HANDLE f = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (f == INVALID_HANDLE_VALUE) return out;
		LARGE_INTEGER size{};
		if (GetFileSizeEx(f, &size) && size.QuadPart < 16 * 1024 * 1024) {
			out.resize(static_cast<size_t>(size.QuadPart));
			DWORD read = 0;
			if (!out.empty() && (!ReadFile(f, &out[0], static_cast<DWORD>(out.size()), &read, nullptr) || read != out.size())) out.clear();
		}
		CloseHandle(f);
		return out;
	}

	// Writes the hidden playlist only when its content changes.
	bool WritePlaylist(const std::string& path, const std::string& content)
	{
		if (ReadWholeFile(path) == content) return true;
		SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_NORMAL);
		HANDLE f = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN, nullptr);
		if (f == INVALID_HANDLE_VALUE) return false;
		DWORD written = 0;
		const bool ok = WriteFile(f, content.data(), static_cast<DWORD>(content.size()), &written, nullptr) && written == content.size();
		CloseHandle(f);
		SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_HIDDEN);
		return ok;
	}

	// Deletes a hidden playlist and, if given, its folder when the plugin
	// created it (hidden) and it is now empty (RemoveDirectory fails otherwise).
	void RemovePlaylist(const std::string& playlist, const std::string& folder)
	{
		if (GetFileAttributesA(playlist.c_str()) != INVALID_FILE_ATTRIBUTES) {
			SetFileAttributesA(playlist.c_str(), FILE_ATTRIBUTE_NORMAL);
			DeleteFileA(playlist.c_str());
		}
		std::string f = folder;
		while (!f.empty()) {
			const DWORD a = GetFileAttributesA(f.c_str());
			if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY) || !(a & FILE_ATTRIBUTE_HIDDEN)) break;
			if (!RemoveDirectoryA(f.c_str())) break;
			// then its parent, if the plugin created it too (DJ\ of DJ\<language>\)
			if (f.back() == '\\') f.pop_back();
			const size_t slash = f.find_last_of('\\');
			if (slash == std::string::npos) break;
			f.resize(slash + 1);
		}
	}

	// Creates a folder and its missing parents, hidden.
	bool CreateHiddenFolder(const std::string& folder)
	{
		std::string path;
		for (size_t i = 0; i < folder.size(); ++i) {
			path += folder[i];
			if ((folder[i] == '\\' || folder[i] == '/' || i + 1 == folder.size()) && path.size() > 3 && GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
				if (!CreateDirectoryA(path.c_str(), nullptr)) return false;
				SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_HIDDEN);
			}
		}
		return GetFileAttributesA(folder.c_str()) != INVALID_FILE_ATTRIBUTES;
	}

	const Pack* FindPack(const char* path, const char** rest)
	{
		if (!path || g_packs.empty()) return nullptr;
		const std::string lower = Lower(path);
		for (const auto& kv : g_packs) {
			const std::string& key = kv.first;
			// The pack path is normally at the start. For DJ clips, jingles and
			// commercials the station's PlayNext (0x8D4127) always puts the clip
			// folder in front of the playlist entry ("...\DJ\English\C:\...\x.sc4radio\..."),
			// so the pack path can also follow a folder.
			for (size_t at = lower.find(key); at != std::string::npos; at = lower.find(key, at + 1)) {
				const size_t end = at + key.size();
				if (at > 0 && lower[at - 1] != '\\' && lower[at - 1] != '/') continue;
				if (lower.size() > end + 1 && (lower[end] == '\\' || lower[end] == '/')) {
					*rest = path + end + 1;
					return &kv.second;
				}
			}
		}
		return nullptr;
	}
}

int StationPack::PrepareStation(const std::string& rawDir, const std::string& stationName)
{
	const std::string dir = WithSlash(rawDir);
	std::vector<std::string> files = FindFiles(dir + "*.sc4radio");
	for (const std::string& f : FindFiles(dir + "*.dat")) files.push_back(f);

	std::string playlists[4];
	int counts[4] = {};
	for (const std::string& name : files) {
		Pack pack;
		pack.stationDir = Lower(dir);
		if (!LoadPack(dir + name, pack)) continue;
		const bool isSc4Radio = Lower(name).size() > 9 && Lower(name).compare(Lower(name).size() - 9, 9, ".sc4radio") == 0;
		if (pack.songs.empty()) {
			if (isSc4Radio) Logger::Write("Station '%s': %s has no songs", stationName.c_str(), name.c_str());
			continue;
		}
		int here[4] = {};
		for (const Song& s : pack.songs) {
			const int k = static_cast<int>(s.kind);
			playlists[k] += VirtualPath(pack, s) + "\r\n";
			++here[k];
			++counts[k];
		}
		Logger::Write("Station '%s': %s, %d songs, %d DJ, %d jingles, %d commercials%s", stationName.c_str(), name.c_str(),
			here[0], here[1], here[2], here[3], pack.logoSize ? ", logo" : "");
		g_packs[Lower(pack.path)] = std::move(pack);
	}

	// The music playlist goes in the station folder. DJ, jingles and commercials
	// are written by PrepareClips once the game has built their folders; here
	// only the playlists of the plain DJ\, Jingle\, Commercials\ subfolders
	// (written by earlier versions) are removed.
	const std::string musicPlaylist = dir + kPlaylistName;
	if (counts[0] == 0) RemovePlaylist(musicPlaylist, std::string());
	else if (!WritePlaylist(musicPlaylist, playlists[0])) {
		Logger::Write("Station '%s': cannot write %s (error %lu)", stationName.c_str(), musicPlaylist.c_str(), GetLastError());
	}
	for (const KindInfo& kind : kKinds) {
		if (*kind.folder) RemovePlaylist(dir + kind.folder + kPlaylistName, dir + kind.folder);
	}
	return counts[0];
}

bool StationPack::HasPack(const std::string& stationDir)
{
	const std::string dir = Lower(WithSlash(stationDir));
	for (const auto& kv : g_packs) {
		if (kv.second.stationDir == dir) return true;
	}
	return false;
}

std::string StationPack::StationName(const std::string& stationDir)
{
	const std::string dir = Lower(WithSlash(stationDir));
	for (const auto& kv : g_packs) {
		if (kv.second.stationDir == dir && !kv.second.stationName.empty()) return kv.second.stationName;
	}
	return std::string();
}

void StationPack::RemoveSharedCommercials(const std::string& customDir)
{
	const std::string shared = WithSlash(customDir) + "Commercials\\";
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((shared + "*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	std::vector<std::string> folders;
	do {
		if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && std::strcmp(fd.cFileName, ".") && std::strcmp(fd.cFileName, "..")) {
			folders.push_back(shared + fd.cFileName + "\\");
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);
	for (const std::string& f : folders) RemovePlaylist(f + kPlaylistName, f);
	RemovePlaylist(shared + kPlaylistName, shared);
}

std::vector<uint8_t> StationPack::LogoBytes(const std::string& stationDir)
{
	std::vector<uint8_t> out;
	const std::string dir = Lower(WithSlash(stationDir));
	for (const auto& kv : g_packs) {
		const Pack& p = kv.second;
		if (p.stationDir != dir || p.logoSize == 0 || p.logoSize > 16 * 1024 * 1024) continue;
		HANDLE f = CreateFileA(p.path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (f == INVALID_HANDLE_VALUE) continue;
		out.resize(p.logoSize);
		if (!ReadAt(f, p.logoOffset, out.data(), p.logoSize)) out.clear();
		CloseHandle(f);
		if (!out.empty()) break;
	}
	return out;
}

bool StationPack::Resolve(const char* path, std::string* packPath, Song* song)
{
	const char* rest = nullptr;
	const Pack* pack = FindPack(path, &rest);
	if (!pack) return false;
	// <8 hex digits>\<name>
	char* end = nullptr;
	const unsigned long instance = std::strtoul(rest, &end, 16);
	if (end != rest + 8 || (*end != '\\' && *end != '/')) return false;
	for (const Song& s : pack->songs) {
		if (s.instance == instance) {
			if (packPath) *packPath = pack->path;
			if (song) *song = s;
			return true;
		}
	}
	return false;
}

std::vector<uint8_t> StationPack::ReadSong(const char* virtualPath)
{
	std::vector<uint8_t> out;
	std::string packPath;
	Song song{};
	if (!Resolve(virtualPath, &packPath, &song)) return out;
	HANDLE f = CreateFileA(packPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (f == INVALID_HANDLE_VALUE) return out;
	out.resize(song.size);
	if (!ReadAt(f, song.offset, out.data(), song.size)) out.clear();
	CloseHandle(f);
	return out;
}

void* StationPack::OpenSong(const char* virtualPath, uint32_t& offset, uint32_t& size)
{
	std::string packPath;
	Song song{};
	if (!Resolve(virtualPath, &packPath, &song)) return INVALID_HANDLE_VALUE;
	HANDLE f = CreateFileA(packPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (f != INVALID_HANDLE_VALUE) {
		offset = song.offset;
		size = song.size;
	}
	return f;
}

uint64_t StationPack::ModifiedTime(const char* virtualPath)
{
	const char* rest = nullptr;
	const Pack* pack = FindPack(virtualPath, &rest);
	return pack ? pack->modified : 0;
}

void StationPack::PrepareClips(const std::vector<ClipFolders>& stations)
{
	// The game reads DJ and jingles from each station's folder, but
	// commercials from one folder for all the stations it loaded together
	// (<radio dir>\Commercials\<language>\), so the playlists of the same
	// folder are merged.
	struct Target { std::string folder; std::string playlist; int count = 0; int kind = 0; std::vector<std::string> names; };
	std::map<std::string, Target> targets; // key: lower-case folder
	for (const ClipFolders& st : stations) {
		const std::string dir = Lower(WithSlash(st.stationDir));
		for (int k = 0; k < 3; ++k) {
			if (st.folders[k].empty()) continue;
			Target& t = targets[Lower(WithSlash(st.folders[k]))];
			t.folder = WithSlash(st.folders[k]);
			t.kind = k;
			for (const auto& kv : g_packs) {
				if (kv.second.stationDir != dir) continue;
				for (const Song& s : kv.second.songs) {
					if (static_cast<int>(s.kind) - 1 != k) continue;
					t.playlist += VirtualPath(kv.second, s) + "\r\n";
					++t.count;
				}
			}
			if (std::find(t.names.begin(), t.names.end(), st.stationName) == t.names.end()) t.names.push_back(st.stationName);
		}
	}
	const char* labels[3] = { "DJ", "jingles", "commercials" };
	for (auto& kv : targets) {
		Target& t = kv.second;
		const std::string playlist = t.folder + kPlaylistName;
		std::string who;
		for (const std::string& n : t.names) who += (who.empty() ? "" : ", ") + n;
		if (t.count == 0) {
			RemovePlaylist(playlist, t.folder);
			continue;
		}
		if (!CreateHiddenFolder(t.folder)) {
			Logger::Write("Station packs: cannot create %s (error %lu)", t.folder.c_str(), GetLastError());
			continue;
		}
		if (WritePlaylist(playlist, t.playlist)) Logger::Write("Station packs: %d %s in %s (%s)", t.count, labels[t.kind], t.folder.c_str(), who.c_str());
		else Logger::Write("Station packs: cannot write %s (error %lu)", playlist.c_str(), GetLastError());
	}
}
