// Windows implementation of platform.h. Do NOT include raylib.h here.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>     // Before windows.h: needed by iphlpapi.h (network status)
#include <windows.h>
#include <winhttp.h>
#include <wincodec.h>
#include <wincrypt.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <propsys.h>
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
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "propsys.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "powrprof.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "wlanapi.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d11.lib")

// Text of the app (UTF-8) to the kind of text that the functions of Windows want.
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

// Sends one request to the internet and waits for the whole answer. Slow: only from a worker thread, never from
// drawing.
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

// Downloads one address. false = no connection; "status" is the answer of the server (200 = OK).
bool HttpGet(const std::string& url, std::vector<unsigned char>& body, int& status)
{
    return HttpRequest("GET", url, "", "", body, status);
}

// ------------------------------------------------------------------------------------
// Image decoding (Windows Imaging Component: JPG, PNG, BMP, GIF, TIFF...)
// ------------------------------------------------------------------------------------
template <typename T> static void SafeRelease(T*& p) { if (p) { p->Release(); p = NULL; } }

// Turns the bytes of a picture file (JPG, PNG...) into pixels. The decoder of Windows does the work.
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

// ----- Folders and files -----

// The way back from Widen: text of Windows to the text of the app.
static std::string Narrow(const wchar_t* w)
{
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (n <= 1) return "";
    std::string s(n - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, NULL, NULL);
    return s;
}

