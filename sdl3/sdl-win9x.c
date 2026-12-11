/* SDL3 for Windows 95 to 2000 (SDLOldWindows.cmake): Windows 95 and 98 have most UTF-16 (W)
 * functions only as stubs that fail. There these call the ANSI ones, with the text in the
 * system's code page; NT gets its W functions. */
#include <windows.h>
#include <stdlib.h>
#include <setupapi.h>
#include <wchar.h>
#define IMPORT(name, bytes) __typeof__(&legacy_##name) import_##name __asm__("__imp__" #name "@" #bytes) = legacy_##name
static BOOL WINAPI legacy_VerifyVersionInfoW(LPOSVERSIONINFOEXW wanted, DWORD types, DWORDLONG conditions)
{
    typedef BOOL(WINAPI * Fn)(LPOSVERSIONINFOEXW, DWORD, DWORDLONG);
    Fn fn = (Fn)GetProcAddress(GetModuleHandleA("kernel32.dll"), "VerifyVersionInfoW");
    if (fn) {
        return fn(wanted, types, conditions);
    }
    OSVERSIONINFOA info = {sizeof(info)};
    if (!GetVersionExA(&info)) {
        return FALSE;
    }
    DWORD actual[] = {info.dwMinorVersion, info.dwMajorVersion, info.dwBuildNumber, info.dwPlatformId, 0, 0, 0, 0};
    DWORD request[] = {wanted->dwMinorVersion, wanted->dwMajorVersion,    wanted->dwBuildNumber,
                       wanted->dwPlatformId,   wanted->wServicePackMinor, wanted->wServicePackMajor,
                       wanted->wSuiteMask,     wanted->wProductType};
    for (unsigned i = 0; i < 8; i++) {
        if (types & (1u << i)) {
            unsigned condition = (conditions >> (i * 3)) & 7;
            BOOL pass = condition == VER_EQUAL           ? actual[i] == request[i]
                        : condition == VER_GREATER       ? actual[i] > request[i]
                        : condition == VER_GREATER_EQUAL ? actual[i] >= request[i]
                        : condition == VER_LESS          ? actual[i] < request[i]
                        : condition == VER_LESS_EQUAL    ? actual[i] <= request[i]
                                                         : FALSE;
            if (!pass) {
                SetLastError(ERROR_OLD_WIN_VERSION);
                return FALSE;
            }
        }
    }
    return TRUE;
}
IMPORT(VerifyVersionInfoW, 16);

