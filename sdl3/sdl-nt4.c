/* SDL3 for Windows 95 to 2000 (SDLOldWindows.cmake): SDL's imports that NT 4 and Windows 95
 * lack. Where Windows has the function it is called; otherwise one primary monitor stands in
 * for the monitor functions, and the older file, memory and shell functions for the rest. */
#include <windows.h>
#include <shlobj.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#define RESOLVE(dll, name, type) ((type)GetProcAddress(GetModuleHandleA(dll), name))
#define IMPORT(name, bytes) __typeof__(&legacy_##name) import_##name __asm__("__imp__" #name "@" #bytes) = legacy_##name

static BOOL win9x(void)
{
    return (GetVersion() & 0x80000000u) != 0;
}
static char *ansi(LPCWSTR text)
{
    if (!text) {
        return NULL;
    }
    int n = WideCharToMultiByte(CP_ACP, 0, text, -1, NULL, 0, NULL, NULL);
    char *result = n > 0 ? malloc(n) : NULL;
    if (result) {
        WideCharToMultiByte(CP_ACP, 0, text, -1, result, n, NULL, NULL);
    }
    return result;
}

static BOOL WINAPI legacy_GetFileSizeEx(HANDLE file, PLARGE_INTEGER size)
{
    typedef BOOL(WINAPI * Fn)(HANDLE, PLARGE_INTEGER);
    Fn fn = RESOLVE("kernel32.dll", "GetFileSizeEx", Fn);
    if (fn) {
        return fn(file, size);
    }
    SetLastError(NO_ERROR);
    size->LowPart = GetFileSize(file, (LPDWORD)&size->HighPart);
    return size->LowPart != INVALID_FILE_SIZE || GetLastError() == NO_ERROR;
}
IMPORT(GetFileSizeEx, 8);
static BOOL WINAPI legacy_SetFilePointerEx(HANDLE file, LARGE_INTEGER distance, PLARGE_INTEGER result, DWORD method)
{
    typedef BOOL(WINAPI * Fn)(HANDLE, LARGE_INTEGER, PLARGE_INTEGER, DWORD);
    Fn fn = RESOLVE("kernel32.dll", "SetFilePointerEx", Fn);
    if (fn) {
        return fn(file, distance, result, method);
    }
    SetLastError(NO_ERROR);
    distance.LowPart = SetFilePointer(file, distance.LowPart, &distance.HighPart, method);
    if (distance.LowPart == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR) {
        return FALSE;
    }
    if (result) {
        *result = distance;
    }
    return TRUE;
}
IMPORT(SetFilePointerEx, 20);
static BOOL WINAPI legacy_GlobalMemoryStatusEx(LPMEMORYSTATUSEX out)
{
    typedef BOOL(WINAPI * Fn)(LPMEMORYSTATUSEX);
    Fn fn = RESOLVE("kernel32.dll", "GlobalMemoryStatusEx", Fn);
    if (fn) {
        return fn(out);
    }
    MEMORYSTATUS info = {sizeof(info)};
    GlobalMemoryStatus(&info);
    out->dwMemoryLoad = info.dwMemoryLoad;
    out->ullTotalPhys = info.dwTotalPhys;
    out->ullAvailPhys = info.dwAvailPhys;
    out->ullTotalPageFile = info.dwTotalPageFile;
    out->ullAvailPageFile = info.dwAvailPageFile;
    out->ullTotalVirtual = info.dwTotalVirtual;
    out->ullAvailVirtual = info.dwAvailVirtual;
    out->ullAvailExtendedVirtual = 0;
    return TRUE;
}
IMPORT(GlobalMemoryStatusEx, 4);
static EXECUTION_STATE WINAPI legacy_SetThreadExecutionState(EXECUTION_STATE flags)
{
    typedef EXECUTION_STATE(WINAPI * Fn)(EXECUTION_STATE);
    Fn fn = RESOLVE("kernel32.dll", "SetThreadExecutionState", Fn);
    return fn ? fn(flags) : ES_CONTINUOUS;
}
IMPORT(SetThreadExecutionState, 4);
static ULONGLONG WINAPI legacy_VerSetConditionMask(ULONGLONG mask, DWORD type, BYTE condition)
{
    typedef ULONGLONG(WINAPI * Fn)(ULONGLONG, DWORD, BYTE);
    Fn fn = RESOLVE("kernel32.dll", "VerSetConditionMask", Fn);
    if (fn) {
        return fn(mask, type, condition);
    }
    for (unsigned i = 0; i < 8; i++) {
        if (type & (1u << i)) {
            mask = (mask & ~((ULONGLONG)7 << (i * 3))) | ((ULONGLONG)(condition & 7) << (i * 3));
        }
    }
    return mask;
}
IMPORT(VerSetConditionMask, 16);
static HRESULT WINAPI legacy_SHGetFolderPathW(HWND window, int folder, HANDLE token, DWORD flags, LPWSTR path)
{
    typedef HRESULT(WINAPI * Fn)(HWND, int, HANDLE, DWORD, LPWSTR);
    Fn fn = RESOLVE("shell32.dll", "SHGetFolderPathW", Fn);
    if (fn) {
        return fn(window, folder, token, flags, path);
    }
    if (token || flags != SHGFP_TYPE_CURRENT) {
        return E_NOTIMPL;
    }
    LPITEMIDLIST item = NULL;
    HRESULT hr = SHGetSpecialFolderLocation(window, folder & 0xff, &item);
    if (FAILED(hr)) {
        return hr;
    }
    char ansi[MAX_PATH];
    BOOL ok = SHGetPathFromIDListA(item, ansi);
    CoTaskMemFree(item);
    if (!ok || !MultiByteToWideChar(CP_ACP, 0, ansi, -1, path, MAX_PATH)) {
        return E_FAIL;
    }
    return S_OK;
}
IMPORT(SHGetFolderPathW, 20);

