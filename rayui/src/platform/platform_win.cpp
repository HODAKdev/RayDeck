// Windows implementation of platform.h. Do NOT include raylib.h here.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>     // Before windows.h: needed by iphlpapi.h (network status)
#include <windows.h>
#include <winhttp.h>
#include <wincodec.h>
#include <wincrypt.h>
#include <shellapi.h>
#include <powrprof.h>
#include <dwmapi.h>
#include <iphlpapi.h>
#include <wlanapi.h>
#include <GL/gl.h>
#include <dxgi.h>
#include <d3d11.h>
#include <d3d12.h>

#include <algorithm>
#include <math.h>
#include <mutex>

#include "platform/platform.h"

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "powrprof.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "wlanapi.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d11.lib")

static std::wstring Widen(const std::string& s)
{
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

// ------------------------------------------------------------------------------------
// HTTP
// ------------------------------------------------------------------------------------
static HINTERNET HttpSession()
{
    static HINTERNET  session = NULL;
    static std::once_flag once;
    std::call_once(once, []()
        {
            session = WinHttpOpen(L"GameStation/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
            if (session) WinHttpSetTimeouts(session, 5000, 8000, 10000, 15000);
        });
    return session;
}

bool HttpRequest(const std::string& method, const std::string& url, const std::string& headers,
                 const std::string& requestBody, std::vector<unsigned char>& body, int& status)
{
    body.clear();
    status = 0;

    HINTERNET session = HttpSession();
    if (!session) return false;

    std::wstring wurl = Widen(url);
    URL_COMPONENTS uc = {};
    uc.dwStructSize = sizeof(uc);
    uc.dwSchemeLength = (DWORD)-1;
    uc.dwHostNameLength = (DWORD)-1;
    uc.dwUrlPathLength = (DWORD)-1;
    uc.dwExtraInfoLength = (DWORD)-1;
    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) return false;

    std::wstring host(uc.lpszHostName, uc.dwHostNameLength);
    std::wstring path(uc.lpszUrlPath, uc.dwUrlPathLength);
    if (uc.dwExtraInfoLength > 0) path.append(uc.lpszExtraInfo, uc.dwExtraInfoLength);
    if (path.empty()) path = L"/";

    std::wstring wheaders = Widen(headers);

    bool ok = false;
    HINTERNET connect = WinHttpConnect(session, host.c_str(), uc.nPort, 0);
    HINTERNET request = NULL;
    if (connect)
        request = WinHttpOpenRequest(connect, Widen(method).c_str(), path.c_str(), NULL, WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES, (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0);

    if (request &&
        WinHttpSendRequest(request,
            headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : wheaders.c_str(), headers.empty() ? 0 : (DWORD)-1L,
            requestBody.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)requestBody.data(), (DWORD)requestBody.size(),
            (DWORD)requestBody.size(), 0) &&
        WinHttpReceiveResponse(request, NULL))
    {
        DWORD code = 0, size = sizeof(code);
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &code, &size, WINHTTP_NO_HEADER_INDEX);
        status = (int)code;

        ok = true;
        for (;;)
        {
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(request, &avail)) { ok = false; break; }
            if (avail == 0) break;

            size_t old = body.size();
            body.resize(old + avail);
            DWORD read = 0;
            if (!WinHttpReadData(request, body.data() + old, avail, &read)) { ok = false; break; }
            body.resize(old + read);
        }
    }

    if (request) WinHttpCloseHandle(request);
    if (connect) WinHttpCloseHandle(connect);
    return ok;
}

bool HttpGet(const std::string& url, std::vector<unsigned char>& body, int& status)
{
    return HttpRequest("GET", url, "", "", body, status);
}

// ------------------------------------------------------------------------------------
// Image decoding (Windows Imaging Component: JPG, PNG, BMP, GIF, TIFF...)
// ------------------------------------------------------------------------------------
template <typename T> static void SafeRelease(T*& p) { if (p) { p->Release(); p = NULL; } }

