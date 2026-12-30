#include "miravelle/shared/Log.h"

#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#include <chrono>
#include <memory>
#include <vector>

namespace mv::log {

void Init(const std::string& appName)
{
    std::vector<spdlog::sink_ptr> sinks;

    auto console = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
    console->set_pattern("%^[%H:%M:%S.%e] [%n] [%l]%$ %v");
    sinks.push_back(console);

    try {
        spdlog::sink_ptr file;
        if (appName == "client") {
            // Private troubleshooting logs. Never included in the shareable diagnostic report.
            file = std::make_shared<spdlog::sinks::rotating_file_sink_mt>("logs/client.log", 1024 * 1024, 4, true);
        } else {
            file = std::make_shared<spdlog::sinks::basic_file_sink_mt>("logs/" + appName + ".log", true);
        }
        file->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%n] [%l] %v");
        sinks.push_back(file);
    } catch (const spdlog::spdlog_ex&) {
        // A missing log file should never stop the game from running; the console still works.
    }

    auto logger = std::make_shared<spdlog::logger>(appName, sinks.begin(), sinks.end());
#ifndef NDEBUG
    logger->set_level(spdlog::level::debug);
#else
    logger->set_level(spdlog::level::info);
#endif
    logger->flush_on(spdlog::level::warn);

    spdlog::set_default_logger(logger);

    // Write buffered lines to disk at least once a second, so a crash loses almost nothing.
    spdlog::flush_every(std::chrono::seconds(1));
}

void Shutdown()
{
    spdlog::shutdown();
}

} // namespace mv::log
