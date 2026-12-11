/* DirectSound for Miles: buffers in guest memory, so Lock points straight in; no
 * hardware buffers or 3D, so Miles mixes in software. */
#include <math.h>
#include <string.h>

#include "host.h"
#include "rt.h"

#define DS_OK 0u
#define E_NOINTERFACE 0x80004002u
#define DSERR_INVALIDPARAM 0x80070057u
#define DSERR_INVALIDCALL 0x88780032u
#define DSERR_BADFORMAT 0x88780064u
#define DSERR_CONTROLUNAVAIL 0x8878001eu
#define DSERR_ALLOCATED 0x8878000au

enum { DSSCL_WRITEPRIMARY = 4 };
enum {
    DSBCAPS_PRIMARYBUFFER = 0x1, DSBCAPS_LOCHARDWARE = 0x4, DSBCAPS_LOCSOFTWARE = 0x8, DSBCAPS_CTRL3D = 0x10,
    DSBCAPS_CTRLFREQUENCY = 0x20, DSBCAPS_CTRLPAN = 0x40, DSBCAPS_CTRLVOLUME = 0x80,
    DSBCAPS_CTRLPOSITIONNOTIFY = 0x100,
};
enum { DSBPLAY_LOOPING = 1 };
enum { DSBSTATUS_PLAYING = 1, DSBSTATUS_LOOPING = 4 };
enum { DSBLOCK_FROMWRITECURSOR = 1, DSBLOCK_ENTIREBUFFER = 2 };

/* the write cursor runs this far ahead of the play cursor, as on a sound
 * card whose DMA has already taken the bytes in between */
#define WRITE_AHEAD_MS 10

typedef struct {
    bool used, primary, playing, looping;
    uint32_t obj, refs, flags;
    uint32_t data, size;        /* guest memory, bytes */
    int channels, bits, block, rate;
    double pos;                 /* play position in sample frames */
    uint32_t freq;              /* playback rate, 0 for the format's */
    int volume, pan;            /* hundredths of a dB, as DirectSound gives them */
    float gain_l, gain_r;
    uint32_t lock_off, lock_bytes;  /* the last Lock, for the queue depth in -v */
    uint64_t log_us;                /* the next queue line in -v */
} Buffer;

#define MAX_BUFFERS 128
static Buffer buffers[MAX_BUFFERS];
static uint32_t ds_obj, ds_refs, ds_coop;
static bool have_output;

/* the primary buffer's format, from SetFormat (only reported back: the
 * mixer converts every buffer to the host's format itself) */
static int prim_channels = 2, prim_bits = 16, prim_rate = 22050;

static const char *const ds_methods[] = {"QueryInterface", "AddRef", "Release", "CreateSoundBuffer", "GetCaps",
                                         "DuplicateSoundBuffer", "SetCooperativeLevel", "Compact",
                                         "GetSpeakerConfig", "SetSpeakerConfig", "Initialize", NULL};
static const char *const buf_methods[] = {"QueryInterface", "AddRef", "Release", "GetCaps", "GetCurrentPosition",
                                          "GetFormat", "GetVolume", "GetPan", "GetFrequency", "GetStatus",
                                          "Initialize", "Lock", "Play", "SetCurrentPosition", "SetFormat",
                                          "SetVolume", "SetPan", "SetFrequency", "Stop", "Unlock", "Restore", NULL};

static Buffer *buffer_of(uint32_t obj, const char *method)
{
    uint32_t i = obj ? COM_INDEX(obj) : MAX_BUFFERS;
    if (i >= MAX_BUFFERS || !buffers[i].used || buffers[i].obj != obj)
        fatal("%s on an unknown sound buffer 0x%08x", method, obj);
    return &buffers[i];
}

static void ds_this(const char *method)
{
    if (!ds_obj || ARG(0) != ds_obj)
        fatal("%s on an unknown DirectSound object 0x%08x", method, ARG(0));
}