// Reads what is in a folder: names, sizes, dates. false = no access or the folder is gone; hidden and system
// files are left out.
bool ListFolder(const std::string& path, std::vector<FileEntry>& entries)
{
    entries.clear();
    std::wstring find = Widen(path);
    if (find.empty()) return false;
    if (find.back() != L'\\') find += L'\\';
    if (find.size() > 200 && find.compare(0, 2, L"\\\\") != 0) find = L"\\\\?\\" + find;     // Longer than MAX_PATH
    find += L'*';

    WIN32_FIND_DATAW data;
    HANDLE h = FindFirstFileExW(find.c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;       // An empty drive has not even "."
    std::vector<WIN32_FIND_DATAW> found;
    do
    {
        if (data.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) continue;
        if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0) continue;
        found.push_back(data);
    } while (FindNextFileW(h, &data));
    FindClose(h);

    // Like the Explorer: "File 2" is before "File 10"
    std::sort(found.begin(), found.end(), [](const WIN32_FIND_DATAW& a, const WIN32_FIND_DATAW& b)
    {
        const bool fa = (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0, fb = (b.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        return fa != fb ? fa : StrCmpLogicalW(a.cFileName, b.cFileName) < 0;
    });
    entries.reserve(found.size());
    for (const WIN32_FIND_DATAW& d : found)
    {
        FileEntry e;
        e.name = Narrow(d.cFileName);
        e.folder = (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        e.size = ((unsigned long long)d.nFileSizeHigh << 32) | d.nFileSizeLow;
        auto seconds = [](const FILETIME& ft)           // 100 ns since 1601 -> seconds since 1970
        {
            const unsigned long long t = ((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
            return t == 0 ? 0LL : (long long)(t / 10000000ULL) - 11644473600LL;
        };
        e.changed = seconds(d.ftLastWriteTime);
        e.created = seconds(d.ftCreationTime);
        e.cloud = (d.dwFileAttributes & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS)) != 0;
        entries.push_back(e);
    }
    return true;
}

// First list of Settings > Files: Desktop, Downloads and so on, then all the drives.
std::vector<FilePlace> GetFilePlaces()
{
    std::vector<FilePlace> places;
    const KNOWNFOLDERID* folders[] = { &FOLDERID_Desktop, &FOLDERID_Downloads, &FOLDERID_Documents, &FOLDERID_Pictures, &FOLDERID_Music, &FOLDERID_Videos };
    for (int i = 0; i < PLACE_DRIVE; i++)
    {
        PWSTR path = NULL;
        if (SUCCEEDED(SHGetKnownFolderPath(*folders[i], 0, NULL, &path)))
        {
            FilePlace p;
            p.kind = i;
            p.path = Narrow(path);
            places.push_back(p);
        }
        CoTaskMemFree(path);
    }

    DWORD oldMode = 0;
    SetThreadErrorMode(SEM_FAILCRITICALERRORS, &oldMode);       // No "insert a disk" window for an empty card reader
    const DWORD drives = GetLogicalDrives();
    for (int i = 0; i < 26; i++)
    {
        if (!(drives & (1u << i))) continue;
        const wchar_t root[] = { (wchar_t)(L'A' + i), L':', L'\\', 0 };
        const UINT type = GetDriveTypeW(root);
        if (type == DRIVE_NO_ROOT_DIR || type == DRIVE_UNKNOWN) continue;
        FilePlace p;
        p.path = Narrow(root);
        if (type != DRIVE_REMOTE)           // One that is not connected would take long
        {
            wchar_t label[MAX_PATH + 1] = L"";
            if (!GetVolumeInformationW(root, label, MAX_PATH + 1, NULL, NULL, NULL, NULL, 0)) continue;      // Nothing in it
            p.name = Narrow(label);
            ULARGE_INTEGER freeBytes, totalBytes;
            if (GetDiskFreeSpaceExW(root, &freeBytes, &totalBytes, NULL))
            {
                p.totalGB = totalBytes.QuadPart / (1024.0 * 1024.0 * 1024.0);
                p.freeGB = freeBytes.QuadPart / (1024.0 * 1024.0 * 1024.0);
            }
        }
        places.push_back(p);
    }
    SetThreadErrorMode(oldMode, NULL);
    return places;
}

// Loads a picture already made smaller to maxW x maxH, turned the right way up by its photo data.
static bool PicturePreview(const std::wstring& path, int maxW, int maxH, FilePreview& out)
{
    IWICImagingFactory*    factory = NULL;
    IWICBitmapDecoder*     decoder = NULL;
    IWICBitmapFrameDecode* frame = NULL;
    IWICFormatConverter*   first = NULL;
    IWICFormatConverter*   converter = NULL;
    IWICBitmapScaler*      scaler = NULL;
    IWICBitmap*            shrunk = NULL;
    IWICBitmapFlipRotator* turned = NULL;
    UINT w = 0, h = 0;
    bool ok = false;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(), NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) &&
        SUCCEEDED(decoder->GetFrame(0, &frame)) && SUCCEEDED(frame->GetSize(&w, &h)) && w > 0 && h > 0)
    {
        // Photos of a phone are often saved lying, with a note how to turn them
        int orientation = 1;
        IWICMetadataQueryReader* notes = NULL;
        if (SUCCEEDED(frame->GetMetadataQueryReader(&notes)))
        {
            PROPVARIANT v;
            PropVariantInit(&v);
            if (SUCCEEDED(notes->GetMetadataByName(L"/app1/ifd/{ushort=274}", &v)) && v.vt == VT_UI2) orientation = v.uiVal;
            PropVariantClear(&v);
        }
        SafeRelease(notes);
        static const int kTurns[9] = { WICBitmapTransformRotate0, WICBitmapTransformRotate0, WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate180, WICBitmapTransformFlipVertical,
            WICBitmapTransformRotate90 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate90, WICBitmapTransformRotate270 | WICBitmapTransformFlipHorizontal, WICBitmapTransformRotate270 };
        if (orientation < 1 || orientation > 8) orientation = 1;
        const bool lying = orientation >= 5;

        out.fullW = (int)(lying ? h : w);
        out.fullH = (int)(lying ? w : h);
        const double scale = std::min(1.0, std::min((double)maxW / out.fullW, (double)maxH / out.fullH));
        const UINT sw = (UINT)std::max(1.0, floor(w * scale + 0.5)), sh = (UINT)std::max(1.0, floor(h * scale + 0.5));
        UINT tw = 0, th = 0;
        // The scaler gives BGRA whatever it gets, so the order of the colors is set after it
        if (SUCCEEDED(factory->CreateFormatConverter(&first)) &&
            SUCCEEDED(first->Initialize(frame, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom)) &&
            SUCCEEDED(factory->CreateBitmapScaler(&scaler)) && SUCCEEDED(scaler->Initialize(first, sw, sh, WICBitmapInterpolationModeFant)) &&
            SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
            SUCCEEDED(converter->Initialize(scaler, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom)) &&
            SUCCEEDED(factory->CreateBitmapFromSource(converter, WICBitmapCacheOnLoad, &shrunk)) &&
            SUCCEEDED(factory->CreateBitmapFlipRotator(&turned)) && SUCCEEDED(turned->Initialize(shrunk, (WICBitmapTransformOptions)kTurns[orientation])) &&
            SUCCEEDED(turned->GetSize(&tw, &th)))
        {
            out.rgba.resize((size_t)tw * th * 4);
            ok = SUCCEEDED(turned->CopyPixels(NULL, tw * 4, (UINT)out.rgba.size(), out.rgba.data()));
            out.width = (int)tw;
            out.height = (int)th;
        }
    }
    SafeRelease(turned);
    SafeRelease(shrunk);
    SafeRelease(converter);
    SafeRelease(scaler);
    SafeRelease(first);
    SafeRelease(frame);
    SafeRelease(decoder);
    SafeRelease(factory);
    return ok;
}

// The small picture of the Explorer. Only a real one, not the icon of the program
static bool ShellPreview(const std::wstring& path, int maxW, int maxH, FilePreview& out)
{
    IShellItemImageFactory* item = NULL;
    HBITMAP bitmap = NULL;
    bool ok = false;
    if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), NULL, IID_PPV_ARGS(&item))) &&
        SUCCEEDED(item->GetImage(SIZE{ maxW, maxH }, SIIGBF_THUMBNAILONLY, &bitmap)) && bitmap)
    {
        BITMAP bm = {};
        GetObjectW(bitmap, sizeof(bm), &bm);
        BITMAPINFO info = {};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = bm.bmWidth;
        info.bmiHeader.biHeight = -bm.bmHeight;             // From the top
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        out.rgba.resize((size_t)bm.bmWidth * bm.bmHeight * 4);
        HDC dc = GetDC(NULL);
        ok = bm.bmWidth > 0 && bm.bmHeight > 0 && GetDIBits(dc, bitmap, 0, bm.bmHeight, out.rgba.data(), &info, DIB_RGB_COLORS) == bm.bmHeight;
        ReleaseDC(NULL, dc);
        for (size_t i = 0; i + 3 < out.rgba.size(); i += 4)
        {
            std::swap(out.rgba[i], out.rgba[i + 2]);        // BGR
            out.rgba[i + 3] = 255;
        }
        out.width = bm.bmWidth;
        out.height = bm.bmHeight;
    }
    if (bitmap) DeleteObject(bitmap);
    SafeRelease(item);
    return ok;
}

