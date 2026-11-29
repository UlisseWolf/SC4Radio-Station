#include "Logger.h"
#include <windows.h>
#include <cstdarg>
#include <cstdio>

namespace
{
	std::string g_path;
}

void Logger::Init(const std::string& path)
{
	g_path = path;
	if (FILE* f = std::fopen(g_path.c_str(), "w")) {
		std::fputs("SC4Radio-Station log\n", f);
		std::fclose(f);
	}
}

void Logger::Write(const char* format, ...)
{
	if (g_path.empty()) return;
	FILE* f = std::fopen(g_path.c_str(), "a");
	if (!f) return;

	SYSTEMTIME t;
	GetLocalTime(&t);
	std::fprintf(f, "[%02u:%02u:%02u] ", t.wHour, t.wMinute, t.wSecond);

	va_list args;
	va_start(args, format);
	std::vfprintf(f, format, args);
	va_end(args);

	std::fputc('\n', f);
	std::fclose(f);
}
