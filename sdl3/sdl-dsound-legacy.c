/* SDL3 for Windows 95 to 2000 (SDLOldWindows.cmake): DirectSound before version 8 has no
 * DirectSoundCreate8 and no recording, wants the shorter DSBUFFERDESC, and some of its drivers
 * crash on formats other than 8 and 16 bit PCM instead of refusing them. */
#include <SDL3/SDL.h>
#include <windows.h>
#ifndef DIRECTSOUND_VERSION
#define DIRECTSOUND_VERSION 0x0800
#endif
#include <dsound.h>
#include <string.h>
#include <stdlib.h>
#include <stddef.h>

HRESULT s4r_create_sound_buffer(LPDIRECTSOUND sound, LPCDSBUFFERDESC descriptor, LPDIRECTSOUNDBUFFER *buffer,
                               LPUNKNOWN outer)
{
    DSBUFFERDESC legacy = *descriptor;
    BOOL old_api = !GetProcAddress(GetModuleHandleA("dsound.dll"), "DirectSoundCreate8");
    if (old_api) {
        /* Old drivers can fault instead of rejecting float/32-bit formats.
         * Let SDL continue to its supported PCM format candidates. */
        if (legacy.lpwfxFormat &&
            (legacy.lpwfxFormat->wFormatTag != WAVE_FORMAT_PCM ||
             (legacy.lpwfxFormat->wBitsPerSample != 8 && legacy.lpwfxFormat->wBitsPerSample != 16))) {
            return DSERR_BADFORMAT;
        }
        legacy.dwSize = offsetof(DSBUFFERDESC, guid3DAlgorithm);
    }
    HRESULT result = IDirectSound_CreateSoundBuffer(sound, &legacy, buffer, outer);
    if (old_api && result == DSERR_INVALIDPARAM && (legacy.dwFlags & DSBCAPS_GETCURRENTPOSITION2)) {
        legacy.dwFlags &= ~DSBCAPS_GETCURRENTPOSITION2;
        result = IDirectSound_CreateSoundBuffer(sound, &legacy, buffer, outer);
    }
    if (old_api && result == DSERR_INVALIDPARAM && (legacy.dwFlags & DSBCAPS_GLOBALFOCUS)) {
        legacy.dwFlags &= ~DSBCAPS_GLOBALFOCUS;
        result = IDirectSound_CreateSoundBuffer(sound, &legacy, buffer, outer);
    }
    return result;
}

static HRESULT WINAPI no_capture(LPCGUID guid, LPDIRECTSOUNDCAPTURE8 *out, LPUNKNOWN outer)
{
    (void)guid;
    (void)outer;
    *out = NULL;
    return DSERR_NODRIVER;
}
static HRESULT WINAPI no_capture_devices(LPDSENUMCALLBACKW callback, LPVOID context)
{
    (void)callback;
    (void)context;
    return DS_OK;
}
static HRESULT WINAPI no_default_guid(LPCGUID source, LPGUID destination)
{
    (void)source;
    (void)destination;
    return E_NOTIMPL;
}
typedef struct {
    LPDSENUMCALLBACKW callback;
    LPVOID context;
} EnumContext;
static WCHAR *wide(const char *text)
{
    if (!text) {
        return NULL;
    }
    int n = MultiByteToWideChar(CP_ACP, 0, text, -1, NULL, 0);
    WCHAR *result = n > 0 ? malloc((size_t)n * sizeof(WCHAR)) : NULL;
    if (result) {
        MultiByteToWideChar(CP_ACP, 0, text, -1, result, n);
    }
    return result;
}
static BOOL CALLBACK enumerate_ansi(GUID *guid, LPCSTR description, LPCSTR module, LPVOID context)
{
    EnumContext *data = context;
    WCHAR *desc = wide(description), *mod = wide(module);
    BOOL result = data->callback(guid, desc ? desc : L"DirectSound", mod, data->context);
    free(desc);
    free(mod);
    return result;
}
static HRESULT WINAPI enumerate_playback(LPDSENUMCALLBACKW callback, LPVOID context)
{
    typedef HRESULT(WINAPI * Fn)(LPDSENUMCALLBACKA, LPVOID);
    Fn fn = (Fn)GetProcAddress(GetModuleHandleA("dsound.dll"), "DirectSoundEnumerateA");
    EnumContext data = {callback, context};
    return fn ? fn(enumerate_ansi, &data) : DSERR_NODRIVER;
}
SDL_FunctionPointer s4r_load_dsound_function(SDL_SharedObject *handle, const char *name)
{
    HMODULE module = (HMODULE)handle;
    if (!GetProcAddress(module, "DirectSoundCreate8")) {
        if (!strcmp(name, "DirectSoundCreate8")) {
            return (SDL_FunctionPointer)GetProcAddress(module, "DirectSoundCreate");
        }
        if (!strcmp(name, "DirectSoundEnumerateW")) {
            return (SDL_FunctionPointer)enumerate_playback;
        }
        if (!strcmp(name, "DirectSoundCaptureCreate8")) {
            return (SDL_FunctionPointer)no_capture;
        }
        if (!strcmp(name, "DirectSoundCaptureEnumerateW")) {
            return (SDL_FunctionPointer)no_capture_devices;
        }
        if (!strcmp(name, "GetDeviceID")) {
            return (SDL_FunctionPointer)no_default_guid;
        }
    }
    return SDL_LoadFunction(handle, name);
}
