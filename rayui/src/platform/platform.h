#pragma once

// ------------------------------------------------------------------------------------
// Operating system services (implemented in platform_win.cpp with the Windows API).
// This header must stay free of raylib and windows.h, because the two clash
// (CloseWindow, DrawText, Rectangle, LoadImage...).
// All functions are safe to call from worker threads, except OpenUrl.
// ------------------------------------------------------------------------------------

#include <string>
#include <vector>

// Downloads a URL (http or https). Returns false on a network error.
// "status" receives the HTTP status code (200 = OK).
bool HttpGet(const std::string& url, std::vector<unsigned char>& body, int& status);

// Any HTTP request (GET, POST...) with extra headers ("Name: value" lines joined with
// "\r\n", or "") and a request body ("" = none). Same return values as HttpGet.
bool HttpRequest(const std::string& method, const std::string& url, const std::string& headers,
                 const std::string& requestBody, std::vector<unsigned char>& body, int& status);

// Decodes a JPG / PNG / BMP / GIF image into 8-bit RGBA pixels
bool DecodeImageRGBA(const std::vector<unsigned char>& data, std::vector<unsigned char>& rgba, int& width, int& height);

// Opens a URL with its registered program (web browser, steam://, com.epicgames.launcher://...)
void OpenUrl(const std::string& url);

// Folders and files (screen_files.cpp). Hidden and system ones are left out, folders come first, then by name
struct FileEntry
{
    std::string        name;
    bool               folder = false;
    unsigned long long size = 0;            // Bytes
    long long          changed = 0;         // time_t
    long long          created = 0;
    bool               cloud = false;       // Only on the internet (OneDrive): reading it would download it
};
bool ListFolder(const std::string& path, std::vector<FileEntry>& entries);     // false = no access, or it is gone
// Folders of the user, then the drives
enum FilePlaceKind { PLACE_DESKTOP, PLACE_DOWNLOADS, PLACE_DOCUMENTS, PLACE_PICTURES, PLACE_MUSIC, PLACE_VIDEOS, PLACE_DRIVE };
struct FilePlace
{
    int         kind = PLACE_DRIVE;
    std::string path;                       // Drives: "C:\\"
    std::string name;                       // Drives: label, "" = none
    double      totalGB = 0.0, freeGB = 0.0;    // Drives, 0 = not known (network)
};
std::vector<FilePlace> GetFilePlaces();
// Small picture of a file, as it fits into maxW x maxH: the picture itself (turned like the camera says), or what Windows shows
// for videos, documents and music. false = it has none. Slow: call it on a worker thread that does nothing else with COM
struct FilePreview
{
    std::vector<unsigned char> rgba;
    int width = 0, height = 0;
    int fullW = 0, fullH = 0;               // Size of the picture, 0 = it is not one
};
struct FileDetails { int width = 0, height = 0; double seconds = 0.0; };        // Pictures, videos, music. 0 = not known
void GetFileDetails(const std::string& path, FileDetails& out);                 // On a worker thread too
bool GetFilePreview(const std::string& path, bool picture, int maxW, int maxH, FilePreview& out);
// Changes of files. "window" = the window of the app, questions and the progress of the system are shown over it
enum FileResult { FILE_OK, FILE_FAILED, FILE_CANCELLED, FILE_EXISTS, FILE_BAD_NAME, FILE_NOTHING, FILE_NO_TRASH };
FileResult RenameFile(const std::string& path, const std::string& name);        // The new name only, in the same folder. Never replaces another file
FileResult CreateFolder(const std::string& folder, const std::string& name);
bool       CopyToClipboard(void* window, const std::string& path, bool cut);    // The clipboard of the system: works together with the Explorer
void       ShowFileProperties(void* window, const std::string& path);
// These two can take long: call them on a worker thread that does nothing else with COM
FileResult PasteFromClipboard(void* window, const std::string& folder, std::string& newName);      // newName = the last pasted one
FileResult MoveToTrash(void* window, const std::string& path);                  // Never deletes for good without the system asking
bool OpenFile(const std::string& path);     // In its own program. false = Windows could not

// Installation folder of the Steam client ("" if Steam is not installed)
std::string GetSteamInstallPath();

