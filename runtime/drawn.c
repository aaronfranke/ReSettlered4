/* The game's parchment scroll and wooden bars drawn in code, for the windows
 * before the player's copy is known; the sizes are those of pictures 214,
 * 216, 215 and 151/152, so both are laid out alike (launcher.c, scroll). */
#include <math.h>
#include <stdlib.h>

#include "launcher.h"
#include "ui.h"

typedef struct {
    float r, g, b;
} Rgb;

static Rgb hex(uint32_t c) { return (Rgb){(c >> 16 & 255) / 255.f, (c >> 8 & 255) / 255.f, (c & 255) / 255.f}; }

static float clamp01(float t) { return t < 0 ? 0 : t > 1 ? 1 : t; }

static Rgb mixc(Rgb a, Rgb b, float t)
{
    t = clamp01(t);
    return (Rgb){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

static Rgb shade(Rgb a, float k) { return (Rgb){a.r * k, a.g * k, a.b * k}; }

static float smooth(float e0, float e1, float x)
{
    float t = clamp01((x - e0) / (e1 - e0));
    return t * t * (3 - 2 * t);
}

/* c over what is there, with coverage alpha */
static void put(Picture *p, int x, int y, Rgb c, float alpha)
{
    if (x < 0 || y < 0 || x >= p->w || y >= p->h || alpha <= 0)
        return;
    uint32_t *px = &p->argb[(size_t)y * p->w + x];
    float a = clamp01(alpha), oa = (*px >> 24) / 255.f, na = a + oa * (1 - a);
    Rgb o = hex(*px);
    c = (Rgb){(c.r * a + o.r * oa * (1 - a)) / na, (c.g * a + o.g * oa * (1 - a)) / na,
              (c.b * a + o.b * oa * (1 - a)) / na};
    *px = (uint32_t)lroundf(na * 255) << 24 | (uint32_t)lroundf(clamp01(c.r) * 255) << 16 |
          (uint32_t)lroundf(clamp01(c.g) * 255) << 8 | (uint32_t)lroundf(clamp01(c.b) * 255);
}

static bool make(Picture *p, int w, int h)
{
    p->w = w;
    p->h = h;
    p->argb = calloc((size_t)w * h, 4);
    return p->argb != NULL;
}

/* fbm noise centred on 0, about -1 to 1 */
static float noise(float x, float y, int seed) { return (ui_noise(x, y, seed) - 0.48f) * 4.5f; }

/* cream paper with a few brown stains and fine fibres */
static Rgb paper(float x, float y)
{
    float blot = noise(x / 110, y / 110, 3), stain = noise(x / 60, y / 60, 21), fibre = noise(x / 3, y / 9, 9);
    Rgb c = mixc(hex(0xf2e4bc), hex(0xe0c690), 0.5f + 0.35f * blot);
    c = mixc(c, hex(0xa87838), smooth(0.55f, 1.1f, stain) * 0.45f);
    return shade(c, 1 + 0.035f * fibre);
}

/* The sheet: torn left and right edges, curled up into a yellow strip and
 * browned near them; its top and bottom go under the roll and the rod. */
bool drawn_sheet(Picture *p)
{
    if (!make(p, 586, 458))
        return false;
    for (int y = 0; y < p->h; y++) {
        /* the curl follows the slow line, the tears only the outline */
        float soft_l = 20 + 7 * noise(1.5f, y / 70.f, 5), soft_r = 566 + 7 * noise(7.5f, y / 70.f, 15);
        float left = soft_l + 1.6f * noise(3.5f, y / 5.f, 6), right = soft_r + 1.6f * noise(9.5f, y / 5.f, 16);
        for (int x = 0; x < p->w; x++) {
            float d = fminf(x - left, right - x), ds = fminf(x - soft_l, soft_r - x);
            if (d < -1)
                continue;
            Rgb c = paper((float)x, (float)y);
            float burn = (1 - smooth(0, 90, ds)) * (0.55f + 0.25f * noise(x / 30.f, y / 30.f, 31));
            c = mixc(c, hex(0xa0702e), burn * 0.55f);
            /* the curled edge, lit yellow and round, with a brown fold where it turns */
            float curl = 1 - smooth(11, 16, ds);
            Rgb gold = shade(hex(0xf0c450), 0.82f + 0.25f * sinf(3.14159f * clamp01(ds / 15)) +
                                                 0.06f * noise(x / 5.f, y / 14.f, 41));
            c = mixc(c, gold, curl);
            c = mixc(c, hex(0x8a5a22), 0.35f * expf(-(ds - 16.5f) * (ds - 16.5f) / 4.f));
            put(p, x, y, c, d + 1);
        }
    }
    return true;
}

/* across a cylinder of radius r: v from -1 at the top to 1 at the bottom;
 * lit from above, with a highlight band in the upper third */
static float roundness(float v)
{
    float body = sqrtf(fmaxf(0, 1 - v * v));
    return 0.45f + 0.5f * body * (1 - 0.3f * v) + 0.3f * expf(-(v + 0.45f) * (v + 0.45f) / 0.03f);
}

/* a disc of dark ribbed wood seen from its edge; kx, ky from -1 to 1 */
static void knob(Picture *p, int x, int y, float kx, float ky)
{
    float k = kx * kx + ky * ky;
    if (k > 1)
        return;
    float ribs = 0.8f + 0.2f * cosf(asinf(fmaxf(-1, fminf(1, ky))) * 16);
    float lit = roundness(ky * 0.95f) * (1 + 0.25f * (1 - fabsf(kx)) * (ky < 0));
    put(p, x, y, shade(hex(0x5a3418), ribs * lit), (1 - k) * 14);
}

/* a silver dome lit from the top left */
static void dome(Picture *p, int x, int y, float dx, float dy)
{
    float d = dx * dx + dy * dy;
    if (d > 1)
        return;
    float lit = 0.25f + 0.55f * sqrtf(1 - d) - 0.3f * dy - 0.1f * dx;
    lit += 0.9f * expf(-((dx + 0.3f) * (dx + 0.3f) + (dy + 0.4f) * (dy + 0.4f)) / 0.09f);
    put(p, x, y, shade(hex(0x9098a8), lit), (1 - d) * 12);
}

/* the rolled-up top of the sheet between two dark knobs with silver domes */
bool drawn_roll(Picture *p)
{
    if (!make(p, 646, 60))
        return false;
    const float cy = 30, r = 21;
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++) {
            float v = (y - cy) / r;
            if (x >= 46 && x < 600 && fabsf(v) <= 1.05f) {
                Rgb c = mixc(paper(x * 0.6f, y * 4.0f), hex(0xe6c070), 0.35f);
                float end = fminf(x - 46, 599 - x);
                c = mixc(c, hex(0xf0c040), 1 - smooth(8, 14, end));
                put(p, x, y, shade(c, roundness(v) * (1.08f - 0.18f * v)), (1.05f - fabsf(v)) * r);
            }
        }
    for (int side = 0; side < 2; side++)
        for (int y = 0; y < p->h; y++)
            for (int i = 0; i < 52; i++) {
                int x = side ? p->w - 1 - i : i;
                knob(p, x, y, (i - 36) / 11.f, (y - cy) / 29.f);
                dome(p, x, y, (i - 21) / 12.f, (y - cy) / 20.f);
            }
    return true;
}

/* the dark carved rod the sheet hangs down to, with a bronze braid and
 * silver rings before its knobs */
bool drawn_rod(Picture *p)
{
    if (!make(p, 634, 74))
        return false;
    const float cy = 37, r = 15;
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++) {
            float v = (y - cy) / r;
            if (x >= 40 && x < 594 && fabsf(v) <= 1.05f) {
                Rgb c = shade(hex(0x4a2a12), 0.85f + 0.3f * noise(x / 25.f, y / 3.f, 51));
                float s1 = cy + 8 * sinf(x / 13.f), s2 = cy - 8 * sinf(x / 13.f);
                float near = fminf(fabsf(y - s1), fabsf(y - s2));
                if (near < 3.6f)
                    c = mixc(c, hex(0xb8823e), smooth(3.6f, 1.6f, near));
                put(p, x, y, shade(c, roundness(v)), (1.05f - fabsf(v)) * r);
            }
        }
    for (int side = 0; side < 2; side++)
        for (int y = 0; y < p->h; y++)
            for (int i = 0; i < 44; i++) {
                int x = side ? p->w - 1 - i : i;
                float v;
                if (i >= 26) {
                    /* two silver rings */
                    v = (y - cy) / 20.f;
                    if (fabsf(v) <= 1 && (i < 32 || i >= 35))
                        put(p, x, y, shade(hex(0xa8b0bc), roundness(v)), (1 - fabsf(v)) * 20);
                    else if (fabsf(v) <= 0.85f)
                        put(p, x, y, shade(hex(0x6a7280), roundness(v / 0.85f)), 1);
                    continue;
                }
                knob(p, x, y, (i - 17) / 10.f, (y - cy) / 25.f);
                dome(p, x, y, (i - 7) / 7.f, (y - cy) / 13.f);
            }
    return true;
}

