// Windows implementation of platform.h. Do NOT include raylib.h here.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>
#include <wincodec.h>
#include <wincrypt.h>
#include <shellapi.h>
#include <powrprof.h>
#include <dwmapi.h>

#include <mutex>
#include <thread>

#include "platform/platform.h"

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "powrprof.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")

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

bool HttpGet(const std::string& url, std::vector<unsigned char>& body, int& status)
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

    bool ok = false;
    HINTERNET connect = WinHttpConnect(session, host.c_str(), uc.nPort, 0);
    HINTERNET request = NULL;
    if (connect)
        request = WinHttpOpenRequest(connect, L"GET", path.c_str(), NULL, WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES, (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0);

    if (request &&
        WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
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
// Shell (terminal screen): hidden cmd.exe with its input / output connected to pipes.
// It runs inside a job object, so stopping it also ends every program it started.
// ------------------------------------------------------------------------------------
namespace {

struct ShellState
{
    HANDLE      process = NULL;
    HANDLE      job = NULL;
    HANDLE      inWrite = NULL;     // Our end of the shell's input
    HANDLE      outRead = NULL;     // Our end of the shell's output (stdout + stderr)
    std::thread reader;
    std::mutex  mutex;
    std::string pending;            // Read from the pipe, not yet taken by ShellRead
};

ShellState gShell;

void ShellReaderThread(HANDLE pipe)
{
    char  buf[4096];
    DWORD got = 0;
    while (ReadFile(pipe, buf, sizeof(buf), &got, NULL) && got > 0)
    {
        std::lock_guard<std::mutex> lock(gShell.mutex);
        gShell.pending.append(buf, got);
    }
}

} // namespace

const char* ShellName() { return "cmd.exe"; }

bool ShellStart()
{
    ShellStop();

    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE inRead = NULL, inWrite = NULL, outRead = NULL, outWrite = NULL;
    if (!CreatePipe(&outRead, &outWrite, &sa, 0)) return false;
    if (!CreatePipe(&inRead, &inWrite, &sa, 0))
    {
        CloseHandle(outRead);
        CloseHandle(outWrite);
        return false;
    }
    // Our ends must not be inherited, otherwise the pipes never report "closed"
    SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(inWrite, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = inRead;
    si.hStdOutput = outWrite;
    si.hStdError = outWrite;

    // UTF-8 output (chcp 65001), starting in the user's home folder
    wchar_t cmdLine[] = L"cmd.exe /Q /K chcp 65001 >nul";
    wchar_t home[MAX_PATH] = L"";
    GetEnvironmentVariableW(L"USERPROFILE", home, MAX_PATH);

    PROCESS_INFORMATION pi = {};
    BOOL ok = CreateProcessW(NULL, cmdLine, NULL, NULL, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED,
                             NULL, home[0] ? home : NULL, &si, &pi);
    CloseHandle(inRead);        // The shell has its own copies now
    CloseHandle(outWrite);
    if (!ok)
    {
        CloseHandle(inWrite);
        CloseHandle(outRead);
        return false;
    }

    HANDLE job = CreateJobObjectW(NULL, NULL);
    if (job)
    {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION info = {};
        info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info));
        AssignProcessToJobObject(job, pi.hProcess);
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);

    gShell.process = pi.hProcess;
    gShell.job = job;
    gShell.inWrite = inWrite;
    gShell.outRead = outRead;
    {
        std::lock_guard<std::mutex> lock(gShell.mutex);
        gShell.pending.clear();
    }
    gShell.reader = std::thread(ShellReaderThread, outRead);
    return true;
}

void ShellStop()
{
    if (gShell.process == NULL) return;

    if (gShell.job) TerminateJobObject(gShell.job, 1);      // The shell and all its programs
    else            TerminateProcess(gShell.process, 1);
    WaitForSingleObject(gShell.process, 2000);

    CloseHandle(gShell.inWrite);
    CancelIoEx(gShell.outRead, NULL);                       // Wake the reader if still waiting
    if (gShell.reader.joinable()) gShell.reader.join();
    CloseHandle(gShell.outRead);
    if (gShell.job) CloseHandle(gShell.job);
    CloseHandle(gShell.process);
    gShell.process = gShell.job = gShell.inWrite = gShell.outRead = NULL;
}

bool ShellRunning()
{
    return gShell.process != NULL && WaitForSingleObject(gShell.process, 0) == WAIT_TIMEOUT;
}

void ShellWrite(const std::string& text)
{
    if (gShell.inWrite == NULL) return;
    DWORD written = 0;
    WriteFile(gShell.inWrite, text.data(), (DWORD)text.size(), &written, NULL);
}

std::string ShellRead()
{
    std::lock_guard<std::mutex> lock(gShell.mutex);
    std::string out;
    out.swap(gShell.pending);
    return out;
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
