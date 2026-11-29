// SC4Radio-Station - low level access to the game's radio (cRZRadio).
// Addresses: SimCity 4.exe 1.1.641, image base 0x400000. See docs/exe-analysis.md.
#include "RadioHook.h"
#include "Logger.h"
#include "SongInfo.h"
#include "StationPack.h"
#include <set>
#include "cIGZFrameWork.h"
#include "cRZBaseString.h"
#include <windows.h>
#include <cstring>
#include <vector>
#include <algorithm>
#include <cctype>
#include <map>

namespace
{
	// cRZRadio system service
	constexpr uint32_t kRadioServiceID = 0x1D07B39F; // kRZRadioDefaultServiceId
	constexpr uint32_t kGZIID_cIGZRadio = 0xE0510260;

	// cRZRadio object layout: +0x00 cIGZSystemService vtable, +0x1C cIGZRadio vtable
	constexpr uintptr_t kRadioServiceVTable = 0x00ACC3C0;
	constexpr uintptr_t kRadioIfaceVTable = 0x00ACC310;
	constexpr uintptr_t kStationVTable = 0x00ACC290;
	constexpr uint32_t kRadioIfaceOffset = 0x1C;

	// Verified cIGZRadio slots (index into kRadioIfaceVTable)
	enum RadioSlot : uint32_t
	{
		kSlotPlayNextSong = 8,          // bool (bool)
		kSlotGetCurrentStationIdx = 10, // bool (uint32_t&) - slot 9 is the char* overload (0x8D3025)
		kSlotGetStationByIndex = 12,    // cIGZRadioStation* (uint32_t)
		kSlotSetStationByName = 13,     // bool (const char* name4, intptr_t* fade) -> calls slot 14
		kSlotSetStationByIndex = 14,    // bool (uint32_t index)
		kSlotGetStationCount = 17,      // int32_t ()
		kSlotAddStation = 19,           // bool (cIGZRadioStation*) - takes over the caller's reference
		kSlotRemoveAllStations = 22,    // bool (bool release)
		kSlotSetRadioDirectory = 29,    // bool (cIGZString const&)
	};

	// Original function addresses expected in those slots (build check).
	struct ExpectedSlot { uint32_t slot; uintptr_t addr; };
	constexpr ExpectedSlot kExpected[] = {
		{ kSlotPlayNextSong,         0x008D312A },
		{ kSlotGetCurrentStationIdx, 0x008D300B },
		{ kSlotGetStationByIndex,    0x008D3048 },
		{ kSlotSetStationByName,     0x008D490B },
		{ kSlotSetStationByIndex,    0x008D3066 },
		{ kSlotGetStationCount,      0x008D30C7 },
		{ kSlotAddStation,           0x008D38E5 },
		{ kSlotRemoveAllStations,    0x008D3733 },
		{ kSlotSetRadioDirectory,    0x008D3673 },
		{ 32,                        0x008D5092 }, // GetCurrentSong: layout below
	};

	// Path parts used only by the station loader (0x8D49F8): it scans
	// <radio dir> + "Stations\" and reads each station's music from
	// <station dir> + "Music\". Pointing them at "" makes it scan <radio dir>
	// itself and read the music from the station folder.
	constexpr uintptr_t kStationsSubdirPtr = 0x00B16048;
	constexpr uintptr_t kStationsSubdirStr = 0x00ACC1C8; // "Stations\"
	constexpr uintptr_t kMusicSubdirPtr = 0x00B1604C;
	constexpr uintptr_t kMusicSubdirStr = 0x00ACC1C0;    // "Music\"

	constexpr uint32_t kServiceSlotLoadStations = 16; // 0x8D49F8, bool ()
	constexpr uintptr_t kLoadStationsAddr = 0x008D49F8;
	constexpr uint32_t kStationSlotGetName4 = 9;      // 0x8D2E5F, void (char* out4)

	// Song order (station vtable 0xACC290). Each list of songs (music +0x98,
	// DJ +0xB4, jingles +0xD0, commercials +0xEC) is an STLport std::list of
	// cRZString: node +0 next, +4 prev, +8 the string (char range at +0x0C/+0x10).
	// Reorder (slot 17) calls SortList (slot 18) on each list with the mode in
	// station+0xFC, set by SetOrderMode (slot 13): 0 = random_shuffle (the game
	// default: the loader takes it from bit 0 of the radio options), 1 = by file
	// modification time. Reorder runs when a station is activated (slot 7) and
	// then sets the cursor to the first node; PlayNext (slot 23) moves the cursor
	// before playing, so the second node is the first song played.
	constexpr uint32_t kStationSlotSetOrderMode = 13;  // void (int mode)
	constexpr uintptr_t kStationSetOrderModeAddr = 0x008D29FC;
	constexpr uint32_t kStationSlotReorder = 17;       // bool (int mode)
	constexpr uintptr_t kStationReorderAddr = 0x008D4317;
	constexpr uint32_t kStationSlotSortList = 18;      // void (cRZString const* dir, list* songs, int mode)
	constexpr uintptr_t kStationSortListAddr = 0x008D5EC3;
	constexpr int kOrderModeSorted = 1;
	constexpr uintptr_t kStationGetName4Addr = 0x008D2E5F;

