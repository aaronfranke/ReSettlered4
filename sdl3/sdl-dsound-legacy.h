/* included in SDL_directsound.c (SDLOldWindows.cmake): sends its lookups and buffers through
 * sdl-dsound-legacy.c */
#include "SDL_internal.h"
#ifndef DIRECTSOUND_VERSION
#define DIRECTSOUND_VERSION 0x0800
#endif
#include <dsound.h>
SDL_FunctionPointer s4r_load_dsound_function(SDL_SharedObject *handle, const char *name);
HRESULT s4r_create_sound_buffer(LPDIRECTSOUND sound, LPCDSBUFFERDESC descriptor, LPDIRECTSOUNDBUFFER *buffer,
                                LPUNKNOWN outer);
#undef SDL_LoadFunction
#define SDL_LoadFunction s4r_load_dsound_function
#undef IDirectSound_CreateSoundBuffer
#define IDirectSound_CreateSoundBuffer(sound, descriptor, buffer, outer)                                               \
    s4r_create_sound_buffer(sound, descriptor, buffer, outer)
