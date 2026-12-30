// Files: looks through the folders of the computer, in the style of the settings. Opened from Settings > Files.
// It starts with the folders of the user and the drives. ENTER opens a folder, on a file it shows the actions;
// "Back" goes to the folder before, from the first list to the settings. Next to the list is a panel with what is known
// about the highlighted file (also a small picture of it, see FILES_PREVIEW).
// F, X or the right button opens the actions of the highlighted row, the "..." button at the top those of the open
// folder. Copy, cut and paste use the clipboard of the system, "Delete" only moves to the Recycle Bin.
//
// Folders are read on a worker thread (a sleeping disk or a network drive can take seconds). The list on the
// screen stays until the new one is ready.

#include "screens/screens.h"
#include "core/storage.h"
#include "audio/sound.h"
#include "platform/platform.h"
#include "ui/layout.h"
#include "ui/language.h"
#include "ui/draw/menu_icons.h"
#include "ui/draw/ui.h"
#include "ui/widgets/keyboard.h"
#include "ui/widgets/rows.h"
#include "ui/widgets/small_keyboard.h"
#include "ui/widgets/toast.h"
#include "ui/widgets/topbar.h"
#include "util/timeutil.h"

#include <atomic>
#include <math.h>
#include <memory>
#include <stdio.h>
#include <string.h>
#include <string>
#include <thread>
#include <vector>

