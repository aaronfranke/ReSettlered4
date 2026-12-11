/* included in SDL_systimer.c (SDLOldWindows.cmake): its delay becomes the one for NT */
#include "SDL_internal.h"
#define SDL_SYS_DelayNS s4r_delay_modern