// Reads the size of a picture or video and the length of a film or song. Can take long, so on a worker thread.
void GetFileDetails(const std::string& path, FileDetails& out)
{
    const HRESULT init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IPropertyStore* store = NULL;
    if (SUCCEEDED(SHGetPropertyStoreFromParsingName(Widen(path).c_str(), NULL, GPS_DEFAULT, IID_PPV_ARGS(&store))))
    {
        auto number = [&](const wchar_t* name) -> unsigned long long
        {
            PROPERTYKEY key;
            PROPVARIANT v;
            PropVariantInit(&v);
            unsigned long long n = 0;
            if (SUCCEEDED(PSGetPropertyKeyFromName(name, &key)) && SUCCEEDED(store->GetValue(key, &v)))
                n = v.vt == VT_UI4 ? v.ulVal : v.vt == VT_UI8 ? v.uhVal.QuadPart : 0;
            PropVariantClear(&v);
            return n;
        };
        out.width = (int)number(L"System.Image.HorizontalSize");
        out.height = (int)number(L"System.Image.VerticalSize");
        if (out.width == 0) { out.width = (int)number(L"System.Video.FrameWidth"); out.height = (int)number(L"System.Video.FrameHeight"); }
        out.seconds = number(L"System.Media.Duration") / 10000000.0;
    }
    SafeRelease(store);
    if (SUCCEEDED(init)) CoUninitialize();
}

// Small picture of a file: from the picture itself, else the one Windows shows in the Explorer.
bool GetFilePreview(const std::string& path, bool picture, int maxW, int maxH, FilePreview& out)
{
    const HRESULT init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    const std::wstring file = Widen(path);
    const bool ok = (picture && PicturePreview(file, maxW, maxH, out)) || ShellPreview(file, maxW, maxH, out);
    if (SUCCEEDED(init)) CoUninitialize();
    return ok;
}

// ----- Changes of files -----

static std::wstring LongPath(const std::wstring& path)      // Paths over MAX_PATH need the prefix
{
    return path.size() > 240 && path.compare(0, 2, L"\\\\") != 0 ? L"\\\\?\\" + path : path;
}