bool DecodeImageRGBA(const std::vector<unsigned char>& data, std::vector<unsigned char>& rgba, int& width, int& height)
{
    width = height = 0;
    if (data.empty()) return false;

    HRESULT init = CoInitializeEx(NULL, COINIT_MULTITHREADED);

    IWICImagingFactory*    factory = NULL;
    IWICStream*            stream = NULL;
    IWICBitmapDecoder*     decoder = NULL;
    IWICBitmapFrameDecode* frame = NULL;
    IWICFormatConverter*   converter = NULL;
    bool ok = false;

    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(factory->CreateStream(&stream)) &&
        SUCCEEDED(stream->InitializeFromMemory((BYTE*)data.data(), (DWORD)data.size())) &&
        SUCCEEDED(factory->CreateDecoderFromStream(stream, NULL, WICDecodeMetadataCacheOnDemand, &decoder)) &&
        SUCCEEDED(decoder->GetFrame(0, &frame)) &&
        SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
        SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
            NULL, 0.0, WICBitmapPaletteTypeCustom)))
    {
        UINT w = 0, h = 0;
        if (SUCCEEDED(converter->GetSize(&w, &h)) && w > 0 && h > 0 && w <= 8192 && h <= 8192)
        {
            rgba.resize((size_t)w * h * 4);
            if (SUCCEEDED(converter->CopyPixels(NULL, w * 4, (UINT)rgba.size(), rgba.data())))
            {
                width = (int)w;
                height = (int)h;
                ok = true;
            }
        }
    }

    SafeRelease(converter);
    SafeRelease(frame);
    SafeRelease(decoder);
    SafeRelease(stream);
    SafeRelease(factory);
    if (SUCCEEDED(init)) CoUninitialize();
    return ok;
}

// ------------------------------------------------------------------------------------
// Misc
// ------------------------------------------------------------------------------------
void OpenUrl(const std::string& url)
{
    ShellExecuteW(NULL, L"open", Widen(url).c_str(), NULL, NULL, SW_SHOWNORMAL);
}

