#include "StationLogo.h"
#include "Logger.h"

#include "cIGZBuffer.h"
#include "cIGZCOM.h"
#include "cIGZWin.h"
#include "cRZBaseString.h"
#include "cRZCOMDllDirector.h"

#include <windows.h>
#include <wincodec.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <vector>

namespace
{
	// Gimex image loader (SimCity 4.exe 1.1.641): the game gets it with
	// GetClassObject(0xA2FFB5D3, 0x02FFBB60) and loads disk images with slot 4,
	// LoadFromFile(cIGZString const& path, cIGZBuffer** out, colorType 8) (0x42BEF9).
	constexpr uint32_t kGZCLSID_GimexFactory = 0xA2FFB5D3;
	constexpr uint32_t kGZIID_GimexFactory = 0x02FFBB60;
	constexpr uint32_t kGimexSlotLoadFromFileCreate = 4;
	constexpr uint32_t kColorTypeR8G8B8 = 8;

	// cIGZWinBMP (IID 0xC12CEA13, vtable 0xADF66C): slot 4 SetImage(cIGZBuffer*)
	// AddRefs the buffer and resets the image area to the window size (0x9BC57E).
	constexpr uint32_t kGZIID_cIGZWinBMP = 0xC12CEA13;
	constexpr uint32_t kWinBMPSlotSetImage = 4;
	constexpr uintptr_t kWinBMPSetImageAddr = 0x009BC57E;

	typedef bool(__fastcall* GimexLoadFn)(void* self, void* edx, const cIGZString& path, cIGZBuffer** out, uint32_t colorType);
	typedef void(__fastcall* SetImageFn)(void* self, void* edx, cIGZBuffer* buffer);
	typedef uint32_t(__fastcall* ReleaseFn)(void* self, void* edx);

	// Background of the logo frame in ui/RadioStation.ui: (237,243,240).
	constexpr uint8_t kBgR = 237, kBgG = 243, kBgB = 240;

	struct Logo
	{
		std::string png;              // cached, fitted PNG
		cIGZBuffer* buffer = nullptr; // loaded on first use
	};
	std::map<std::string, Logo> g_logos;

	void ReleaseUnknown(void* object)
	{
		if (object) reinterpret_cast<ReleaseFn>((*reinterpret_cast<uintptr_t**>(object))[2])(object, nullptr);
	}