/* DirectSound's hundredths of a dB to a linear factor; -10000 is silence */
static float db100(int v)
{
    return v <= -10000 ? 0.0f : (float)pow(10.0, v / 2000.0);
}

static void update_gains(Buffer *b)
{
    float g = db100(b->volume);
    b->gain_l = g * db100(b->pan > 0 ? -b->pan : 0);
    b->gain_r = g * db100(b->pan < 0 ? b->pan : 0);
}

/* the mixer runs on SDL's audio thread; whatever it reads changes only under audio_lock */

static float sample_at(const Buffer *b, uint32_t frame, int ch)
{
    const uint8_t *p = MEM_PTR(b->data) + frame * (uint32_t)b->block;
    if (b->channels == 2)
        p += ch * (b->bits / 8);
    if (b->bits == 8)
        return (float)((int)p[0] - 128) / 128.0f;
    return (float)(int16_t)(p[0] | p[1] << 8) / 32768.0f;
}

static void mix(float *out, int frames)
{
    memset(out, 0, sizeof(float) * 2 * (size_t)frames);
    for (int i = 0; i < MAX_BUFFERS; i++) {
        Buffer *b = &buffers[i];
        if (!b->used || !b->playing || !b->data)
            continue;
        uint32_t nframes = b->size / (uint32_t)b->block;
        double step = (double)(b->freq ? b->freq : (uint32_t)b->rate) / AUDIO_RATE;
        for (int f = 0; f < frames; f++) {
            /* linear between the two nearest frames: plain enough for
             * the game's 22 kHz effects, and no clicks from rounding */
            uint32_t a = (uint32_t)b->pos, n = a + 1 < nframes ? a + 1 : (b->looping ? 0 : a);
            float t = (float)(b->pos - a);
            float l = sample_at(b, a, 0) * (1 - t) + sample_at(b, n, 0) * t;
            float r = b->channels == 2 ? sample_at(b, a, 1) * (1 - t) + sample_at(b, n, 1) * t : l;
            out[2 * f] += l * b->gain_l;
            out[2 * f + 1] += r * b->gain_r;
            b->pos += step;
            if (b->pos >= nframes) {
                if (!b->looping) {
                    b->playing = false;
                    b->pos = 0;
                    break;
                }
                b->pos = fmod(b->pos, nframes);
            }
        }
    }
}

/* DirectSoundCreate(guid, LPDIRECTSOUND *, outer) */
static void ds_DirectSoundCreate(void)
{
    if (ARG(0))
        fatal("DirectSoundCreate for a particular device, called from 0x%08x", RD(ESP));
    if (ds_obj) {
        WD(ARG(1), 0);
        RET_STD(3, DSERR_ALLOCATED);
        return;
    }
    have_output = audio_open(mix);
    ds_obj = com_new(com_vtable("dsound", "IDirectSound", ds_methods), 0);
    ds_refs = 1;
    WD(ARG(1), ds_obj);
    RET_STD(3, DS_OK);
}

static void ds_QueryInterface(void)
{
    ds_this("IDirectSound::QueryInterface");
    rt_log("IDirectSound::QueryInterface for an interface it lacks, called from 0x%08x", RD(ESP));
    WD(ARG(2), 0);
    RET_STD(3, E_NOINTERFACE);
}

static void ds_AddRef(void)
{
    ds_this("IDirectSound::AddRef");
    RET_STD(1, ++ds_refs);
}

static void ds_Release(void)
{
    ds_this("IDirectSound::Release");
    uint32_t left = --ds_refs;
    if (!left) {
        /* the buffers go with the device, as in DirectSound */
        audio_lock();
        for (int i = 0; i < MAX_BUFFERS; i++) {
            Buffer *b = &buffers[i];
            if (!b->used)
                continue;
            if (b->data && !b->primary)
                heap_free(process_heap(), b->data);
            com_free(b->obj);
            memset(b, 0, sizeof *b);
        }
        audio_unlock();
        com_free(ds_obj);
        ds_obj = 0;
    }
    RET_STD(1, left);
}