	// The radio stores its directory as a [begin, end) char range at +0x38/+0x3C
	// of the cIGZRadio sub-object (see GetRadioDirectory, 0x8D36D3).
	constexpr uint32_t kRadioDirBegin = 0x38;
	constexpr uint32_t kRadioDirEnd = 0x3C;

	// The current song (set by SetCurrentSong, slot 33, from 0x8D3132 when a
	// file starts) is a cRZString at +0x58: char range [begin, end) at
	// +0x5C/+0x60; GetCurrentSong (slot 32, 0x8D5092) returns it only while the
	// byte at +0x6C is set. Slot 32 copies with a non-virtual cRZString
	// assignment (0x424380), so it must not get one of our strings: read it here.
	constexpr uint32_t kSongBegin = 0x5C;
	constexpr uint32_t kSongEnd = 0x60;
	constexpr uint32_t kSongPlaying = 0x6C;

	// __thiscall emulated with __fastcall + dummy EDX: identical on MSVC and GCC.
	typedef bool(__fastcall* SetStationByIndexFn)(void* self, void* edx, uint32_t index);
	typedef bool(__fastcall* GetCurrentStationIdxFn)(void* self, void* edx, uint32_t& index);
	typedef void*(__fastcall* GetStationByIndexFn)(void* self, void* edx, uint32_t index);
	typedef int32_t(__fastcall* GetStationCountFn)(void* self, void* edx);
	typedef bool(__fastcall* PlayNextSongFn)(void* self, void* edx, bool b);
	typedef bool(__fastcall* LoadStationsFn)(void* self, void* edx);
	typedef void(__fastcall* GetName4Fn)(void* self, void* edx, char* out4);
	typedef bool(__fastcall* AddStationFn)(void* self, void* edx, void* station);
	typedef bool(__fastcall* RemoveAllStationsFn)(void* self, void* edx, bool release);
	typedef bool(__fastcall* SetRadioDirectoryFn)(void* self, void* edx, const cIGZString& dir);
	typedef uint32_t(__fastcall* RefCountFn)(void* self, void* edx);

	// cIGZUnknown::AddRef / Release of a station (vtable slots 1 and 2).
	void StationAddRef(void* station) { reinterpret_cast<RefCountFn>((*reinterpret_cast<uintptr_t**>(station))[1])(station, nullptr); }

	typedef bool(__fastcall* SortListFn)(void* self, void* edx, void* dir, void* list, int mode);
	typedef void(__fastcall* SetOrderModeFn)(void* self, void* edx, int mode);
	typedef bool(__fastcall* ReorderFn)(void* self, void* edx, int mode);

	void* g_radio = nullptr; // cIGZRadio sub-object
	SortListFn g_origSortList = nullptr;
	SongOrder g_songOrder = SongOrder::Shuffle;
	bool g_ready = false;
	bool g_hooked = false;
	bool g_bypass = false;
	bool g_hasLock = false;
	bool g_hasGameRequest = false;
	uint32_t g_lastGameRequest = 0; // station the game itself asked for
	RadioHook::StationKey g_lock{};
	SetStationByIndexFn g_origSetStationByIndex = nullptr;

	uintptr_t* RadioVTable() { return *reinterpret_cast<uintptr_t**>(g_radio); }

	template <typename T>
	T Slot(uint32_t slot) { return reinterpret_cast<T>(RadioVTable()[slot]); }

	bool StationName4(void* station, RadioHook::StationKey& out)
	{
		if (!station) return false;
		uintptr_t vt = *reinterpret_cast<uintptr_t*>(station);
		if (vt != kStationVTable || reinterpret_cast<uintptr_t*>(vt)[kStationSlotGetName4] != kStationGetName4Addr) {
			return false;
		}
		reinterpret_cast<GetName4Fn>(kStationGetName4Addr)(station, nullptr, out.c);
		return true;
	}

	struct ListNode
	{
		ListNode* next;
		ListNode* prev;
		void* stringVTable;
		const char* begin;
		const char* end;
	};

	// Case-insensitive comparison; runs of digits compare by value ("2" < "10").
	// File name part of an entry (playlist entries can be full paths).
	const char* NameStart(const ListNode* n)
	{
		const char* name = n->begin;
		for (const char* c = n->begin; c < n->end; ++c) if (*c == '\\' || *c == '/') name = c + 1;
		return name;
	}

