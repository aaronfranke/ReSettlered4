#include "SDL_internal.h"
/* included in SDL_syssem.c (SDLOldWindows.cmake): the generic mutexes are semaphores, and the
 * first comes before the hints can be read. WaitOnAddress, which the hint chooses against, is
 * Windows 8's anyway. */
#undef SDL_GetHintBoolean
#define SDL_GetHintBoolean(name, default_value) true