namespace {

const float  kRowGap = 12.0f, kHeaderH = SECTION_HEADER_H;      // Same as the settings list
constexpr float kPanelW = MENU_BOX_W, kPanelX = SCREEN_W - 60.0f - kPanelW, kPanelY = SETTINGS_LIST_TOP + SECTION_HEADER_H;     // As wide as the menus of the control center
const float  kPictureH = roundf(kPanelW * 9.0f / 16.0f);
constexpr float kListX = 120.0f, kListW = kPanelX - 60.0f - kListX;       // The rest is for the list, the scroll bar is in the gap
static_assert(kPanelW >= 220.0f, "MENU_BOX_W: the date and time do not fit in the panel");
static_assert(kListW >= 480.0f, "MENU_BOX_W: not enough room for the list of the files");
const int    kPage = 7;                 // Rows that PAGE UP / DOWN and LB / RB jump over
const double kSlow = 0.3;               // Seconds until "Loading..." is shown instead of the old list

enum Section { SEC_PLACES, SEC_DRIVES, SEC_FOLDER };

struct Item
{
    int         section = SEC_FOLDER;
    int         icon = MI_DOCUMENT;     // MenuIcon
    std::string name, sub, value;
    std::string path;
    bool        folder = false;
    // For the panel
    std::string kind;
    long long   created = 0, changed = 0;       // time_t, 0 = not known
    bool        still = false;          // Its file is not read: only on the internet, or a network drive that may not answer
    bool        drive = false;
    float       used = -1.0f;           // Drive: how full it is, 0..1
    std::string freeText;
};

// One folder on the way to the open one: "Back" returns to its row
struct Place
{
    std::string path;                   // "" = the first list
    std::string selName;                // Highlighted row, by its name: the folder may have changed since
    int         sel = 0;
    float       scroll = 0.0f;
};

// Reading of a folder. The thread has its own pointer to it, so it can be forgotten at any time
struct Job
{
    std::string            path;
    bool                   ok = false;
    std::vector<FileEntry> entries;
    std::vector<FilePlace> places;
    std::atomic<bool>      done{ false };
};

std::vector<Item>    gItems;
std::vector<Place>   gWay;              // Folders above the open one
Place                gNow;              // The open one (its sel and scroll change all the time)
std::shared_ptr<Job> gJob;              // Being read now
Place                gNext;             // ... for this place
enum Move { MOVE_IN, MOVE_BACK, MOVE_REFRESH };
Move                 gMove = MOVE_IN;
double               gJobStart = 0.0;
bool                 gHadFocus = true;  // The window

bool                 gMore = false;     // The "..." button at the top has the focus

// Can the "..." button be used here? Not in the first list, it is no real folder.
bool HasMore() { return !gNow.path.empty(); }       // The first list is no folder: nothing to paste into, no "..." button

// Menu with the actions, in the place of the panel
enum Action { ACT_OPEN, ACT_COPY, ACT_CUT, ACT_PASTE, ACT_RENAME, ACT_DELETE, ACT_NEW_FOLDER, ACT_PROPERTIES };
struct ActionItem { Action action; int icon; const char* label; };
bool  gMenuOpen = false;
bool  gMenuAtRow = false;               // Actions of the highlighted row, or of the open folder (under the "..." button)
float gMenuAnim = 0.0f;               // The panel goes as it comes
bool  gMenuBoxes = true;                // A box per row, or one window (Settings > Appearance > Control center > Menu style)
int   gMenuSel = 0;
float gAskTimer = 0.0f;                 // > 0: "Delete" was pressed once and asks

// Paste and delete can take long: on a worker thread, one at a time
struct Work
{
    Action            action = ACT_PASTE;
    std::string       folder, path, newName;
    FileResult        result = FILE_FAILED;
    std::atomic<bool> done{ false };
};
std::shared_ptr<Work> gWork;
std::string gSelectName;                // Row to highlight after the next reading: the new file

// Typing a name, instead of the list
bool        gTyping = false;
Action      gTypeFor = ACT_RENAME;      // Or ACT_NEW_FOLDER
std::string gTypePath;                  // What gets the name, or the folder the new one is made in
std::string gTypeOld, gTypeExt;         // The old name, and its ending (".jpg"): that one stays and is not typed
const float     kTypeW = 772.0f;        // As wide as the keyboard
const Rectangle kTypeBox = { (SCREEN_W - kTypeW) / 2.0f, 208.0f, kTypeW, 48.0f };
const float     kTypeKeysY = 304.0f;

// What the panel shows of the highlighted row, read on a worker thread too
struct Info
{
    std::string       path;
    bool              folder = false, picture = false, media = false;
    FileDetails       details;
    int               maxW = 0, maxH = 0;
    int               count = -1;       // Things in a folder
    bool              ok = false;       // There is a small picture
    FilePreview       preview;
    std::atomic<bool> done{ false };
};
std::shared_ptr<Info> gInfoJob;         // Only one at a time, also when the highlight moves on
std::string gInfoPath;                  // The panel is about this one
bool        gInfoKnown = false;
float       gInfoWait = 0.0f;
int         gInfoCount = -1, gFullW = 0, gFullH = 0;
double      gLength = 0.0;              // Seconds of a video or song
Texture2D   gPicture = {};
float       gPictureAnim = 0.0f;

// ----- What a file is -----

// Ending of a file name in small letters: "jpg", "" = it has none.
std::string Extension(const std::string& name)      // "jpg", "" = none
{
    const size_t dot = name.rfind('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 == name.size() || name.size() - dot > 8) return "";
    std::string ext = name.substr(dot + 1);
    for (char& c : ext) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return ext;
}

// Is the ending in the list? The list has a space before and after every word.
bool OneOf(const std::string& ext, const char* list)        // list: " jpg png "
{
    return !ext.empty() && std::string(list).find(" " + ext + " ") != std::string::npos;
}

// Files that would run something. They get the icon of a window.
bool IsProgram(const std::string& ext) { return OneOf(ext, " exe com bat cmd msi msix appx ps1 vbs vbe js jse wsf hta scr pif reg jar "); }

// Icon of a file by its ending. Add new endings to the lists here.
int FileIcon(const std::string& ext)
{
    if (OneOf(ext, " jpg jpeg png gif bmp webp tif tiff svg ico heic psd ")) return MI_IMAGE;
    if (OneOf(ext, " mp4 mkv avi mov webm wmv m4v mpg mpeg "))               return MI_PLAY;
    if (OneOf(ext, " mp3 wav flac ogg m4a aac wma opus mid "))               return MI_NOTE;
    if (OneOf(ext, " zip rar 7z gz tar xz cab iso "))                        return MI_CUBE;
    if (IsProgram(ext) || OneOf(ext, " lnk url "))                           return MI_WINDOW;
    if (OneOf(ext, " c cpp h hpp cs py html css json xml lua java sh "))     return MI_CODE;
    return MI_DOCUMENT;
}

// Size as text: "12 KB", "3.4 MB".
std::string SizeText(unsigned long long bytes)
{
    char text[32];
    const double kb = bytes / 1024.0;
    if (bytes < 1024)                  snprintf(text, sizeof(text), "%d B", (int)bytes);
    else if (kb < 1024.0)              snprintf(text, sizeof(text), "%.0f KB", kb);
    else if (kb < 1024.0 * 1024.0)     snprintf(text, sizeof(text), "%.1f MB", kb / 1024.0);
    else                               snprintf(text, sizeof(text), "%.1f GB", kb / (1024.0 * 1024.0));
    return text;
}

// ----- Reading -----

// Starts reading a folder on another thread, so the app does not stop on a slow drive. ShowRead shows it when
// it is done.
void StartReading(const Place& place, Move move)
{
    gNext = place;
    gMove = move;
    gJobStart = GetTime();
    gJob = std::make_shared<Job>();
    gJob->path = place.path;
    std::shared_ptr<Job> job = gJob;
    std::thread([job]
    {
        if (job->path.empty()) { job->places = GetFilePlaces(); job->ok = true; }
        else                   job->ok = ListFolder(job->path, job->entries);
        job->done = true;
    }).detach();
}

// Fills in the first list: folders of the user and drives.
void AddPlaces(const std::vector<FilePlace>& places)
{
    static const struct { const char* name; int icon; } kFolders[] = {      // FilePlaceKind
        { "Desktop", MI_MONITOR }, { "Downloads", MI_DOWNLOAD }, { "Documents", MI_DOCUMENT },
        { "Pictures", MI_IMAGE }, { "Music", MI_NOTE }, { "Videos", MI_PLAY },
    };
    for (const FilePlace& p : places)
    {
        Item item;
        item.path = p.path;
        item.folder = true;
        if (p.kind != PLACE_DRIVE)
        {
            item.section = SEC_PLACES;
            item.icon = kFolders[p.kind].icon;
            item.name = Tr(kFolders[p.kind].name);
            item.sub = p.path;
            item.kind = Tr("Folder");
        }
        else
        {
            item.section = SEC_DRIVES;
            item.drive = item.still = true;
            item.kind = p.totalGB > 0.0 ? Tr("Drive") : Tr("Network drive");
            item.icon = MI_DISK;
            item.name = (p.name.empty() ? Tr("Drive") : p.name) + " (" + p.path.substr(0, 2) + ")";
            char text[96];
            if (p.totalGB > 0.0)
            {
                snprintf(text, sizeof(text), Tr("%.1f GB free"), p.freeGB);
                item.sub = text;
                snprintf(text, sizeof(text), "%.0f GB", p.totalGB);
                item.value = text;
                item.used = (float)(1.0 - p.freeGB / p.totalGB);
                snprintf(text, sizeof(text), "%.1f GB", p.freeGB);
                item.freeText = text;
            }
            else item.sub = Tr("Network drive");
        }
        gItems.push_back(item);
    }
}

// Fills in the list with what was read from a folder.
void AddEntries(const std::string& folder, const std::vector<FileEntry>& entries)
{
    const std::string start = folder.back() == '\\' ? folder : folder + "\\";
    gItems.reserve(entries.size());
    for (const FileEntry& e : entries)
    {
        Item item;
        item.name = e.name;
        item.path = start + e.name;
        item.folder = e.folder;

        const std::string ext = e.folder ? "" : Extension(e.name);
        std::string kind = e.folder ? Tr("Folder") : ext.empty() ? Tr("File") : ext;
        if (!ext.empty()) for (char& c : kind) if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        struct tm day = {};
        const time_t changed = (time_t)e.changed;
        item.sub = localtime_s(&day, &changed) == 0 ? kind + "  -  " + FormatDay(&day) : kind;
        item.changed = e.changed;
        item.created = e.created;
        item.kind = kind;
        item.still = e.cloud;

        item.icon = e.folder ? MI_FOLDER : FileIcon(ext);
        if (!e.folder) item.value = SizeText(e.size);
        gItems.push_back(item);
    }
}

// The folder was read: it replaces the one on the screen
void ShowRead(App& app)
{
    std::shared_ptr<Job> job = gJob;
    gJob = nullptr;
    if (!job->ok)
    {
        if (gMove == MOVE_REFRESH) return;          // The old list stays
        PlayUiSound(SND_WARNING);
        ShowToast(app, TOAST_ERROR, 2.5f, "%s", Tr("This folder cannot be opened"));
        // Gone since (a drive was removed): further back. The first list always works
        if (gMove == MOVE_BACK && !gWay.empty()) { gWay.pop_back(); StartReading(gWay.empty() ? Place() : gWay.back(), MOVE_BACK); }
        return;
    }

    if (gMove == MOVE_IN && !job->path.empty()) gWay.push_back(gNow);
    if (gMove == MOVE_BACK && !gWay.empty())    gWay.pop_back();
    if (gMove == MOVE_REFRESH)                  gNext = gNow;       // It may have moved while it was read
    gNow = gNext;
    if (!gSelectName.empty()) gNow.selName = gSelectName;
    gSelectName.clear();
    if (!HasMore()) gMore = false;

    gItems.clear();
    if (job->path.empty()) AddPlaces(job->places);
    else                   AddEntries(job->path, job->entries);

    // The same row as before, also when there are new files above it
    const int count = (int)gItems.size();
    if (gNow.sel >= count) gNow.sel = count > 0 ? count - 1 : 0;
    if (!gNow.selName.empty() && count > 0 && gItems[gNow.sel].name != gNow.selName)
        for (int i = 0; i < count; i++) if (gItems[i].name == gNow.selName) { gNow.sel = i; break; }
    if (gMove != MOVE_REFRESH) app.fade = 1.0f;
    else if (gMenuAtRow && (count == 0 || gItems[gNow.sel].name != gNow.selName)) gMenuOpen = false;    // Its file is gone
}

// Show "Loading..."? Only when the reading takes longer, or it would flash with every folder.
bool ShowsLoading() { return gJob && gMove != MOVE_REFRESH && GetTime() - gJobStart > kSlow; }

// ----- Places of the rows -----

// Is this the first row of its section? Then a title is above it.
bool FirstOfSection(int i) { return i == 0 || gItems[i].section != gItems[i - 1].section; }

float RowTop(int i)         // In the list that is not scrolled
{
    const int titles = gItems[i].section == SEC_DRIVES && gItems[0].section != SEC_DRIVES ? 2 : 1;
    return SETTINGS_LIST_TOP + titles * kHeaderH + i * (SettingsRowH() + kRowGap);
}

// Where the list has to scroll to so that the row "sel" is visible.
float ScrollFor(int sel, float scroll) { return ListScrollTarget(sel, scroll, SettingsRowH(), RowTop); }

// Place of a row on the screen with the present scrolling.
Rectangle RowRect(int i) { return Rectangle{ kListX, RowTop(i) - gNow.scroll, kListW, SettingsRowH() }; }

// Rows that are on the screen: a folder can have thousands of them
void VisibleRows(int& first, int& last)
{
    const float step = SettingsRowH() + kRowGap;
    first = (int)((gNow.scroll - 2.0f * kHeaderH) / step) - 1;
    last = (int)((gNow.scroll + SCREEN_H) / step) + 1;
    if (first < 0) first = 0;
    if (last > (int)gItems.size() - 1) last = (int)gItems.size() - 1;
}

// The path above the list. Too long: folders in the middle are left out, the end is what matters
std::string PathTitle(const std::string& path, int size, int maxW)
{
    if (UiMeasure(path.c_str(), size) <= maxW) return path;
    size_t from = path.find('\\');
    while (from != std::string::npos)
    {
        const size_t next = path.find('\\', from + 1);
        if (next == std::string::npos) break;
        const std::string text = path.substr(0, 3) + "..." + path.substr(next);
        if (UiMeasure(text.c_str(), size) <= maxW) return text;
        from = next;
    }
    return UiCutText(path.substr(path.rfind('\\') + 1).c_str(), size, maxW);
}

// ----- Panel -----

// Forgets the picture and details of the file in the panel on the right.
void ClearInfo()
{
    if (gPicture.id != 0) UnloadTexture(gPicture);
    gPicture = Texture2D{};
    gPictureAnim = 0.0f;
    gInfoPath.clear();
    gInfoKnown = false;
    gInfoWait = 0.0f;
    gInfoCount = -1;
    gFullW = gFullH = 0;
    gLength = 0.0;
}

// Loads the picture and details of the highlighted file on another thread, after a moment of rest on it.
void UpdateInfo(float dt)
{
    const Item* item = gItems.empty() ? nullptr : &gItems[gNow.sel];
    if ((item ? item->path : "") != gInfoPath)
    {
        ClearInfo();
        if (item) gInfoPath = item->path;
    }
    if (gInfoJob && gInfoJob->done)
    {
        const std::shared_ptr<Info> job = gInfoJob;
        gInfoJob = nullptr;
        if (job->path == gInfoPath)         // Else the highlight has moved on
        {
            gInfoKnown = true;
            gInfoCount = job->count;
            gFullW = job->details.width;
            gFullH = job->details.height;
            gLength = job->details.seconds;
            if (job->ok)
            {
                if (job->preview.fullW > 0) { gFullW = job->preview.fullW; gFullH = job->preview.fullH; }      // Turned like the picture
                Image image = { job->preview.rgba.data(), job->preview.width, job->preview.height, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
                gPicture = LoadTextureFromImage(image);         // The pixels stay those of the job
                SetTextureFilter(gPicture, TEXTURE_FILTER_BILINEAR);
                SetTextureWrap(gPicture, TEXTURE_WRAP_CLAMP);
            }
        }
    }
    if (gPicture.id != 0) gPictureAnim += (1.0f - gPictureAnim) * (1.0f - expf(-dt * 12.0f));

    // Not for the rows a held arrow only runs over
    gInfoWait += dt;
    const bool media = item && (item->icon == MI_IMAGE || item->icon == MI_PLAY || item->icon == MI_NOTE);
    if (!item || item->still || (!item->folder && !FILES_PREVIEW && !media) || gInfoKnown || gInfoJob || gInfoWait < 0.15f) return;
    gInfoJob = std::make_shared<Info>();
    gInfoJob->path = item->path;
    gInfoJob->folder = item->folder;
    gInfoJob->picture = item->icon == MI_IMAGE;
    gInfoJob->media = media;
    const float scale = (float)GetScreenWidth() / SCREEN_W;             // As many pixels as it gets on the screen
    gInfoJob->maxW = (int)ceilf(kPanelW * scale);
    gInfoJob->maxH = (int)ceilf(kPictureH * scale);
    std::shared_ptr<Info> job = gInfoJob;
    std::thread([job]
    {
        if (job->folder)
        {
            std::vector<FileEntry> inside;
            if (ListFolder(job->path, inside)) job->count = (int)inside.size();
        }
        else
        {
            if (job->media)    GetFileDetails(job->path, job->details);
            if (FILES_PREVIEW) job->ok = GetFilePreview(job->path, job->picture, job->maxW, job->maxH, job->preview);
        }
        job->done = true;
    }).detach();
}

// The name in one or two lines. It has often no spaces, so it is cut anywhere
int DrawName(const std::string& name, float x, float y, int size, int maxW, Color ink)
{
    if (UiMeasure(name.c_str(), size) <= maxW)
    {
        UiTextEdge(name.c_str(), x, (int)y, size, ink);
        return 1;
    }
    size_t fits = 0, nice = 0;
    for (size_t i = 1; i <= name.size(); i++)
    {
        if (i < name.size() && ((unsigned char)name[i] & 0xC0) == 0x80) continue;       // Inside of a letter
        if (UiMeasure(name.substr(0, i).c_str(), size) > maxW) break;
        fits = i;
        if (strchr(" _-.", name[i - 1])) nice = i;
    }
    if (nice > fits / 2) fits = nice;
    UiTextEdge(name.substr(0, fits).c_str(), x, (int)y, size, ink);
    UiTextEdge(UiCutText(name.c_str() + fits, size, maxW).c_str(), x, (int)y + size + 6, size, ink);
    return 2;
}

// Date and time of a file as text, "" = not known.
std::string DayAndTime(long long when, bool use24h)
{
    struct tm t = {};
    const time_t seconds = (time_t)when;
    if (when <= 0 || localtime_s(&t, &seconds) != 0) return "";
    const std::string day = FormatDay(&t);
    return day + "  " + FormatClock(&t, use24h);
}

// Length of a video or song: "3:25" or "1:02:45".
std::string LengthText(double seconds)
{
    const int s = (int)(seconds + 0.5);
    return s >= 3600 ? TextFormat("%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60) : TextFormat("%d:%02d", s / 60, s % 60);
}

// Draws the panel on the right: picture or icon, name and details of the file.
void DrawPanelInfo(const Item& item, bool use24h)
{
    const float a = 1.0f - gMenuAnim;               // Makes room for the actions
    if (a < 0.01f) return;
    const bool read = item.path == gInfoPath;       // Else it is the open folder
    const int  inside = read ? gInfoCount : (int)gItems.size();
    // The small picture, or the icon of the file
    const Rectangle box = { kPanelX, kPanelY, kPanelW, kPictureH };
    const float radius = 0.1f * SettingsRowH();                         // Like the rows
    DrawRowBox(box, radius, 0.0f, a);
    const Vector2 mid = { box.x + box.width / 2.0f, box.y + box.height / 2.0f };
    if (!read || gPictureAnim < 1.0f) DrawMenuIcon(item.icon, mid, 48.0f, Fade(UiTextInk(), 0.8f * a * (read ? 1.0f - gPictureAnim : 1.0f)));
    if (read && gPicture.id != 0)
    {
        const float scale = fminf(fminf(box.width / gPicture.width, box.height / gPicture.height), 2.0f);      // Tiny ones only twice as big
        const float w = roundf(gPicture.width * scale), h = roundf(gPicture.height * scale);
        const Color tint = Fade(WHITE, gPictureAnim * a);
        DrawSoftRoundedImage(gPicture, Rectangle{ 0, 0, (float)gPicture.width, (float)gPicture.height },
            Rectangle{ roundf(mid.x - w / 2.0f), roundf(mid.y - h / 2.0f), w, h }, radius, tint, tint);
    }

    float y = box.y + box.height + 22.0f;
    y += DrawName(item.name, kPanelX, y, 22, (int)kPanelW, Fade(UiTextInk(), a)) * 28.0f + 22.0f;

    auto line = [&](const char* label, const std::string& value)
    {
        if (value.empty()) return;
        UiTextMiddle(Tr(label), (int)kPanelX, y, 16, Fade(UiTextInkSmall(), 0.6f * a));
        const int room = (int)kPanelW - UiMeasure(Tr(label), 16) - 24;
        const int size = UiFitSize(value.c_str(), 17, room, 14);
        UiTextRight(UiCutText(value.c_str(), size, room).c_str(), kPanelX + kPanelW, y, size, Fade(UiTextInk(), a));
        y += 32.0f;
    };
    line("Kind", item.kind);
    if (read && gFullW > 0) line("Dimensions", TextFormat("%d x %d", gFullW, gFullH));
    if (read && gLength > 0.0) line("Length", LengthText(gLength));
    if (inside >= 0) line("Items", std::to_string(inside));
    line("Free", item.freeText);
    line("Size", item.value);
    line("Created", DayAndTime(item.created, use24h));
    line("Changed", DayAndTime(item.changed, use24h));
    if (item.section == SEC_PLACES) line("Location", item.path);
    if (item.used >= 0.0f)                                              // How full the drive is
    {
        const Rectangle bar = { kPanelX, y - 4.0f, kPanelW, 8.0f };
        DrawSoftRoundedRect(bar, 4.0f, Fade(UiTextInk(), 0.2f * a));
        DrawSoftRoundedRect(Rectangle{ bar.x, bar.y, fmaxf(bar.width * item.used, bar.height), bar.height }, 4.0f, Fade(UiTextInk(), 0.9f * a));
    }
}

// ----- Actions -----

// Name of the open folder for the title.
std::string FolderName()                            // Of the open folder, "C:" for a drive
{
    const size_t cut = gNow.path.find_last_of('\\');
    return cut == std::string::npos ? gNow.path : cut + 1 == gNow.path.size() ? gNow.path.substr(0, cut) : gNow.path.substr(cut + 1);
}

Vector2 MoreCenter() { return Vector2{ SCREEN_W - BackButtonCenter().x, BackButtonCenter().y }; }      // Opposite the back arrow

constexpr float kMenuRowH = MENU_BOX_H, kMenuGap = MENU_BOX_GAP, kMenuPad = 8.0f;       // Like the boxes of the Power menu
constexpr int   kMenuMax = 6;                       // The most actions, see below
static_assert(kPanelY + kMenuMax * (kMenuRowH + kMenuGap) - kMenuGap <= SETTINGS_LIST_BOTTOM, "MENU_BOX_H / MENU_BOX_GAP: the actions of a file are higher than the list");

// Items of the "..." menu by what is highlighted. The order here is the order on the screen; what an item does
// is in DoAction.
std::vector<ActionItem> Actions()
{
    const ActionItem open = { ACT_OPEN, MI_WINDOW, "Open" }, info = { ACT_PROPERTIES, MI_INFO, "Properties" };
    if (!gMenuAtRow)        return { { ACT_PASTE, MI_PASTE, "Paste" }, { ACT_NEW_FOLDER, MI_FOLDER, "New folder" }, info };
    if (gNow.path.empty())  return { open, info };          // The folders of the user and the drives stay as they are
    return { open, { ACT_COPY, MI_COPY, "Copy" }, { ACT_CUT, MI_CUT, "Cut" }, { ACT_RENAME, MI_PENCIL, "Rename" },
        { ACT_DELETE, MI_TRASH, "Delete" }, info };
}

// Place of one item of the menu in the right panel.
Rectangle MenuRow(int i)
{
    const float pad = gMenuBoxes ? 0.0f : kMenuPad, gap = gMenuBoxes ? kMenuGap : 0.0f;
    return Rectangle{ kPanelX + pad, kPanelY + pad + i * (kMenuRowH + gap), kPanelW - 2.0f * pad, kMenuRowH };
}

// Place of the whole menu with "count" items.
Rectangle MenuRect(int count)
{
    const Rectangle last = MenuRow(count - 1);
    return Rectangle{ kPanelX, kPanelY, kPanelW, last.y + last.height - kPanelY + (gMenuBoxes ? 0.0f : kMenuPad) };
}

// Opens the menu, for the highlighted file ("atRow") or for the open folder.
void OpenMenu(bool atRow)
{
    PlayUiSound(SND_OPEN);
    gMenuOpen = true;
    gMenuAtRow = atRow;
    gMenuSel = 0;
    gAskTimer = 0.0f;
}

// ----- Keys -----

// Opens a folder in the list, or a file in its own program.
void OpenItem(App& app, int i)
{
    const Item& item = gItems[i];
    if (item.folder)
    {
        PlayUiSound(SND_PAGE);
        gNow.selName = item.name;
        Place to;
        to.path = item.path;
        StartReading(to, MOVE_IN);
        return;
    }
    if (OpenFile(item.path)) PlayUiSound(SND_PAGE);
    else
    {
        PlayUiSound(SND_WARNING);
        ShowToast(app, TOAST_ERROR, 2.5f, "%s", Tr("This file cannot be opened"));
    }
}

// Reads the open folder again after a change.
void Refresh()
{
    if (gJob && gMove != MOVE_REFRESH) StartReading(gNext, gMove);      // On the way somewhere: maybe read before the change
    else                               StartReading(gNow, MOVE_REFRESH);
}

// Notification that something did not work, with a sound.
void ShowProblem(App& app, const char* text)
{
    PlayUiSound(SND_WARNING);
    ShowToast(app, TOAST_ERROR, 3.0f, "%s", Tr(text));
}

// Opens the keyboard for a new name or a new folder. The ending of a file is not shown and is put back in
// ConfirmTyping, so it can not be lost.
void StartTyping(App& app, Action action)
{
    std::string text;
    gTypeOld.clear();
    gTypeExt.clear();
    if (action == ACT_RENAME)
    {
        const Item& item = gItems[gNow.sel];
        gTypePath = item.path;
        gTypeOld = item.name;
        if (!item.folder && !Extension(item.name).empty()) gTypeExt = item.name.substr(item.name.rfind('.'));
        text = item.name.substr(0, item.name.size() - gTypeExt.size());
        if (text.size() > TEXT_INPUT_MAX) { ShowProblem(app, "This name is too long to change here"); return; }
    }
    else gTypePath = gNow.path;
    PlayUiSound(SND_SELECT);
    TextInputBegin(app.input, text.c_str(), TEXT_INPUT_MAX, false, false);
    app.input.keys.anyLetter = true;
    UnselectBack();
    gTyping = true;
    gTypeFor = action;
    gMenuAnim = 0.0f;
    app.fade = 1.0f;
}

// Renames the file or creates the folder when the name is fine, else it says what is wrong.
void ConfirmTyping(App& app)
{
    TextInputTrim(app.input);
    const std::string name = app.input.text + gTypeExt;
    FileResult result = FILE_OK;
    if (app.input.len == 0) result = FILE_NOTHING;
    else if (gTypeFor == ACT_NEW_FOLDER) result = CreateFolder(gTypePath, name);
    else if (name != gTypeOld)           result = RenameFile(gTypePath, name);
    if (result != FILE_OK)
    {
        PlayUiSound(SND_ERROR);
        snprintf(app.input.message, sizeof(app.input.message), "%s", Tr(result == FILE_NOTHING ? "The name is empty" : result == FILE_EXISTS ? "This name is already in the folder"
            : result == FILE_BAD_NAME ? "This name is not allowed" : gTypeFor == ACT_NEW_FOLDER ? "The folder cannot be created here" : "Cannot be renamed, maybe it is in use"));
        return;
    }
    PlayUiSound(SND_SELECT);
    gTyping = false;
    app.fade = 1.0f;
    if (name == gTypeOld) return;
    gSelectName = name;
    gMore = false;
    Refresh();
}

// Starts moving to the Recycle Bin or pasting on another thread. Only one such action runs at a time.
void StartWork(App& app, Action action)
{
    if (gWork) { ShowProblem(app, "Wait, the last action is still running"); return; }
    PlayUiSound(SND_SELECT);
    gWork = std::make_shared<Work>();
    gWork->action = action;
    gWork->folder = gNow.path;
    if (action == ACT_DELETE) gWork->path = gItems[gNow.sel].path;
    void* window = GetWindowHandle();
    std::shared_ptr<Work> work = gWork;
    std::thread([work, window]
    {
        work->result = work->action == ACT_DELETE ? MoveToTrash(window, work->path) : PasteFromClipboard(window, work->folder, work->newName);
        work->done = true;
    }).detach();
}

// Tells how the action ended and reads the folder again.
void FinishWork(App& app)
{
    const std::shared_ptr<Work> work = gWork;
    gWork = nullptr;
    const bool trash = work->action == ACT_DELETE;
    switch (work->result)
    {
    case FILE_OK:        ShowToast(app, trash ? MI_TRASH : MI_PASTE, 2.0f, "%s", Tr(trash ? "Moved to the Recycle Bin" : "Pasted")); break;
    case FILE_CANCELLED: break;
    case FILE_NOTHING:   ShowProblem(app, "There is nothing to paste"); return;
    case FILE_NO_TRASH:  ShowProblem(app, "There is no Recycle Bin here, nothing was deleted"); return;
    default:             ShowProblem(app, trash ? "Cannot be deleted, maybe it is in use" : "Cannot be pasted here");
    }
    if (!trash && gNow.path == work->folder && !gTyping) { gSelectName = work->newName; if (!work->newName.empty()) gMore = false; }
    Refresh();                          // Also after a problem: a part of it can be done
}

// Does what an item of the menu says. Delete only asks at the first press.
void DoAction(App& app, Action action)
{
    if (action == ACT_DELETE && gAskTimer <= 0.0f)      // The first press only asks
    {
        PlayUiSound(SND_WARNING);
        gAskTimer = 3.0f;
        return;
    }
    gMenuOpen = false;
    switch (action)
    {
    case ACT_OPEN:       OpenItem(app, gNow.sel); break;
    case ACT_RENAME:
    case ACT_NEW_FOLDER: StartTyping(app, action); break;
    case ACT_PASTE:
    case ACT_DELETE:     StartWork(app, action); break;
    case ACT_PROPERTIES:
        PlayUiSound(SND_SELECT);
        ShowFileProperties(GetWindowHandle(), gMenuAtRow ? gItems[gNow.sel].path : gNow.path);
        break;
    default:
        if (!CopyToClipboard(GetWindowHandle(), gItems[gNow.sel].path, action == ACT_CUT)) { ShowProblem(app, "Cannot be copied now, try again"); break; }
        PlayUiSound(SND_SELECT);
        ShowToast(app, action == ACT_CUT ? MI_CUT : MI_COPY, 2.5f, "%s", Tr(action == ACT_CUT ? "Ready to move, now paste it in a folder" : "Copied, now paste it in a folder"));
    }
}

// One folder up the way it was entered, from the first list back to the settings.
void GoBack(App& app)
{
    PlayUiSound(SND_BACK);
    if (gJob && gMove != MOVE_REFRESH && !gItems.empty()) { gJob = nullptr; return; }      // Takes too long: stay here
    if (gWay.empty())
    {
        gJob = nullptr;
        ClearInfo();
        app.screen = SCREEN_SETTINGS;
        app.fade = 1.0f;
        return;
    }
    StartReading(gWay.back(), MOVE_BACK);
}

// The actions, in the look of the Power menu. The list gets darker, the highlighted row stays where it was
void DrawMenu(const App& app, const Frame& f)
{
    static float focusAnim[8] = { 0 };
    if (gMenuAnim < 0.01f) return;
    const std::vector<ActionItem> items = Actions();
    const int   count = (int)items.size();
    const float a = gMenuAnim, rise = roundf((1.0f - a) * 10.0f);       // Slides up a little while it fades in
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, GetPopupDim(app.settings) / 100.0f * a));
    BlurScreen(gMenuBoxes && !app.settings.darkMenus ? GetBlur(app.settings) : 0.0f);

    // What it is for, in line with the path above the list
    const std::string name = gMenuAtRow ? gItems[gNow.sel].name : FolderName();
    UiTextEdge(UiCutText(name.c_str(), 17, (int)kPanelW - (gMenuAtRow ? 0 : 60)).c_str(), kPanelX, (int)(SETTINGS_LIST_TOP + SECTION_TITLE_Y), 17, Fade(UiTextInk(), 0.65f * a));

    if (!gMenuBoxes)
    {
        Rectangle all = MenuRect(count);
        all.y += rise;
        DrawPopupWindow(all, a, GetPopupBorder(app.settings));
    }
    for (int i = 0; i < count; i++)
    {
        Rectangle r = MenuRow(i);
        r.y += rise;
        const float focus = ButtonFocus(focusAnim[i], i == gMenuSel, f.dt), mid = r.y + r.height / 2.0f;
        const bool  asking = items[i].action == ACT_DELETE && gAskTimer > 0.0f;     // In red, like in the Power menu
        const char* label = Tr(asking ? "Move to the Recycle Bin?" : items[i].label);
        const Color ink = Fade(asking ? (FOCUS_WHITE ? Color{ 220, 50, 50, 255 } : Color{ 255, 120, 110, 255 }) : ButtonInk(focus), a);
        if (gMenuBoxes) DrawMenuBox(app, r, focus, a);
        else            DrawFocusBox(r, POPUP_RADIUS - kMenuPad, 0.0f, focus, a);
        DrawMenuIcon(items[i].icon, Vector2{ r.x + r.height / 2.0f, mid }, 21.0f, ink);
        UiTextMiddle(label, (int)(r.x + r.height / 2.0f + 23.0f), mid, UiFitSize(label, 18, (int)(r.width - r.height / 2.0f) - 39, 13), ink);
    }
}

} // namespace

// Opens Settings > Files at its first list.
void OpenFilesScreen(App& app)
{
    gItems.clear();
    gWay.clear();
    gNow = Place();
    gMore = false;
    gMenuOpen = false;
    gMenuAnim = 0.0f;
    gTyping = false;
    gSelectName.clear();
    ClearInfo();
    gHadFocus = true;
    StartReading(gNow, MOVE_IN);
    app.screen = SCREEN_FILES;
    app.fade = 1.0f;
}

// Input of the screen: list, menu and keyboard, and takes over what the other threads have finished.
void UpdateFilesScreen(App& app, const Frame& f)
{
    // Back from another program: maybe there are new files
    const bool focus = IsWindowFocused();
    if (focus && !gHadFocus && !gJob) StartReading(gNow, MOVE_REFRESH);
    gHadFocus = focus;

    if (gWork && gWork->done) FinishWork(app);
    if (gJob && gJob->done) ShowRead(app);
    UpdateInfo(f.dt);

    if (gTyping)
    {
        const TextInputResult result = UpdateNameInput(app, f, TextInputKeysMiddle(kTypeKeysY));
        if (result == TEXT_INPUT_OK) ConfirmTyping(app);
        else if (result == TEXT_INPUT_CANCEL) { gTyping = false; app.fade = 1.0f; }
        return;
    }

    const bool gamepad = IsGamepadAvailable(0);
    const int  count = (int)gItems.size();
    auto pressed = [&](int key, int button) { return IsKeyPressed(key) || (gamepad && IsGamepadButtonPressed(0, button)); };

    const bool moved = f.mouseMove.x != 0.0f || f.mouseMove.y != 0.0f;
    bool up = NavUp(), down = NavDown(), left = NavLeft(), right = NavRight();         // Held arrows repeat
    const bool confirm = pressed(KEY_ENTER, GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || IsKeyPressed(KEY_SPACE);

    // ----- Actions: the window gets all the input while it is open -----
    gMenuBoxes = !app.settings.windowMenus;
    gMenuAnim += ((gMenuOpen ? 1.0f : 0.0f) - gMenuAnim) * (1.0f - expf(-f.dt * 18.0f));
    if (gMenuOpen)
    {
        const std::vector<ActionItem> items = Actions();
        const int n = (int)items.size(), old = gMenuSel;
        if (up && gMenuSel > 0)       gMenuSel--;
        if (down && gMenuSel < n - 1) gMenuSel++;
        bool hit = false;
        for (int i = 0; i < n; i++)
            if (CheckCollisionPointRec(f.mouse, MenuRow(i)))
            {
                hit = true;
                if (moved || MouseClicked()) gMenuSel = i;
            }
        if (gMenuSel != old) { PlayUiSound(SND_MOVE); gAskTimer = 0.0f; }
        gAskTimer -= f.dt;
        const bool outside = MouseClicked() && !CheckCollisionPointRec(f.mouse, MenuRect(n));
        if (confirm || (hit && MouseClicked())) DoAction(app, items[gMenuSel].action);
        else if (outside || pressed(KEY_ESCAPE, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT) || pressed(KEY_F, GAMEPAD_BUTTON_RIGHT_FACE_LEFT) || IsKeyPressed(KEY_BACKSPACE))
        {
            gMenuOpen = false;
            PlayUiSound(SND_CLOSE);
        }
        return;
    }

    // ----- Top of the screen: UP goes to the "..." (to the back arrow where it is missing), LEFT to the back arrow -----
    const bool hadMore = gMore, hadBack = BackSelected();
    const bool back = UpdateBackButton(f, up, down, gMore || (!HasMore() && gNow.sel <= 0), !gMore);
    if (back) { GoBack(app); return; }
    if (!hadBack && gMore && left) SelectBack();
    if (hadBack || BackSelected()) up = down = left = right = false;
    if (gJob && gMove != MOVE_REFRESH) return;          // Being read: only "Back" works

    bool menu = pressed(KEY_F, GAMEPAD_BUTTON_RIGHT_FACE_LEFT) || IsKeyPressed(KEY_KB_MENU), menuAtRow = !gMore && !hadBack && !BackSelected() && count > 0;
    if (HasMore() && CheckCollisionPointCircle(f.mouse, MoreCenter(), TOPBAR_AVATAR_SIZE / 2.0f + 6.0f))
    {
        if (moved || MouseClicked()) { gMore = true; UnselectBack(); }
        if (MouseClicked()) { menu = true; menuAtRow = false; }
    }
    if (hadMore && !hadBack && !BackSelected())
    {
        if (down) gMore = false;
        else if (confirm) { menu = true; menuAtRow = false; }
    }
    else if (HasMore() && !hadMore && up && gNow.sel <= 0 && (IsKeyPressed(KEY_UP) || (gamepad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP))))
        gMore = true;                                   // A new press only: a held arrow stops at the first row
    if (gMore != hadMore && !menu) PlayUiSound(SND_MOVE);
    if (menu && (menuAtRow || HasMore())) { UnselectBack(); OpenMenu(menuAtRow); return; }
    if (count == 0) return;

    // ----- The list -----
    const int  oldSel = gNow.sel;
    const bool inList = !hadMore && !gMore && !hadBack && !BackSelected();
    int sel = oldSel;
    if (inList)
    {
        if (up)   sel--;
        if (down) sel++;
        if (pressed(KEY_PAGE_UP, GAMEPAD_BUTTON_LEFT_TRIGGER_1))    sel -= kPage;
        if (pressed(KEY_PAGE_DOWN, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) sel += kPage;
        if (IsKeyPressed(KEY_HOME)) sel = 0;
        if (IsKeyPressed(KEY_END))  sel = count - 1;
    }
    const float wheel = MouseWheel();
    if (wheel != 0.0f) { UnselectBack(); gMore = false; sel -= (int)roundf(wheel * 2.0f); }
    gNow.sel = sel < 0 ? 0 : sel > count - 1 ? count - 1 : sel;

    bool open = inList && confirm;
    if (inList && pressed(KEY_RIGHT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) && gItems[gNow.sel].folder) open = true;     // Like the arrow of its row

    // Mouse: hover highlights a row, click opens it, the right button shows its actions (only fully visible rows)
    int first, last;
    VisibleRows(first, last);
    for (int i = first; i <= last; i++)
    {
        const Rectangle rr = RowRect(i);
        if (ListRowFade(rr.y, rr.y + rr.height) <= 0.9f || !CheckCollisionPointRec(f.mouse, rr)) continue;
        const bool actions = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
        if (moved || MouseClicked() || actions) { gNow.sel = i; gMore = false; UnselectBack(); }
        if (MouseClicked()) open = true;
        if (actions) { gNow.selName = gItems[i].name; OpenMenu(true); return; }
    }

    if (gNow.sel != oldSel)
        PlayUiSound(SND_MOVE);
    gNow.selName = gItems[gNow.sel].name;

    // Scroll so the highlighted row is visible (same rules as the settings)
    const float target = ScrollFor(gNow.sel, gNow.scroll), oldScroll = gNow.scroll;
    gNow.scroll += (target - gNow.scroll) * (1.0f - expf(-f.dt * 14.0f));
    if (fabsf(target - gNow.scroll) < 0.2f) gNow.scroll = target;
    ParticlesParallax(0.0f, gNow.scroll - oldScroll);

    // A file has often nothing that could open it (Linux without a desktop), so it shows its actions
    if (open && gItems[gNow.sel].folder) OpenItem(app, gNow.sel);
    else if (open) OpenMenu(true);
}

// Draws the list on the left and the panel or menu on the right, or the keyboard while typing.
void DrawFilesScreen(const App& app, const Frame& f)
{
    DrawGameBackground(app, f);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, SETTINGS_SHADE));
    BlurScreen(GetBlur(app.settings));     // For the rows
    DrawBackButton();
    if (gTyping)
    {
        const bool rename = gTypeFor == ACT_RENAME;
        DrawProfileTitle(Tr(rename ? "Rename" : "New folder"));
        const std::string about = rename ? gTypeOld : PathTitle(gTypePath, 18, (int)kTypeW);
        DrawTextCentered(UiCutText(about.c_str(), 18, (int)kTypeW).c_str(), SCREEN_W / 2, 136, 18, Fade(UiTextInk(), 0.65f));
        TextInputDraw(app.input, kTypeBox, TextInputKeysMiddle(kTypeKeysY), f, Tr("New name"), 1.0f, GetPopupBorder(app.settings), !BackSelected());
        NameInputHints(app);
        return;
    }
    const char* hints = gMenuOpen ? "[^][v] Move    [ENTER] Select    [ESC] Close"
        : BackHints(gMore ? "[ENTER] Open    [v] Down    [ESC] Back"
        : !gItems.empty() && !gItems[gNow.sel].folder ? "[^][v] Move    [ENTER] Actions    [ESC] Back"
        : "[^][v] Move    [ENTER] Open    [F|button_x] Actions    [ESC] Back");