	std::wstring Wide(const std::string& s)
	{
		if (s.empty()) return std::wstring();
		int n = MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, nullptr, 0);
		std::wstring w(n, L'\0');
		MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, &w[0], n);
		w.resize(n - 1);
		return w;
	}

	std::string CacheDirectory()
	{
		char temp[MAX_PATH] = {};
		GetTempPathA(MAX_PATH, temp);
		std::string dir = std::string(temp) + "SC4RadioStation\\";
		CreateDirectoryA(dir.c_str(), nullptr);
		return dir;
	}

	std::string KeyFileName(const std::string& key)
	{
		static const char* hex = "0123456789abcdef";
		std::string name = "logo_";
		for (unsigned char c : key) { name += hex[c >> 4]; name += hex[c & 15]; }
		return name + ".png";
	}

	// Pixels: kSize x kSize, 32-bit BGRA, opaque.
	using Pixels = std::vector<uint8_t>;

	Pixels Background()
	{
		Pixels px(StationLogo::kSize * StationLogo::kSize * 4);
		for (size_t i = 0; i < px.size(); i += 4) { px[i] = kBgB; px[i + 1] = kBgG; px[i + 2] = kBgR; px[i + 3] = 255; }
		return px;
	}

	struct ComScope
	{
		bool uninit;
		ComScope() { HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); uninit = SUCCEEDED(hr); }
		~ComScope() { if (uninit) CoUninitialize(); }
	};

	template <typename T> void SafeRelease(T*& p) { if (p) { p->Release(); p = nullptr; } }

	// Fits an image (a file, or bytes in memory) into the logo square, keeping its proportions.
	bool DrawImage(IWICImagingFactory* wic, const std::string& file, const std::vector<uint8_t>* bytes, Pixels& px)
	{
		IWICBitmapDecoder* decoder = nullptr;
		IWICBitmapFrameDecode* frame = nullptr;
		IWICFormatConverter* converter = nullptr;
		IWICBitmapScaler* scaler = nullptr;
		IWICStream* stream = nullptr;
		bool ok = false;

		HRESULT hr;
		if (bytes) {
			hr = wic->CreateStream(&stream);
			if (SUCCEEDED(hr)) hr = stream->InitializeFromMemory(const_cast<BYTE*>(bytes->data()), static_cast<DWORD>(bytes->size()));
			if (SUCCEEDED(hr)) hr = wic->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &decoder);
		}
		else {
			const std::wstring path = Wide(file);
			hr = wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder);
		}
		if (SUCCEEDED(hr) &&
			SUCCEEDED(decoder->GetFrame(0, &frame)) &&
			SUCCEEDED(wic->CreateFormatConverter(&converter)) &&
			SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
			UINT w = 0, h = 0;
			converter->GetSize(&w, &h);
			if (w > 0 && h > 0) {
				// The whole 96 x 96 frame: a 96 x 96 image is copied pixel for pixel
				// (up to 1.1.1 it was fitted into 92 x 92, which blurred it).
				const double box = StationLogo::kSize;
				const double scale = std::min(box / w, box / h);
				const UINT tw = std::max(1u, static_cast<UINT>(w * scale + 0.5));
				const UINT th = std::max(1u, static_cast<UINT>(h * scale + 0.5));
				std::vector<uint8_t> src(static_cast<size_t>(tw) * th * 4);
				const bool sameSize = tw == w && th == h;
				if (sameSize
					? SUCCEEDED(converter->CopyPixels(nullptr, tw * 4, static_cast<UINT>(src.size()), src.data()))
					: SUCCEEDED(wic->CreateBitmapScaler(&scaler)) &&
					  SUCCEEDED(scaler->Initialize(converter, tw, th, WICBitmapInterpolationModeHighQualityCubic)) &&
					  SUCCEEDED(scaler->CopyPixels(nullptr, tw * 4, static_cast<UINT>(src.size()), src.data()))) {
					// Premultiplied alpha over the background, centred.
					const UINT ox = (StationLogo::kSize - tw) / 2, oy = (StationLogo::kSize - th) / 2;
					for (UINT y = 0; y < th; ++y) {
						for (UINT x = 0; x < tw; ++x) {
							const uint8_t* s = &src[(static_cast<size_t>(y) * tw + x) * 4];
							uint8_t* d = &px[((static_cast<size_t>(y) + oy) * StationLogo::kSize + x + ox) * 4];
							const int inv = 255 - s[3];
							for (int c = 0; c < 3; ++c) d[c] = static_cast<uint8_t>(std::min(255, s[c] + d[c] * inv / 255));
						}
					}
					ok = true;
				}
			}
		}
		SafeRelease(scaler);
		SafeRelease(converter);
		SafeRelease(frame);
		SafeRelease(decoder);
		SafeRelease(stream);
		return ok;
	}

	std::string Initials(const std::string& name)
	{
		std::string out;
		bool start = true;
		for (unsigned char c : name) {
			if (std::isalnum(c)) {
				if (start && out.size() < 2) out += static_cast<char>(std::toupper(c));
				start = false;
			}
			else {
				start = true;
			}
		}
		return out.empty() ? "?" : out;
	}

	// A rounded square in a colour of the game's UI palette with the initials.
	void DrawDefault(const std::string& name, Pixels& px)
	{
		static const COLORREF palette[] = {
			RGB(52, 66, 96), RGB(63, 110, 140), RGB(70, 116, 88), RGB(140, 92, 60), RGB(110, 72, 122), RGB(58, 112, 112),
		};
		unsigned hash = 0;
		for (unsigned char c : name) hash = hash * 31 + c;

		const int size = StationLogo::kSize;
		BITMAPINFO bi = {};
		bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
		bi.bmiHeader.biWidth = size;
		bi.bmiHeader.biHeight = -size; // top-down
		bi.bmiHeader.biPlanes = 1;
		bi.bmiHeader.biBitCount = 32;
		bi.bmiHeader.biCompression = BI_RGB;

		void* bits = nullptr;
		HDC dc = CreateCompatibleDC(nullptr);
		HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
		if (!dc || !bmp || !bits) {
			if (bmp) DeleteObject(bmp);
			if (dc) DeleteDC(dc);
			return;
		}
		HGDIOBJ oldBmp = SelectObject(dc, bmp);
		std::copy(px.begin(), px.end(), static_cast<uint8_t*>(bits));

		const COLORREF color = palette[hash % (sizeof(palette) / sizeof(palette[0]))];
		HBRUSH brush = CreateSolidBrush(color);
		HPEN pen = CreatePen(PS_SOLID, 2, RGB(GetRValue(color) / 2, GetGValue(color) / 2, GetBValue(color) / 2));
		HGDIOBJ oldBrush = SelectObject(dc, brush);
		HGDIOBJ oldPen = SelectObject(dc, pen);
		RoundRect(dc, 6, 6, size - 6, size - 6, 22, 22);

		const std::string text = Initials(name);
		HFONT font = CreateFontA(text.size() > 1 ? -36 : -46, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, "Arial");
		HGDIOBJ oldFont = SelectObject(dc, font);
		SetBkMode(dc, TRANSPARENT);
		SetTextColor(dc, RGB(255, 255, 255));
		RECT rc = { 0, 0, size, size };
		DrawTextA(dc, text.c_str(), -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		GdiFlush();

		const uint8_t* p = static_cast<const uint8_t*>(bits);
		for (size_t i = 0; i < px.size(); i += 4) { px[i] = p[i]; px[i + 1] = p[i + 1]; px[i + 2] = p[i + 2]; px[i + 3] = 255; }

		SelectObject(dc, oldFont);
		SelectObject(dc, oldPen);
		SelectObject(dc, oldBrush);
		SelectObject(dc, oldBmp);
		DeleteObject(font);
		DeleteObject(pen);
		DeleteObject(brush);
		DeleteObject(bmp);
		DeleteDC(dc);
	}

	bool SavePng(IWICImagingFactory* wic, const std::string& file, Pixels& px)
	{
		IWICStream* stream = nullptr;
		IWICBitmapEncoder* encoder = nullptr;
		IWICBitmapFrameEncode* frame = nullptr;
		IPropertyBag2* props = nullptr;
		IWICBitmap* bitmap = nullptr;
		const UINT size = StationLogo::kSize;

		const std::wstring path = Wide(file);
		const bool ok =
			SUCCEEDED(wic->CreateBitmapFromMemory(size, size, GUID_WICPixelFormat32bppBGRA, size * 4, static_cast<UINT>(px.size()), px.data(), &bitmap)) &&
			SUCCEEDED(wic->CreateStream(&stream)) &&
			SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
			SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
			SUCCEEDED(encoder->Initialize(stream, WICBitmapEncoderNoCache)) &&
			SUCCEEDED(encoder->CreateNewFrame(&frame, &props)) &&
			SUCCEEDED(frame->Initialize(props)) &&
			SUCCEEDED(frame->SetSize(size, size)) &&
			SUCCEEDED(frame->WriteSource(bitmap, nullptr)) &&
			SUCCEEDED(frame->Commit()) &&
			SUCCEEDED(encoder->Commit());

		SafeRelease(props);
		SafeRelease(frame);
		SafeRelease(encoder);
		SafeRelease(stream);
		SafeRelease(bitmap);
		return ok;
	}

	cIGZBuffer* LoadWithGimex(const std::string& file)
	{
		cIGZCOM* com = GZCOM();
		void* factory = nullptr;
		if (!com || !com->GetClassObject(kGZCLSID_GimexFactory, kGZIID_GimexFactory, &factory) || !factory) return nullptr;

		cIGZBuffer* buffer = nullptr;
		auto load = reinterpret_cast<GimexLoadFn>((*reinterpret_cast<uintptr_t**>(factory))[kGimexSlotLoadFromFileCreate]);
		if (!load(factory, nullptr, cRZBaseString(file.c_str()), &buffer, kColorTypeR8G8B8)) buffer = nullptr;
		ReleaseUnknown(factory);
		return buffer;
	}
}

