/* WINMM: the multimedia timer. Sound goes elsewhere. */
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

const NativeExport winmm_exports[] = {
    {"winmm", "timeGetTime", w_timeGetTime},
    {"winmm", "timeBeginPeriod", w_timePeriod},
    {"winmm", "timeEndPeriod", w_timePeriod},
    {NULL, NULL, NULL},
};