std::string GetSteamInstallPath()
{
    char  buffer[MAX_PATH] = "";
    DWORD size = sizeof(buffer);
    if (RegGetValueA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath", RRF_RT_REG_SZ, NULL, buffer, &size) == ERROR_SUCCESS)
        return buffer;
    return "";
}

bool ProtectString(const std::string& plain, std::string& hexOut)
{
    DATA_BLOB in = { (DWORD)plain.size(), (BYTE*)plain.data() };
    DATA_BLOB out = {};
    if (!CryptProtectData(&in, L"GameStation", NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;

    static const char* hex = "0123456789abcdef";
    hexOut.clear();
    for (DWORD i = 0; i < out.cbData; i++)
    {
        hexOut += hex[out.pbData[i] >> 4];
        hexOut += hex[out.pbData[i] & 15];
    }
    LocalFree(out.pbData);
    return true;
}

bool UnprotectString(const std::string& hexIn, std::string& plain)
{
    if (hexIn.size() % 2 != 0) return false;

    std::vector<BYTE> bytes(hexIn.size() / 2);
    for (size_t i = 0; i < bytes.size(); i++)
    {
        unsigned int v = 0;
        if (sscanf_s(hexIn.c_str() + i * 2, "%2x", &v) != 1) return false;
        bytes[i] = (BYTE)v;
    }

    DATA_BLOB in = { (DWORD)bytes.size(), bytes.data() };
    DATA_BLOB out = {};
    if (!CryptUnprotectData(&in, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;

    plain.assign((const char*)out.pbData, out.cbData);
    LocalFree(out.pbData);
    return true;
}

// ------------------------------------------------------------------------------------
// Battery
// ------------------------------------------------------------------------------------

bool GetBatteryStatus(int& percent, bool& charging)
{
    SYSTEM_POWER_STATUS ps;
    if (!GetSystemPowerStatus(&ps)) return false;
    if (ps.BatteryFlag == 128 || ps.BatteryFlag == 255 || ps.BatteryLifePercent == 255)
        return false;   // No system battery, or its state is unknown

    percent = ps.BatteryLifePercent > 100 ? 100 : ps.BatteryLifePercent;
    charging = (ps.ACLineStatus == 1);
    return true;
}

bool GetBatteryPower(float& energy, float& full, float& power)
{
    SYSTEM_BATTERY_STATE b = { 0 };
    if (CallNtPowerInformation(SystemBatteryState, NULL, 0, &b, sizeof(b)) != 0 || !b.BatteryPresent) return false;
    if (b.MaxCapacity == 0 || b.MaxCapacity == 0xFFFFFFFF || b.RemainingCapacity == 0xFFFFFFFF || b.Rate == 0x80000000) return false;   // Unknown

    energy = (float)b.RemainingCapacity;
    full = (float)b.MaxCapacity;
    power = (float)(LONG)b.Rate;
    return true;
}

// ------------------------------------------------------------------------------------
// Network (top bar): an adapter that is up and has a default gateway counts as connected.
// Wi-Fi wins over a cable.
// ------------------------------------------------------------------------------------
NetState GetNetworkStatus()
{
    ULONG size = 16 * 1024;
    std::vector<unsigned char> buf(size);
    ULONG flags = GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    ULONG r = GetAdaptersAddresses(AF_UNSPEC, flags, NULL, (PIP_ADAPTER_ADDRESSES)buf.data(), &size);
    if (r == ERROR_BUFFER_OVERFLOW)
    {
        buf.resize(size);
        r = GetAdaptersAddresses(AF_UNSPEC, flags, NULL, (PIP_ADAPTER_ADDRESSES)buf.data(), &size);
    }
    if (r != NO_ERROR) return NET_NONE;

    bool wifi = false, wired = false;
    for (PIP_ADAPTER_ADDRESSES a = (PIP_ADAPTER_ADDRESSES)buf.data(); a != NULL; a = a->Next)
    {
        if (a->OperStatus != IfOperStatusUp || a->FirstGatewayAddress == NULL) continue;
        if (a->IfType == IF_TYPE_IEEE80211) wifi = true;
        else if (a->IfType == IF_TYPE_ETHERNET_CSMACD) wired = true;
    }
    if (wifi) return NET_WIFI;
    return wired ? NET_WIRED : NET_NONE;
}

int GetWifiSignal(std::string* name)
{
    HANDLE client = NULL;
    DWORD  version = 0;
    if (WlanOpenHandle(2, NULL, &version, &client) != ERROR_SUCCESS) return -1;

    int signal = -1;
    PWLAN_INTERFACE_INFO_LIST list = NULL;
    if (WlanEnumInterfaces(client, NULL, &list) == ERROR_SUCCESS)
    {
        for (DWORD i = 0; i < list->dwNumberOfItems && signal < 0; i++)
        {
            if (list->InterfaceInfo[i].isState != wlan_interface_state_connected) continue;
            DWORD size = 0;
            PWLAN_CONNECTION_ATTRIBUTES conn = NULL;
            if (WlanQueryInterface(client, &list->InterfaceInfo[i].InterfaceGuid, wlan_intf_opcode_current_connection,
                                   NULL, &size, (PVOID*)&conn, NULL) == ERROR_SUCCESS && conn != NULL)
            {
                signal = (int)conn->wlanAssociationAttributes.wlanSignalQuality;
                // Up to 32 bytes without an end, normally UTF-8: anything else is left out
                const DOT11_SSID& ssid = conn->wlanAssociationAttributes.dot11Ssid;
                const char* text = (const char*)ssid.ucSSID;
                const int   len = ssid.uSSIDLength <= DOT11_SSID_MAX_LENGTH ? (int)ssid.uSSIDLength : 0;
                bool ok = len > 0 && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, len, NULL, 0) > 0;
                for (int c = 0; c < len; c++) if (ssid.ucSSID[c] < 32) ok = false;
                if (name && ok) name->assign(text, len);
                WlanFreeMemory(conn);
            }
        }
        WlanFreeMemory(list);
    }
    WlanCloseHandle(client, NULL);
    return signal;
}

// ------------------------------------------------------------------------------------
// Power (shut down / restart / sleep)
// ------------------------------------------------------------------------------------

// A program may only turn the computer off after enabling the shutdown privilege
static bool EnableShutdownPrivilege()
{
    HANDLE token;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) return false;

    TOKEN_PRIVILEGES tp = {};
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    bool ok = LookupPrivilegeValueW(NULL, L"SeShutdownPrivilege", &tp.Privileges[0].Luid) &&
              AdjustTokenPrivileges(token, FALSE, &tp, 0, NULL, NULL) &&
              GetLastError() == ERROR_SUCCESS;
    CloseHandle(token);
    return ok;
}

bool SystemShutdown()
{
    if (!EnableShutdownPrivilege()) return false;
    return ExitWindowsEx(EWX_SHUTDOWN | EWX_POWEROFF, SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_FLAG_PLANNED) != FALSE;
}

bool SystemRestart()
{
    if (!EnableShutdownPrivilege()) return false;
    return ExitWindowsEx(EWX_REBOOT, SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_FLAG_PLANNED) != FALSE;
}

bool SystemSleep()
{
    if (!EnableShutdownPrivilege()) return false;
    return SetSuspendState(FALSE, FALSE, FALSE) != FALSE;     // FALSE = sleep, not hibernate
}

// ------------------------------------------------------------------------------------
// Dark title bar
// ------------------------------------------------------------------------------------
void SetDarkTitleBar(void* window)
{
    HWND hwnd = (HWND)window;
    if (hwnd == NULL) return;

    BOOL dark = TRUE;
    // 20 = DWMWA_USE_IMMERSIVE_DARK_MODE; Windows 10 before build 19041 used 19
    if (FAILED(DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark))))
        DwmSetWindowAttribute(hwnd, 19, &dark, sizeof(dark));

    // Windows 10 keeps the light title bar until the frame is painted again:
    // switching the "active" look off and back on repaints it right away
    bool active = (GetActiveWindow() == hwnd);
    SendMessageW(hwnd, WM_NCACTIVATE, active ? FALSE : TRUE, 0);
    SendMessageW(hwnd, WM_NCACTIVATE, active ? TRUE : FALSE, 0);
}

// ------------------------------------------------------------------------------------
// Graphics card
// ------------------------------------------------------------------------------------
std::string GetGpuName()
{
    const char* renderer = (const char*)glGetString(GL_RENDERER);
    if (renderer == NULL) return "Unknown GPU";
    std::string name = renderer;
    size_t slash = name.find('/');              // NVIDIA adds "/PCIe/SSE2"
    if (slash != std::string::npos) name.resize(slash);
    return name;
}

bool IsIntegratedGpu(const std::string& name)
{
    std::string n;
    for (char c : name) n += (char)tolower((unsigned char)c);
    if (n.find("nvidia") != std::string::npos) return false;
    if (n.find("intel") != std::string::npos)  return n.find("arc") == std::string::npos;    // Arc = dedicated
    // AMD: dedicated cards are "Radeon RX / Pro / R9..."; the built-in ones are
    // "Radeon(TM) Graphics", "Radeon Vega ... Graphics", "Radeon 780M"...
    if (n.find("radeon") != std::string::npos)
        return n.find(" rx ") == std::string::npos && n.find("rx ") != 0 && n.find(" pro") == std::string::npos;
    return false;
}

// ------------------------------------------------------------------------------------
// System information (Settings > About > System info)
// ------------------------------------------------------------------------------------
static std::string Narrow(const std::wstring& w)
{
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), NULL, 0, NULL, NULL);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, NULL, NULL);
    return s;
}

