/* SDL3 for Windows 95 to 2000 (SDLOldWindows.cmake): SDL's imports from XP. Each one calls
 * Windows' own where there is one and otherwise fails as it would, so without raw input SDL
 * takes the mouse from window messages. IMPORT puts them where SDL's import addresses are. */
#include <windows.h>

#define RESOLVE(dll, name, type) ((type)GetProcAddress(GetModuleHandleA(dll), name))
#define IMPORT(name, bytes) __typeof__(&legacy_##name) import_##name __asm__("__imp__" #name "@" #bytes) = legacy_##name

static PVOID WINAPI legacy_AddVectoredExceptionHandler(ULONG first, PVECTORED_EXCEPTION_HANDLER handler)
{
    typedef PVOID(WINAPI * Fn)(ULONG, PVECTORED_EXCEPTION_HANDLER);
    Fn fn = RESOLVE("kernel32.dll", "AddVectoredExceptionHandler", Fn);
    return fn ? fn(first, handler) : NULL;
}
IMPORT(AddVectoredExceptionHandler, 8);
static ULONG WINAPI legacy_RemoveVectoredExceptionHandler(PVOID handle)
{
    typedef ULONG(WINAPI * Fn)(PVOID);
    Fn fn = RESOLVE("kernel32.dll", "RemoveVectoredExceptionHandler", Fn);
    return fn ? fn(handle) : 0;
}
IMPORT(RemoveVectoredExceptionHandler, 4);
static BOOL WINAPI legacy_AttachConsole(DWORD process)
{
    typedef BOOL(WINAPI * Fn)(DWORD);
    Fn fn = RESOLVE("kernel32.dll", "AttachConsole", Fn);
    if (fn) {
        return fn(process);
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
IMPORT(AttachConsole, 4);
static BOOL WINAPI legacy_IsWow64Process(HANDLE process, PBOOL result)
{
    typedef BOOL(WINAPI * Fn)(HANDLE, PBOOL);
    Fn fn = RESOLVE("kernel32.dll", "IsWow64Process", Fn);
    if (fn) {
        return fn(process, result);
    }
    *result = FALSE;
    return TRUE;
}
IMPORT(IsWow64Process, 8);
static BOOL WINAPI legacy_GetModuleHandleExW(DWORD flags, LPCWSTR name, HMODULE *result)
{
    typedef BOOL(WINAPI * Fn)(DWORD, LPCWSTR, HMODULE *);
    Fn fn = RESOLVE("kernel32.dll", "GetModuleHandleExW", Fn);
    if (fn) {
        return fn(flags, name, result);
    }
    if (flags & GET_MODULE_HANDLE_EX_FLAG_PIN) {
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
        return FALSE;
    }
    if (flags & GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS) {
        MEMORY_BASIC_INFORMATION info;
        if (!VirtualQuery(name, &info, sizeof(info))) {
            return FALSE;
        }
        *result = (HMODULE)info.AllocationBase;
    } else {
        *result = GetModuleHandleW(name);
    }
    if (!*result) {
        return FALSE;
    }
    if (!(flags & GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT)) {
        WCHAR path[MAX_PATH];
        DWORD length = GetModuleFileNameW(*result, path, MAX_PATH);
        if (!length || length == MAX_PATH) {
            return FALSE;
        }
        *result = LoadLibraryW(path);
    }
    return *result != NULL;
}
IMPORT(GetModuleHandleExW, 12);

static UINT WINAPI legacy_GetRawInputBuffer(PRAWINPUT data, PUINT size, UINT header)
{
    typedef UINT(WINAPI * Fn)(PRAWINPUT, PUINT, UINT);
    Fn fn = RESOLVE("user32.dll", "GetRawInputBuffer", Fn);
    if (fn) {
        return fn(data, size, header);
    }
    *size = 0;
    return 0;
}
IMPORT(GetRawInputBuffer, 12);
static UINT WINAPI legacy_GetRawInputData(HRAWINPUT input, UINT command, LPVOID data, PUINT size, UINT header)
{
    typedef UINT(WINAPI * Fn)(HRAWINPUT, UINT, LPVOID, PUINT, UINT);
    Fn fn = RESOLVE("user32.dll", "GetRawInputData", Fn);
    if (fn) {
        return fn(input, command, data, size, header);
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return (UINT)-1;
}
IMPORT(GetRawInputData, 20);
static UINT WINAPI legacy_GetRawInputDeviceInfoA(HANDLE device, UINT command, LPVOID data, PUINT size)
{
    typedef UINT(WINAPI * Fn)(HANDLE, UINT, LPVOID, PUINT);
    Fn fn = RESOLVE("user32.dll", "GetRawInputDeviceInfoA", Fn);
    if (fn) {
        return fn(device, command, data, size);
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return (UINT)-1;
}
IMPORT(GetRawInputDeviceInfoA, 16);
static UINT WINAPI legacy_GetRawInputDeviceList(PRAWINPUTDEVICELIST data, PUINT count, UINT size)
{
    typedef UINT(WINAPI * Fn)(PRAWINPUTDEVICELIST, PUINT, UINT);
    Fn fn = RESOLVE("user32.dll", "GetRawInputDeviceList", Fn);
    if (fn) {
        return fn(data, count, size);
    }
    *count = 0;
    return 0;
}
IMPORT(GetRawInputDeviceList, 12);
static BOOL WINAPI legacy_RegisterRawInputDevices(PCRAWINPUTDEVICE devices, UINT count, UINT size)
{
    typedef BOOL(WINAPI * Fn)(PCRAWINPUTDEVICE, UINT, UINT);
    Fn fn = RESOLVE("user32.dll", "RegisterRawInputDevices", Fn);
    if (fn) {
        return fn(devices, count, size);
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
IMPORT(RegisterRawInputDevices, 12);
