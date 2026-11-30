#include "Logger.h"
#include <windows.h>
#include <cstdarg>
#include <cstdio>

namespace
{
	std::string g_path;
	bool g_debug = false;

	void WriteLine(const char* format, va_list args)
	{
		if (g_path.empty()) return;
		FILE* f = std::fopen(g_path.c_str(), "a");
		if (!f) return;

		SYSTEMTIME t;
		GetLocalTime(&t);
		std::fprintf(f, "[%02u:%02u:%02u] ", t.wHour, t.wMinute, t.wSecond);
		std::vfprintf(f, format, args);
		std::fputc('\n', f);
		std::fclose(f);
	}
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
	va_list args;
	va_start(args, format);
	WriteLine(format, args);
	va_end(args);
}

void Logger::Debug(const char* format, ...)
{
	if (!g_debug) return;
	va_list args;
	va_start(args, format);
	WriteLine(format, args);
	va_end(args);
}

void Logger::SetDebug(bool enabled)
{
	g_debug = enabled;
}

bool Logger::IsDebug()
{
	return g_debug;
}