// Text value from the registry ("" when missing)
static std::string RegText(HKEY root, const wchar_t* key, const wchar_t* name)
{
    wchar_t buffer[256] = L"";
    DWORD   size = sizeof(buffer);
    if (RegGetValueW(root, key, name, RRF_RT_REG_SZ, NULL, buffer, &size) != ERROR_SUCCESS) return "";
    return Narrow(buffer);
}

std::string GetOsName()
{
    const wchar_t* key = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    std::string product = RegText(HKEY_LOCAL_MACHINE, key, L"ProductName");     // "Windows 10 Pro"
    std::string version = RegText(HKEY_LOCAL_MACHINE, key, L"DisplayVersion");  // "22H2"
    std::string build = RegText(HKEY_LOCAL_MACHINE, key, L"CurrentBuild");      // "19045"
    if (product.empty()) product = "Windows";

    // Windows 11 still says "Windows 10" in ProductName; build 22000+ is Windows 11
    size_t ten = product.find("Windows 10");
    if (ten != std::string::npos && atoi(build.c_str()) >= 22000) product.replace(ten, 10, "Windows 11");

    std::string text = product;
    if (!version.empty()) text += " " + version;
    if (!build.empty())   text += " (build " + build + ")";
    return text;
}

std::string GetCpuName()
{
    std::string name = RegText(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString");
    while (!name.empty() && name.back() == ' ') name.pop_back();             // Some CPUs pad the name
    size_t start = name.find_first_not_of(' ');
    return (start == std::string::npos) ? "Unknown CPU" : name.substr(start);
}

int GetCpuThreads() { return (int)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS); }