	bool NaturalLess(const ListNode* a, const ListNode* b)
	{
		const char* p = NameStart(a); const char* pe = a->end;
		const char* q = NameStart(b); const char* qe = b->end;
		while (p < pe && q < qe) {
			const unsigned char c = static_cast<unsigned char>(*p), d = static_cast<unsigned char>(*q);
			if (c >= '0' && c <= '9' && d >= '0' && d <= '9') {
				const char* ps = p; while (ps < pe && *ps == '0') ++ps;
				const char* qs = q; while (qs < qe && *qs == '0') ++qs;
				const char* pn = ps; while (pn < pe && *pn >= '0' && *pn <= '9') ++pn;
				const char* qn = qs; while (qn < qe && *qn >= '0' && *qn <= '9') ++qn;
				if (pn - ps != qn - qs) return (pn - ps) < (qn - qs);
				for (; ps < pn; ++ps, ++qs) if (*ps != *qs) return *ps < *qs;
				p = pn; q = qn;
				continue;
			}
			const int lc = std::tolower(c), ld = std::tolower(d);
			if (lc != ld) return lc < ld;
			++p; ++q;
		}
		return (pe - p) < (qe - q);
	}

	// Number at the start of a file name ("01 - Intro.mp3" -> 1), 0 if none.
	int FileNameNumber(const ListNode* n)
	{
		const char* p = n->begin;
		const char* name = p;
		for (const char* c = p; c < n->end; ++c) if (*c == '\\' || *c == '/') name = c + 1;
		while (name < n->end && *name == ' ') ++name;
		int v = 0;
		bool any = false;
		for (; name < n->end && *name >= '0' && *name <= '9' && v < 100000; ++name) { v = v * 10 + (*name - '0'); any = true; }
		return any ? v : 0;
	}

	// ID3 track numbers, cached by path and modification time (the game
	// reorders a station every time it is activated).
	struct TrackCacheEntry { ULONGLONG modified; int track; };
	std::map<std::string, TrackCacheEntry> g_trackCache;

	int CachedTrackNumber(const std::string& path)
	{
		ULONGLONG modified = StationPack::ModifiedTime(path.c_str()); // songs inside a station pack
		if (modified == 0) {
			WIN32_FILE_ATTRIBUTE_DATA data;
			if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &data)) return 0;
			modified = (static_cast<ULONGLONG>(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
		}
		auto it = g_trackCache.find(path);
		if (it != g_trackCache.end() && it->second.modified == modified) return it->second.track;
		const int track = SongInfo::TrackNumber(path);
		g_trackCache[path] = TrackCacheEntry{ modified, track };
		return track;
	}

	// Folder of the list, the cRZString passed to SortList (+4 begin, +8 end).
	std::string ListDirectory(const void* dir)
	{
		if (!dir) return std::string();
		const char* begin = *reinterpret_cast<const char* const*>(static_cast<const char*>(dir) + 4);
		const char* end = *reinterpret_cast<const char* const*>(static_cast<const char*>(dir) + 8);
		if (!begin || end < begin || end - begin > 4096) return std::string();
		std::string s(begin, end);
		if (!s.empty() && s.back() != '\\' && s.back() != '/') s += '\\';
		return s;
	}

	struct SortEntry { ListNode* node; int key; };

	// Sorts a station's song list by relinking its nodes (no allocation in the
	// game's heap). The last song goes first, so that after Reorder puts the
	// cursor on the first node, playback starts with the first song.
	void SortSongs(const void* dir, void* list)
	{
		ListNode* head = *static_cast<ListNode**>(list);
		if (!head || head->next == head) return;
		std::vector<SortEntry> entries;
		for (ListNode* n = head->next; n != head && entries.size() < 100000; n = n->next) entries.push_back(SortEntry{ n, 0 });

		// Diagnostics for station packs: the entries the game read from the hidden playlist.
		{
			static std::set<std::string> logged;
			const std::string first(entries.front().node->begin, entries.front().node->end);
			std::string lower = first;
			std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			const bool virt = StationPack::IsVirtual(first.c_str());
			if ((virt || lower.find(".sc4radio") != std::string::npos || lower.find(".dat\\") != std::string::npos) && logged.insert(first).second) {
				Logger::Write("Pack playlist read by the game: %u entries, first '%s'%s", static_cast<unsigned>(entries.size()), first.c_str(),
					virt ? "" : " (NOT a known pack path)");
			}
		}
		if (g_songOrder == SongOrder::Track) {
			const std::string folder = ListDirectory(dir);
			for (SortEntry& e : entries) {
				const std::string file(e.node->begin, e.node->end);
				const bool absolute = file.size() > 1 && (file[1] == ':' || (file[0] == '\\' && file[1] == '\\'));
				e.key = CachedTrackNumber(absolute ? file : folder + file);
				if (e.key == 0) e.key = FileNameNumber(e.node);
			}
		}
		// Numbered songs first, by number; then the others; ties by file name.
		std::stable_sort(entries.begin(), entries.end(), [](const SortEntry& a, const SortEntry& b) {
			if ((a.key > 0) != (b.key > 0)) return a.key > 0;
			if (a.key != b.key) return a.key < b.key;
			return NaturalLess(a.node, b.node);
		});
		std::vector<ListNode*> nodes;
		nodes.reserve(entries.size());
		for (const SortEntry& e : entries) nodes.push_back(e.node);
		std::rotate(nodes.begin(), nodes.end() - 1, nodes.end());
		ListNode* prev = head;
		for (ListNode* n : nodes) { prev->next = n; n->prev = prev; prev = n; }
		prev->next = head;
		head->prev = prev;
	}

