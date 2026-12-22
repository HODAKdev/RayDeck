#pragma once

// Console log through spdlog (include/spdlog, header-only). All messages of raylib and of the
// launcher (TraceLog) end up here. The look is chosen in main.cpp: LogInit + LogSetColor.
// spdlog includes windows.h, which clashes with raylib.h, so it is used only inside log.cpp.

#include <stdarg.h>

enum LogColor
{
    LOGC_GRAY   = 8,        // The color numbers of the Windows console
    LOGC_BLUE   = 9,
    LOGC_GREEN  = 10,
    LOGC_CYAN   = 11,
    LOGC_RED    = 12,
    LOGC_PURPLE = 13,
    LOGC_YELLOW = 14,
    LOGC_WHITE  = 15
};

// Call first in main(). pattern: %H:%M:%S = time, %e = milliseconds, %l = level, %v = message,
// %^ ... %$ = the colored part (https://github.com/gabime/spdlog/wiki/Custom-formatting)
void LogInit(const char* pattern);

// Color of a level; level = LOG_TRACE ... LOG_FATAL of raylib
void LogSetColor(int level, LogColor color);

// For SetTraceLogCallback() of raylib
void LogRaylib(int level, const char* text, va_list args);