    static float moreAnim = 0.0f;
    if (HasMore()) DrawTopBarButton(MI_MORE, MoreCenter(), Tr("Actions"), (gMore && !BackSelected()) || (gMenuOpen && !gMenuAtRow), moreAnim, nullptr, WHITE, 24.0f, ToastClockAlpha());     // A notification takes its place

    const bool loading = ShowsLoading();
    const float left = kListX;
    if (!gNow.path.empty() || loading)
    {
        const std::string& path = loading ? gNext.path : gNow.path;
        UiTextEdge(PathTitle(path, 17, (int)kListW).c_str(), left, (int)(SETTINGS_LIST_TOP + SECTION_TITLE_Y), 17, Fade(UiTextInk(), 0.65f));
    }
    if (loading || gItems.empty())
    {
        if (loading || !gJob) DrawTextCentered(Tr(loading ? "Loading..." : "This folder is empty"), (int)(kListX + kListW / 2.0f), SCREEN_H / 2 - 14, 22, Fade(UiTextInk(), 0.8f));
        DrawBottomHints(hints);
        DrawMenu(app, f);
        return;
    }

    int first, last;
    VisibleRows(first, last);
    for (int i = first; i <= last; i++)
    {
        const Item&     item = gItems[i];
        const Rectangle rr = RowRect(i);
        const float     vis = ListRowFade(rr.y, rr.y + rr.height);
        if (vis <= 0.0f) continue;

        const bool     sel = i == gNow.sel && !BackSelected() && !gMore;
        const RowStyle st = GetRowStyle(rr.height);
        const int      id = i % 200;                    // More than fit on the screen

        // Right end: the arrow of a folder, the size of a file
        const std::string value = item.value;
        const float right = rr.x + rr.width - SETTINGS_ROW_PAD;
        const int   valueW = value.empty() ? 0 : UiMeasure(value.c_str(), st.value);
        const int   textEnd = (int)right - valueW - (item.folder ? 50 : 20);

        DrawRowTexts(rr, id, sel, vis, f.dt, item.icon,
            UiCutText(item.name.c_str(), st.label, textEnd - (int)rr.x - st.textX).c_str(), item.sub.c_str(), textEnd);
        if (item.folder) DrawSelector(RowControlRect(rr), value.c_str(), -1, -1, sel, vis, id, (float)st.value);
        else UiTextRight(value.c_str(), right, rr.y + rr.height / 2.0f, st.value, Fade(UiTextInk(), vis));
    }