// Can a file be called this on Windows? Forbidden are signs like : or ?, a dot at the end and names like CON.
static bool FileNameAllowed(const std::wstring& name)
{
    if (name.empty() || name.size() > 255 || name.back() == L'.' || name.back() == L' ') return false;
    for (wchar_t c : name) if (c < 32 || wcschr(L"<>:\"/\\|?*", c)) return false;
    // Names of devices, also with an extension
    std::wstring base = name.substr(0, name.find(L'.'));
    for (const wchar_t* bad : { L"CON", L"PRN", L"AUX", L"NUL" }) if (_wcsicmp(base.c_str(), bad) == 0) return false;
    if (base.size() == 4 && (_wcsnicmp(base.c_str(), L"COM", 3) == 0 || _wcsnicmp(base.c_str(), L"LPT", 3) == 0) && base[3] >= L'1' && base[3] <= L'9') return false;
    return true;
}

// What went wrong in the last call of Windows, in our words (FileResult).
static FileResult LastFileError()
{
    const DWORD e = GetLastError();
    return e == ERROR_ALREADY_EXISTS || e == ERROR_FILE_EXISTS ? FILE_EXISTS : e == ERROR_INVALID_NAME ? FILE_BAD_NAME : FILE_FAILED;
}

// Gives a file or folder another name in the same folder. It never replaces another file, then the result is
// FILE_EXISTS.
FileResult RenameFile(const std::string& path, const std::string& name)
{
    const std::wstring from = Widen(path), to = Widen(name);
    if (!FileNameAllowed(to)) return FILE_BAD_NAME;
    const std::wstring folder = from.substr(0, from.rfind(L'\\') + 1);
    return MoveFileExW(LongPath(from).c_str(), LongPath(folder + to).c_str(), 0) ? FILE_OK : LastFileError();
}

// Makes a new empty folder.
FileResult CreateFolder(const std::string& folder, const std::string& name)
{
    std::wstring path = Widen(folder);
    const std::wstring wide = Widen(name);
    if (!FileNameAllowed(wide)) return FILE_BAD_NAME;
    if (path.back() != L'\\') path += L'\\';
    return CreateDirectoryW(LongPath(path + wide).c_str(), NULL) ? FILE_OK : LastFileError();
}

static bool OpenTheClipboard(HWND window)       // Another program can have it open for a moment
{
    for (int i = 0; i < 10; i++)
    {
        if (OpenClipboard(window)) return true;
        Sleep(10);
    }
    return false;
}

// Puts a file on the clipboard like Ctrl+C (or Ctrl+X with "cut") in the Explorer. Nothing is copied until the
// paste.
bool CopyToClipboard(void* window, const std::string& path, bool cut)
{
    const std::wstring file = Widen(path);
    const size_t bytes = sizeof(DROPFILES) + (file.size() + 2) * sizeof(wchar_t);       // The list ends with two zeros
    HGLOBAL files = GlobalAlloc(GHND, bytes), effect = GlobalAlloc(GHND, sizeof(DWORD));
    bool ok = false;
    if (files && effect && OpenTheClipboard((HWND)window))
    {
        DROPFILES* drop = (DROPFILES*)GlobalLock(files);
        drop->pFiles = sizeof(DROPFILES);
        drop->fWide = TRUE;
        memcpy((BYTE*)drop + sizeof(DROPFILES), file.c_str(), file.size() * sizeof(wchar_t));
        GlobalUnlock(files);
        *(DWORD*)GlobalLock(effect) = cut ? DROPEFFECT_MOVE : DROPEFFECT_COPY | DROPEFFECT_LINK;        // Like the Explorer
        GlobalUnlock(effect);

        EmptyClipboard();
        if (SetClipboardData(CF_HDROP, files))          // Now it belongs to the clipboard
        {
            files = NULL;
            ok = true;
            if (SetClipboardData(RegisterClipboardFormatW(L"Preferred DropEffect"), effect)) effect = NULL;
            else if (cut) { EmptyClipboard(); ok = false; }
        }
        CloseClipboard();
    }
    if (files) GlobalFree(files);
    if (effect) GlobalFree(effect);
    return ok;
}

// Opens the Properties window of Windows for a file.
void ShowFileProperties(void* window, const std::string& path)
{
    const std::wstring file = Widen(path);
    SHELLEXECUTEINFOW info = {};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_INVOKEIDLIST | SEE_MASK_FLAG_NO_UI;
    info.hwnd = (HWND)window;
    info.lpVerb = L"properties";
    info.lpFile = file.c_str();
    info.nShow = SW_SHOWNORMAL;
    ShellExecuteExW(&info);
}

