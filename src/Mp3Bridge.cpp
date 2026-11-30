#include "Mp3Bridge.h"
#include "Logger.h"
#include "StationPack.h"
#include "cIGZString.h"
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace
{
	// ---- Game addresses (SimCity 4 1.1.641) --------------------------------

	constexpr uintptr_t kFileExists = 0x919E96;              // bool __cdecl(cIGZString const*)
	// Calls to kFileExists in the radio code (cRZRadio / station), all "push path; call; pop".
	constexpr uintptr_t kExistsCalls[] = { 0x8D3DD0, 0x8D3EA9, 0x8D3F04, 0x8D3F68, 0x8D409A, 0x8D41B2, 0x8D58EF };

	constexpr uintptr_t kMp3ReaderVTable = 0xAD4ED8;         // MP3 reader (size 0x1104)
	constexpr int kReaderSlotRelease = 2;                    // 0x94A5C0, deletes when the count is 1
	constexpr int kReaderSlotOpen = 7;                       // 0x94AC88, opens the path at +0x10D4
	constexpr uintptr_t kReaderRelease = 0x94A5C0;
	constexpr uintptr_t kReaderOpen = 0x94AC88;
	constexpr size_t kReaderPathOffset = 0x10D4;             // cRZString
	constexpr size_t kReaderFileOffset = 0x20;               // embedded cRZFile
	constexpr size_t kReaderRefCountOffset = 4;
	constexpr size_t kReaderOpenedOffset = 0x10D0;            // byte: Open already done (a second Open keeps the file)

	constexpr uintptr_t kRZFileVTable = 0xABFED0;
	constexpr int kRZFileSlots = 33;                          // cIGZFile slots + scalar deleting destructor
	constexpr uintptr_t kRZFileOpen = 0x919B00;
	constexpr uintptr_t kRZFileRead = 0x918382;

	// cIGZFile slots (MSVC order)
	enum FileSlot
	{
		kOpen = 3, kIsOpen, kClose, kPosition, kLength, kSetLength, kSeekToBegin, kSeekToEnd,
		kSeekToRelativePosition, kSeekToPosition, kSeek, kRead, kReadWithCount, kWrite, kWriteWithCount,
		kFlush, kRemove, kRename, kExists
	};

	// ---- Song files in memory -------------------------------------------------

	struct MemFile
	{
		std::vector<uint8_t> data;
		uint32_t pos = 0;
		bool open = false;
		bool loggedRead = false;
		uint64_t totalRead = 0;
		uint64_t nextProgressLog = 1024 * 1024;
		std::string name;
	};

	SRWLOCK g_lock = SRWLOCK_INIT;
	std::map<void*, std::unique_ptr<MemFile>> g_files; // key: the embedded cRZFile
	void* g_proxyVTable[kRZFileSlots];

	struct Lock
	{
		Lock() { AcquireSRWLockExclusive(&g_lock); }
		~Lock() { ReleaseSRWLockExclusive(&g_lock); }
	};

	MemFile* Find(void* file)
	{
		auto it = g_files.find(file);
		return it == g_files.end() ? nullptr : it->second.get();
	}

	uint32_t Clamp(int64_t pos, size_t size)
	{
		if (pos < 0) return 0;
		if (pos > static_cast<int64_t>(size)) return static_cast<uint32_t>(size);
		return static_cast<uint32_t>(pos);
	}

	// Proxy cIGZFile functions (thiscall, written as fastcall with an unused edx).
	bool __fastcall P_Open(void* self, void*, uint32_t, uint32_t, uint32_t)
	{
		Lock l;
		MemFile* f = Find(self);
		if (!f) return false;
		f->open = true;
		f->pos = 0;
		return true;
	}

	bool __fastcall P_IsOpen(void* self, void*)
	{
		Lock l;
		MemFile* f = Find(self);
		return f && f->open;
	}

	bool __fastcall P_Close(void* self, void*)
	{
		Lock l;
		MemFile* f = Find(self);
		if (f) f->open = false;
		return true;
	}

	int32_t __fastcall P_Position(void* self, void*)
	{
		Lock l;
		MemFile* f = Find(self);
		return f && f->open ? static_cast<int32_t>(f->pos) : -1;
	}

	uint32_t __fastcall P_Length(void* self, void*)
	{
		Lock l;
		MemFile* f = Find(self);
		return f ? static_cast<uint32_t>(f->data.size()) : 0;
	}

	bool __fastcall P_False1(void*, void*, uint32_t) { return false; }

	uint32_t __fastcall P_Seek(void* self, void*, int32_t pos, int32_t mode)
	{
		Lock l;
		MemFile* f = Find(self);
		if (!f) return 0;
		int64_t base = mode == 1 ? f->pos : mode == 2 ? static_cast<int64_t>(f->data.size()) : 0;
		f->pos = Clamp(base + pos, f->data.size());
		return f->pos;
	}

	uint32_t __fastcall P_SeekToBegin(void* self, void* edx) { return P_Seek(self, edx, 0, 0); }
	uint32_t __fastcall P_SeekToEnd(void* self, void* edx) { return P_Seek(self, edx, 0, 2); }
	uint32_t __fastcall P_SeekToRelativePosition(void* self, void* edx, int32_t pos) { return P_Seek(self, edx, pos, 1); }
	uint32_t __fastcall P_SeekToPosition(void* self, void* edx, uint32_t pos) { return P_Seek(self, edx, static_cast<int32_t>(pos), 0); }

	uint32_t ReadLocked(MemFile* f, void* out, uint32_t count)
	{
		const uint32_t avail = static_cast<uint32_t>(f->data.size()) - f->pos;
		const uint32_t n = count < avail ? count : avail;
		if (n) std::memcpy(out, f->data.data() + f->pos, n);
		f->pos += n;
		f->totalRead += n;
		// Diagnostics: shows whether the game keeps reading a song while it plays.
		if (f->totalRead >= f->nextProgressLog) {
			f->nextProgressLog += 1024 * 1024;
			Logger::Debug("MP3 bridge: %llu KB of '%s' read, at %u of %u", static_cast<unsigned long long>(f->totalRead / 1024),
				f->name.substr(f->name.find_last_of('\\') + 1).c_str(), f->pos, static_cast<unsigned>(f->data.size()));
		}
		if (!f->loggedRead) {
			f->loggedRead = true;
			Logger::Debug("MP3 bridge: first read of '%s' (%u of %u bytes requested)", f->name.c_str(), n, count);
		}
		return n;
	}

	void LogRefusedRead(MemFile* f)
	{
		static int count = 0;
		if (count++ < 20) Logger::Write("MP3 bridge: read refused (%s)", f ? ("file not open: " + f->name).c_str() : "unknown file object");
	}

	bool __fastcall P_Read(void* self, void*, void* out, uint32_t count)
	{
		Lock l;
		MemFile* f = Find(self);
		if (!f || !f->open || !out) { LogRefusedRead(f); return false; }
		return ReadLocked(f, out, count) == count;
	}

	bool __fastcall P_ReadWithCount(void* self, void*, void* out, uint32_t* count)
	{
		Lock l;
		MemFile* f = Find(self);
		if (!f || !f->open || !out || !count) { LogRefusedRead(f); return false; }
		const uint32_t wanted = *count;
		*count = ReadLocked(f, out, wanted);
		return *count > 0 || wanted == 0;
	}

	bool __fastcall P_False2(void*, void*, void*, uint32_t) { return false; }
	bool __fastcall P_False0(void*, void*) { return false; }
	bool __fastcall P_FalsePtr(void*, void*, void*) { return false; }
	bool __fastcall P_True0(void*, void*) { return true; }

	// ---- Hooks ------------------------------------------------------------------

	typedef bool(__cdecl* FileExistsFn)(const cIGZString*);
	typedef bool(__fastcall* ReaderOpenFn)(void*, void*);
	typedef uint32_t(__fastcall* ReaderReleaseFn)(void*, void*);
	ReaderOpenFn g_origOpen = reinterpret_cast<ReaderOpenFn>(kReaderOpen);
	ReaderReleaseFn g_origRelease = reinterpret_cast<ReaderReleaseFn>(kReaderRelease);

	// Gives the embedded cRZFile back its own vtable and forgets its song.
	void Detach(void* file)
	{
		Lock l;
		if (*static_cast<void**>(file) == g_proxyVTable) *static_cast<void**>(file) = reinterpret_cast<void*>(kRZFileVTable);
		auto it = g_files.find(file);
		if (it != g_files.end()) {
			Logger::Debug("MP3 bridge: done with '%s' (%llu bytes read)", it->second->name.c_str(),
				static_cast<unsigned long long>(it->second->totalRead));
			g_files.erase(it);
		}
	}

	bool __cdecl Hook_FileExists(const cIGZString* path)
	{
		const char* s = path ? path->ToChar() : nullptr;
		if (s && StationPack::IsVirtual(s)) {
			static std::set<std::string> logged;
			Lock l;
			if (logged.size() < 200 && logged.insert(s).second) Logger::Debug("MP3 bridge: exists check for '%s' -> yes", s);
			return true;
		}
		return reinterpret_cast<FileExistsFn>(kFileExists)(path);
	}

	bool __fastcall Hook_ReaderOpen(void* reader, void* edx)
	{
		// The sound system calls Open again on a reader that is already open:
		// the game then keeps the open file, and so must the bridge.
		if (*(static_cast<uint8_t*>(reader) + kReaderOpenedOffset) != 0) return g_origOpen(reader, edx);

		void* file = static_cast<uint8_t*>(reader) + kReaderFileOffset;
		Detach(file);

		const cIGZString* pathStr = reinterpret_cast<const cIGZString*>(static_cast<uint8_t*>(reader) + kReaderPathOffset);
		const char* path = pathStr->ToChar();
		if (path && StationPack::IsVirtual(path)) {
			if (*static_cast<void**>(file) != reinterpret_cast<void*>(kRZFileVTable)) {
				Logger::Write("MP3 bridge: unexpected file object in the MP3 reader, '%s' not opened", path);
				return false;
			}
			auto mem = std::make_unique<MemFile>();
			mem->data = StationPack::ReadSong(path);
			mem->name = path;
			if (mem->data.empty()) {
				Logger::Write("MP3 bridge: cannot read '%s' from its pack", path);
				return false;
			}
			if (Logger::IsDebug()) {
				Logger::Debug("MP3 bridge: opening '%s' (%u bytes)", path, static_cast<unsigned>(mem->data.size()));
			}
			else {
				// Compact log: one line per song played from a pack, with its file name only.
				const char* slash = std::strrchr(path, '\\');
				Logger::Write("Playing '%s'", slash ? slash + 1 : path);
			}
			{
				Lock l;
				g_files[file] = std::move(mem);
				*static_cast<void**>(file) = g_proxyVTable;
			}
			const bool ok = g_origOpen(reader, edx);
			if (!ok) {
				Logger::Write("MP3 bridge: the MP3 reader refused '%s'", path);
				Detach(file);
			}
			return ok;
		}
		return g_origOpen(reader, edx);
	}

	uint32_t __fastcall Hook_ReaderRelease(void* reader, void* edx)
	{
		if (*reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(reader) + kReaderRefCountOffset) == 1) {
			Detach(static_cast<uint8_t*>(reader) + kReaderFileOffset);
		}
		return g_origRelease(reader, edx);
	}

	// ---- Patching ---------------------------------------------------------------

	bool WriteSlot(uintptr_t vtable, int slot, void* fn)
	{
		void** p = reinterpret_cast<void**>(vtable) + slot;
		DWORD old;
		if (!VirtualProtect(p, sizeof(*p), PAGE_READWRITE, &old)) return false;
		*p = fn;
		VirtualProtect(p, sizeof(*p), old, &old);
		return true;
	}

	uintptr_t CallTarget(uintptr_t site)
	{
		const uint8_t* p = reinterpret_cast<const uint8_t*>(site);
		if (p[0] != 0xE8) return 0;
		int32_t rel;
		std::memcpy(&rel, p + 1, 4);
		return site + 5 + rel;
	}

	bool RedirectCall(uintptr_t site, void* fn)
	{
		uint8_t* p = reinterpret_cast<uint8_t*>(site);
		DWORD old;
		if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
		const int32_t rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(fn) - (site + 5));
		std::memcpy(p + 1, &rel, 4);
		VirtualProtect(p, 5, old, &old);
		FlushInstructionCache(GetCurrentProcess(), p, 5);
		return true;
	}

	uintptr_t Slot(uintptr_t vtable, int slot) { return reinterpret_cast<uintptr_t*>(vtable)[slot]; }
}