std::string StationLogo::FindImage(const std::string& stationDir)
{
	// The station folder first, then its Music subfolder, where the game keeps the
	// songs of its own stations (Radio\Stations\Mayor\Music\, ...Region\Music\).
	std::string image = FindImageIn(stationDir);
	if (image.empty()) image = FindImageIn(stationDir + "Music\\");
	return image;
}

std::string StationLogo::FindImageIn(const std::string& stationDir)
{
	if (GetFileAttributesA((stationDir + "logo.png").c_str()) != INVALID_FILE_ATTRIBUTES) return stationDir + "logo.png";
	for (const char* pattern : { "*.png", "*.jpg", "*.jpeg", "*.bmp", "*.gif" }) {
		WIN32_FIND_DATAA fd;
		HANDLE h = FindFirstFileA((stationDir + pattern).c_str(), &fd);
		if (h == INVALID_HANDLE_VALUE) continue;
		std::string found;
		do {
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { found = fd.cFileName; break; }
		} while (FindNextFileA(h, &fd));
		FindClose(h);
		if (!found.empty()) return stationDir + found;
	}
	return std::string();
}

void StationLogo::Prepare(const std::string& key, const std::string& image, const std::string& name, const std::vector<uint8_t>* imageBytes)
{
	ComScope com;
	IWICImagingFactory* wic = nullptr;
	if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, reinterpret_cast<void**>(&wic)))) {
		Logger::Write("Logos disabled: Windows Imaging Component not available");
		return;
	}

	Pixels px = Background();
	const bool haveBytes = imageBytes && !imageBytes->empty();
	if (haveBytes ? !DrawImage(wic, std::string(), imageBytes, px) : (image.empty() || !DrawImage(wic, image, nullptr, px))) {
		if (haveBytes) Logger::Write("Cannot read the logo inside the station pack of '%s': using the default logo", name.c_str());
		else if (!image.empty()) Logger::Write("Cannot read the logo %s: using the default logo", image.c_str());
		px = Background();
		DrawDefault(name, px);
	}

	const std::string png = CacheDirectory() + KeyFileName(key);
	if (SavePng(wic, png, px)) {
		Logo& logo = g_logos[key];
		if (logo.buffer) { logo.buffer->Release(); logo.buffer = nullptr; }
		logo.png = png;
	}
	else {
		Logger::Write("Cannot write the logo cache %s", png.c_str());
	}
	wic->Release();
}

bool StationLogo::Show(cIGZWin* parent, uint32_t bmpWindowID, const std::string& key)
{
	auto it = g_logos.find(key);
	if (!parent || it == g_logos.end()) return false;
	Logo& logo = it->second;
	if (!logo.buffer) {
		logo.buffer = LoadWithGimex(logo.png);
		if (!logo.buffer) {
			Logger::Write("Gimex could not load %s", logo.png.c_str());
			return false;
		}
	}

	void* bmp = nullptr;
	if (!parent->GetChildAsRecursive(bmpWindowID, kGZIID_cIGZWinBMP, &bmp) || !bmp) return false;
	uintptr_t* vt = *reinterpret_cast<uintptr_t**>(bmp);
	const bool supported = vt[kWinBMPSlotSetImage] == kWinBMPSetImageAddr;
	if (supported) reinterpret_cast<SetImageFn>(vt[kWinBMPSlotSetImage])(bmp, nullptr, logo.buffer);
	ReleaseUnknown(bmp);
	return supported;
}

void StationLogo::Shutdown()
{
	for (auto& entry : g_logos) {
		if (entry.second.buffer) entry.second.buffer->Release();
		entry.second.buffer = nullptr;
	}
	g_logos.clear();
}