    // Titles of the first list: the one on top stays there while its rows scroll
    if (gNow.path.empty())
        for (int i = 0; i < (int)gItems.size(); i++)
        {
            if (!FirstOfSection(i)) continue;
            int end = i;
            while (end + 1 < (int)gItems.size() && gItems[end + 1].section == gItems[i].section) end++;
            const Rectangle rr = RowRect(i);
            float y = rr.y - kHeaderH;
            const float vis = ListTitleFade(y, rr.y + rr.height, RowRect(end).y);
            if (vis > 0.0f) UiTextEdge(TrUpper(gItems[i].section == SEC_PLACES ? "Folders" : "Drives").c_str(), left, (int)(y + SECTION_TITLE_Y), 17, Fade(UiTextInk(), 0.65f * vis));
        }

    DrawListScrollBar(SettingsRowH(), kRowGap, gNow.scroll, ScrollFor((int)gItems.size() - 1, 0.0f), kListX + kListW + 20.0f);
    if ((gMore && !BackSelected()) || (gMenuOpen && !gMenuAtRow))       // The "..." is about the open folder, so the panel is too
    {
        Item folder;
        folder.section = SEC_PLACES;
        folder.icon = MI_FOLDER;
        folder.name = FolderName();
        folder.path = gNow.path;
        folder.kind = Tr(gNow.path.size() <= 3 ? "Drive" : "Folder");
        DrawPanelInfo(folder, app.settings.use24h);
    }
    else DrawPanelInfo(gItems[gNow.sel], app.settings.use24h);
    DrawBottomHints(hints);
    DrawMenu(app, f);
}
