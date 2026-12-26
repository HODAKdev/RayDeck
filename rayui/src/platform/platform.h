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