// Watches an operation of the shell: how new files are named, and that nothing is deleted where there is no Recycle Bin.
// Lives on the stack, longer than the operation
struct FileWatcher : IFileOperationProgressSink
{
    std::wstring newName;
    bool noTrash = false;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override
    {
        if (id == __uuidof(IUnknown) || id == __uuidof(IFileOperationProgressSink)) { *out = this; return S_OK; }
        *out = NULL;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE StartOperations() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE FinishOperations(HRESULT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreRenameItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem* made) override { return Made(made); }
    HRESULT STDMETHODCALLTYPE PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem* made) override { return Made(made); }
    HRESULT STDMETHODCALLTYPE PreDeleteItem(DWORD flags, IShellItem*) override
    {
        if (flags & TSF_DELETE_RECYCLE_IF_POSSIBLE) return S_OK;
        noTrash = true;
        return E_ABORT;
    }
    HRESULT STDMETHODCALLTYPE PostDeleteItem(DWORD, IShellItem*, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreNewItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE UpdateProgress(UINT, UINT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE ResetTimer() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PauseTimer() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE ResumeTimer() override { return S_OK; }

    HRESULT Made(IShellItem* item)
    {
        PWSTR path = NULL;
        if (item && SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
        {
            newName = PathFindFileNameW(path);          // The last one: the files inside of a folder are not reported
            CoTaskMemFree(path);
        }
        return S_OK;
    }
};

enum FileWork { WORK_COPY, WORK_MOVE, WORK_TRASH };

// Copies, moves or deletes files the way the Explorer does, with its window for the progress and questions.
// "watcher" learns how it ended.
static FileResult RunFileWork(HWND window, FileWork work, DWORD flags, const std::vector<std::wstring>& files, const std::wstring& folder, FileWatcher& watcher)
{
    IFileOperation* op = NULL;
    IShellItem*     to = NULL;
    FileResult      result = FILE_FAILED;
    HRESULT hr = CoCreateInstance(__uuidof(FileOperation), NULL, CLSCTX_ALL, IID_PPV_ARGS(&op));
    if (SUCCEEDED(hr)) hr = op->SetOperationFlags(flags);
    if (SUCCEEDED(hr) && window) hr = op->SetOwnerWindow(window);
    if (SUCCEEDED(hr) && work != WORK_TRASH) hr = SHCreateItemFromParsingName(folder.c_str(), NULL, IID_PPV_ARGS(&to));
    for (size_t i = 0; i < files.size() && SUCCEEDED(hr); i++)
    {
        IShellItem* item = NULL;
        hr = SHCreateItemFromParsingName(files[i].c_str(), NULL, IID_PPV_ARGS(&item));
        if (SUCCEEDED(hr))
            hr = work == WORK_COPY ? op->CopyItem(item, to, NULL, &watcher) : work == WORK_MOVE ? op->MoveItem(item, to, NULL, &watcher) : op->DeleteItem(item, &watcher);
        SafeRelease(item);
    }
    if (SUCCEEDED(hr))
    {
        hr = op->PerformOperations();
        BOOL aborted = FALSE;
        op->GetAnyOperationsAborted(&aborted);
        result = watcher.noTrash ? FILE_NO_TRASH : aborted || hr == HRESULT_FROM_WIN32(ERROR_CANCELLED) ? FILE_CANCELLED : SUCCEEDED(hr) ? FILE_OK : FILE_FAILED;
    }
    SafeRelease(to);
    SafeRelease(op);
    return result;
}

// Moves a file to the Recycle Bin. Where there is no bin nothing is deleted and the result is FILE_NO_TRASH.
FileResult MoveToTrash(void* window, const std::string& path)
{
    const HRESULT init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    FileWatcher watcher;
    // The app has asked already. FOF_WANTNUKEWARNING: Windows still asks when something is too big for the Recycle Bin
    const FileResult result = RunFileWork((HWND)window, WORK_TRASH, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOFX_RECYCLEONDELETE, { Widen(path) }, L"", watcher);
    if (SUCCEEDED(init)) CoUninitialize();
    return result;
}

// Copies (or moves after a cut) the files from the clipboard into a folder. Waits until it is done, so on a
// worker thread.
FileResult PasteFromClipboard(void* window, const std::string& folder, std::string& newName)
{
    std::vector<std::wstring> files;
    bool cut = false;
    if (!OpenTheClipboard(NULL)) return FILE_FAILED;
    if (HDROP drop = (HDROP)GetClipboardData(CF_HDROP))
        for (UINT i = 0, n = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0); i < n; i++)
        {
            std::wstring file(DragQueryFileW(drop, i, NULL, 0) + 1, L'\0');
            DragQueryFileW(drop, i, &file[0], (UINT)file.size());
            file.pop_back();                            // Its zero
            files.push_back(file);
        }
    if (HANDLE effect = GetClipboardData(RegisterClipboardFormatW(L"Preferred DropEffect")))
        if (const DWORD* value = (const DWORD*)GlobalLock(effect))
        {
            cut = (*value & DROPEFFECT_MOVE) != 0 && (*value & DROPEFFECT_COPY) == 0;
            GlobalUnlock(effect);
        }
    const DWORD content = GetClipboardSequenceNumber();
    CloseClipboard();
    if (files.empty()) return FILE_NOTHING;

    std::wstring to = Widen(folder);
    std::wstring from = files[0].substr(0, files[0].rfind(L'\\') + 1), end = to.back() == L'\\' ? to : to + L'\\';
    const bool same = _wcsicmp(from.c_str(), end.c_str()) == 0;
    if (same && cut) { newName = Narrow(PathFindFileNameW(files[0].c_str())); return FILE_OK; }    // It is there already

    const HRESULT init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    FileWatcher watcher;
    // Into the same folder: "File - Copy". Elsewhere Windows asks what to do with a file of the same name
    const DWORD flags = FOF_ALLOWUNDO | FOF_NOCONFIRMMKDIR | (same ? FOF_RENAMEONCOLLISION : 0);
    const FileResult result = RunFileWork((HWND)window, cut ? WORK_MOVE : WORK_COPY, flags, files, to, watcher);
    if (SUCCEEDED(init)) CoUninitialize();
    newName = Narrow(watcher.newName.c_str());

    // Moved: the old place in the clipboard is not there any more
    if (cut && result == FILE_OK && GetClipboardSequenceNumber() == content && OpenTheClipboard(NULL))
    {
        EmptyClipboard();
        CloseClipboard();
    }
    return result;
}

// Opens a file in the program that Windows has for it.
bool OpenFile(const std::string& path)
{
    const std::wstring file = Widen(path), folder = file.substr(0, file.rfind(L'\\') + 1);
    return (INT_PTR)ShellExecuteW(NULL, NULL, file.c_str(), NULL, folder.c_str(), SW_SHOWNORMAL) > 32;
}

// Folder where Steam is installed, "" = it is not.
std::string GetSteamInstallPath()
{
    char  buffer[MAX_PATH] = "";
    DWORD size = sizeof(buffer);
    if (RegGetValueA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath", RRF_RT_REG_SZ, NULL, buffer, &size) == ERROR_SUCCESS)
        return buffer;
    return "";
}

// Encrypts a text so that only this user of Windows can read it, for the logins of the stores. The result are
// hexadecimal digits.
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

// Decrypts a text from ProtectString. false = it is damaged or from another user.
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

// Charge in % and whether the charger is in. false = no battery, as in a desktop computer.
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

// Energy in the battery and how fast it changes; the remaining time is counted from it.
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

// Signal of the connected Wi-Fi in %, -1 = none. "name" gets the name of the network when Windows tells it.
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

// Turns the computer off. false = Windows did not allow it.
bool SystemShutdown()
{
    if (!EnableShutdownPrivilege()) return false;
    return ExitWindowsEx(EWX_SHUTDOWN | EWX_POWEROFF, SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_FLAG_PLANNED) != FALSE;
}

// Restarts the computer.
bool SystemRestart()
{
    if (!EnableShutdownPrivilege()) return false;
    return ExitWindowsEx(EWX_REBOOT, SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_FLAG_PLANNED) != FALSE;
}

// Puts the computer to sleep, the launcher goes on after it wakes up.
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

// Guesses from its name whether a graphics card is built into the processor. Used to pick the stronger one of
// two.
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

// Name and version of Windows for System info.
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

// Name of the processor for System info.
std::string GetCpuName()
{
    std::string name = RegText(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString");
    while (!name.empty() && name.back() == ' ') name.pop_back();             // Some CPUs pad the name
    size_t start = name.find_first_not_of(' ');
    return (start == std::string::npos) ? "Unknown CPU" : name.substr(start);
}

// How many threads the processor can run at once.
int GetCpuThreads() { return (int)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS); }

// Size of the memory and how much of it is free, in GB.
bool GetMemoryInfo(double& totalGB, double& freeGB)
{
    MEMORYSTATUSEX m = { sizeof(m) };
    if (!GlobalMemoryStatusEx(&m)) return false;
    totalGB = m.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);
    freeGB = m.ullAvailPhys / (1024.0 * 1024.0 * 1024.0);
    return true;
}

// Size and free space of the drive the launcher is on, in GB.
bool GetDiskInfo(double& totalGB, double& freeGB)
{
    ULARGE_INTEGER freeBytes, totalBytes;
    if (!GetDiskFreeSpaceExW(NULL, &freeBytes, &totalBytes, NULL)) return false;     // Drive of the launcher
    totalGB = totalBytes.QuadPart / (1024.0 * 1024.0 * 1024.0);
    freeGB = freeBytes.QuadPart / (1024.0 * 1024.0 * 1024.0);
    return true;
}

// How long the computer has been running.
double GetUptimeSeconds() { return GetTickCount64() / 1000.0; }

// Version of OpenGL and who made the driver. Only after the window is created.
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

// Number of the real cores, threads do not count.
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

// What the computer has, to compare it with the requirements of a game. Read only once, then remembered.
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

// false = Windows does not take the power mode and charge limit from us, they are only remembered while the app
// runs.
bool PowerSettingsSupported()          { return false; }
// Chosen power mode (PowerProfile).
int  GetPowerProfile()                 { return gPowerProfile; }
// Remembers the power mode. Always false here: nothing in Windows changes.
bool SetPowerProfile(int profile)      { gPowerProfile = profile; return false; }
// Is the battery saver on in our menu?
bool GetBatterySaver()                 { return gBatterySaver; }
// Remembers the battery saver, nothing in Windows changes.
bool SetBatterySaver(bool on)          { gBatterySaver = on; return false; }
// At how many % the charging should stop, 100 = no limit.
int  GetChargeLimit()                  { return gChargeLimit; }
// Remembers the charge limit, nothing in Windows changes.
bool SetChargeLimit(int percent)       { gChargeLimit = percent; return false; }

// ----- Wi-Fi control, pretended -----
static bool        gWifiOn = true;
static bool        gWifiChosen = false;     // false = what Windows says, true = gWifiChoice (empty = disconnected)
static std::string gWifiChoice;
static WifiNetwork gWifiReal = { "", -1, true };      // The one Windows is connected to
static ULONGLONG   gWifiConnectUntil = 0;
static const WifiNetwork kWifiMadeUp[] = { { "Home 5G", 82, true }, { "Living room", 54, true }, { "Guest", 28, false } };

// Is the Wi-Fi on in our menu? The whole Wi-Fi menu is only pretended for now (WIFI_SIMULATED).
bool GetWifiOn()       { return gWifiOn; }
// Turns the pretended Wi-Fi on or off, the real one stays as it is.
void SetWifiOn(bool on) { gWifiOn = on; }
// Pretends to disconnect from the network.
void DisconnectWifi()  { gWifiChosen = true; gWifiChoice.clear(); }
// Is it still "Connecting..."? It takes 1.5 s after ConnectWifi.
bool WifiConnecting()  { return GetTickCount64() < gWifiConnectUntil; }

// Pretends to connect to a network. Choosing the real one shows the true state again.
void ConnectWifi(const std::string& name)
{
    gWifiChosen = name != gWifiReal.name;           // Back to the real one: Windows tells its state again
    gWifiChoice = name;
    gWifiConnectUntil = GetTickCount64() + 1500;
}

// Networks for the Wi-Fi menu without the current one: the real one and the made up ones from kWifiMadeUp.
std::vector<WifiNetwork> GetWifiNetworks(const std::string& current)
{
    std::vector<WifiNetwork> list;
    if (!gWifiOn) return list;
    if (!gWifiReal.name.empty() && gWifiReal.name != current) list.push_back(gWifiReal);
    for (const WifiNetwork& n : kWifiMadeUp) if (n.name != current && n.name != gWifiReal.name) list.push_back(n);
    return list;
}

// Changes what Windows says about the network by what was chosen in our Wi-Fi menu.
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