static void ds_SetCooperativeLevel(void)
{
    ds_this("IDirectSound::SetCooperativeLevel");
    ds_coop = ARG(2);
    RET_STD(3, DS_OK);
}

/* GetCaps(this, DSCAPS *): a software device without hardware buffers */
static void ds_GetCaps(void)
{
    ds_this("IDirectSound::GetCaps");
    uint32_t c = ARG(1);
    uint32_t size = RD(c);
    if (size < 96)
        fatal("IDirectSound::GetCaps with a DSCAPS of %u bytes", size);
    memset(MEM_PTR(c) + 4, 0, size - 4);
    WD(c + 4, 0x1f | 0xf00);            /* primary and secondary: mono, stereo, 8, 16 bit; continuous rate */
    WD(c + 8, 100);                      /* dwMinSecondarySampleRate */
    WD(c + 12, 100000);                  /* dwMaxSecondarySampleRate */
    WD(c + 16, 1);                       /* dwPrimaryBuffers */
    RET_STD(2, DS_OK);
}

static void ds_GetSpeakerConfig(void)
{
    ds_this("IDirectSound::GetSpeakerConfig");
    WD(ARG(1), 4);                       /* DSSPEAKER_STEREO */
    RET_STD(2, DS_OK);
}

static bool read_format(uint32_t wfx, int *channels, int *bits, int *rate)
{
    if (RW(wfx) != 1)                    /* WAVE_FORMAT_PCM */
        return false;
    int c = RW(wfx + 2), b = RW(wfx + 14);
    if ((c != 1 && c != 2) || (b != 8 && b != 16) || RD(wfx + 4) < 100 || RD(wfx + 4) > 200000)
        return false;
    *channels = c;
    *bits = b;
    *rate = (int)RD(wfx + 4);
    return true;
}

/* CreateSoundBuffer(this, DSBUFFERDESC *, LPDIRECTSOUNDBUFFER *, outer) */
static void ds_CreateSoundBuffer(void)
{
    ds_this("IDirectSound::CreateSoundBuffer");
    uint32_t d = ARG(1), flags = RD(d + 4), bytes = RD(d + 8), wfx = RD(d + 16);
    WD(ARG(2), 0);
    if (flags & (DSBCAPS_LOCHARDWARE | DSBCAPS_CTRL3D | DSBCAPS_CTRLPOSITIONNOTIFY)) {
        /* none of these exist on the device GetCaps describes */
        TRACE("CreateSoundBuffer with flags 0x%x refused", flags);
        RET_STD(4, DSERR_CONTROLUNAVAIL);
        return;
    }
    int i = 0;
    while (i < MAX_BUFFERS && buffers[i].used)
        i++;
    if (i == MAX_BUFFERS)
        fatal("more than %d sound buffers", MAX_BUFFERS);
    Buffer b = {.used = true, .refs = 1, .flags = flags};
    if (flags & DSBCAPS_PRIMARYBUFFER) {
        if (bytes || wfx) {
            RET_STD(4, DSERR_INVALIDPARAM);
            return;
        }
        b.primary = true;
        b.channels = prim_channels;
        b.bits = prim_bits;
        b.rate = prim_rate;
    } else {
        if (!wfx || !read_format(wfx, &b.channels, &b.bits, &b.rate)) {
            RET_STD(4, DSERR_BADFORMAT);
            return;
        }
        if (bytes < 4 || bytes > 0x1000000) {
            RET_STD(4, DSERR_INVALIDPARAM);
            return;
        }
        b.size = bytes;
        b.data = heap_alloc(process_heap(), bytes, true);
        if (!b.data)
            fatal("out of guest memory for a sound buffer of %u bytes", bytes);
    }
    b.block = b.channels * b.bits / 8;
    b.size -= b.size % (uint32_t)b.block;
    update_gains(&b);
    b.obj = com_new(com_vtable("dsound", "IDirectSoundBuffer", buf_methods), (uint32_t)i);
    audio_lock();
    buffers[i] = b;
    audio_unlock();
    TRACE("sound buffer %d: %s, %d Hz, %d bit, %d channels, %u bytes, flags 0x%x", i,
         b.primary ? "primary" : "secondary", b.rate, b.bits, b.channels, b.size, flags);
    WD(ARG(2), b.obj);
    RET_STD(4, DS_OK);
}