	// Replacement for the station's SortList (slot 18).
	// cIGZRadio slot 26, GetOption(index) (0x8D2BA3): 0 = DJ (+0x30), 1 =
	// commercials (+0x31), 3 = language fallback (+0x32); any other index is
	// false. A station plays a kind of clip only if this is true (slot 20,
	// 0x8D2EB0, asks 0 for DJ, 1 for commercials and 2 for jingles, so the game
	// never plays jingles). The values come from the game's settings and are
	// normally off.
	typedef bool(__fastcall* GetOptionFn)(void* self, void* edx, int index);
	constexpr uint32_t kSlotGetOption = 26;
	constexpr uintptr_t kGetOptionAddr = 0x008D2BA3;
	GetOptionFn g_origGetOption = nullptr;
	bool g_clipEnabled[3] = { true, true, true }; // DJ, commercials, jingles (indexes 0, 1, 2)

	bool __fastcall Hook_GetOption(void* self, void* edx, int index)
	{
		if (index >= 0 && index <= 2) return g_clipEnabled[index];
		return g_origGetOption(self, edx, index);
	}

	size_t CountList(const void* list)
	{
		const ListNode* head = *static_cast<ListNode* const*>(list);
		size_t n = 0;
		if (head) for (const ListNode* p = head->next; p && p != head && n < 100000; p = p->next) ++n;
		return n;
	}

	// Diagnostics: the size of the four lists of a station, once per station
	// and whenever they change (station +0x98 music, +0xB4 DJ, +0xD0 commercials, +0xEC jingles).
	void LogStationLists(void* station, const void* list)
	{
		const char* base = static_cast<const char*>(station);
		if (list != base + 0x98) return; // Reorder sorts the music list once per activation
		const size_t counts[4] = { CountList(base + 0x98), CountList(base + 0xB4), CountList(base + 0xEC), CountList(base + 0xD0) };
		static std::map<void*, std::vector<size_t>> logged;
		std::vector<size_t> now(counts, counts + 4);
		if (logged[station] == now) return;
		logged[station] = now;
		char name[5] = {};
		reinterpret_cast<GetName4Fn>(kStationGetName4Addr)(station, nullptr, name);
		Logger::Write("Station '%.4s' lists: %u songs, %u DJ, %u jingles, %u commercials", name,
			static_cast<unsigned>(counts[0]), static_cast<unsigned>(counts[1]), static_cast<unsigned>(counts[2]), static_cast<unsigned>(counts[3]));
	}

	bool __fastcall Hook_SortList(void* self, void* edx, void* dir, void* list, int mode)
	{
		LogStationLists(self, list);
		if (g_songOrder != SongOrder::Shuffle && mode == kOrderModeSorted) {
			SortSongs(dir, list);
			return true;
		}
		return g_origSortList(self, edx, dir, list, mode);
	}

	// Replacement for cIGZRadio::SetStation(uint32_t index) (slot 14).
	// SetStation(name, fade) (slot 13) resolves the name and calls this slot,
	// so every station change made by the game passes through here.
	bool __fastcall Hook_SetStationByIndex(void* self, void* edx, uint32_t index)
	{
		if (!g_bypass) {
			g_lastGameRequest = index;
			g_hasGameRequest = true;
		}
		if (!g_bypass && g_hasLock) {
			uint32_t locked;
			if (RadioHook::FindStation(g_lock, locked)) {
				if (locked != index) {
					RadioHook::StationKey requested{};
					RadioHook::GetStationKey(index, requested);
					Logger::Write("Game requested station '%s' -> keeping '%s'", requested.Str().c_str(), g_lock.Str().c_str());
				}
				index = locked;
			}
		}
		return g_origSetStationByIndex(self, edx, index);
	}
}

bool RadioHook::StationKey::operator==(const StationKey& o) const
{
	return std::memcmp(c, o.c, 4) == 0;
}

bool RadioHook::Init(cIGZFrameWork* pFramework)
{
	if (g_ready) return true;
	if (!pFramework) return false;

	void* radio = nullptr;
	if (!pFramework->GetSystemService(kRadioServiceID, kGZIID_cIGZRadio, &radio) || !radio) {
		Logger::Write("Radio service 0x%08X not found", kRadioServiceID);
		return false;
	}
	// GetSystemService AddRef'd it; the service lives as long as the game, keep the pointer.
	g_radio = radio;

	uintptr_t* vt = RadioVTable();
	uintptr_t* serviceVt = *reinterpret_cast<uintptr_t**>(static_cast<char*>(g_radio) - kRadioIfaceOffset);
	if (reinterpret_cast<uintptr_t>(vt) != kRadioIfaceVTable || reinterpret_cast<uintptr_t>(serviceVt) != kRadioServiceVTable) {
		Logger::Write("Unsupported game build: radio vtable %p (expected %08X). Only SimCity 4 1.1.641 is supported.", vt, (unsigned)kRadioIfaceVTable);
		return false;
	}
	for (const ExpectedSlot& e : kExpected) {
		if (vt[e.slot] != e.addr) {
			Logger::Write("Unsupported game build: radio slot %u = %08X (expected %08X)", e.slot, (unsigned)vt[e.slot], (unsigned)e.addr);
			return false;
		}
	}
	g_origSetStationByIndex = reinterpret_cast<SetStationByIndexFn>(vt[kSlotSetStationByIndex]);
	g_ready = true;
	return true;
}

