#include "util/timeutil.h"
#include "ui/language.h"

#include "raylib.h"

struct tm GetLocalTime(void)
{
    time_t now = ::time(NULL);
    struct tm t;
#ifdef _MSC_VER
    localtime_s(&t, &now);
#else
    t = *localtime(&now);
#endif
    return t;
}

const char* FormatClock(const struct tm* t, bool use24h)
{
    if (use24h) return TextFormat("%02d:%02d", t->tm_hour, t->tm_min);

    int hour12 = t->tm_hour % 12;
    if (hour12 == 0) hour12 = 12;
    return TextFormat("%d:%02d %s", hour12, t->tm_min, (t->tm_hour < 12) ? "AM" : "PM");
}

const char* FormatDay(const struct tm* t)
{
    static const char* months[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    return TextFormat("%d %s %d", t->tm_mday, Tr(months[t->tm_mon]), t->tm_year + 1900);
}

const char* FormatDate(const struct tm* t)
{
    static const char* days[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    return TextFormat("%s %s", Tr(days[t->tm_wday]), FormatDay(t));
}

const char* FormatWeekday(const struct tm* t)
{
    static const char* days[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
    return Tr(days[t->tm_wday]);
}

const char* FormatPlaytime(float seconds)
{
    int total = (int)seconds;
    int hours = total / 3600;
    int minutes = (total % 3600) / 60;
    if (hours == 0) return TextFormat(Tr("%dm"), minutes);      // "47m" instead of "0h 47m"
    return TextFormat(Tr("%dh %dm"), hours, minutes);           // "10h 1m" (no leading zero)
}
