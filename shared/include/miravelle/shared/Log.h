#pragma once

// Header-only spdlog includes windows.h. Keep its legacy macros out of callers.
#ifdef _WIN32
#pragma push_macro("near")
#pragma push_macro("far")
#pragma push_macro("small")
#endif
#include <spdlog/spdlog.h>
#ifdef _WIN32
#pragma pop_macro("small")
#pragma pop_macro("far")
#pragma pop_macro("near")
#endif

#include <string>

namespace mv::log {

// Sets up the default logger: coloured console output plus a file in logs/<appName>.log.
// Call once at program start, before any logging.
void Init(const std::string& appName);

// Flushes and tears down all loggers. Call once before the program exits.
void Shutdown();

} // namespace mv::log

// Short logging macros used across the codebase.
#define MV_TRACE(...) ::spdlog::trace(__VA_ARGS__)
#define MV_DEBUG(...) ::spdlog::debug(__VA_ARGS__)
#define MV_INFO(...)  ::spdlog::info(__VA_ARGS__)
#define MV_WARN(...)  ::spdlog::warn(__VA_ARGS__)
#define MV_ERROR(...) ::spdlog::error(__VA_ARGS__)
#define MV_FATAL(...) ::spdlog::critical(__VA_ARGS__)
