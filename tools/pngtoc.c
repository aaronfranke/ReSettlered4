/* Turn PNG pictures into a C table of RGBA pixels, for the window icon:
 *
 *     pngtoc assets/icon-*.png > build/icon.c
 *
 * The build compiles and runs this, so it needs only the C library and
 * carries its own inflate. It reads what tools/logo.py writes: 8-bit
 * RGBA, not interlaced. The largest picture comes first, as SDL takes the
 * first one as the icon and the others as its smaller sizes. The runtime
 * cannot decode the PNGs itself with SDL_LoadPNG_IO: that is new in SDL
 * 3.4, and the program still runs on 3.2. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *cur_path;

static void die(const char *msg)
{
    fprintf(stderr, "pngtoc: %s: %s\n", cur_path, msg);
    exit(1);
}

static void *xrealloc(void *p, size_t n)
{
    p = realloc(p, n ? n : 1);
    if (!p)
        die("out of memory");
    return p;
}

/* ---- inflate (RFC 1950 and 1951) ---- */

typedef struct {
    const uint8_t *in;
    size_t in_len, in_pos;
    uint32_t bitbuf;
    int bitcnt;                 /* fewer than 8 bits are left over between calls */
    uint8_t *out;
    size_t out_len, out_cap;
} Inflate;

static int bits(Inflate *s, int need)
{
    uint32_t v = s->bitbuf;
    while (s->bitcnt < need) {
        if (s->in_pos >= s->in_len)
            die("compressed data ends early");
        v |= (uint32_t)s->in[s->in_pos++] << s->bitcnt;
        s->bitcnt += 8;
    }
    s->bitbuf = v >> need;
    s->bitcnt -= need;
    return (int)(v & ((1u << need) - 1));
}

static void put(Inflate *s, uint8_t b)
{
    if (s->out_len == s->out_cap) {
        s->out_cap = s->out_cap ? s->out_cap * 2 : 65536;
        s->out = xrealloc(s->out, s->out_cap);
    }
    s->out[s->out_len++] = b;
}

/* A canonical Huffman code: how many codes have each length, and the
 * symbols in code order. */
typedef struct {
    short count[16];
    short symbol[288];
} Huffman;

static void build(Huffman *h, const uint8_t *lengths, int n)
{
    short offs[16];
    memset(h->count, 0, sizeof h->count);
    for (int i = 0; i < n; i++)
        h->count[lengths[i]]++;
    h->count[0] = 0;
    offs[1] = 0;
    for (int len = 1; len < 15; len++)
        offs[len + 1] = (short)(offs[len] + h->count[len]);
    for (int i = 0; i < n; i++)
        if (lengths[i])
            h->symbol[offs[lengths[i]]++] = (short)i;
}

/* Bit by bit: slow, but the icons are a few hundred kilobytes. */
static int decode(Inflate *s, const Huffman *h)
{
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
        code |= bits(s, 1);
        int count = h->count[len];
        if (code - count < first)
            return h->symbol[index + (code - first)];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    die("bad Huffman code");
    return -1;
}