bool RadioHook::IsReady() { return g_ready; }

bool RadioHook::InstallHook()
{
	if (!g_ready) return false;
	if (g_hooked) return true;

	uintptr_t* slot = &RadioVTable()[kSlotSetStationByIndex];
	DWORD oldProtect;
	if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &oldProtect)) {
		Logger::Write("VirtualProtect failed (%lu)", GetLastError());
		return false;
	}
	*slot = reinterpret_cast<uintptr_t>(&Hook_SetStationByIndex);
	VirtualProtect(slot, sizeof(*slot), oldProtect, &oldProtect);
	FlushInstructionCache(GetCurrentProcess(), slot, sizeof(*slot));
	g_hooked = true;
	return true;
}

void RadioHook::SetLockedStation(const StationKey* key)
{
	g_hasLock = key != nullptr;
	if (key) g_lock = *key;
}

bool RadioHook::GetLockedStation(StationKey& out)
{
	if (g_hasLock) out = g_lock;
	return g_hasLock;
}

uint32_t RadioHook::GetStationCount()
{
	if (!g_ready) return 0;
	int32_t n = Slot<GetStationCountFn>(kSlotGetStationCount)(g_radio, nullptr);
	return n > 0 ? static_cast<uint32_t>(n) : 0;
}

bool RadioHook::GetStationKey(uint32_t index, StationKey& out)
{
	if (!g_ready) return false;
	void* station = Slot<GetStationByIndexFn>(kSlotGetStationByIndex)(g_radio, nullptr, index);
	return StationName4(station, out);
}

bool RadioHook::FindStation(const StationKey& key, uint32_t& index)
{
	const uint32_t count = GetStationCount();
	for (uint32_t i = 0; i < count; ++i) {
		StationKey k;
		if (GetStationKey(i, k) && k == key) {
			index = i;
			return true;
		}
	}
	return false;
}

bool RadioHook::GetLastGameRequest(uint32_t& index)
{
	if (g_hasGameRequest) index = g_lastGameRequest;
	return g_hasGameRequest;
}

bool RadioHook::GetCurrentStation(uint32_t& index)
{
	if (!g_ready) return false;
	return Slot<GetCurrentStationIdxFn>(kSlotGetCurrentStationIdx)(g_radio, nullptr, index);
}

bool RadioHook::SwitchToStation(uint32_t index)
{
	if (!g_ready || index >= GetStationCount()) return false;
	uint32_t before = UINT32_MAX;
	GetCurrentStation(before);
	g_bypass = true;
	bool ok = g_origSetStationByIndex(g_radio, nullptr, index);
	g_bypass = false;
	// SetStation (0x8D3066) stops the song and activates the new station, but
	// the station only starts its next song on its own schedule, which can take
	// minutes. Ask for the next song now (the same message as Skip Song, which
	// the radio handles after the stop).
	if (ok && before != index) PlayNextSong();
	return ok;
}

bool RadioHook::PlayNextSong()
{
	if (!g_ready) return false;
	return Slot<PlayNextSongFn>(kSlotPlayNextSong)(g_radio, nullptr, true);
}

bool RadioHook::GetCurrentSong(std::string& path)
{
	if (!g_ready) return false;
	const char* base = static_cast<char*>(g_radio);
	if (*reinterpret_cast<const uint8_t*>(base + kSongPlaying) == 0) return false;
	const char* begin = *reinterpret_cast<const char* const*>(base + kSongBegin);
	const char* end = *reinterpret_cast<const char* const*>(base + kSongEnd);
	if (!begin || end <= begin || end - begin > 1024) return false;
	path.assign(begin, end);
	return true;
}

std::string RadioHook::GetRadioDirectory()
{
	if (!g_ready) return std::string();
	const char* begin = *reinterpret_cast<const char**>(static_cast<char*>(g_radio) + kRadioDirBegin);
	const char* end = *reinterpret_cast<const char**>(static_cast<char*>(g_radio) + kRadioDirEnd);
	if (!begin || end < begin || end - begin > MAX_PATH) return std::string();
	return std::string(begin, end);
}

bool RadioHook::ReloadStations()
{
	if (!g_ready) return false;
	void* service = static_cast<char*>(g_radio) - kRadioIfaceOffset;
	uintptr_t* serviceVt = *reinterpret_cast<uintptr_t**>(service);
	if (serviceVt[kServiceSlotLoadStations] != kLoadStationsAddr) return false;
	return reinterpret_cast<LoadStationsFn>(kLoadStationsAddr)(service, nullptr);
}

