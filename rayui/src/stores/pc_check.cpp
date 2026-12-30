#include "stores/pc_check.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace {

// Small words of letters, digits and dots: "Intel(R) Core(TM) i5-9300H" -> intel, r, core, tm, i5, 9300h
std::vector<std::string> Words(const std::string& s)
{
    std::vector<std::string> out;
    std::string word;
    for (size_t i = 0; i <= s.size(); i++)
    {
        unsigned char c = i < s.size() ? (unsigned char)s[i] : ' ';
        bool dot = c == '.' && !word.empty() && isdigit((unsigned char)word.back()) && i + 1 < s.size() && isdigit((unsigned char)s[i + 1]);
        if (c < 128 && (isalnum(c) || dot)) { word += (char)tolower(c); continue; }
        if (!word.empty()) out.push_back(word);
        word.clear();
    }
    return out;
}

// Text in small letters, for comparing.
std::string Lower(const std::string& s)
{
    std::string out;
    for (char c : s) out += (char)tolower((unsigned char)c);
    return out;
}

// Is "part" somewhere in the text?
bool Has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

// Is the text only a number?
bool AllDigits(const std::string& s)
{
    for (char c : s) if (!isdigit((unsigned char)c)) return false;
    return !s.empty();
}

// First size in the text in GB: "4 GB RAM", "500MB available space". 0 = none
double SizeGB(const std::string& text)
{
    const std::vector<std::string> w = Words(text);
    for (size_t i = 0; i < w.size(); i++)
    {
        if (!isdigit((unsigned char)w[i][0])) continue;
        char*       end = nullptr;
        double      number = strtod(w[i].c_str(), &end);
        std::string unit = *end ? end : i + 1 < w.size() ? w[i + 1] : "";
        if (unit == "tb") return number * 1024.0;
        if (unit == "gb" || unit == "gigabytes") return number;
        if (unit == "mb") return number / 1024.0;
    }
    return 0.0;
}

// Oldest Windows named in the text as major * 10 + minor (7 = 61). 0 = none
int OldestWindows(const std::string& text)
{
    static const struct { const char* name; int version; } kNames[] = {
        { "2000", 50 }, { "xp", 51 }, { "vista", 60 }, { "7", 61 }, { "8", 62 }, { "8.1", 63 }, { "10", 100 }, { "11", 110 } };
    int  oldest = 0;
    bool windows = false;
    for (std::string w : Words(text))
    {
        if (w.compare(0, 7, "windows") == 0)  { windows = true; w.erase(0, 7); }
        else if (w.compare(0, 3, "win") == 0) { windows = true; w.erase(0, 3); }
        if (!windows) continue;
        if (w == "version" || w == "build") windows = false;            // "Windows 10 version 20H2"
        for (const auto& n : kNames) if (w == n.name && (oldest == 0 || n.version < oldest)) oldest = n.version;
    }
    return oldest;
}

// ------------------------------------------------------------------------------------
// Processors: only against models of the same maker
// ------------------------------------------------------------------------------------
struct Cpu
{
    bool intel = false;
    int  tier = 0;          // i5 / Ryzen 5 = 5
    int  gen = 0;           // i5-9300H = 9, Ryzen 5 3600 = 3. 0 = only "Intel i5"
    int  model = 0;         // The number
    bool laptop = false;
    bool lowPower = false;  // U, G, Y: thin laptops
};

// "i5-9300H", "Ryzen 7 2700X"
std::vector<Cpu> ParseCpus(const std::string& text)
{
    std::vector<Cpu> list;
    const std::vector<std::string> w = Words(text);
    for (size_t i = 0; i < w.size(); i++)
    {
        Cpu c;
        std::string number;
        size_t      next = i + 1;
        if (w[i].size() >= 2 && w[i][0] == 'i' && strchr("3579", w[i][1]) && (w[i].size() == 2 || isdigit((unsigned char)w[i][2])))
        {
            c.intel = true;
            c.tier = w[i][1] - '0';
            if (w[i].size() > 2) { number = w[i].substr(2); next = i; }     // "i52500k"
        }
        else if (w[i] == "ryzen" && i + 1 < w.size() && w[i + 1].size() == 1 && strchr("3579", w[i + 1][0]))
        {
            c.tier = w[i + 1][0] - '0';
            next = i + 2;
        }
        else continue;

        if (number.empty() && next < w.size()) number = w[next];
        size_t digits = 0;
        while (digits < number.size() && isdigit((unsigned char)number[digits])) digits++;
        if (digits >= 3 && digits <= 5)
        {
            c.model = atoi(number.substr(0, digits).c_str());
            const std::string suffix = number.substr(digits);
            if (!c.intel)         c.gen = digits == 4 ? c.model / 1000 : 0;
            else if (digits == 3) c.gen = 1;                                // i5-650
            else if (digits == 5) c.gen = c.model / 1000;
            else                  c.gen = c.model / 1000 == 1 ? c.model / 100 : c.model / 1000;     // i7-1165G7 / i5-9300H
            c.laptop = Has(suffix, "h") || Has(suffix, "u") || Has(suffix, "m") || Has(suffix, "y") || Has(suffix, "g") ||
                (!c.intel && suffix.compare(0, 1, "h") == 0);
            if (!c.intel && suffix == "g") c.laptop = false;                // Desktop with graphics
            c.lowPower = c.laptop && !Has(suffix, "h");
        }
        list.push_back(c);
    }
    return list;
}