static void buf_QueryInterface(void)
{
    buffer_of(ARG(0), "IDirectSoundBuffer::QueryInterface");
    rt_log("IDirectSoundBuffer::QueryInterface for an interface it lacks, called from 0x%08x", RD(ESP));
    WD(ARG(2), 0);
    RET_STD(3, E_NOINTERFACE);
}

static void buf_AddRef(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::AddRef");
    RET_STD(1, ++b->refs);
}

static void buf_Release(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::Release");
    uint32_t left = --b->refs;
    if (!left) {
        uint32_t data = b->primary ? 0 : b->data, obj = b->obj;
        audio_lock();
        memset(b, 0, sizeof *b);
        audio_unlock();
        if (data)
            heap_free(process_heap(), data);
        com_free(obj);
    }
    RET_STD(1, left);
}

static void buf_GetCaps(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::GetCaps");
    uint32_t c = ARG(1);
    WD(c + 4, (b->flags & ~(uint32_t)DSBCAPS_LOCHARDWARE) | DSBCAPS_LOCSOFTWARE);
    WD(c + 8, b->size);
    WD(c + 12, 0);
    WD(c + 16, 0);
    RET_STD(2, DS_OK);
}

/* GetCurrentPosition(this, DWORD *play, DWORD *write): where the host's output is */
static void buf_GetCurrentPosition(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::GetCurrentPosition");
    audio_lock();
    uint32_t play = (uint32_t)b->pos * (uint32_t)b->block;
    bool playing = b->playing;
    audio_unlock();
    uint32_t write = play;
    if (playing && b->size) {
        uint32_t ahead = (uint32_t)(b->rate * WRITE_AHEAD_MS / 1000) * (uint32_t)b->block;
        write = (play + ahead) % b->size;
    }
    if (ARG(1))
        WD(ARG(1), play);
    if (ARG(2))
        WD(ARG(2), write);
    RET_STD(3, DS_OK);
}

static void write_format(uint32_t wfx, const Buffer *b)
{
    WW(wfx, 1);
    WW(wfx + 2, (uint16_t)b->channels);
    WD(wfx + 4, (uint32_t)b->rate);
    WD(wfx + 8, (uint32_t)(b->rate * b->block));
    WW(wfx + 12, (uint16_t)b->block);
    WW(wfx + 14, (uint16_t)b->bits);
}

/* GetFormat(this, WAVEFORMATEX *, size, DWORD *written) */
static void buf_GetFormat(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::GetFormat");
    if (ARG(1)) {
        if (ARG(2) < 16)
            fatal("IDirectSoundBuffer::GetFormat into %u bytes", ARG(2));
        write_format(ARG(1), b);
        if (ARG(2) >= 18)
            WW(ARG(1) + 16, 0);
    }
    if (ARG(3))
        WD(ARG(3), 18);
    RET_STD(4, DS_OK);
}

static void buf_SetFormat(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::SetFormat");
    if (!b->primary) {
        RET_STD(2, DSERR_INVALIDCALL);
        return;
    }
    int c, bits, rate;
    if (!read_format(ARG(1), &c, &bits, &rate)) {
        RET_STD(2, DSERR_BADFORMAT);
        return;
    }
    prim_channels = b->channels = c;
    prim_bits = b->bits = bits;
    prim_rate = b->rate = rate;
    b->block = c * bits / 8;
    TRACE("primary sound format: %d Hz, %d bit, %d channels", rate, bits, c);
    RET_STD(2, DS_OK);
}

static void buf_GetVolume(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::GetVolume");
    WD(ARG(1), (uint32_t)b->volume);
    RET_STD(2, DS_OK);
}