int RadioHook::LoadStationsFrom(const std::vector<std::string>& dirs)
{
	if (!g_ready) return 0;
	if (*reinterpret_cast<uintptr_t*>(kStationsSubdirPtr) != kStationsSubdirStr ||
		*reinterpret_cast<uintptr_t*>(kMusicSubdirPtr) != kMusicSubdirStr) {
		Logger::Write("Custom stations disabled: unexpected station loader data");
		return 0;
	}

	// The game's own stations, normally loaded already by the radio's Init.
	if (GetStationCount() == 0) ReloadStations();
	// Only the game's own music is kept from the game folder: Region (krgn) and
	// Mayor (kmay). Stations added to <SC4>\Radio\Stations\ are not supported.
	std::vector<void*> gameStations;
	for (uint32_t i = 0; i < GetStationCount(); ++i) {
		void* station = Slot<GetStationByIndexFn>(kSlotGetStationByIndex)(g_radio, nullptr, i);
		if (!station) continue;
		StationKey key{};
		const bool known = StationName4(station, key) &&
			(std::memcmp(key.c, "krgn", 4) == 0 || std::memcmp(key.c, "kmay", 4) == 0);
		if (!known) {
			Logger::Write("Station '%s' in the game's Radio folder: not supported, ignored (custom stations go in Plugins\\160-radio-stations)", key.Str().c_str());
			continue;
		}
		StationAddRef(station); // survives the loader's RemoveAllStations(true)
		gameStations.push_back(station);
	}
	// The station playing now, if it is one of those kept.
	void* current = nullptr;
	uint32_t currentIndex;
	if (GetCurrentStation(currentIndex) && currentIndex < GetStationCount()) {
		void* playing = Slot<GetStationByIndexFn>(kSlotGetStationByIndex)(g_radio, nullptr, currentIndex);
		for (void* station : gameStations) if (station == playing) current = station;
	}

	// Run the loader on each dir with the two path parts emptied. Each run
	// starts with RemoveAllStations(true): the stations of the previous runs
	// survive through our references.
	const std::string gameDir = GetRadioDirectory();
	static const char kEmpty[] = "";
	auto setDir = Slot<SetRadioDirectoryFn>(kSlotSetRadioDirectory);
	std::vector<void*> customStations;
	for (std::string dir : dirs) {
		if (dir.empty()) continue;
		if (dir.back() != '\\' && dir.back() != '/') dir += '\\';
		setDir(g_radio, nullptr, cRZBaseString(dir.c_str()));
		*reinterpret_cast<const char**>(kStationsSubdirPtr) = kEmpty;
		*reinterpret_cast<const char**>(kMusicSubdirPtr) = kEmpty;
		ReloadStations();
		*reinterpret_cast<uintptr_t*>(kStationsSubdirPtr) = kStationsSubdirStr;
		*reinterpret_cast<uintptr_t*>(kMusicSubdirPtr) = kMusicSubdirStr;
		for (uint32_t i = 0; i < GetStationCount(); ++i) {
			void* station = Slot<GetStationByIndexFn>(kSlotGetStationByIndex)(g_radio, nullptr, i);
			if (station) {
				StationAddRef(station);
				customStations.push_back(station);
			}
		}
	}
	setDir(g_radio, nullptr, cRZBaseString(gameDir.c_str()));

	// Game stations first, then the custom ones. AddStation takes over our references.
	Slot<RemoveAllStationsFn>(kSlotRemoveAllStations)(g_radio, nullptr, true);
	auto add = Slot<AddStationFn>(kSlotAddStation);
	for (void* station : gameStations) add(g_radio, nullptr, station);
	for (void* station : customStations) add(g_radio, nullptr, station);

	if (current) {
		for (uint32_t i = 0; i < gameStations.size(); ++i) {
			if (gameStations[i] == current) SwitchToStation(i);
		}
	}
	return static_cast<int>(customStations.size());
}