// Is the processor of the computer good enough for the needed one? Only an estimate by generation and class.
HwMatch CompareCpu(const Cpu& pc, int cores, const Cpu& need)
{
    if (need.gen == 0) return pc.tier >= need.tier && cores >= 4 ? HW_OK : HW_CLOSE;
    if (pc.gen == need.gen && pc.model == need.model && pc.laptop == need.laptop) return HW_OK;

    // A new generation is not always faster than the fast models of the one before: some distance is needed
    // (more for a laptop), and at least as many cores as these models usually have
    const int  lead = pc.gen - need.gen;
    const int  needLead = need.laptop || !pc.laptop ? 2 : pc.lowPower ? 5 : 3;
    const int  needCores = need.laptop || need.tier < 5 ? 4 : need.intel ? (need.gen < 8 ? 4 : need.gen > 8 && need.tier >= 7 ? 8 : 6) : need.tier >= 7 ? 8 : 6;
    if (pc.tier >= need.tier && cores >= needCores && lead >= needLead) return HW_OK;
    if (!pc.laptop && lead == 0 && pc.tier >= need.tier && pc.model > need.model) return HW_OK;
    // Much newer: faster than a higher model too (i5-9300H > i7-3770)
    if (need.intel && cores >= needCores && lead >= (!pc.laptop ? 5 : pc.lowPower ? 8 : 6)) return HW_OK;
    if (!pc.laptop && !need.laptop && pc.tier < need.tier && lead <= 0) return HW_LOW;
    if (pc.tier <= need.tier && !need.laptop && lead <= (pc.laptop ? -1 : -2)) return HW_LOW;
    if (pc.tier <= need.tier && lead <= -3) return HW_LOW;
    if (pc.tier <= need.tier && lead == 0 && pc.laptop && !need.laptop) return HW_LOW;
    return HW_CLOSE;
}

// Finds the processors in the text of the requirements and compares them with ours.
HwMatch CheckCpu(const std::string& text, const PcSpecs& pc)
{
    const std::vector<Cpu> mine = ParseCpus(pc.cpu);
    if (mine.empty() || mine[0].gen == 0) return HW_UNKNOWN;
    const std::string low = Lower(text);
    if (Has(low, " gen") || Has(low, "generation")) return HW_UNKNOWN;     // "8th gen Intel i5"

    // Several models of one maker: one of them is enough
    int  count = 0, lower = 0, others = 0;
    for (const Cpu& need : ParseCpus(text))
    {
        if (need.intel != mine[0].intel) { others++; continue; }
        HwMatch m = CompareCpu(mine[0], pc.cores, need);
        if (m == HW_OK) return HW_OK;
        count++;
        if (m == HW_LOW) lower++;
    }
    if (count > 0) return lower == count ? HW_LOW : HW_CLOSE;
    if (others > 0) return HW_UNKNOWN;

    // Only old names or a number of cores: any four cores of the last ten years are enough
    const bool modern = pc.cores >= 4 && (mine[0].intel ? mine[0].gen >= 6 : true);
    static const char* const kNewer[] = { "xeon", "ultra", "ryzen", "threadripper", "six", "hexa", "octa", "eight", "6 core", "6-core", "8 core", "8-core" };
    for (const char* n : kNewer) if (Has(low, n)) return HW_UNKNOWN;
    const std::vector<std::string> w = Words(text);
    for (size_t i = 0; i < w.size(); i++)
    {
        char*  end = nullptr;
        double ghz = strtod(w[i].c_str(), &end);
        if ((!strcmp(end, "ghz") || (!*end && i + 1 < w.size() && w[i + 1] == "ghz")) && ghz > 3.5) return HW_UNKNOWN;
    }
    static const char* const kOld[] = { "core 2", "core2", "dual core", "dual-core", "quad core", "quad-core", "pentium", "celeron", "athlon", "phenom" };
    if (modern) for (const char* o : kOld) if (Has(low, o)) return HW_OK;
    return HW_UNKNOWN;
}