bool GetMemoryInfo(double& totalGB, double& freeGB)
{
    MEMORYSTATUSEX m = { sizeof(m) };
    if (!GlobalMemoryStatusEx(&m)) return false;
    totalGB = m.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);
    freeGB = m.ullAvailPhys / (1024.0 * 1024.0 * 1024.0);
    return true;
}

bool GetDiskInfo(double& totalGB, double& freeGB)
{
    ULARGE_INTEGER freeBytes, totalBytes;
    if (!GetDiskFreeSpaceExW(NULL, &freeBytes, &totalBytes, NULL)) return false;     // Drive of the launcher
    totalGB = totalBytes.QuadPart / (1024.0 * 1024.0 * 1024.0);
    freeGB = freeBytes.QuadPart / (1024.0 * 1024.0 * 1024.0);
    return true;
}

double GetUptimeSeconds() { return GetTickCount64() / 1000.0; }

std::string GetGlVersion()
{
    const char* version = (const char*)glGetString(GL_VERSION);
    const char* vendor = (const char*)glGetString(GL_VENDOR);
    std::string text = version ? version : "Unknown";
    if (vendor) text += std::string("  -  ") + vendor;
    return text;
}

// ------------------------------------------------------------------------------------
// The computer compared with the requirements of a game
// ------------------------------------------------------------------------------------

// All graphics cards and the newest DirectX one of them can do (12 only with the full feature level)
static void ReadGpus(PcSpecs& pc)
{
    IDXGIFactory1* factory = NULL;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&factory))) return;

    // Loaded by hand: Windows 7 and 8 have no d3d12.dll
    HMODULE d3d12 = LoadLibraryExW(L"d3d12.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    PFN_D3D12_CREATE_DEVICE create12 = d3d12 ? (PFN_D3D12_CREATE_DEVICE)GetProcAddress(d3d12, "D3D12CreateDevice") : NULL;

    IDXGIAdapter1* adapter = NULL;
    for (UINT i = 0; factory->EnumAdapters1(i, &adapter) == S_OK; i++)
    {
        DXGI_ADAPTER_DESC1 desc = {};
        if (SUCCEEDED(adapter->GetDesc1(&desc)) && !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
        {
            pc.gpus.push_back(Narrow(desc.Description));
            D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_9_1;
            int directX = 9;
            if (create12 && SUCCEEDED(create12(adapter, D3D_FEATURE_LEVEL_12_0, __uuidof(ID3D12Device), NULL))) directX = 12;
            else if (SUCCEEDED(D3D11CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, NULL, 0, NULL, 0, D3D11_SDK_VERSION, NULL, &level, NULL)))
                directX = level >= D3D_FEATURE_LEVEL_11_0 ? 11 : level >= D3D_FEATURE_LEVEL_10_0 ? 10 : 9;
            if (directX > pc.directX) pc.directX = directX;
        }
        SafeRelease(adapter);
    }
    SafeRelease(factory);
    if (d3d12) FreeLibrary(d3d12);
}

static int PhysicalCores()
{
    DWORD size = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, NULL, &size);
    std::vector<unsigned char> data(size);
    if (size == 0 || !GetLogicalProcessorInformationEx(RelationProcessorCore, (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)data.data(), &size)) return 0;
    int cores = 0;
    for (DWORD pos = 0; pos < size; pos += ((PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)(data.data() + pos))->Size) cores++;
    return cores;
}