bool RadioHook::ApplySongOrder(SongOrder order)
{
	if (!g_ready) return false;
	g_songOrder = order;
	if (order == SongOrder::Shuffle) return true; // the game's shuffle, nothing to change

	const uint32_t count = GetStationCount();
	if (count == 0) return false;
	void* first = Slot<GetStationByIndexFn>(kSlotGetStationByIndex)(g_radio, nullptr, 0);
	if (!first) return false;
	uintptr_t* vt = *reinterpret_cast<uintptr_t**>(first);
	if (reinterpret_cast<uintptr_t>(vt) != kStationVTable) return false;

	if (!g_origSortList) {
		if (vt[kStationSlotSortList] != kStationSortListAddr || vt[kStationSlotSetOrderMode] != kStationSetOrderModeAddr ||
			vt[kStationSlotReorder] != kStationReorderAddr) {
			Logger::Write("Song order disabled: unexpected station functions");
			return false;
		}
		uintptr_t* slot = &vt[kStationSlotSortList];
		DWORD oldProtect;
		if (!VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &oldProtect)) return false;
		g_origSortList = reinterpret_cast<SortListFn>(*slot);
		*slot = reinterpret_cast<uintptr_t>(&Hook_SortList);
		VirtualProtect(slot, sizeof(*slot), oldProtect, &oldProtect);
	}

	// Every station (game and custom) keeps mode 1 when the game reorders it
	// on activation; reorder each one now as well.
	for (uint32_t i = 0; i < count; ++i) {
		void* station = Slot<GetStationByIndexFn>(kSlotGetStationByIndex)(g_radio, nullptr, i);
		if (!station || *reinterpret_cast<uintptr_t*>(station) != kStationVTable) continue;
		reinterpret_cast<SetOrderModeFn>(kStationSetOrderModeAddr)(station, nullptr, kOrderModeSorted);
		reinterpret_cast<ReorderFn>(kStationReorderAddr)(station, nullptr, kOrderModeSorted);
	}
	return true;
}

bool RadioHook::SetClipChances(int music, int dj, int jingle, int commercial)
{
	// Clips play only when the radio's options allow them: a chance of 0
	// switches a kind off, any other value (or the game's default) on.
	if (g_ready) {
		uintptr_t* slot = &RadioVTable()[kSlotGetOption];
		if (*slot == kGetOptionAddr || *slot == reinterpret_cast<uintptr_t>(&Hook_GetOption)) {
			g_clipEnabled[0] = dj != 0;
			g_clipEnabled[1] = commercial != 0;
			g_clipEnabled[2] = jingle != 0;
			if (*slot == kGetOptionAddr) {
				g_origGetOption = reinterpret_cast<GetOptionFn>(*slot);
				DWORD oldProtect;
				if (VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &oldProtect)) {
					*slot = reinterpret_cast<uintptr_t>(&Hook_GetOption);
					VirtualProtect(slot, sizeof(*slot), oldProtect, &oldProtect);
				}
			}
		}
		else {
			Logger::Write("Clip options: unexpected radio slot 26, DJ and commercials follow the game's settings");
		}
	}

	// "cmp edx, imm8" after rand() % 100 in the station tick, with the game's value.
	struct Site { uintptr_t addr; uint8_t original; int value; const char* name; };
	const Site sites[] = {
		{ 0x008D2D74, 0x4B, music, "music" },
		{ 0x008D2DCB, 0x32, dj, "DJ" },
		{ 0x008D2E15, 0x0A, jingle, "jingles" },         // segment type 3: list +0xEC, folder +0xD8 (Jingle\)
		{ 0x008D2DF2, 0x0A, commercial, "commercials" }, // segment type 2: list +0xD0, folder +0xBC (Commercials\)
	};
	for (const Site& s : sites) {
		const uint8_t* p = reinterpret_cast<const uint8_t*>(s.addr);
		if (p[0] != 0x83 || p[1] != 0xFA || (p[2] != s.original && p[2] > 100)) {
			Logger::Write("Clip chances: unexpected code at %08X, game values kept", static_cast<unsigned>(s.addr));
			return false;
		}
	}
	for (const Site& s : sites) {
		uint8_t* imm = reinterpret_cast<uint8_t*>(s.addr) + 2;
		const uint8_t value = static_cast<uint8_t>(s.value < 0 ? s.original : s.value > 100 ? 100 : s.value);
		if (*imm == value) continue;
		DWORD old;
		if (!VirtualProtect(imm, 1, PAGE_EXECUTE_READWRITE, &old)) return false;
		*imm = value;
		VirtualProtect(imm, 1, old, &old);
		FlushInstructionCache(GetCurrentProcess(), imm, 1);
	}
	Logger::Write("Clip chances: another song %d%%, DJ %d%%, jingles %d%%, commercials %d%%",
		reinterpret_cast<const uint8_t*>(sites[0].addr)[2], reinterpret_cast<const uint8_t*>(sites[1].addr)[2],
		reinterpret_cast<const uint8_t*>(sites[2].addr)[2], reinterpret_cast<const uint8_t*>(sites[3].addr)[2]);
	return true;
}

bool RadioHook::SetSongGap(int milliseconds)
{
	uint8_t* p = reinterpret_cast<uint8_t*>(0x008D2D45); // cmp eax, imm32 (game: 4000)
	uint32_t current;
	std::memcpy(&current, p + 1, 4);
	if (p[0] != 0x3D || current > 60000 || p[5] != 0x0F || p[6] != 0x82) { // followed by jb
		Logger::Write("Song gap: unexpected code at 008D2D45, game value kept");
		return false;
	}
	const uint32_t value = static_cast<uint32_t>(milliseconds < 0 ? 4000 : milliseconds > 60000 ? 60000 : milliseconds);
	if (current != value) {
		DWORD old;
		if (!VirtualProtect(p + 1, 4, PAGE_EXECUTE_READWRITE, &old)) return false;
		std::memcpy(p + 1, &value, 4);
		VirtualProtect(p + 1, 4, old, &old);
		FlushInstructionCache(GetCurrentProcess(), p + 1, 4);
	}
	Logger::Write("Song gap: %u ms", value);
	return true;
}