/* A plank with rounded ends: a light rim lit from the top left, a dark line
 * inside, mottled brown wood; pressed, the rim's light moves to the bottom. */
bool drawn_bar(Picture *p, bool pressed)
{
    if (!make(p, 271, 30))
        return false;
    const float rad = 6;
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++) {
            float qx = fmaxf(fmaxf(rad - x, x - (p->w - 1 - rad)), 0), qy = fmaxf(fmaxf(rad - y, y - (p->h - 1 - rad)), 0);
            float d = rad - sqrtf(qx * qx + qy * qy);   /* depth inside the outline */
            if (d < -0.5f)
                continue;
            float top = 1 - (float)y / (p->h - 1);
            Rgb c;
            if (d < 1)
                c = hex(0x24160a);
            else if (d < 3) {
                float lit = pressed ? 1 - top : top;
                c = mixc(hex(0x9a8662), hex(0xeadcb4), lit);
            } else if (d < 4)
                c = hex(0x2c1a0c);
            else {
                float grain = noise(x / 40.f, y / 2.5f, 61), blot = noise(x / 14.f, y / 6.f, 67);
                c = mixc(hex(0x6a4220), hex(0x9a6a36), 0.5f + 0.3f * grain + 0.25f * blot);
                if (noise(x / 1.5f, y / 1.5f, 71) > 1.1f)
                    c = shade(c, 0.7f);
                c = shade(c, (pressed ? 0.82f : 1) * (0.9f + 0.2f * top));
            }
            put(p, x, y, c, d + 0.5f);
        }
    return true;
}