static void buf_GetPan(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::GetPan");
    WD(ARG(1), (uint32_t)b->pan);
    RET_STD(2, DS_OK);
}

static void buf_GetFrequency(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::GetFrequency");
    WD(ARG(1), b->freq ? b->freq : (uint32_t)b->rate);
    RET_STD(2, DS_OK);
}

static void buf_SetVolume(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::SetVolume");
    int v = (int)ARG(1);
    if (v > 0 || v < -10000) {
        RET_STD(2, DSERR_INVALIDPARAM);
        return;
    }
    audio_lock();
    b->volume = v;
    update_gains(b);
    audio_unlock();
    DEBUG("sound buffer %d: volume %d", (int)(b - buffers), v);
    RET_STD(2, DS_OK);
}

static void buf_SetPan(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::SetPan");
    int v = (int)ARG(1);
    if (v > 10000 || v < -10000) {
        RET_STD(2, DSERR_INVALIDPARAM);
        return;
    }
    audio_lock();
    b->pan = v;
    update_gains(b);
    audio_unlock();
    RET_STD(2, DS_OK);
}

static void buf_SetFrequency(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::SetFrequency");
    uint32_t f = ARG(1);
    if (b->primary || (f && (f < 100 || f > 100000))) {
        RET_STD(2, b->primary ? DSERR_CONTROLUNAVAIL : DSERR_INVALIDPARAM);
        return;
    }
    audio_lock();
    b->freq = f;
    audio_unlock();
    RET_STD(2, DS_OK);
}

static void buf_GetStatus(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::GetStatus");
    audio_lock();
    uint32_t s = b->playing ? DSBSTATUS_PLAYING | (b->looping ? DSBSTATUS_LOOPING : 0) : 0;
    audio_unlock();
    WD(ARG(1), s);
    RET_STD(2, DS_OK);
}

/* Lock(this, offset, bytes, ptr1 *, len1 *, ptr2 *, len2 *, flags) */
static void buf_Lock(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::Lock");
    if (b->primary && !b->data)
        fatal("IDirectSoundBuffer::Lock on the primary buffer, called from 0x%08x", RD(ESP));
    uint32_t off = ARG(1), bytes = ARG(2), flags = ARG(7);
    if (flags & DSBLOCK_FROMWRITECURSOR) {
        audio_lock();
        uint32_t play = (uint32_t)b->pos * (uint32_t)b->block;
        audio_unlock();
        off = (play + (uint32_t)(b->rate * WRITE_AHEAD_MS / 1000) * (uint32_t)b->block) % b->size;
    }
    if (flags & DSBLOCK_ENTIREBUFFER)
        bytes = b->size;
    if (off >= b->size || bytes > b->size || !bytes) {
        RET_STD(8, DSERR_INVALIDPARAM);
        return;
    }
    uint32_t first = bytes < b->size - off ? bytes : b->size - off;
    WD(ARG(3), b->data + off);
    WD(ARG(4), first);
    if (ARG(5))
        WD(ARG(5), first < bytes ? b->data : 0);
    if (ARG(6))
        WD(ARG(6), bytes - first);
    else if (first < bytes)
        fatal("IDirectSoundBuffer::Lock wraps without a second pointer, called from 0x%08x", RD(ESP));
    audio_lock();
    b->lock_off = off;
    b->lock_bytes = bytes;
    audio_unlock();
    RET_STD(8, DS_OK);
}

static void buf_Unlock(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::Unlock");
    uint32_t queued = 0, ms = 0;
    bool log = false;
    audio_lock();
    if (b->size && b->block && b->lock_bytes) {
        uint32_t play = (uint32_t)b->pos * (uint32_t)b->block;
        uint32_t end = (b->lock_off + b->lock_bytes) % b->size;
        queued = (end + b->size - play) % b->size;
        ms = (uint32_t)((uint64_t)queued * 1000 / ((uint64_t)b->rate * b->block));
        log = host_time_us() >= b->log_us;
        if (log)
            b->log_us = host_time_us() + 1000000;
    }
    audio_unlock();
    if (log)
        DEBUG("sound buffer %d: %u bytes (about %u ms) queued after Unlock", (int)(b - buffers), queued, ms);
    RET_STD(5, DS_OK);
}