// Encrypts / decrypts a secret for the current Windows user (DPAPI), as a hex string.
// Used for API keys and passwords stored in the data folder.
bool ProtectString(const std::string& plain, std::string& hexOut);
bool UnprotectString(const std::string& hexIn, std::string& plain);

// Battery state of the computer. Returns false when there is no battery (desktop PC).
// "percent" is 0..100, "charging" is true while the charger is plugged in.
bool GetBatteryStatus(int& percent, bool& charging);

// Energy in the battery now and when full (mWh) and the power flowing in (+) or out (-) in mW, 0 = none.
// Returns false when the battery does not report them.
bool GetBatteryPower(float& energy, float& full, float& power);

// Battery and power settings that Linux has (power-profiles-daemon, the charge threshold of the battery).
// Windows does nothing with them yet: PowerSettingsSupported() is false there and the values are only
// kept while the launcher runs, so the battery panel can already show and change them.
enum PowerProfile { POWER_SAVER, POWER_BALANCED, POWER_PERFORMANCE, POWER_PROFILE_COUNT };
bool PowerSettingsSupported();
int  GetPowerProfile();                 // PowerProfile
bool SetPowerProfile(int profile);
bool GetBatterySaver();                 // Lower brightness and background work while on battery
bool SetBatterySaver(bool on);
int  GetChargeLimit();                  // Stop charging at this % (80 keeps the battery healthy longer, 100 = off)
bool SetChargeLimit(int percent);

// Network connection of the computer (top bar)
enum NetState { NET_NONE, NET_WIFI, NET_WIRED };
NetState GetNetworkStatus();
int      GetWifiSignal(std::string* name = nullptr);     // Signal of the connected Wi-Fi, 0-100 %; -1 = unknown / none. name: of the network (SSID), stays empty when Windows does not tell it

// Wi-Fi control for the Wi-Fi window (WIFI_SIMULATED). Like the power settings above only pretended on
// Windows, while the launcher runs. Call them on the main thread.
struct WifiNetwork { std::string name; int signal; bool locked; };
bool GetWifiOn();
void SetWifiOn(bool on);
std::vector<WifiNetwork> GetWifiNetworks(const std::string& current);       // In range, without the current one
void ConnectWifi(const std::string& name);
void DisconnectWifi();
bool WifiConnecting();                                  // Just chosen, not connected yet
void ApplyWifiState(NetState& state, int& signal, std::string& name);       // What Windows says -> with the pretended changes

// Power actions of the computer. Return false when Windows refused (e.g. no permission).
bool SystemShutdown();      // Turns the computer off
bool SystemRestart();       // Restarts the computer
bool SystemSleep();         // Puts the computer to sleep (the launcher keeps running)

// Dark window title bar (Windows 10 2004+ / 11). "window" is raylib's GetWindowHandle().
void SetDarkTitleBar(void* window);

// Name of the graphics card the window renders on (from OpenGL, e.g. "NVIDIA GeForce
// RTX 3060/PCIe/SSE2") and a guess whether it is the integrated one (iGPU) or a dedicated
// card. Call after the window is created (needs the OpenGL context).
std::string GetGpuName();
bool        IsIntegratedGpu(const std::string& name);

// System information (Settings > About > System info)
std::string GetOsName();            // "Windows 11 Pro 23H2 (build 22631)"
std::string GetCpuName();           // "AMD Ryzen 7 5800X 8-Core Processor"
int         GetCpuThreads();        // Logical processors
bool        GetMemoryInfo(double& totalGB, double& freeGB);
bool        GetDiskInfo(double& totalGB, double& freeGB);     // Drive the launcher runs from
// What the requirements of a game are compared with (slow the first time: call it on a worker thread)
struct PcSpecs
{
    int         windows = 0;        // Version * 10: 7 = 61, 8.1 = 63, 10 = 100, 11 = 110. 0 = not known
    double      memoryGB = 0.0;     // Built in
    double      freeDiskGB = 0.0;   // On the fixed drive with the most free space
    int         directX = 0;        // 9 - 12
    std::string cpu;
    int         cores = 0;          // Physical ones
    std::vector<std::string> gpus;  // All of them: a laptop has two
};
PcSpecs     GetPcSpecs();
double      GetUptimeSeconds();     // Time since Windows started
std::string GetGlVersion();         // OpenGL version + driver vendor (after the window is created)
