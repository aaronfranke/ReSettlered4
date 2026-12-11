/* Windows 95 and 98 wait with Sleep: SDL's waitable timers do not work there */
#include "SDL_internal.h"
#include <windows.h>
void s4r_delay_modern(Uint64 ns);
void SDL_SYS_DelayNS(Uint64 ns)
{
    if (GetVersion() & 0x80000000u) {
        Uint64 ms = ns / 1000000 + (ns % 1000000 != 0);
        Sleep(ms > 0xfffffffe ? 0xfffffffe : (DWORD)ms);
    } else {
        s4r_delay_modern(ns);
    }
}