static const short len_base[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                                   35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const short len_extra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
                                    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const short dist_base[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
                                    257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
                                    8193, 12289, 16385, 24577};
static const short dist_extra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
                                     7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

static void codes(Inflate *s, const Huffman *lit, const Huffman *dist)
{
    for (;;) {
        int sym = decode(s, lit);
        if (sym < 256) {
            put(s, (uint8_t)sym);
            continue;
        }
        if (sym == 256)
            return;
        sym -= 257;
        if (sym >= 29)
            die("bad length code");
        int len = len_base[sym] + bits(s, len_extra[sym]);
        int d = decode(s, dist);
        if (d >= 30)
            die("bad distance code");
        size_t back = (size_t)dist_base[d] + (size_t)bits(s, dist_extra[d]);
        if (back > s->out_len)
            die("distance reaches before the start");
        while (len--)
            put(s, s->out[s->out_len - back]);
    }
}

static void stored_block(Inflate *s)
{
    s->bitbuf = 0;              /* the rest of the current byte */
    s->bitcnt = 0;
    if (s->in_len - s->in_pos < 4)
        die("compressed data ends early");
    const uint8_t *p = s->in + s->in_pos;
    unsigned len = p[0] | p[1] << 8, nlen = p[2] | p[3] << 8;
    s->in_pos += 4;
    if (len != (~nlen & 0xffffu))
        die("bad stored block");
    if (s->in_len - s->in_pos < len)
        die("compressed data ends early");
    while (len--)
        put(s, s->in[s->in_pos++]);
}

static void fixed_block(Inflate *s)
{
    static Huffman lit, dist;
    static int ready;
    if (!ready) {
        uint8_t l[288];
        int i = 0;
        for (; i < 144; i++)
            l[i] = 8;
        for (; i < 256; i++)
            l[i] = 9;
        for (; i < 280; i++)
            l[i] = 7;
        for (; i < 288; i++)
            l[i] = 8;
        build(&lit, l, 288);
        for (i = 0; i < 30; i++)
            l[i] = 5;
        build(&dist, l, 30);
        ready = 1;
    }
    codes(s, &lit, &dist);
}

static void dynamic_block(Inflate *s)
{
    static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    int nlen = bits(s, 5) + 257, ndist = bits(s, 5) + 1, ncode = bits(s, 4) + 4;
    if (nlen > 286 || ndist > 30)
        die("bad dynamic block");
    uint8_t lengths[320] = {0};
    for (int i = 0; i < ncode; i++)
        lengths[order[i]] = (uint8_t)bits(s, 3);
    Huffman lencode, lit, dist;
    build(&lencode, lengths, 19);
    memset(lengths, 0, sizeof lengths);
    int i = 0;
    while (i < nlen + ndist) {
        int sym = decode(s, &lencode);
        if (sym < 16) {
            lengths[i++] = (uint8_t)sym;
            continue;
        }
        int rep, val = 0;
        if (sym == 16) {
            if (!i)
                die("bad dynamic block");
            val = lengths[i - 1];
            rep = 3 + bits(s, 2);
        } else if (sym == 17) {
            rep = 3 + bits(s, 3);
        } else {
            rep = 11 + bits(s, 7);
        }
        if (i + rep > nlen + ndist)
            die("bad dynamic block");
        while (rep--)
            lengths[i++] = (uint8_t)val;
    }
    build(&lit, lengths, nlen);
    build(&dist, lengths + nlen, ndist);
    codes(s, &lit, &dist);
}

static uint32_t adler32(const uint8_t *p, size_t n)
{
    uint32_t a = 1, b = 0;
    while (n--) {
        a = (a + *p++) % 65521;
        b = (b + a) % 65521;
    }
    return b << 16 | a;
}

static uint8_t *inflate_zlib(const uint8_t *in, size_t n, size_t *out_len)
{
    if (n < 6 || (in[0] & 15) != 8 || ((in[0] << 8) | in[1]) % 31 || (in[1] & 32))
        die("the pixel data is not a zlib stream");
    Inflate s = {.in = in, .in_len = n, .in_pos = 2};
    int last;
    do {
        last = bits(&s, 1);
        switch (bits(&s, 2)) {
        case 0: stored_block(&s); break;
        case 1: fixed_block(&s); break;
        case 2: dynamic_block(&s); break;
        default: die("bad block type");
        }
    } while (!last);
    if (s.in_len - s.in_pos < 4)
        die("compressed data ends early");
    const uint8_t *p = s.in + s.in_pos;
    if (((uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]) !=
        adler32(s.out, s.out_len))
        die("checksum of the pixel data is wrong");
    *out_len = s.out_len;
    return s.out;
}

/* ---- PNG ---- */

typedef struct {
    int w, h;
    uint8_t *rgba;
} Picture;

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint8_t *read_file(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        die("cannot open");
    uint8_t *data = NULL;
    size_t len = 0, cap = 0, got;
    do {
        if (len == cap) {
            cap = cap ? cap * 2 : 65536;
            data = xrealloc(data, cap);
        }
        got = fread(data + len, 1, cap - len, f);
        len += got;
    } while (got);
    fclose(f);
    *n = len;
    return data;
}

static Picture read_png(const char *path)
{
    cur_path = path;
    size_t n;
    uint8_t *data = read_file(path, &n);
    if (n < 8 || memcmp(data, "\x89PNG\r\n\x1a\n", 8))
        die("not a PNG file");
    uint8_t *idat = NULL;
    size_t idat_len = 0;
    uint32_t w = 0, h = 0;
    int have_head = 0, depth = 0, color = 0, interlace = 0;
    for (size_t p = 8; n - p >= 12;) {
        uint32_t len = be32(data + p);
        const uint8_t *kind = data + p + 4, *body = data + p + 8;
        if (len > n - p - 12)
            die("a chunk runs past the end of the file");
        if (!memcmp(kind, "IHDR", 4) && len >= 13) {
            w = be32(body);
            h = be32(body + 4);
            depth = body[8];
            color = body[9];
            interlace = body[12];
            have_head = 1;
        } else if (!memcmp(kind, "IDAT", 4)) {
            idat = xrealloc(idat, idat_len + len);
            memcpy(idat + idat_len, body, len);
            idat_len += len;
        } else if (!memcmp(kind, "IEND", 4)) {
            break;
        }
        p += 12 + (size_t)len;
    }
    if (!have_head || !w || !h || w > 4096 || h > 4096)
        die("no usable IHDR");
    if (depth != 8 || color != 6 || interlace)
        die("needs 8-bit RGBA without interlacing (tools/logo.py writes that)");
    size_t raw_len;
    uint8_t *raw = inflate_zlib(idat, idat_len, &raw_len);
    size_t stride = 4 * (size_t)w;
    if (raw_len < (stride + 1) * h)
        die("too little pixel data");
    uint8_t *out = xrealloc(NULL, stride * h);
    for (uint32_t y = 0; y < h; y++) {
        const uint8_t *src = raw + y * (stride + 1);
        uint8_t *line = out + y * stride;
        const uint8_t *prev = y ? line - stride : NULL;
        for (size_t i = 0; i < stride; i++) {
            int a = i >= 4 ? line[i - 4] : 0;
            int b = prev ? prev[i] : 0;
            int c = prev && i >= 4 ? prev[i - 4] : 0;
            int pred;
            switch (src[0]) {
            case 0: pred = 0; break;
            case 1: pred = a; break;
            case 2: pred = b; break;
            case 3: pred = (a + b) / 2; break;
            case 4: {
                int pa = abs(b - c), pb = abs(a - c), pc = abs(a + b - 2 * c);
                pred = pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
                break;
            }
            default: die("unknown filter type"); return (Picture){0};
            }
            line[i] = (uint8_t)(src[1 + i] + pred);
        }
    }
    free(raw);
    free(idat);
    free(data);
    return (Picture){(int)w, (int)h, out};
}

int main(int argc, char **argv)
{
    int n = argc - 1;
    Picture *pics = xrealloc(NULL, (size_t)n * sizeof *pics);
    /* largest first; insertion keeps the given order among equal widths */
    for (int i = 0; i < n; i++) {
        Picture pic = read_png(argv[i + 1]);
        int j = i;
        for (; j > 0 && pics[j - 1].w < pic.w; j--)
            pics[j] = pics[j - 1];
        pics[j] = pic;
    }
    printf("/* Made by tools/pngtoc.c from assets/icon-*.png at build time. */\n");
    printf("#include \"icon.h\"\n\n");
    for (int i = 0; i < n; i++) {
        const Picture *p = &pics[i];
        size_t size = (size_t)p->w * (size_t)p->h * 4;
        printf("static const unsigned char icon_%dx%d[] = {\n", p->w, p->h);
        for (size_t k = 0; k < size; k += 24) {
            fputs("    ", stdout);
            for (size_t m = k; m < k + 24 && m < size; m++)
                printf(m == k ? "%d" : ",%d", p->rgba[m]);
            fputs(",\n", stdout);
        }
        printf("};\n\n");
    }
    printf("const IconImage icon_images[] = {\n");
    for (int i = 0; i < n; i++)
        printf("    {%d, %d, icon_%dx%d},\n", pics[i].w, pics[i].h, pics[i].w, pics[i].h);
    printf("};\n");
    printf("const int icon_count = %d;\n", n);
    return ferror(stdout) ? 1 : 0;
}
