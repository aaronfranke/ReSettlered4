/* Direct3D 7: the device GfxEngine's capability check needs.
 *
 * InitEngine always runs a hardware check (docs/game-notes.md, Graphics
 * start): it creates a HAL device on a small 3D surface, reads its caps
 * and enumerates its texture formats, and fails the whole engine if any
 * of that is missing, whatever renderer the settings choose. The caps
 * below are what the check asks for, kept small (one texture stage, 16-bit
 * targets) because a software rasterizer will have to honour them once
 * the game draws through this device. Every drawing method still stops
 * with its name (com.c). */
#include <string.h>

#include "rt.h"

/* from GfxEngine's own copy (0x18c353a8) */
static const uint8_t IID_IDirect3DHALDevice[16] = {0xe0, 0x3d, 0xe6, 0x84, 0xaa, 0x46, 0xcf, 0x11,
                                                   0x81, 0x6f, 0x00, 0x00, 0xc0, 0x20, 0x15, 0x6e};

#define D3D_OK 0u
#define DDERR_INVALIDPARAMS 0x80070057u

static const char *const d3d7_methods[] = {
    "QueryInterface", "AddRef", "Release", "EnumDevices", "CreateDevice", "CreateVertexBuffer",
    "EnumZBufferFormats", "EvictManagedTextures", NULL,
};

static const char *const device7_methods[] = {
    "QueryInterface", "AddRef", "Release", "GetCaps", "EnumTextureFormats", "BeginScene", "EndScene",
    "GetDirect3D", "SetRenderTarget", "GetRenderTarget", "Clear", "SetTransform", "GetTransform",
    "SetViewport", "MultiplyTransform", "GetViewport", "SetMaterial", "GetMaterial", "SetLight", "GetLight",
    "SetRenderState", "GetRenderState", "BeginStateBlock", "EndStateBlock", "PreLoad", "DrawPrimitive",
    "DrawIndexedPrimitive", "SetClipStatus", "GetClipStatus", "DrawPrimitiveStrided",
    "DrawIndexedPrimitiveStrided", "DrawPrimitiveVB", "DrawIndexedPrimitiveVB", "ComputeSphereVisibility",
    "GetTexture", "SetTexture", "GetTextureStageState", "SetTextureStageState", "ValidateDevice",
    "ApplyStateBlock", "CaptureStateBlock", "DeleteStateBlock", "CreateStateBlock", "Load", "LightEnable",
    "GetLightEnable", "SetClipPlane", "GetClipPlane", "GetInfo", NULL,
};

static uint32_t d3d_obj, d3d_refs;

typedef struct {
    bool used;
    uint32_t obj, refs, target;
} Device;

#define MAX_DEVICES 4
static Device devices[MAX_DEVICES];

static Device *device_of(uint32_t obj, const char *fn)
{
    uint32_t i = obj ? COM_INDEX(obj) : MAX_DEVICES;
    if (i >= MAX_DEVICES || !devices[i].used || devices[i].obj != obj)
        fatal("%s: 0x%08x is not a Direct3D device, called from 0x%08x", fn, obj, RD(ESP));
    return &devices[i];
}

uint32_t d3d7_object(void)
{
    if (!d3d_obj)
        d3d_obj = com_new(com_vtable("ddraw", "IDirect3D7", d3d7_methods), 0);
    d3d_refs++;
    return d3d_obj;
}

static void d3d_AddRef(void) { RET_STD(1, ++d3d_refs); }

static void d3d_Release(void)
{
    if (d3d_refs)
        d3d_refs--;
    RET_STD(1, d3d_refs);
}

/* CreateDevice(rclsid, LPDIRECTDRAWSURFACE7 target, LPDIRECT3DDEVICE7 *) */
static void d3d_CreateDevice(void)
{
    uint32_t clsid = ARG(1), target = ARG(2), out = ARG(3);
    if (!guid_is(clsid, IID_IDirect3DHALDevice))
        fatal("IDirect3D7::CreateDevice for a device other than the HAL device, called from 0x%08x", RD(ESP));
    if (!ddraw_is_3d_surface(target)) {
        RET_STD(4, DDERR_INVALIDPARAMS);
        return;
    }
    int i = 0;
    while (i < MAX_DEVICES && devices[i].used)
        i++;
    if (i == MAX_DEVICES)
        fatal("more than %d Direct3D devices", MAX_DEVICES);
    devices[i] = (Device){true, com_new(com_vtable("ddraw", "IDirect3DDevice7", device7_methods), (uint32_t)i), 1,
                          target};
    WD(out, devices[i].obj);
    rt_log("IDirect3D7::CreateDevice: HAL device 0x%08x", devices[i].obj);
    RET_STD(4, D3D_OK);
}

static void dev_AddRef(void) { RET_STD(1, ++device_of(ARG(0), "IDirect3DDevice7::AddRef")->refs); }

static void dev_Release(void)
{
    Device *d = device_of(ARG(0), "IDirect3DDevice7::Release");
    uint32_t left = --d->refs;
    if (!left) {
        com_free(d->obj);
        d->used = false;
    }
    RET_STD(1, left);
}

