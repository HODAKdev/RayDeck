// Built with /utf-8 (set for this file in rayui.vcxproj), the fmt library inside spdlog needs it
#include "core/log.h"

#include "spdlog/spdlog.h"
#include "spdlog/sinks/stdout_color_sinks.h"

#include <memory>
#include <stdio.h>
#include <stdlib.h>

namespace {

std::shared_ptr<spdlog::sinks::stdout_color_sink_mt> gSink;

// Levels of raylib (TraceLogLevel in raylib.h, which cannot be included here)
enum { RL_TRACE = 1, RL_DEBUG, RL_INFO, RL_WARNING, RL_ERROR, RL_FATAL };

// Level of a message from raylib in the numbers of spdlog, the library that writes the log.
spdlog::level::level_enum ToSpdlog(int level)
{
    switch (level)
    {
    case RL_TRACE:   return spdlog::level::trace;
    case RL_DEBUG:   return spdlog::level::debug;
    case RL_WARNING: return spdlog::level::warn;
    case RL_ERROR:   return spdlog::level::err;
    case RL_FATAL:   return spdlog::level::critical;
    default:         return spdlog::level::info;
    }
}

} // namespace

// Starts the log in the console. "pattern" is how one line looks, see log.h.
void LogInit(const char* pattern)
{
    gSink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();     // _mt: also used by the download threads
    auto logger = std::make_shared<spdlog::logger>("raydeck", gSink);
    logger->set_level(spdlog::level::trace);        // raylib already filters (SetTraceLogLevel)
    logger->set_pattern(pattern);
    logger->flush_on(spdlog::level::warn);
    spdlog::set_default_logger(logger);
}

// Color of the messages of one level in the console.
void LogSetColor(int level, LogColor color)
{
    if (gSink) gSink->set_color(ToSpdlog(level), (unsigned short)color);
}

// raylib calls this for each of its messages, so they look the same as ours. After a fatal error the program
// ends here.
void LogRaylib(int level, const char* text, va_list args)
{
    char message[1024];
    vsnprintf(message, sizeof(message), text, args);
    spdlog::default_logger_raw()->log(ToSpdlog(level), spdlog::string_view_t(message));

    // Without a callback raylib ends the program itself after a fatal error
    if (level == RL_FATAL) { spdlog::shutdown(); exit(EXIT_FAILURE); }
}
