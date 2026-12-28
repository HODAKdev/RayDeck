#pragma once

#include <time.h>

// Current local date and time
struct tm GetLocalTime(void);

// Formats the clock as "14:35" (24-hour) or "2:35 PM" (12-hour)
const char* FormatClock(const struct tm* t, bool use24h);

// Formats the date as "Sat 5 Dec 2026"
const char* FormatDate(const struct tm* t);
const char* FormatDay(const struct tm* t);       // "5 Dec 2025"

const char* FormatWeekday(const struct tm* t);   // "Saturday"

// Formats seconds as "12h 05m"
const char* FormatPlaytime(float seconds);
