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

// Power actions of the computer. Return false when Windows refused (e.g. no permission).
bool SystemShutdown();      // Turns the computer off
bool SystemRestart();       // Restarts the computer
bool SystemSleep();         // Puts the computer to sleep (the launcher keeps running)

// ------------------------------------------------------------------------------------
// Shell for the terminal screen (cmd.exe on Windows; /bin/sh on a Linux build later).
// The shell runs hidden and is connected through pipes: text written with ShellWrite
// goes to its input, ShellRead returns what it printed since the last call.
// All text is UTF-8. The shell and everything it started are killed by ShellStop.
// ------------------------------------------------------------------------------------
bool        ShellStart();                       // Starts the shell (stops a running one first)
void        ShellStop();
bool        ShellRunning();
void        ShellWrite(const std::string& text);
std::string ShellRead();                        // New output, "" when there is none (never blocks)
const char* ShellName();                        // Shown in the terminal title, e.g. "cmd.exe"

// Dark window title bar (Windows 10 2004+ / 11). "window" is raylib's GetWindowHandle().
void SetDarkTitleBar(void* window);
