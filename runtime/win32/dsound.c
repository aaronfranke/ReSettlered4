/* DirectSound: for now a machine without a sound device.
 *
 * Miles mixes in a thread of its own (CreateThread), and the runtime runs
 * one guest thread. Until guest threads exist, DirectSoundCreate fails the
 * way it does on a PC without sound hardware, and Miles and SoundEngine
 * take their no-sound path. */
#include "rt.h"

#define DSERR_NODRIVER 0x88780078u

/* DirectSoundCreate(guid, LPDIRECTSOUND *, outer) */
static void ds_DirectSoundCreate(void)
{
    if (ARG(1))
        WD(ARG(1), 0);
    rt_log("DirectSoundCreate: no sound device (sound needs guest threads, see docs/roadmap.md)");
    RET_STD(3, DSERR_NODRIVER);
}

const NativeExport dsound_exports[] = {
    {"dsound", "DirectSoundCreate", ds_DirectSoundCreate},
    {NULL, NULL, NULL},
};