static BOOL win9x(void)
{
    return (GetVersion() & 0x80000000u) != 0;
}
static char *ansi(LPCWSTR text)
{
    if (!text) {
        return NULL;
    }
    BOOL substituted = FALSE;
    int n = WideCharToMultiByte(CP_ACP, 0, text, -1, NULL, 0, NULL, &substituted);
    if (!n || substituted) {
        SetLastError(ERROR_NO_UNICODE_TRANSLATION);
        return NULL;
    }
    char *result = n > 0 ? malloc(n) : NULL;
    if (!result) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }
    WideCharToMultiByte(CP_ACP, 0, text, -1, result, n, NULL, &substituted);
    int count = MultiByteToWideChar(CP_ACP, 0, result, -1, NULL, 0);
    WCHAR *roundtrip = count > 0 ? malloc((size_t)count * sizeof(WCHAR)) : NULL;
    BOOL matches = roundtrip && !substituted && MultiByteToWideChar(CP_ACP, 0, result, -1, roundtrip, count) &&
                   !wcscmp(text, roundtrip);
    free(roundtrip);
    if (!matches) {
        free(result);
        SetLastError(ERROR_NO_UNICODE_TRANSLATION);
        return NULL;
    }
    return result;
}
static char *required_ansi(LPCWSTR text)
{
    if (!text) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    return ansi(text);
}
static HANDLE WINAPI legacy_CreateSemaphoreW(LPSECURITY_ATTRIBUTES security, LONG initial, LONG maximum, LPCWSTR name)
{
    typedef HANDLE(WINAPI * Fn)(LPSECURITY_ATTRIBUTES, LONG, LONG, LPCWSTR);
    if (!win9x()) {
        return ((Fn)GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateSemaphoreW"))(security, initial, maximum,
                                                                                          name);
    }
    char *text = ansi(name);
    if (name && !text) {
        return NULL;
    }
    HANDLE result = CreateSemaphoreA(security, initial, maximum, text);
    free(text);
    return result;
}
IMPORT(CreateSemaphoreW, 16);
static HANDLE WINAPI legacy_CreateMutexW(LPSECURITY_ATTRIBUTES security, BOOL owner, LPCWSTR name)
{
    typedef HANDLE(WINAPI * Fn)(LPSECURITY_ATTRIBUTES, BOOL, LPCWSTR);
    if (!win9x()) {
        return ((Fn)GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateMutexW"))(security, owner, name);
    }
    char *text = ansi(name);
    if (name && !text) {
        return NULL;
    }
    HANDLE result = CreateMutexA(security, owner, text);
    free(text);
    return result;
}
IMPORT(CreateMutexW, 12);
static HANDLE WINAPI legacy_CreateEventW(LPSECURITY_ATTRIBUTES security, BOOL manual, BOOL initial, LPCWSTR name)
{
    typedef HANDLE(WINAPI * Fn)(LPSECURITY_ATTRIBUTES, BOOL, BOOL, LPCWSTR);
    if (!win9x()) {
        return ((Fn)GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateEventW"))(security, manual, initial, name);
    }
    char *text = ansi(name);
    if (name && !text) {
        return NULL;
    }
    HANDLE result = CreateEventA(security, manual, initial, text);
    free(text);
    return result;
}
IMPORT(CreateEventW, 16);

#define REAL(name, dll) ((__typeof__(&name))GetProcAddress(GetModuleHandleA(dll), #name))
static char *name_ansi(LPCWSTR text)
{
    return IS_INTRESOURCE(text) ? (char *)text : ansi(text);
}
static void free_name(char *text)
{
    if (!IS_INTRESOURCE(text)) {
        free(text);
    }
}
static HMODULE WINAPI legacy_GetModuleHandleW(LPCWSTR name)
{
    if (!win9x()) {
        return REAL(GetModuleHandleW, "kernel32.dll")(name);
    }
    char *text = ansi(name);
    if (name && !text) {
        return NULL;
    }
    HMODULE result = GetModuleHandleA(text);
    free(text);
    return result;
}
IMPORT(GetModuleHandleW, 4);
static DWORD WINAPI legacy_GetModuleFileNameW(HMODULE module, LPWSTR path, DWORD size)
{
    if (!win9x()) {
        return REAL(GetModuleFileNameW, "kernel32.dll")(module, path, size);
    }
    char text[MAX_PATH];
    DWORD n = GetModuleFileNameA(module, text, MAX_PATH);
    if (!n || n == MAX_PATH) {
        return 0;
    }
    int result = MultiByteToWideChar(CP_ACP, 0, text, -1, path, size);
    return result ? result - 1 : 0;
}
IMPORT(GetModuleFileNameW, 12);
static ATOM WINAPI legacy_RegisterClassW(const WNDCLASSW *wide)
{
    if (!win9x()) {
        return REAL(RegisterClassW, "user32.dll")(wide);
    }
    WNDCLASSA narrow;
    memcpy(&narrow, wide, sizeof(narrow));
    narrow.lpszClassName = name_ansi(wide->lpszClassName);
    narrow.lpszMenuName = name_ansi(wide->lpszMenuName);
    if ((wide->lpszClassName && !narrow.lpszClassName) || (wide->lpszMenuName && !narrow.lpszMenuName)) {
        free_name((char *)narrow.lpszClassName);
        free_name((char *)narrow.lpszMenuName);
        return 0;
    }
    ATOM result = RegisterClassA(&narrow);
    free_name((char *)narrow.lpszClassName);
    free_name((char *)narrow.lpszMenuName);
    return result;
}
IMPORT(RegisterClassW, 4);
static ATOM WINAPI legacy_RegisterClassExW(const WNDCLASSEXW *wide)
{
    if (!win9x()) {
        return REAL(RegisterClassExW, "user32.dll")(wide);
    }
    WNDCLASSEXA narrow;
    memcpy(&narrow, wide, sizeof(narrow));
    narrow.lpszClassName = name_ansi(wide->lpszClassName);
    narrow.lpszMenuName = name_ansi(wide->lpszMenuName);
    if ((wide->lpszClassName && !narrow.lpszClassName) || (wide->lpszMenuName && !narrow.lpszMenuName)) {
        free_name((char *)narrow.lpszClassName);
        free_name((char *)narrow.lpszMenuName);
        return 0;
    }
    ATOM result = RegisterClassExA(&narrow);
    free_name((char *)narrow.lpszClassName);
    free_name((char *)narrow.lpszMenuName);
    return result;
}
IMPORT(RegisterClassExW, 4);
static BOOL WINAPI legacy_UnregisterClassW(LPCWSTR name, HINSTANCE instance)
{
    if (!win9x()) {
        return REAL(UnregisterClassW, "user32.dll")(name, instance);
    }
    char *text = name_ansi(name);
    BOOL result = UnregisterClassA(text, instance);
    free_name(text);
    return result;
}
IMPORT(UnregisterClassW, 8);
static BOOL WINAPI legacy_GetClassInfoExW(HINSTANCE instance, LPCWSTR name, WNDCLASSEXW *out)
{
    if (!win9x()) {
        return REAL(GetClassInfoExW, "user32.dll")(instance, name, out);
    }
    char *text = name_ansi(name);
    WNDCLASSEXA narrow = {sizeof(narrow)};
    BOOL result = GetClassInfoExA(instance, text, &narrow);
    free_name(text);
    if (result) {
        memcpy(out, &narrow, sizeof(*out));
        out->lpszClassName = name;
        out->lpszMenuName = NULL;
    }
    return result;
}
IMPORT(GetClassInfoExW, 12);
static HWND WINAPI legacy_CreateWindowExW(DWORD ex, LPCWSTR cls, LPCWSTR title, DWORD style, int x, int y, int w, int h,
                                          HWND parent, HMENU menu, HINSTANCE instance, LPVOID param)
{
    if (!win9x()) {
        return REAL(CreateWindowExW, "user32.dll")(ex, cls, title, style, x, y, w, h, parent, menu, instance, param);
    }
    char *a = name_ansi(cls), *b = ansi(title);
    if ((cls && !a) || (title && !b)) {
        free_name(a);
        free(b);
        return NULL;
    }
    HWND result = CreateWindowExA(ex, a, b, style, x, y, w, h, parent, menu, instance, param);
    free_name(a);
    free(b);
    return result;
}
IMPORT(CreateWindowExW, 48);
static LRESULT WINAPI legacy_DefWindowProcW(HWND window, UINT message, WPARAM w, LPARAM l)
{
    return win9x() ? DefWindowProcA(window, message, w, l) : REAL(DefWindowProcW, "user32.dll")(window, message, w, l);
}
IMPORT(DefWindowProcW, 16);
static LRESULT WINAPI legacy_CallWindowProcW(WNDPROC proc, HWND window, UINT message, WPARAM w, LPARAM l)
{
    return win9x() ? CallWindowProcA(proc, window, message, w, l)
                   : REAL(CallWindowProcW, "user32.dll")(proc, window, message, w, l);
}
IMPORT(CallWindowProcW, 20);
static LONG WINAPI legacy_GetWindowLongW(HWND window, int index)
{
    return win9x() ? GetWindowLongA(window, index) : REAL(GetWindowLongW, "user32.dll")(window, index);
}
IMPORT(GetWindowLongW, 8);
static LONG WINAPI legacy_SetWindowLongW(HWND window, int index, LONG value)
{
    return win9x() ? SetWindowLongA(window, index, value) : REAL(SetWindowLongW, "user32.dll")(window, index, value);
}
IMPORT(SetWindowLongW, 12);
static BOOL WINAPI legacy_SetWindowTextW(HWND window, LPCWSTR title)
{
    if (!win9x()) {
        return REAL(SetWindowTextW, "user32.dll")(window, title);
    }
    char *text = ansi(title);
    if (title && !text) {
        return FALSE;
    }
    BOOL result = SetWindowTextA(window, text);
    free(text);
    return result;
}
IMPORT(SetWindowTextW, 8);
static LRESULT WINAPI legacy_SendMessageW(HWND window, UINT message, WPARAM w, LPARAM l)
{
    return win9x() ? SendMessageA(window, message, w, l) : REAL(SendMessageW, "user32.dll")(window, message, w, l);
}
IMPORT(SendMessageW, 16);
static HANDLE WINAPI legacy_GetPropW(HWND window, LPCWSTR name)
{
    if (!win9x()) {
        return REAL(GetPropW, "user32.dll")(window, name);
    }
    char *text = name_ansi(name);
    HANDLE result = GetPropA(window, text);
    free_name(text);
    return result;
}
IMPORT(GetPropW, 8);
static BOOL WINAPI legacy_SetPropW(HWND window, LPCWSTR name, HANDLE value)
{
    if (!win9x()) {
        return REAL(SetPropW, "user32.dll")(window, name, value);
    }
    char *text = name_ansi(name);
    BOOL result = SetPropA(window, text, value);
    free_name(text);
    return result;
}
IMPORT(SetPropW, 12);
static HANDLE WINAPI legacy_RemovePropW(HWND window, LPCWSTR name)
{
    if (!win9x()) {
        return REAL(RemovePropW, "user32.dll")(window, name);
    }
    char *text = name_ansi(name);
    HANDLE result = RemovePropA(window, text);
    free_name(text);
    return result;
}
IMPORT(RemovePropW, 8);
static HCURSOR WINAPI legacy_LoadCursorW(HINSTANCE instance, LPCWSTR name)
{
    if (!win9x()) {
        return REAL(LoadCursorW, "user32.dll")(instance, name);
    }
    char *text = name_ansi(name);
    HCURSOR result = LoadCursorA(instance, text);
    free_name(text);
    return result;
}
IMPORT(LoadCursorW, 8);
static HICON WINAPI legacy_LoadIconW(HINSTANCE instance, LPCWSTR name)
{
    if (!win9x()) {
        return REAL(LoadIconW, "user32.dll")(instance, name);
    }
    char *text = name_ansi(name);
    HICON result = LoadIconA(instance, text);
    free_name(text);
    return result;
}
IMPORT(LoadIconW, 8);

static HMODULE WINAPI legacy_LoadLibraryW(LPCWSTR path)
{
    if (!win9x()) {
        return REAL(LoadLibraryW, "kernel32.dll")(path);
    }
    char *text = required_ansi(path);
    if (!text) {
        return NULL;
    }
    HMODULE result = LoadLibraryA(text);
    free(text);
    return result;
}
IMPORT(LoadLibraryW, 4);
static BOOL WINAPI legacy_CreateDirectoryW(LPCWSTR path, LPSECURITY_ATTRIBUTES security)
{
    if (!win9x()) {
        return REAL(CreateDirectoryW, "kernel32.dll")(path, security);
    }
    char *text = required_ansi(path);
    if (!text) {
        return FALSE;
    }
    BOOL result = CreateDirectoryA(text, security);
    DWORD error = GetLastError();
    free(text);
    SetLastError(error);
    return result;
}
IMPORT(CreateDirectoryW, 8);
static DWORD WINAPI legacy_GetFileAttributesW(LPCWSTR path)
{
    if (!win9x()) {
        return REAL(GetFileAttributesW, "kernel32.dll")(path);
    }
    char *text = required_ansi(path);
    if (!text) {
        return INVALID_FILE_ATTRIBUTES;
    }
    DWORD result = GetFileAttributesA(text);
    DWORD error = GetLastError();
    free(text);
    SetLastError(error);
    return result;
}
IMPORT(GetFileAttributesW, 4);
static BOOL WINAPI legacy_GetFileAttributesExW(LPCWSTR path, GET_FILEEX_INFO_LEVELS level, LPVOID out)
{
    if (!win9x()) {
        return REAL(GetFileAttributesExW, "kernel32.dll")(path, level, out);
    }
    if (level != GetFileExInfoStandard) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    char *text = required_ansi(path);
    if (!text) {
        return FALSE;
    }
    WIN32_FIND_DATAA found;
    HANDLE find = FindFirstFileA(text, &found);
    DWORD error = GetLastError();
    free(text);
    if (find == INVALID_HANDLE_VALUE) {
        SetLastError(error);
        return FALSE;
    }
    FindClose(find);
    WIN32_FILE_ATTRIBUTE_DATA *info = out;
    info->dwFileAttributes = found.dwFileAttributes;
    info->ftCreationTime = found.ftCreationTime;
    info->ftLastAccessTime = found.ftLastAccessTime;
    info->ftLastWriteTime = found.ftLastWriteTime;
    info->nFileSizeHigh = found.nFileSizeHigh;
    info->nFileSizeLow = found.nFileSizeLow;
    return TRUE;
}
IMPORT(GetFileAttributesExW, 12);
static HANDLE WINAPI legacy_CreateFileW(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                                        DWORD creation, DWORD flags, HANDLE template)
{
    if (!win9x()) {
        return REAL(CreateFileW, "kernel32.dll")(path, access, share, security, creation, flags, template);
    }
    char *text = required_ansi(path);
    if (!text) {
        return INVALID_HANDLE_VALUE;
    }
    HANDLE result = CreateFileA(text, access, share, security, creation, flags, template);
    DWORD error = GetLastError();
    free(text);
    SetLastError(error);
    return result;
}
IMPORT(CreateFileW, 28);
static void find_to_wide(const WIN32_FIND_DATAA *in, WIN32_FIND_DATAW *out)
{
    memcpy(out, in, offsetof(WIN32_FIND_DATAA, cFileName));
    MultiByteToWideChar(CP_ACP, 0, in->cFileName, -1, out->cFileName, MAX_PATH);
    MultiByteToWideChar(CP_ACP, 0, in->cAlternateFileName, -1, out->cAlternateFileName, 14);
}
static HANDLE WINAPI legacy_FindFirstFileExW(LPCWSTR pattern, FINDEX_INFO_LEVELS level, LPVOID out,
                                             FINDEX_SEARCH_OPS search, LPVOID filter, DWORD flags)
{
    if (!win9x()) {
        return REAL(FindFirstFileExW, "kernel32.dll")(pattern, level, out, search, filter, flags);
    }
    if (level != FindExInfoStandard || search != FindExSearchNameMatch || filter || flags) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }
    char *text = required_ansi(pattern);
    if (!text) {
        return INVALID_HANDLE_VALUE;
    }
    WIN32_FIND_DATAA data;
    HANDLE result = FindFirstFileA(text, &data);
    DWORD error = GetLastError();
    free(text);
    if (result != INVALID_HANDLE_VALUE) {
        find_to_wide(&data, out);
    }
    SetLastError(error);
    return result;
}
IMPORT(FindFirstFileExW, 24);
static BOOL WINAPI legacy_FindNextFileW(HANDLE find, WIN32_FIND_DATAW *out)
{
    if (!win9x()) {
        return REAL(FindNextFileW, "kernel32.dll")(find, out);
    }
    WIN32_FIND_DATAA data;
    BOOL result = FindNextFileA(find, &data);
    if (result) {
        find_to_wide(&data, out);
    }
    return result;
}
IMPORT(FindNextFileW, 8);
static BOOL WINAPI legacy_DeleteFileW(LPCWSTR path)
{
    if (!win9x()) {
        return REAL(DeleteFileW, "kernel32.dll")(path);
    }
    char *text = required_ansi(path);
    if (!text) {
        return FALSE;
    }
    BOOL result = DeleteFileA(text);
    DWORD error = GetLastError();
    free(text);
    SetLastError(error);
    return result;
}
IMPORT(DeleteFileW, 4);
static BOOL WINAPI legacy_RemoveDirectoryW(LPCWSTR path)
{
    if (!win9x()) {
        return REAL(RemoveDirectoryW, "kernel32.dll")(path);
    }
    char *text = required_ansi(path);
    if (!text) {
        return FALSE;
    }
    BOOL result = RemoveDirectoryA(text);
    DWORD error = GetLastError();
    free(text);
    SetLastError(error);
    return result;
}
IMPORT(RemoveDirectoryW, 4);
static DWORD WINAPI legacy_GetCurrentDirectoryW(DWORD size, LPWSTR out)
{
    if (!win9x()) {
        return REAL(GetCurrentDirectoryW, "kernel32.dll")(size, out);
    }
    char text[MAX_PATH];
    DWORD n = GetCurrentDirectoryA(MAX_PATH, text);
    if (!n || n >= MAX_PATH) {
        return 0;
    }
    int needed = MultiByteToWideChar(CP_ACP, 0, text, -1, NULL, 0);
    if (size < (DWORD)needed) {
        return needed;
    }
    return MultiByteToWideChar(CP_ACP, 0, text, -1, out, size) ? needed - 1 : 0;
}
IMPORT(GetCurrentDirectoryW, 8);

static BOOL WINAPI legacy_CopyFileExW(LPCWSTR source, LPCWSTR destination, LPPROGRESS_ROUTINE progress, LPVOID context,
                                      LPBOOL cancel, DWORD flags)
{
    if (!win9x()) {
        return REAL(CopyFileExW, "kernel32.dll")(source, destination, progress, context, cancel, flags);
    }
    if (progress || context) {
        SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
        return FALSE;
    }
    if (cancel && *cancel) {
        SetLastError(ERROR_REQUEST_ABORTED);
        return FALSE;
    }
    char *a = required_ansi(source), *b = required_ansi(destination);
    if (!a || !b) {
        free(a);
        free(b);
        return FALSE;
    }
    BOOL result = CopyFileA(a, b, (flags & COPY_FILE_FAIL_IF_EXISTS) != 0);
    DWORD error = GetLastError();
    free(a);
    free(b);
    SetLastError(error);
    return result;
}
IMPORT(CopyFileExW, 24);
static BOOL WINAPI legacy_MoveFileExW(LPCWSTR source, LPCWSTR destination, DWORD flags)
{
    if (!win9x()) {
        return REAL(MoveFileExW, "kernel32.dll")(source, destination, flags);
    }
    char *a = required_ansi(source), *b = required_ansi(destination);
    if (!a || !b) {
        free(a);
        free(b);
        return FALSE;
    }
    /* Windows 9x cannot replace a file in one step. */
    if ((flags & MOVEFILE_REPLACE_EXISTING) && GetFileAttributesA(a) != INVALID_FILE_ATTRIBUTES) {
        DeleteFileA(b);
    }
    BOOL result = MoveFileA(a, b);
    DWORD error = GetLastError();
    free(a);
    free(b);
    SetLastError(error);
    return result;
}
IMPORT(MoveFileExW, 12);
static HRESULT WINAPI legacy_CoInitializeEx(LPVOID reserved, DWORD flags)
{
    typedef HRESULT(WINAPI * Fn)(LPVOID, DWORD);
    Fn fn = REAL(CoInitializeEx, "ole32.dll");
    if (fn) {
        return fn(reserved, flags);
    }
    if (!(flags & COINIT_APARTMENTTHREADED)) {
        return RPC_E_CHANGED_MODE;
    }
    return CoInitialize(reserved);
}
IMPORT(CoInitializeEx, 8);
static BOOL WINAPI legacy_TrackMouseEvent(LPTRACKMOUSEEVENT event)
{
    typedef BOOL(WINAPI * Fn)(LPTRACKMOUSEEVENT);
    Fn fn = REAL(TrackMouseEvent, "user32.dll");
    if (fn) {
        return fn(event);
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
IMPORT(TrackMouseEvent, 4);
static LONG WINAPI legacy_ChangeDisplaySettingsExW(LPCWSTR device, DEVMODEW *mode, HWND window, DWORD flags,
                                                   LPVOID parameter)
{
    if (!win9x()) {
        return REAL(ChangeDisplaySettingsExW, "user32.dll")(device, mode, window, flags, parameter);
    }
    if (window || parameter) {
        return DISP_CHANGE_BADPARAM;
    }
    if (!mode) {
        return ChangeDisplaySettingsA(NULL, flags);
    }
    DEVMODEA old = {0};
    memcpy(&old.dmSpecVersion, &mode->dmSpecVersion,
           offsetof(DEVMODEA, dmFormName) - offsetof(DEVMODEA, dmSpecVersion));
    memcpy(&old.dmLogPixels, &mode->dmLogPixels, sizeof(DEVMODEA) - offsetof(DEVMODEA, dmLogPixels));
    WideCharToMultiByte(CP_ACP, 0, mode->dmDeviceName, -1, (char *)old.dmDeviceName, CCHDEVICENAME, NULL, NULL);
    WideCharToMultiByte(CP_ACP, 0, mode->dmFormName, -1, (char *)old.dmFormName, CCHFORMNAME, NULL, NULL);
    old.dmSize = sizeof(old);
    old.dmDriverExtra = 0;
    return ChangeDisplaySettingsA(&old, flags);
}
IMPORT(ChangeDisplaySettingsExW, 20);

static HDEVINFO WINAPI legacy_SetupDiGetClassDevsA(const GUID *cls, PCSTR enumerator, HWND parent, DWORD flags)
{
    __typeof__(&SetupDiGetClassDevsA) fn = REAL(SetupDiGetClassDevsA, "setupapi.dll");
    if (fn) {
        return fn(cls, enumerator, parent, flags);
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return INVALID_HANDLE_VALUE;
}
IMPORT(SetupDiGetClassDevsA, 16);
static BOOL WINAPI legacy_SetupDiDestroyDeviceInfoList(HDEVINFO info)
{
    __typeof__(&SetupDiDestroyDeviceInfoList) fn = REAL(SetupDiDestroyDeviceInfoList, "setupapi.dll");
    if (fn) {
        return fn(info);
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
IMPORT(SetupDiDestroyDeviceInfoList, 4);
static BOOL WINAPI legacy_SetupDiEnumDeviceInfo(HDEVINFO info, DWORD index, PSP_DEVINFO_DATA data)
{
    __typeof__(&SetupDiEnumDeviceInfo) fn = REAL(SetupDiEnumDeviceInfo, "setupapi.dll");
    if (fn) {
        return fn(info, index, data);
    }
    SetLastError(ERROR_NO_MORE_ITEMS);
    return FALSE;
}
IMPORT(SetupDiEnumDeviceInfo, 12);
static BOOL WINAPI legacy_SetupDiGetDeviceInstanceIdA(HDEVINFO info, PSP_DEVINFO_DATA data, PSTR instance, DWORD size,
                                                      PDWORD required)
{
    __typeof__(&SetupDiGetDeviceInstanceIdA) fn = REAL(SetupDiGetDeviceInstanceIdA, "setupapi.dll");
    if (fn) {
        return fn(info, data, instance, size, required);
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
IMPORT(SetupDiGetDeviceInstanceIdA, 20);
static BOOL WINAPI legacy_SetupDiGetDeviceRegistryPropertyW(HDEVINFO info, PSP_DEVINFO_DATA data, DWORD property,
                                                            PDWORD type, PBYTE buffer, DWORD size, PDWORD required)
{
    __typeof__(&SetupDiGetDeviceRegistryPropertyW) fn = REAL(SetupDiGetDeviceRegistryPropertyW, "setupapi.dll");
    if (fn) {
        return fn(info, data, property, type, buffer, size, required);
    }
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
IMPORT(SetupDiGetDeviceRegistryPropertyW, 28);