/* Play(this, reserved, priority, flags) */
static void buf_Play(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::Play");
    audio_lock();
    b->playing = true;
    b->looping = b->primary || (ARG(3) & DSBPLAY_LOOPING);
    audio_unlock();
    RET_STD(4, DS_OK);
}

static void buf_Stop(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::Stop");
    audio_lock();
    b->playing = false;
    audio_unlock();
    RET_STD(1, DS_OK);
}

static void buf_SetCurrentPosition(void)
{
    Buffer *b = buffer_of(ARG(0), "IDirectSoundBuffer::SetCurrentPosition");
    if (b->primary || ARG(1) >= b->size) {
        RET_STD(2, DSERR_INVALIDCALL);
        return;
    }
    audio_lock();
    b->pos = ARG(1) / (uint32_t)b->block;
    audio_unlock();
    RET_STD(2, DS_OK);
}

/* buffers are never lost: they are guest memory */
static void buf_Restore(void)
{
    buffer_of(ARG(0), "IDirectSoundBuffer::Restore");
    RET_STD(1, DS_OK);
}

const NativeExport dsound_exports[] = {
    {"dsound", "DirectSoundCreate", ds_DirectSoundCreate},
    {"dsound", "IDirectSound::QueryInterface", ds_QueryInterface},
    {"dsound", "IDirectSound::AddRef", ds_AddRef},
    {"dsound", "IDirectSound::Release", ds_Release},
    {"dsound", "IDirectSound::CreateSoundBuffer", ds_CreateSoundBuffer},
    {"dsound", "IDirectSound::GetCaps", ds_GetCaps},
    {"dsound", "IDirectSound::SetCooperativeLevel", ds_SetCooperativeLevel},
    {"dsound", "IDirectSound::GetSpeakerConfig", ds_GetSpeakerConfig},
    {"dsound", "IDirectSoundBuffer::QueryInterface", buf_QueryInterface},
    {"dsound", "IDirectSoundBuffer::AddRef", buf_AddRef},
    {"dsound", "IDirectSoundBuffer::Release", buf_Release},
    {"dsound", "IDirectSoundBuffer::GetCaps", buf_GetCaps},
    {"dsound", "IDirectSoundBuffer::GetCurrentPosition", buf_GetCurrentPosition},
    {"dsound", "IDirectSoundBuffer::GetFormat", buf_GetFormat},
    {"dsound", "IDirectSoundBuffer::GetVolume", buf_GetVolume},
    {"dsound", "IDirectSoundBuffer::GetPan", buf_GetPan},
    {"dsound", "IDirectSoundBuffer::GetFrequency", buf_GetFrequency},
    {"dsound", "IDirectSoundBuffer::GetStatus", buf_GetStatus},
    {"dsound", "IDirectSoundBuffer::Lock", buf_Lock},
    {"dsound", "IDirectSoundBuffer::Play", buf_Play},
    {"dsound", "IDirectSoundBuffer::SetCurrentPosition", buf_SetCurrentPosition},
    {"dsound", "IDirectSoundBuffer::SetFormat", buf_SetFormat},
    {"dsound", "IDirectSoundBuffer::SetVolume", buf_SetVolume},
    {"dsound", "IDirectSoundBuffer::SetPan", buf_SetPan},
    {"dsound", "IDirectSoundBuffer::SetFrequency", buf_SetFrequency},
    {"dsound", "IDirectSoundBuffer::Stop", buf_Stop},
    {"dsound", "IDirectSoundBuffer::Unlock", buf_Unlock},
    {"dsound", "IDirectSoundBuffer::Restore", buf_Restore},
    {NULL, NULL, NULL},
};
