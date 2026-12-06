/* Direct3D 7: the device GfxEngine's capability check needs.
 *
 * InitEngine always runs a hardware check (docs/game-notes.md, Graphics
 * start): it creates a HAL device on a small 3D surface, reads its caps
 * and enumerates its texture formats, and fails the whole engine if any
 * of that is missing, whatever renderer the settings choose. The caps
 * below are what the check asks for, kept small (one texture stage, 16-bit
 * targets) because a software rasterizer will have to honour them once
 * the game draws through this device.
 *
 * The device keeps the state Direct3D 7 keeps (viewport, render states,
 * texture stage states, textures, the scene brackets) as the game sets
 * it. DrawPrimitive draws on the graphics card (gpu.c) what GfxEngine
 * draws (docs/game-notes.md, The hardware path in use): transformed
 * triangle lists, one texture with the default stage setup, alpha
 * blending, no z-buffer. Any other state stops with what it is, and the
 * methods nobody implemented stop with their name (com.c). */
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

#define MAX_STAGES 8
#define MAX_RENDER_STATES 256
#define MAX_STAGE_STATES 32

typedef struct {
    bool used;
    uint32_t obj, refs, target;
    bool in_scene;
    uint32_t viewport[6];           /* D3DVIEWPORT7: x, y, width, height, min z, max z (floats) */
    uint32_t rs[MAX_RENDER_STATES];
    uint32_t tss[MAX_STAGES][MAX_STAGE_STATES];
    uint32_t texture[MAX_STAGES];   /* surface objects, 0 for none */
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
    devices[i] = (Device){.used = true,
                          .obj = com_new(com_vtable("ddraw", "IDirect3DDevice7", device7_methods), (uint32_t)i),
                          .refs = 1,
                          .target = target};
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

/* SetViewport(D3DVIEWPORT7 *) */
static void dev_SetViewport(void)
{
    Device *d = device_of(ARG(0), "IDirect3DDevice7::SetViewport");
    memcpy(d->viewport, MEM + ARG(1), sizeof d->viewport);
    LOGV("SetViewport %u,%u %ux%u", d->viewport[0], d->viewport[1], d->viewport[2], d->viewport[3]);
    RET_STD(2, D3D_OK);
}

static void dev_GetViewport(void)
{
    Device *d = device_of(ARG(0), "IDirect3DDevice7::GetViewport");
    memcpy(MEM + ARG(1), d->viewport, sizeof d->viewport);
    RET_STD(2, D3D_OK);
}

/* SetRenderState(D3DRENDERSTATETYPE, value) */
static void dev_SetRenderState(void)
{
    Device *d = device_of(ARG(0), "IDirect3DDevice7::SetRenderState");
    uint32_t st = ARG(1);
    if (st >= MAX_RENDER_STATES)
        fatal("IDirect3DDevice7::SetRenderState %u, called from 0x%08x", st, RD(ESP));
    d->rs[st] = ARG(2);
    LOGV("SetRenderState %u = 0x%x", st, ARG(2));
    RET_STD(3, D3D_OK);
}

static void dev_GetRenderState(void)
{
    Device *d = device_of(ARG(0), "IDirect3DDevice7::GetRenderState");
    uint32_t st = ARG(1);
    if (st >= MAX_RENDER_STATES)
        fatal("IDirect3DDevice7::GetRenderState %u, called from 0x%08x", st, RD(ESP));
    WD(ARG(2), d->rs[st]);
    RET_STD(3, D3D_OK);
}

/* SetTextureStageState(stage, D3DTEXTURESTAGESTATETYPE, value) */
static void dev_SetTextureStageState(void)
{
    Device *d = device_of(ARG(0), "IDirect3DDevice7::SetTextureStageState");
    uint32_t stage = ARG(1), st = ARG(2);
    if (stage >= MAX_STAGES || st >= MAX_STAGE_STATES)
        fatal("IDirect3DDevice7::SetTextureStageState %u of stage %u, called from 0x%08x", st, stage, RD(ESP));
    d->tss[stage][st] = ARG(3);
    LOGV("SetTextureStageState %u: %u = 0x%x", stage, st, ARG(3));
    RET_STD(4, D3D_OK);
}

static void dev_GetTextureStageState(void)
{
    Device *d = device_of(ARG(0), "IDirect3DDevice7::GetTextureStageState");
    uint32_t stage = ARG(1), st = ARG(2);
    if (stage >= MAX_STAGES || st >= MAX_STAGE_STATES)
        fatal("IDirect3DDevice7::GetTextureStageState %u of stage %u, called from 0x%08x", st, stage, RD(ESP));
    WD(ARG(3), d->tss[stage][st]);
    RET_STD(4, D3D_OK);
}

/* SetTexture(stage, LPDIRECTDRAWSURFACE7) */
static void dev_SetTexture(void)
{
    Device *d = device_of(ARG(0), "IDirect3DDevice7::SetTexture");
    uint32_t stage = ARG(1), tex = ARG(2);
    if (stage >= MAX_STAGES)
        fatal("IDirect3DDevice7::SetTexture on stage %u, called from 0x%08x", stage, RD(ESP));
    if (tex && !ddraw_is_texture(tex))
        fatal("IDirect3DDevice7::SetTexture with 0x%08x, not a texture, called from 0x%08x", tex, RD(ESP));
    d->texture[stage] = tex;
    RET_STD(3, D3D_OK);
}

static void dev_BeginScene(void)
{
    Device *d = device_of(ARG(0), "IDirect3DDevice7::BeginScene");
    if (d->in_scene)
        fatal("IDirect3DDevice7::BeginScene inside a scene, called from 0x%08x", RD(ESP));
    d->in_scene = true;
    RET_STD(1, D3D_OK);
}

static void dev_EndScene(void)
{
    Device *d = device_of(ARG(0), "IDirect3DDevice7::EndScene");
    if (!d->in_scene)
        fatal("IDirect3DDevice7::EndScene outside a scene, called from 0x%08x", RD(ESP));
    d->in_scene = false;
    RET_STD(1, D3D_OK);
}

/* Load(dst texture, POINT *dst, src texture, RECT *src, flags): a copy
 * of texels, as from a system memory texture into the cache */
static void dev_Load(void)
{
    device_of(ARG(0), "IDirect3DDevice7::Load");
    uint32_t pt = ARG(2);
    int dx = pt ? (int)RD(pt) : 0, dy = pt ? (int)RD(pt + 4) : 0;
    if (!ddraw_load(ARG(1), dx, dy, ARG(3), ARG(4)))
        fatal("IDirect3DDevice7::Load from 0x%08x to 0x%08x failed, called from 0x%08x", ARG(3), ARG(1), RD(ESP));
    RET_STD(6, D3D_OK);
}

/* render states (D3DRENDERSTATETYPE) and stage states the draws look at */
enum {
    RS_ZENABLE = 7, RS_SHADEMODE = 9, RS_ALPHATESTENABLE = 15, RS_SRCBLEND = 19, RS_DESTBLEND = 20,
    RS_ALPHABLENDENABLE = 27, RS_FOGENABLE = 28, RS_SPECULARENABLE = 29,
};
enum {
    TSS_COLOROP = 1, TSS_COLORARG1 = 2, TSS_COLORARG2 = 3, TSS_ALPHAOP = 4, TSS_ALPHAARG1 = 5,
    TSS_ADDRESS = 12, TSS_ADDRESSU = 13, TSS_ADDRESSV = 14, TSS_MAGFILTER = 16,
};
#define D3DPT_TRIANGLELIST 4
#define FVF_TLVERTEX 0x1c4u     /* XYZRHW | DIFFUSE | SPECULAR | TEX1 */

/* a state the game set to something the shader does not do; 0 means the
 * game never set it, so Direct3D's default applies */
static void need(bool ok, const char *what, uint32_t value)
{
    if (!ok)
        fatal("Direct3D draw with %s = %u, which the GPU path does not do yet, called from 0x%08x", what, value,
              RD(ESP));
}

/* DrawPrimitive(type, fvf, vertices, count, flags) */
static void dev_DrawPrimitive(void)
{
    Device *d = device_of(ARG(0), "IDirect3DDevice7::DrawPrimitive");
    uint32_t type = ARG(1), fvf = ARG(2), verts = ARG(3), n = ARG(4);
    need(type == D3DPT_TRIANGLELIST, "primitive type", type);
    need(fvf == FVF_TLVERTEX, "vertex format", fvf);
    if (!render_on_gpu())
        fatal("a Direct3D draw although the game was started for software rendering, called from 0x%08x",
              RD(ESP));
    const uint32_t *rs = d->rs, *t0 = d->tss[0];
    need(!rs[RS_ZENABLE], "ZENABLE", rs[RS_ZENABLE]);
    need(!rs[RS_ALPHATESTENABLE], "ALPHATESTENABLE", rs[RS_ALPHATESTENABLE]);
    need(!rs[RS_FOGENABLE], "FOGENABLE", rs[RS_FOGENABLE]);
    if (rs[RS_ALPHABLENDENABLE]) {
        need(rs[RS_SRCBLEND] == 5, "SRCBLEND", rs[RS_SRCBLEND]);      /* SRCALPHA */
        need(rs[RS_DESTBLEND] == 6, "DESTBLEND", rs[RS_DESTBLEND]);   /* INVSRCALPHA */
    }
    /* stage 0 at its defaults (texture times diffuse, texture alpha),
     * stage 1 off */
    need(!t0[TSS_COLOROP] || t0[TSS_COLOROP] == 4, "COLOROP", t0[TSS_COLOROP]);
    need(!t0[TSS_COLORARG1] || t0[TSS_COLORARG1] == 2, "COLORARG1", t0[TSS_COLORARG1]);
    need(!t0[TSS_COLORARG2], "COLORARG2", t0[TSS_COLORARG2]);
    need(!t0[TSS_ALPHAOP] || t0[TSS_ALPHAOP] == 2, "ALPHAOP", t0[TSS_ALPHAOP]);
    need(!t0[TSS_ALPHAARG1] || t0[TSS_ALPHAARG1] == 2, "ALPHAARG1", t0[TSS_ALPHAARG1]);
    need(d->tss[1][TSS_COLOROP] <= 1, "stage 1 COLOROP", d->tss[1][TSS_COLOROP]);
    need(t0[TSS_ADDRESSU] == t0[TSS_ADDRESSV], "ADDRESSU unlike ADDRESSV", t0[TSS_ADDRESSU]);
    uint32_t addr = t0[TSS_ADDRESS] ? t0[TSS_ADDRESS] : t0[TSS_ADDRESSU];
    need(addr <= 1 || addr == 3, "ADDRESS", addr);      /* WRAP or CLAMP */
    GpuState st = {
        .blend = rs[RS_ALPHABLENDENABLE] != 0,
        .linear = t0[TSS_MAGFILTER] == 2,
        .wrap = addr != 3,
        .flat = rs[RS_SHADEMODE] == 1,
        .specular = rs[RS_SPECULARENABLE] != 0,
    };
    GpuTex *target = ddraw_gpu_target(d->target);
    if (d->viewport[2] && d->viewport[3]) {
        st.scissor[0] = (int)d->viewport[0];
        st.scissor[1] = (int)d->viewport[1];
        st.scissor[2] = (int)d->viewport[2];
        st.scissor[3] = (int)d->viewport[3];
    } else {
        st.scissor[2] = st.scissor[3] = 1 << 16;
    }
    GpuTex *tex = d->texture[0] ? ddraw_gpu_texture(d->texture[0]) : NULL;
    gpu_draw_tl(target, tex, MEM + verts, n, &st);
    RET_STD(6, D3D_OK);
}

const NativeExport d3d_exports[] = {
    {"ddraw", "IDirect3DDevice7::DrawPrimitive", dev_DrawPrimitive},
    {"ddraw", "IDirect3DDevice7::Load", dev_Load},
    {"ddraw", "IDirect3DDevice7::SetViewport", dev_SetViewport},
    {"ddraw", "IDirect3DDevice7::GetViewport", dev_GetViewport},
    {"ddraw", "IDirect3DDevice7::SetRenderState", dev_SetRenderState},
    {"ddraw", "IDirect3DDevice7::GetRenderState", dev_GetRenderState},
    {"ddraw", "IDirect3DDevice7::SetTextureStageState", dev_SetTextureStageState},
    {"ddraw", "IDirect3DDevice7::GetTextureStageState", dev_GetTextureStageState},
    {"ddraw", "IDirect3DDevice7::SetTexture", dev_SetTexture},
    {"ddraw", "IDirect3DDevice7::BeginScene", dev_BeginScene},
    {"ddraw", "IDirect3DDevice7::EndScene", dev_EndScene},
    {"ddraw", "IDirect3D7::AddRef", d3d_AddRef},
    {"ddraw", "IDirect3D7::Release", d3d_Release},
    {"ddraw", "IDirect3D7::CreateDevice", d3d_CreateDevice},
    {"ddraw", "IDirect3DDevice7::AddRef", dev_AddRef},
    {"ddraw", "IDirect3DDevice7::Release", dev_Release},
    {"ddraw", "IDirect3DDevice7::GetCaps", dev_GetCaps},
    {"ddraw", "IDirect3DDevice7::EnumTextureFormats", dev_EnumTextureFormats},
    {NULL, NULL, NULL},
};