bool Mp3Bridge::Install()
{
	// Check everything before changing anything.
	for (uintptr_t site : kExistsCalls) {
		if (CallTarget(site) != kFileExists) {
			Logger::Write("MP3 bridge: unexpected code at %08X, station packs disabled", static_cast<unsigned>(site));
			return false;
		}
	}
	if (Slot(kMp3ReaderVTable, kReaderSlotOpen) != kReaderOpen || Slot(kMp3ReaderVTable, kReaderSlotRelease) != kReaderRelease ||
		Slot(kRZFileVTable, kOpen) != kRZFileOpen || Slot(kRZFileVTable, kRead) != kRZFileRead) {
		Logger::Write("MP3 bridge: unexpected MP3 reader, station packs disabled");
		return false;
	}

	std::memcpy(g_proxyVTable, reinterpret_cast<void*>(kRZFileVTable), sizeof(g_proxyVTable));
	g_proxyVTable[kOpen] = reinterpret_cast<void*>(&P_Open);
	g_proxyVTable[kIsOpen] = reinterpret_cast<void*>(&P_IsOpen);
	g_proxyVTable[kClose] = reinterpret_cast<void*>(&P_Close);
	g_proxyVTable[kPosition] = reinterpret_cast<void*>(&P_Position);
	g_proxyVTable[kLength] = reinterpret_cast<void*>(&P_Length);
	g_proxyVTable[kSetLength] = reinterpret_cast<void*>(&P_False1);
	g_proxyVTable[kSeekToBegin] = reinterpret_cast<void*>(&P_SeekToBegin);
	g_proxyVTable[kSeekToEnd] = reinterpret_cast<void*>(&P_SeekToEnd);
	g_proxyVTable[kSeekToRelativePosition] = reinterpret_cast<void*>(&P_SeekToRelativePosition);
	g_proxyVTable[kSeekToPosition] = reinterpret_cast<void*>(&P_SeekToPosition);
	g_proxyVTable[kSeek] = reinterpret_cast<void*>(&P_Seek);
	g_proxyVTable[kRead] = reinterpret_cast<void*>(&P_Read);
	g_proxyVTable[kReadWithCount] = reinterpret_cast<void*>(&P_ReadWithCount);
	g_proxyVTable[kWrite] = reinterpret_cast<void*>(&P_False2);
	g_proxyVTable[kWriteWithCount] = reinterpret_cast<void*>(&P_False2);
	g_proxyVTable[kFlush] = reinterpret_cast<void*>(&P_False0);
	g_proxyVTable[kRemove] = reinterpret_cast<void*>(&P_False0);
	g_proxyVTable[kRename] = reinterpret_cast<void*>(&P_FalsePtr);
	g_proxyVTable[kExists] = reinterpret_cast<void*>(&P_True0);

	for (uintptr_t site : kExistsCalls) {
		if (!RedirectCall(site, reinterpret_cast<void*>(&Hook_FileExists))) {
			Logger::Write("MP3 bridge: cannot patch %08X", static_cast<unsigned>(site));
			return false;
		}
	}
	if (!WriteSlot(kMp3ReaderVTable, kReaderSlotOpen, reinterpret_cast<void*>(&Hook_ReaderOpen)) ||
		!WriteSlot(kMp3ReaderVTable, kReaderSlotRelease, reinterpret_cast<void*>(&Hook_ReaderRelease))) {
		Logger::Write("MP3 bridge: cannot patch the MP3 reader");
		return false;
	}
	return true;
}