#define PRIMARY_MONITOR ((HMONITOR)(ULONG_PTR)1)
static RECT primary_rect(void)
{
    RECT r = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    return r;
}
static BOOL WINAPI legacy_EnumDisplayMonitors(HDC dc, LPCRECT clip, MONITORENUMPROC callback, LPARAM data)
{
    typedef BOOL(WINAPI * Fn)(HDC, LPCRECT, MONITORENUMPROC, LPARAM);
    Fn fn = RESOLVE("user32.dll", "EnumDisplayMonitors", Fn);
    if (fn) {
        return fn(dc, clip, callback, data);
    }
    RECT rect = primary_rect();
    if (clip && !IntersectRect(&rect, &rect, clip)) {
        return TRUE;
    }
    return callback(PRIMARY_MONITOR, dc, &rect, data);
}
IMPORT(EnumDisplayMonitors, 16);
static BOOL WINAPI legacy_GetMonitorInfoW(HMONITOR monitor, LPMONITORINFO out)
{
    typedef BOOL(WINAPI * Fn)(HMONITOR, LPMONITORINFO);
    Fn fn = RESOLVE("user32.dll", "GetMonitorInfoW", Fn);
    if (win9x()) {
        typedef BOOL(WINAPI * AnsiFn)(HMONITOR, LPMONITORINFO);
        AnsiFn get_info = RESOLVE("user32.dll", "GetMonitorInfoA", AnsiFn);
        if (get_info) {
            MONITORINFOEXA info = {0};
            info.cbSize = sizeof(info);
            if (!get_info(monitor, (LPMONITORINFO)&info)) {
                return FALSE;
            }
            DWORD size = out->cbSize;
            memcpy(out, &info, sizeof(MONITORINFO));
            out->cbSize = size;
            if (size >= sizeof(MONITORINFOEXW)) {
                MultiByteToWideChar(CP_ACP, 0, info.szDevice, -1, ((MONITORINFOEXW *)out)->szDevice, CCHDEVICENAME);
            }
            return TRUE;
        }
    } else if (fn) {
        return fn(monitor, out);
    }
    if (monitor != PRIMARY_MONITOR || out->cbSize < sizeof(MONITORINFO)) {
        return FALSE;
    }
    out->rcMonitor = primary_rect();
    out->rcWork = out->rcMonitor;
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &out->rcWork, 0);
    out->dwFlags = MONITORINFOF_PRIMARY;
    if (out->cbSize >= sizeof(MONITORINFOEXW)) {
        lstrcpyW(((MONITORINFOEXW *)out)->szDevice, L"DISPLAY");
    }
    return TRUE;
}
IMPORT(GetMonitorInfoW, 8);
static HMONITOR WINAPI legacy_MonitorFromPoint(POINT point, DWORD flags)
{
    typedef HMONITOR(WINAPI * Fn)(POINT, DWORD);
    Fn fn = RESOLVE("user32.dll", "MonitorFromPoint", Fn);
    if (fn) {
        return fn(point, flags);
    }
    RECT rect = primary_rect();
    return flags || PtInRect(&rect, point) ? PRIMARY_MONITOR : NULL;
}
IMPORT(MonitorFromPoint, 12);
static HMONITOR WINAPI legacy_MonitorFromWindow(HWND window, DWORD flags)
{
    typedef HMONITOR(WINAPI * Fn)(HWND, DWORD);
    Fn fn = RESOLVE("user32.dll", "MonitorFromWindow", Fn);
    if (fn) {
        return fn(window, flags);
    }
    RECT rect, screen = primary_rect(), intersection;
    return flags || (GetWindowRect(window, &rect) && IntersectRect(&intersection, &screen, &rect)) ? PRIMARY_MONITOR
                                                                                                   : NULL;
}
IMPORT(MonitorFromWindow, 8);
static BOOL WINAPI legacy_FlashWindowEx(PFLASHWINFO info)
{
    typedef BOOL(WINAPI * Fn)(PFLASHWINFO);
    Fn fn = RESOLVE("user32.dll", "FlashWindowEx", Fn);
    return fn ? fn(info) : FlashWindow(info->hwnd, info->dwFlags != FLASHW_STOP);
}
IMPORT(FlashWindowEx, 4);
static DWORD WINAPI legacy_GetClipboardSequenceNumber(void)
{
    typedef DWORD(WINAPI * Fn)(void);
    Fn fn = RESOLVE("user32.dll", "GetClipboardSequenceNumber", Fn);
    return fn ? fn() : 0;
}
IMPORT(GetClipboardSequenceNumber, 0);
static BOOL WINAPI legacy_SetLayeredWindowAttributes(HWND window, COLORREF key, BYTE alpha, DWORD flags)
{
    typedef BOOL(WINAPI * Fn)(HWND, COLORREF, BYTE, DWORD);
    Fn fn = RESOLVE("user32.dll", "SetLayeredWindowAttributes", Fn);
    if (fn) {
        return fn(window, key, alpha, flags);
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
IMPORT(SetLayeredWindowAttributes, 16);

/* NT4 enumerates the primary adapter with a null device name. */
static BOOL WINAPI legacy_EnumDisplaySettingsW(LPCWSTR device, DWORD index, DEVMODEW *mode)
{
    typedef BOOL(WINAPI * Fn)(LPCWSTR, DWORD, DEVMODEW *);
    Fn fn = RESOLVE("user32.dll", "EnumDisplaySettingsW", Fn);
    if (win9x()) {
        DEVMODEA old = {0};
        old.dmSize = sizeof(old);
        char *name = ansi(device);
        if (!GetProcAddress(GetModuleHandleA("user32.dll"), "EnumDisplayMonitors")) {
            free(name);
            name = NULL;
        }
        BOOL ok = EnumDisplaySettingsA(name, index, &old);
        free(name);
        if (!ok && index == ENUM_CURRENT_SETTINGS) {
            HDC dc = GetDC(NULL);
            if (dc) {
                old.dmPelsWidth = GetDeviceCaps(dc, HORZRES);
                old.dmPelsHeight = GetDeviceCaps(dc, VERTRES);
                old.dmBitsPerPel = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES);
                old.dmDisplayFrequency = GetDeviceCaps(dc, VREFRESH);
                old.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL | DM_DISPLAYFREQUENCY;
                ReleaseDC(NULL, dc);
                ok = TRUE;
            }
        }
        if (!ok) {
            return FALSE;
        }
        memset(mode, 0, sizeof(*mode));
        memcpy(&mode->dmSpecVersion, &old.dmSpecVersion,
               offsetof(DEVMODEA, dmFormName) - offsetof(DEVMODEA, dmSpecVersion));
        memcpy(&mode->dmLogPixels, &old.dmLogPixels, sizeof(DEVMODEA) - offsetof(DEVMODEA, dmLogPixels));
        MultiByteToWideChar(CP_ACP, 0, (const char *)old.dmDeviceName, -1, mode->dmDeviceName, CCHDEVICENAME);
        MultiByteToWideChar(CP_ACP, 0, (const char *)old.dmFormName, -1, mode->dmFormName, CCHFORMNAME);
        mode->dmSize = sizeof(*mode);
        mode->dmDriverExtra = 0;
        return TRUE;
    }
    if (!GetProcAddress(GetModuleHandleA("user32.dll"), "EnumDisplayMonitors")) {
        device = NULL;
    }
    return fn(device, index, mode);
}
IMPORT(EnumDisplaySettingsW, 12);
static HDC WINAPI legacy_CreateDCW(LPCWSTR driver, LPCWSTR device, LPCWSTR output, const DEVMODEW *mode)
{
    typedef HDC(WINAPI * Fn)(LPCWSTR, LPCWSTR, LPCWSTR, const DEVMODEW *);
    Fn fn = RESOLVE("gdi32.dll", "CreateDCW", Fn);
    if (win9x()) {
        if (mode) {
            SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
            return NULL;
        }
        char *a = ansi(driver), *b = ansi(device), *c = ansi(output);
        HDC dc = CreateDCA(a, b, c, NULL);
        free(a);
        free(b);
        free(c);
        return dc;
    }
    if (!GetProcAddress(GetModuleHandleA("user32.dll"), "EnumDisplayMonitors")) {
        device = NULL;
    }
    return fn(driver, device, output, mode);
}
IMPORT(CreateDCW, 16);
static BOOL WINAPI legacy_EnumDisplayDevicesW(LPCWSTR device, DWORD index, PDISPLAY_DEVICEW out, DWORD flags)
{
    typedef BOOL(WINAPI * Fn)(LPCWSTR, DWORD, PDISPLAY_DEVICEW, DWORD);
    Fn fn = RESOLVE("user32.dll", "EnumDisplayDevicesW", Fn);
    if (win9x() || !GetProcAddress(GetModuleHandleA("user32.dll"), "EnumDisplayMonitors")) {
        return FALSE;
    }
    return fn(device, index, out, flags);
}
IMPORT(EnumDisplayDevicesW, 16);
