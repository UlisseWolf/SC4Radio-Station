#include "SongInfo.h"
#include "StationPack.h"
#include <windows.h>
#include <cstdint>
#include <vector>

namespace
{
	std::string WideToUtf8(const std::wstring& w)
	{
		if (w.empty()) return std::string();
		int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
		std::string out(n, '\0');
		WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &out[0], n, nullptr, nullptr);
		return out;
	}

	std::string CodePageToUtf8(const char* data, size_t size, UINT codePage)
	{
		if (size == 0) return std::string();
		int n = MultiByteToWideChar(codePage, 0, data, static_cast<int>(size), nullptr, 0);
		std::wstring w(n, L'\0');
		MultiByteToWideChar(codePage, 0, data, static_cast<int>(size), &w[0], n);
		return WideToUtf8(w);
	}

	std::string Trim(std::string s)
	{
		while (!s.empty() && (s.back() == '\0' || s.back() == ' ' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
		size_t b = 0;
		while (b < s.size() && s[b] == ' ') ++b;
		return s.substr(b);
	}

	// ID3v2 text frame: encoding byte, then the text.
	std::string DecodeText(const uint8_t* p, size_t size)
	{
		if (size < 1) return std::string();
		const uint8_t enc = p[0];
		++p; --size;
		switch (enc) {
		case 0: return Trim(CodePageToUtf8(reinterpret_cast<const char*>(p), size, 28591)); // ISO-8859-1
		case 3: return Trim(std::string(reinterpret_cast<const char*>(p), size));             // UTF-8
		case 1:                                                                                 // UTF-16 with BOM
		case 2: {                                                                               // UTF-16BE
			bool bigEndian = enc == 2;
			if (enc == 1 && size >= 2) {
				bigEndian = p[0] == 0xFE && p[1] == 0xFF;
				if ((p[0] == 0xFF && p[1] == 0xFE) || bigEndian) { p += 2; size -= 2; }
			}
			std::wstring w;
			for (size_t i = 0; i + 1 < size; i += 2) {
				wchar_t c = bigEndian ? static_cast<wchar_t>((p[i] << 8) | p[i + 1]) : static_cast<wchar_t>(p[i] | (p[i + 1] << 8));
				if (c == 0) break;
				w += c;
			}
			return Trim(WideToUtf8(w));
		}
		}
		return std::string();
	}

	uint32_t SyncSafe(const uint8_t* p) { return (p[0] << 21) | (p[1] << 14) | (p[2] << 7) | p[3]; }
	uint32_t BigEndian(const uint8_t* p, int bytes) { uint32_t v = 0; for (int i = 0; i < bytes; ++i) v = (v << 8) | p[i]; return v; }

	// An audio file, or a song inside a station pack (StationPack): a range
	// [base, base + size) of a file.
	struct Source
	{
		HANDLE file = INVALID_HANDLE_VALUE;
		uint32_t base = 0;
		uint32_t size = 0;
		uint32_t pos = 0;
	};

	bool OpenSource(const std::string& path, Source& src)
	{
		uint32_t offset = 0, size = 0;
		HANDLE f = StationPack::OpenSong(path.c_str(), offset, size);
		if (f == INVALID_HANDLE_VALUE) {
			f = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (f == INVALID_HANDLE_VALUE) return false;
			LARGE_INTEGER s{};
			GetFileSizeEx(f, &s);
			offset = 0;
			size = s.QuadPart > 0xFFFFFFFFll ? 0xFFFFFFFFu : static_cast<uint32_t>(s.QuadPart);
		}
		src.file = f;
		src.base = offset;
		src.size = size;
		src.pos = 0;
		return true;
	}

	void CloseSource(Source& src)
	{
		if (src.file != INVALID_HANDLE_VALUE) CloseHandle(src.file);
		src.file = INVALID_HANDLE_VALUE;
	}

	bool Seek(Source& src, uint32_t pos)
	{
		if (pos > src.size) return false;
		src.pos = pos;
		return true;
	}

	bool SeekFromEnd(Source& src, uint32_t back)
	{
		return back <= src.size && Seek(src, src.size - back);
	}

	// Reads exactly n bytes at the current position.
	bool Read(Source& src, void* out, uint32_t n, DWORD* got = nullptr)
	{
		if (got) *got = 0;
		const uint32_t avail = src.size - src.pos;
		const uint32_t want = n < avail ? n : avail;
		LARGE_INTEGER p;
		p.QuadPart = static_cast<LONGLONG>(src.base) + src.pos;
		DWORD read = 0;
		if (!SetFilePointerEx(src.file, p, nullptr, FILE_BEGIN) || !ReadFile(src.file, out, want, &read, nullptr)) return false;
		src.pos += read;
		if (got) *got = read;
		return read == n;
	}

	bool ReadId3v2(Source& file, std::string& title, std::string& artist)
	{
		uint8_t header[10];
		DWORD read = 0;
		Seek(file, 0);
		if (!Read(file, header, sizeof(header))) return false;
		if (header[0] != 'I' || header[1] != 'D' || header[2] != '3') return false;
		const int version = header[3];
		const uint8_t flags = header[5];
		const uint32_t size = SyncSafe(header + 6);
		if (version < 2 || version > 4 || size == 0 || size > 4 * 1024 * 1024 || (flags & 0x80)) return false; // unsynchronised tags are rare: skip

		std::vector<uint8_t> tag(size);
		Read(file, tag.data(), size, &read);
		tag.resize(read);

		size_t pos = 0;
		if (version >= 3 && (flags & 0x40) && tag.size() >= 4) { // extended header
			const uint32_t ext = version == 4 ? SyncSafe(tag.data()) : BigEndian(tag.data(), 4) + 4;
			pos = ext;
		}
		const size_t idSize = version == 2 ? 3 : 4;
		const size_t frameHeader = version == 2 ? 6 : 10;
		while (pos + frameHeader <= tag.size()) {
			const uint8_t* f = tag.data() + pos;
			if (f[0] == 0) break; // padding
			const std::string id(reinterpret_cast<const char*>(f), idSize);
			const uint32_t frameSize = version == 2 ? BigEndian(f + 3, 3) : version == 4 ? SyncSafe(f + 4) : BigEndian(f + 4, 4);
			if (frameSize == 0 || pos + frameHeader + frameSize > tag.size()) break;
			const uint8_t* body = f + frameHeader;
			if (id == "TIT2" || id == "TT2") title = DecodeText(body, frameSize);
			else if (id == "TPE1" || id == "TP1") artist = DecodeText(body, frameSize);
			if (!title.empty() && !artist.empty()) break;
			pos += frameHeader + frameSize;
		}
		return !title.empty() || !artist.empty();
	}

	bool ReadId3v1(Source& file, std::string& title, std::string& artist)
	{
		uint8_t tag[128];
		if (!SeekFromEnd(file, 128) || !Read(file, tag, sizeof(tag))) return false;
		if (tag[0] != 'T' || tag[1] != 'A' || tag[2] != 'G') return false;
		title = Trim(CodePageToUtf8(reinterpret_cast<const char*>(tag + 3), 30, 28591));
		artist = Trim(CodePageToUtf8(reinterpret_cast<const char*>(tag + 33), 30, 28591));
		return !title.empty() || !artist.empty();
	}
}

namespace
{
	int LeadingNumber(const std::string& text)
	{
		size_t i = 0;
		while (i < text.size() && (text[i] == ' ' || text[i] == '\0')) ++i;
		int n = 0;
		bool any = false;
		for (; i < text.size() && text[i] >= '0' && text[i] <= '9' && n < 100000; ++i) { n = n * 10 + (text[i] - '0'); any = true; }
		return any ? n : 0;
	}

	// Reads only the frame headers and the small number frames, skipping the
	// others (cover images can be megabytes).
	int ReadId3v2Track(Source& file)
	{
		uint8_t header[10];
		Seek(file, 0);
		if (!Read(file, header, sizeof(header))) return 0;
		if (header[0] != 'I' || header[1] != 'D' || header[2] != '3') return 0;
		const int version = header[3];
		const uint8_t flags = header[5];
		const uint32_t size = SyncSafe(header + 6);
		if (version < 2 || version > 4 || size == 0 || (flags & 0x80)) return 0;

		uint32_t pos = 0;
		if (version >= 3 && (flags & 0x40)) {
			uint8_t ext[4];
			if (!Read(file, ext, 4)) return 0;
			pos = version == 4 ? SyncSafe(ext) : BigEndian(ext, 4) + 4;
		}
		const uint32_t idSize = version == 2 ? 3 : 4;
		const uint32_t frameHeader = version == 2 ? 6 : 10;
		int track = 0, disc = 0;
		while (pos + frameHeader <= size) {
			if (!Seek(file, 10 + pos)) break;
			uint8_t f[10];
			if (!Read(file, f, frameHeader) || f[0] == 0) break;
			const std::string id(reinterpret_cast<const char*>(f), idSize);
			const uint32_t frameSize = version == 2 ? BigEndian(f + 3, 3) : version == 4 ? SyncSafe(f + 4) : BigEndian(f + 4, 4);
			if (frameSize == 0 || pos + frameHeader + frameSize > size) break;
			const bool isTrack = id == "TRCK" || id == "TRK";
			const bool isDisc = id == "TPOS" || id == "TPA";
			if ((isTrack || isDisc) && frameSize < 64) {
				uint8_t body[64];
				if (!Read(file, body, frameSize)) break;
				const int n = LeadingNumber(DecodeText(body, frameSize));
				if (isTrack) track = n; else disc = n;
			}
			pos += frameHeader + frameSize;
		}
		return track > 0 ? (disc > 0 && disc < 1000 ? disc : 0) * 1000 + track : 0;
	}

	int ReadId3v1Track(Source& file)
	{
		uint8_t tag[128];
		if (!SeekFromEnd(file, 128) || !Read(file, tag, sizeof(tag))) return 0;
		if (tag[0] != 'T' || tag[1] != 'A' || tag[2] != 'G') return 0;
		return tag[125] == 0 ? tag[126] : 0; // ID3v1.1: zero byte, then the track
	}
}

int SongInfo::TrackNumber(const std::string& path)
{
	Source file;
	if (!OpenSource(path, file)) return 0;
	int track = ReadId3v2Track(file);
	if (track == 0) track = ReadId3v1Track(file);
	CloseSource(file);
	return track;
}

std::string SongInfo::AnsiToUtf8(const std::string& text)
{
	return CodePageToUtf8(text.data(), text.size(), CP_ACP);
}

std::string SongInfo::Describe(const std::string& path)
{
	std::string title, artist;
	Source file;
	if (OpenSource(path, file)) {
		if (!ReadId3v2(file, title, artist)) {
			title.clear(); artist.clear();
			ReadId3v1(file, title, artist);
		}
		CloseSource(file);
	}
	if (title.empty()) {
		std::string name = path.substr(path.find_last_of("\\/") + 1);
		const size_t dot = name.find_last_of('.');
		if (dot != std::string::npos) name.resize(dot);
		title = AnsiToUtf8(name);
	}
	return artist.empty() ? title : title + " - " + artist;
}
