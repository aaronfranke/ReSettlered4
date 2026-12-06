/* WINMM: the multimedia timer, and no mixer. Sound goes through
 * DirectSound (dsound.c). */
#include "host.h"
#include "rt.h"

static uint64_t start_us;

static void w_timeGetTime(void)
{
    if (!start_us)
        start_us = host_time_us();
    RET_STD(0, (uint32_t)((host_time_us() - start_us) / 1000));
}

/* the host timer already has millisecond resolution */
static void w_timePeriod(void) { RET_STD(1, 0); }

/* SoundEngine sets the Windows mixer's wave volume for its volume options
 * when there is a mixer (0x1900409f). Without one it leaves the system
 * volume alone, which is what a game on someone's desktop should do. */
static void w_mixerGetNumDevs(void) { RET_STD(0, 0); }

/* waveInOpen(phwi, device, format, callback, instance, flags): Miles opens
 * the microphone for the multiplayer voice chat (SoundEngine's
 * AIL_open_input). There is no recording here, as on a PC without a
 * microphone. */
#define MMSYSERR_NODRIVER 6
static void w_waveInOpen(void)
{
    if (ARG(0))
        WD(ARG(0), 0);
    RET_STD(6, MMSYSERR_NODRIVER);
}

const NativeExport winmm_exports[] = {
    {"winmm", "waveInOpen", w_waveInOpen},
    {"winmm", "mixerGetNumDevs", w_mixerGetNumDevs},
    {"winmm", "timeGetTime", w_timeGetTime},
    {"winmm", "timeBeginPeriod", w_timePeriod},
    {"winmm", "timeEndPeriod", w_timePeriod},
    {NULL, NULL, NULL},
};