/* D3DPRIMCAPS (56 bytes) for lines and triangles */
static void put_prim_caps(uint32_t p)
{
    WD(p, 56);
    WD(p + 4, 0x2 | 0x10 | 0x20 | 0x40);    /* misc: MASKZ, CULLNONE, CULLCW, CULLCCW */
    WD(p + 8, 0x1 | 0x10);          /* raster: DITHER, ZTEST */
    WD(p + 12, 0xff);               /* z compare: all */
    WD(p + 16, 0x3ff);              /* source blend: ZERO..INVDESTCOLOR */
    WD(p + 20, 0x3ff);              /* destination blend: the same */
    WD(p + 24, 0xff);               /* alpha compare: all */
    WD(p + 28, 0x1 | 0x8 | 0x1000 | 0x4000);    /* shade: COLORFLATMONO, COLORGOURAUDRGB, ALPHAFLATBLEND, ALPHAGOURAUDBLEND */
    WD(p + 32, 0x1 | 0x2 | 0x4 | 0x8);      /* texture: PERSPECTIVE, POW2, ALPHA, TRANSPARENCY */
    WD(p + 36, 0x1 | 0x2);          /* filter: NEAREST, LINEAR */
    WD(p + 40, 0x1 | 0x2 | 0x8);    /* texture blend: DECAL, MODULATE, MODULATEALPHA */
    WD(p + 44, 0x1 | 0x4);          /* address: WRAP, CLAMP */
}

/* GetCaps(D3DDEVICEDESC7 *): 236 bytes */
static void dev_GetCaps(void)
{
    device_of(ARG(0), "IDirect3DDevice7::GetCaps");
    uint32_t d = ARG(1);
    memset(MEM + d, 0, 236);
    /* FLOATTLVERTEX, EXECUTESYSTEMMEMORY, TLVERTEXSYSTEMMEMORY,
     * TEXTURESYSTEMMEMORY, TEXTUREVIDEOMEMORY, DRAWPRIMTLVERTEX,
     * CANRENDERAFTERFLIP, DRAWPRIMITIVES2, DRAWPRIMITIVES2EX */
    WD(d, 0x1 | 0x10 | 0x40 | 0x100 | 0x200 | 0x400 | 0x800 | 0x2000 | 0x8000);
    put_prim_caps(d + 4);
    put_prim_caps(d + 60);
    WD(d + 116, 0x400);             /* render targets: DDBD_16 */
    WD(d + 120, 0x400);             /* z-buffers: DDBD_16 */
    WD(d + 124, 1);                 /* texture sizes 1..2048 */
    WD(d + 128, 1);
    WD(d + 132, 2048);
    WD(d + 136, 2048);
    WD(d + 140, 2048);              /* texture repeat */
    WD(d + 144, 2048);              /* aspect ratio */
    WD(d + 176, 1);                 /* FVF: one set of texture coordinates */
    WD(d + 180, 0x1 | 0x2 | 0x4 | 0x8);     /* texture ops: DISABLE, SELECTARG1, SELECTARG2, MODULATE */
    WW(d + 184, 1);                 /* one blend stage, one texture */
    WW(d + 186, 1);
    memcpy(MEM + d + 196, IID_IDirect3DHALDevice, 16);
    RET_STD(2, D3D_OK);
}

/* EnumTextureFormats(callback, context): callback(DDPIXELFORMAT *,
 * context) stdcall, D3DENUMRET_CANCEL (0) stops */
static void dev_EnumTextureFormats(void)
{
    device_of(ARG(0), "IDirect3DDevice7::EnumTextureFormats");
    uint32_t cb = ARG(1), ctx = ARG(2);
    /* RGB masks and alpha mask of each format */
    static const uint32_t formats[][4] = {
        {0xf800, 0x07e0, 0x001f, 0},        /* 565 */
        {0x7c00, 0x03e0, 0x001f, 0},        /* 555 */
        {0x7c00, 0x03e0, 0x001f, 0x8000},   /* 1555 */
        {0x0f00, 0x00f0, 0x000f, 0xf000},   /* 4444 */
    };
    ESP -= 32;
    uint32_t pf = ESP;
    for (size_t i = 0; i < sizeof formats / sizeof *formats; i++) {
        memset(MEM + pf, 0, 32);
        WD(pf, 32);
        WD(pf + 4, 0x40 | (formats[i][3] ? 0x1 : 0));   /* DDPF_RGB, DDPF_ALPHAPIXELS */
        WD(pf + 12, 16);
        WD(pf + 16, formats[i][0]);
        WD(pf + 20, formats[i][1]);
        WD(pf + 24, formats[i][2]);
        WD(pf + 28, formats[i][3]);
        PUSH32(ctx);
        PUSH32(pf);
        if (!guest_call(cb))
            return;
        if (!EAX)
            break;
    }
    ESP += 32;
    RET_STD(3, D3D_OK);
}

const NativeExport d3d_exports[] = {
    {"ddraw", "IDirect3D7::AddRef", d3d_AddRef},
    {"ddraw", "IDirect3D7::Release", d3d_Release},
    {"ddraw", "IDirect3D7::CreateDevice", d3d_CreateDevice},
    {"ddraw", "IDirect3DDevice7::AddRef", dev_AddRef},
    {"ddraw", "IDirect3DDevice7::Release", dev_Release},
    {"ddraw", "IDirect3DDevice7::GetCaps", dev_GetCaps},
    {"ddraw", "IDirect3DDevice7::EnumTextureFormats", dev_EnumTextureFormats},
    {NULL, NULL, NULL},
};
