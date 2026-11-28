#pragma once
#include <string>

namespace Logger
{
	void Init(const std::string& path);
	void Write(const char* format, ...);
}