// ------------------------------------------------------------------------------------
// Graphics cards: only against models of the same maker
// ------------------------------------------------------------------------------------

// GeForce number to a rough speed: a new generation is about as fast as the next higher model of the one
// before (GTX 960 ~ GTX 770), so every generation adds to the model number. -1 = not a GeForce number
int GeForceLevel(const std::string& digits, bool faster)
{
    const int n = atoi(digits.c_str());
    if (digits.size() == 3 && n % 5 == 0)
    {
        static const int kGen[] = { 0, 0, -10, -5, 0, 5, 15, 20, 25, 30 };      // GeForce 200 ... 900
        return n >= 200 ? n % 100 + kGen[n / 100] + (faster ? 4 : 0) : -1;
    }
    if (digits.size() != 4) return -1;
    if ((n / 1000 == 8 || n / 1000 == 9) && n % 100 == 0) return 0;             // GeForce 8800, 9600
    static const struct { int gen, add; } kGen[] = { { 10, 45 }, { 16, 50 }, { 20, 55 }, { 30, 65 }, { 40, 75 }, { 50, 80 } };
    for (const auto& g : kGen)
        if (n / 100 == g.gen && n % 100 >= 10 && n % 10 == 0) return n % 100 + g.add + (faster ? 4 : 0);
    return -1;
}

// Levels of all GeForce cards in the text: "GeForce GTX 1660/1060", "Nvidia 450 GTS"
struct GeForce { int level; std::string model; };
// Finds all GeForce cards in a text, with their series and class.
std::vector<GeForce> GeForceLevels(const std::string& text)
{
    std::vector<GeForce> levels;
    const std::vector<std::string> w = Words(text);
    bool nvidia = false;
    for (size_t i = 0; i < w.size(); i++)
    {
        static const char* const kOther[] = { "amd", "ati", "radeon", "rx", "hd", "r9", "r7", "vega", "intel", "arc", "driver", "drivers", "directx", "version" };
        for (const char* o : kOther) if (w[i] == o) nvidia = false;
        std::string token = w[i];
        static const char* const kNvidia[] = { "nvidia", "geforce", "gtx", "rtx", "gts", "gt" };
        for (const char* n : kNvidia)
            if (token.compare(0, strlen(n), n) == 0 && (token.size() == strlen(n) || isdigit((unsigned char)token[strlen(n)])))
            {
                nvidia = true;
                token.erase(0, strlen(n));
                break;
            }
        if (!nvidia) continue;
        size_t digits = 0;
        while (digits < token.size() && isdigit((unsigned char)token[digits])) digits++;
        const std::string next = i + 1 < w.size() ? w[i + 1] : "";
        std::string suffix = token.substr(digits);
        if (suffix.empty() && (next == "mb" || next == "gb")) continue;         // Its memory
        if (suffix.empty() && (next == "ti" || next == "super" || next == "m")) suffix = next;
        if (digits == 0 || (!suffix.empty() && suffix != "ti" && suffix != "super" && suffix != "s" && suffix != "m")) continue;
        const int level = GeForceLevel(token.substr(0, digits), suffix == "ti" || suffix == "super" || suffix == "s");
        if (level != -1) levels.push_back(GeForce{ suffix == "m" ? level - 15 : level, token.substr(0, digits) + suffix });
    }
    return levels;
}

// Radeon RX 5000 and newer: the number without the generation, 6700 = 700. 0 = another card
int NewRadeon(const std::string& text, int& gen)
{
    const std::vector<std::string> w = Words(text);
    for (size_t i = 0; i + 1 < w.size(); i++)
    {
        const std::string number = w[i + 1].substr(0, 4);
        if (w[i] != "rx" || number.size() != 4 || !AllDigits(number)) continue;
        int n = atoi(number.c_str());
        gen = n / 1000;
        return gen >= 5 ? n % 1000 : 0;
    }
    return 0;
}

