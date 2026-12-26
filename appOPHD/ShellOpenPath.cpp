#include "ShellOpenPath.h"

#include <string_view>
#include <cstdlib>
#include <tuple>

#if defined(__EMSCRIPTEN__)
	#include <emscripten.h>
#elif defined(_WIN32)
	#define WIN32_LEAN_AND_MEAN
	#include <windows.h>
	#include <shellapi.h>
#endif


namespace
{
	#if defined(__EMSCRIPTEN__) || defined(_WIN32)
	#elif defined(__APPLE__)
		constexpr const std::string_view ShellOpenCommand{"open"};
	#elif defined(__linux__) || defined(__FreeBSD__)
		constexpr const std::string_view ShellOpenCommand{"xdg-open"};
	#else
		#pragma message("Constant `ShellOpenCommand` not defined for the current platform.")
	#endif
}


void shellOpenPath(const std::string& path)
{
	#if defined(__EMSCRIPTEN__)
		if (path.starts_with("http://") || path.starts_with("https://"))
		{
			EM_ASM({
				window.open(UTF8ToString($0), '_blank', 'noopener,noreferrer');
			}, path.c_str());
		}
	#elif defined(_WIN32)
		std::ignore = ShellExecuteA(NULL, "explore", path.c_str(), NULL, NULL, SW_NORMAL);
	#else
		// Explicitly ignore implementation defined return value
		std::ignore = std::system((std::string{ShellOpenCommand} + " " + "\"" + path + "\"").c_str());
	#endif
}