bool RadioHook::GetClipFolders(uint32_t index, std::string folders[3])
{
	if (!g_ready || index >= GetStationCount()) return false;
	char* station = static_cast<char*>(Slot<GetStationByIndexFn>(kSlotGetStationByIndex)(g_radio, nullptr, index));
	if (!station || *reinterpret_cast<uintptr_t*>(station) != kStationVTable) return false;
	const size_t offsets[3] = { 0xA0, 0xD8, 0xBC }; // DJ, Jingle, Commercials (cRZString: +4 begin, +8 end)
	for (int i = 0; i < 3; ++i) {
		const char* begin = *reinterpret_cast<const char* const*>(station + offsets[i] + 4);
		const char* end = *reinterpret_cast<const char* const*>(station + offsets[i] + 8);
		if (!begin || end < begin || end - begin > 1024) return false;
		folders[i].assign(begin, end);
	}
	return true;
}

bool RadioHook::UseStationCommercials(uint32_t index)
{
	if (!g_ready || index >= GetStationCount()) return false;
	char* station = static_cast<char*>(Slot<GetStationByIndexFn>(kSlotGetStationByIndex)(g_radio, nullptr, index));
	if (!station || *reinterpret_cast<uintptr_t*>(station) != kStationVTable) return false;
	// Both folders are cRZString objects of the same class (vtable at +0, chars +4..+8).
	const uintptr_t djVt = *reinterpret_cast<uintptr_t*>(station + 0xA0);
	const uintptr_t adVt = *reinterpret_cast<uintptr_t*>(station + 0xBC);
	if (!djVt || djVt != adVt) return false;
	const char* begin = *reinterpret_cast<const char* const*>(station + 0xA0 + 4);
	const char* end = *reinterpret_cast<const char* const*>(station + 0xA0 + 8);
	if (!begin || end < begin || end - begin > 1024) return false;
	const std::string dj(begin, end);
	// <station>\DJ\[<language>\]  ->  <station>\Commercials\[<language>\]
	std::string lower = dj;
	for (char& c : lower) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
	const size_t at = lower.rfind("\\dj\\");
	if (at == std::string::npos) return false;
	const std::string commercials = dj.substr(0, at) + "\\Commercials\\" + dj.substr(at + 4);
	// The game's cRZString implements cIGZString: FromChar copies the text.
	reinterpret_cast<cIGZString*>(station + 0xBC)->FromChar(commercials.c_str());
	const char* nb = *reinterpret_cast<const char* const*>(station + 0xBC + 4);
	const char* ne = *reinterpret_cast<const char* const*>(station + 0xBC + 8);
	return nb && ne > nb && std::string(nb, ne) == commercials;
}

bool RadioHook::GetListSizes(uint32_t index, size_t sizes[4])
{
	if (!g_ready || index >= GetStationCount()) return false;
	char* station = static_cast<char*>(Slot<GetStationByIndexFn>(kSlotGetStationByIndex)(g_radio, nullptr, index));
	if (!station || *reinterpret_cast<uintptr_t*>(station) != kStationVTable) return false;
	sizes[0] = CountList(station + 0x98);
	sizes[1] = CountList(station + 0xB4);
	sizes[2] = CountList(station + 0xEC); // jingles
	sizes[3] = CountList(station + 0xD0); // commercials
	return true;
}

bool RadioHook::PlayClipNow(int kind)
{
	// Station segment types (PlayNext, slot 23, 0x8D4127): 1 = DJ (list +0xB4),
	// 2 = commercials (+0xD0), 3 = jingles (+0xEC).
	if (!g_ready || kind < 1 || kind > 3) return false;
	uint32_t index = 0;
	if (!GetCurrentStation(index)) return false;
	char* station = static_cast<char*>(Slot<GetStationByIndexFn>(kSlotGetStationByIndex)(g_radio, nullptr, index));
	if (!station || *reinterpret_cast<uintptr_t*>(station) != kStationVTable) return false;
	constexpr int kStationSlotPlayNext = 23;
	constexpr uintptr_t kStationPlayNextAddr = 0x008D4127;
	if (reinterpret_cast<uintptr_t*>(kStationVTable)[kStationSlotPlayNext] != kStationPlayNextAddr) return false;
	const int type = kind == 1 ? 1 : kind == 2 ? 3 : 2;
	const size_t listOffset = type == 1 ? 0xB4 : type == 2 ? 0xD0 : 0xEC;
	if (CountList(station + listOffset) == 0) return false; // PlayNext needs a song in the list
	typedef bool(__fastcall* PlayNextFn)(void* self, void* edx, int type);
	station[0x24] = 0; // as the station tick does before PlayNext
	return reinterpret_cast<PlayNextFn>(kStationPlayNextAddr)(station, nullptr, type);
}