// The same model of a newer generation is faster: GTX 1650 > GTX 1050 Ti. The Ti and Super cards from 60 up
// are too fast for that (RTX 4060 ~ RTX 3060 Ti), those are left to the levels
bool NewerSameModel(const GeForce& pc, const GeForce& need)
{
    const int a = atoi(pc.model.c_str()), b = atoi(need.model.c_str());
    const bool plain = AllDigits(need.model);
    return a / 100 > b / 100 && a % 100 == b % 100 && (plain || b % 100 <= 50);
}

// Compares the graphics card, unknown = the text has no card that can be compared.
HwMatch CheckGpu(const std::string& text, const PcSpecs& pc)
{
    const std::string low = Lower(text);
    const std::vector<GeForce> needed = GeForceLevels(text);
    HwMatch result = HW_UNKNOWN;
    for (const std::string& gpu : pc.gpus)
    {
        const std::vector<GeForce> mine = GeForceLevels(gpu);
        if (!mine.empty())
        {
            const std::string name = Lower(gpu);
            const bool laptop = Has(name, "laptop") || Has(name, "max-q");
            const int  level = mine[0].level - (laptop ? 5 : 0);
            if (needed.empty())
            {
                // "Intel HD Graphics 4000": any newer card is faster
                if (level >= 80 && Has(low, "intel hd") && !Has(low, "not support")) return HW_OK;
                continue;
            }
            bool lower = true;                      // Several models: one of them is enough
            for (const GeForce& n : needed)
            {
                if (level >= n.level + 10 || (!laptop && (n.model == mine[0].model || NewerSameModel(mine[0], n)))) return HW_OK;
                if (level > n.level - 10) lower = false;
            }
            result = lower ? HW_LOW : HW_CLOSE;
        }
        int gen = 0, needGen = 0;
        const int radeon = NewRadeon(gpu, gen);
        if (radeon > 0)
        {
            const int need = NewRadeon(text, needGen);
            if (need > 0 && radeon >= need && gen >= needGen) return HW_OK;
            if (need > 0) result = radeon <= need && gen <= needGen ? HW_LOW : HW_CLOSE;
            if (need == 0 && radeon >= 600 && (Has(low, "radeon hd") || Has(low, "r9 ") || Has(low, "r7 ") || Has(low, "rx 4") || Has(low, "rx 5"))) return HW_OK;
        }
    }
    return result;
}

// One line of the requirements: chooses how to compare it by its name (OS, Memory, Storage...).
HwMatch Check(const std::string& label, const std::string& text, const PcSpecs& pc, bool installed)
{
    if (text.empty()) return HW_UNKNOWN;
    if (label == "OS")
    {
        const int need = OldestWindows(text);
        return need == 0 || pc.windows == 0 ? HW_UNKNOWN : pc.windows >= need ? HW_OK : HW_LOW;
    }
    if (label == "General")                         // This launcher is a 64-bit program itself
        return Has(Lower(text), "requires a 64-bit processor") ? HW_OK : HW_UNKNOWN;
    if (label == "Memory")
    {
        const double need = SizeGB(text);
        return need <= 0.0 || pc.memoryGB <= 0.0 ? HW_UNKNOWN : pc.memoryGB >= need - 0.1 ? HW_OK : HW_LOW;
    }
    if (label == "Storage" || label == "Hard Drive")
    {
        const double need = SizeGB(text);
        if (need <= 0.0) return HW_UNKNOWN;
        if (installed) return HW_OK;
        return pc.freeDiskGB <= 0.0 ? HW_UNKNOWN : pc.freeDiskGB >= need ? HW_OK : HW_LOW;
    }
    if (label == "DirectX")
    {
        for (const std::string& w : Words(text))
            if (isdigit((unsigned char)w[0])) return pc.directX >= atoi(w.c_str()) ? HW_OK : HW_UNKNOWN;
        return HW_UNKNOWN;
    }
    if (label == "Processor") return CheckCpu(text, pc);
    if (label == "Graphics" || label == "Video Card") return CheckGpu(text, pc);
    return HW_UNKNOWN;
}

} // namespace

// Fills in for every line whether the computer meets the minimum and recommended values.
void CheckRequirements(std::vector<GameRequirement>& rows, const PcSpecs& pc, bool installed)
{
    for (GameRequirement& r : rows)
    {
        r.minimumMatch = Check(r.label, r.minimum, pc, installed);
        r.recommendedMatch = Check(r.label, r.recommended, pc, installed);
    }
}