PcSpecs GetPcSpecs()
{
    static std::mutex mutex;
    static PcSpecs    pc;
    static bool       known = false;
    std::lock_guard<std::mutex> lock(mutex);
    if (!known)
    {
        known = true;
        const int build = atoi(RegText(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"CurrentBuild").c_str());
        pc.windows = build >= 22000 ? 110 : build >= 10240 ? 100 : build >= 9600 ? 63 : build >= 9200 ? 62 : build >= 7600 ? 61 : 0;
        pc.cpu = GetCpuName();
        pc.cores = PhysicalCores();
        ULONGLONG kb = 0;                           // Built in memory: Windows itself sees a bit less
        double    total = 0.0, unused = 0.0;
        if (GetPhysicallyInstalledSystemMemory(&kb)) pc.memoryGB = kb / (1024.0 * 1024.0);
        else if (GetMemoryInfo(total, unused)) pc.memoryGB = ceil(total);
        ReadGpus(pc);
    }

    // Free space changes: read every time. The best fixed drive, a game can be installed on any
    pc.freeDiskGB = 0.0;
    const DWORD drives = GetLogicalDrives();
    for (int i = 0; i < 26; i++)
    {
        if (!(drives & (1u << i))) continue;
        const wchar_t  root[] = { (wchar_t)(L'A' + i), L':', L'\\', 0 };
        ULARGE_INTEGER freeBytes;
        if (GetDriveTypeW(root) == DRIVE_FIXED && GetDiskFreeSpaceExW(root, &freeBytes, NULL, NULL))
            pc.freeDiskGB = (std::max)(pc.freeDiskGB, freeBytes.QuadPart / (1024.0 * 1024.0 * 1024.0));
    }
    return pc;
}

// ------------------------------------------------------------------------------------
// Battery and power settings: only on Linux for now. Here the values just live in memory.
// ------------------------------------------------------------------------------------

static int  gPowerProfile = POWER_BALANCED;
static bool gBatterySaver = false;
static int  gChargeLimit  = 100;

bool PowerSettingsSupported()          { return false; }
int  GetPowerProfile()                 { return gPowerProfile; }
bool SetPowerProfile(int profile)      { gPowerProfile = profile; return false; }
bool GetBatterySaver()                 { return gBatterySaver; }
bool SetBatterySaver(bool on)          { gBatterySaver = on; return false; }
int  GetChargeLimit()                  { return gChargeLimit; }
bool SetChargeLimit(int percent)       { gChargeLimit = percent; return false; }

// ----- Wi-Fi control, pretended -----
static bool        gWifiOn = true;
static bool        gWifiChosen = false;     // false = what Windows says, true = gWifiChoice (empty = disconnected)
static std::string gWifiChoice;
static WifiNetwork gWifiReal = { "", -1, true };      // The one Windows is connected to
static ULONGLONG   gWifiConnectUntil = 0;
static const WifiNetwork kWifiMadeUp[] = { { "Home 5G", 82, true }, { "Living room", 54, true }, { "Guest", 28, false } };

bool GetWifiOn()       { return gWifiOn; }
void SetWifiOn(bool on) { gWifiOn = on; }
void DisconnectWifi()  { gWifiChosen = true; gWifiChoice.clear(); }
bool WifiConnecting()  { return GetTickCount64() < gWifiConnectUntil; }

void ConnectWifi(const std::string& name)
{
    gWifiChosen = name != gWifiReal.name;           // Back to the real one: Windows tells its state again
    gWifiChoice = name;
    gWifiConnectUntil = GetTickCount64() + 1500;
}

std::vector<WifiNetwork> GetWifiNetworks(const std::string& current)
{
    std::vector<WifiNetwork> list;
    if (!gWifiOn) return list;
    if (!gWifiReal.name.empty() && gWifiReal.name != current) list.push_back(gWifiReal);
    for (const WifiNetwork& n : kWifiMadeUp) if (n.name != current && n.name != gWifiReal.name) list.push_back(n);
    return list;
}

void ApplyWifiState(NetState& state, int& signal, std::string& name)
{
    if (state == NET_WIRED) return;
    if (state == NET_WIFI)
    {
        if (name.empty()) name = "Wi-Fi";           // Windows does not tell it
        gWifiReal.name = name;
        gWifiReal.signal = signal;
    }
    if (gWifiOn && !gWifiChosen) return;
    state = NET_NONE; signal = -1; name.clear();
    if (!gWifiOn || gWifiChoice.empty()) return;
    state = NET_WIFI; name = gWifiChoice;
    for (const WifiNetwork& n : kWifiMadeUp) if (n.name == name) signal = n.signal;
}
// ----- end -----
