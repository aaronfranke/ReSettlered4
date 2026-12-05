/* PE parsing and mapping (pe.h). Every read is bounds-checked: the input is
 * a file the player supplies. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe.h"

static void seterr(char *err, size_t errsz, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, errsz, fmt, ap);
    va_end(ap);
}

static uint16_t u16at(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t u32at(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

const PESection *pe_section_at(const PEFile *pe, uint32_t rva)
{
    for (int i = 0; i < pe->nsec; i++) {
        const PESection *s = &pe->sec[i];
        uint32_t len = s->vsize ? s->vsize : s->raw_size;
        if (rva >= s->rva && rva - s->rva < len)
            return s;
    }
    return NULL;
}

/* File offset of n bytes at rva, or -1 when they are not all in the file
 * (zero-filled tails of sections included). */
static long rva_off(const PEFile *pe, uint32_t rva, uint32_t n)
{
    if (rva < pe->size_of_headers && rva + n <= pe->size_of_headers && rva + n <= pe->raw_size)
        return (long)rva;
    const PESection *s = pe_section_at(pe, rva);
    if (!s)
        return -1;
    uint32_t off = rva - s->rva;
    if (off + n > s->raw_size || (uint64_t)s->raw_off + off + n > pe->raw_size)
        return -1;
    return (long)(s->raw_off + off);
}

static const uint8_t *at(const PEFile *pe, uint32_t rva, uint32_t n)
{
    long o = rva_off(pe, rva, n);
    return o < 0 ? NULL : pe->raw + o;
}

/* NUL-terminated string at rva, copied; NULL when it runs off the file */
static char *str_at(const PEFile *pe, uint32_t rva)
{
    for (uint32_t n = 1; n < 4096; n++) {
        const uint8_t *p = at(pe, rva, n);
        if (!p)
            return NULL;
        if (p[n - 1] == 0) {
            char *s = malloc(n);
            if (s)
                memcpy(s, p, n);
            return s;
        }
    }
    return NULL;
}

static bool parse_relocs(PEFile *pe, uint32_t rva, uint32_t size, char *err, size_t errsz)
{
    size_t cap = 0;
    uint32_t pos = 0;
    while (pos + 8 <= size) {
        const uint8_t *h = at(pe, rva + pos, 8);
        if (!h)
            break;
        uint32_t page = u32at(h), block = u32at(h + 4);
        if (block < 8 || pos + block > size)
            break;
        const uint8_t *e = at(pe, rva + pos + 8, block - 8);
        if (!e) {
            seterr(err, errsz, "relocation block at RVA 0x%x runs off the file", rva + pos);
            return false;
        }
        for (uint32_t i = 0; i + 2 <= block - 8; i += 2) {
            uint16_t v = u16at(e + i);
            int type = v >> 12;
            if (type == 0)
                continue;       /* padding */
            if (type != 3) {
                seterr(err, errsz, "relocation type %d at RVA 0x%x is not supported", type, page + (v & 0xfff));
                return false;
            }
            if (pe->nrelocs == cap) {
                cap = cap ? cap * 2 : 1024;
                pe->relocs = realloc(pe->relocs, cap * sizeof *pe->relocs);
            }
            pe->relocs[pe->nrelocs++] = page + (v & 0xfff);
        }
        pos += block;
    }
    return true;
}

static bool parse_imports(PEFile *pe, uint32_t rva, char *err, size_t errsz)
{
    size_t cap = 0;
    for (uint32_t d = rva;; d += 20) {
        const uint8_t *desc = at(pe, d, 20);
        if (!desc) {
            seterr(err, errsz, "import directory at RVA 0x%x runs off the file", d);
            return false;
        }
        uint32_t ilt = u32at(desc), name_rva = u32at(desc + 12), iat = u32at(desc + 16);
        if (!name_rva && !iat)
            break;
        char *dll = str_at(pe, name_rva);
        if (!dll) {
            seterr(err, errsz, "bad import DLL name at RVA 0x%x", name_rva);
            return false;
        }
        /* bound imports leave addresses in the IAT, so names come from the
         * lookup table when there is one */
        uint32_t list = ilt ? ilt : iat;
        for (uint32_t k = 0;; k++) {
            const uint8_t *th = at(pe, list + 4 * k, 4);
            if (!th) {
                seterr(err, errsz, "import thunk of %s runs off the file", dll);
                return false;
            }
            uint32_t v = u32at(th);
            if (!v)
                break;
            if (pe->nimp == cap) {
                cap = cap ? cap * 2 : 256;
                pe->imp = realloc(pe->imp, cap * sizeof *pe->imp);
            }
            PEImport *im = &pe->imp[pe->nimp++];
            memset(im, 0, sizeof *im);
            im->dll = dll;
            im->iat_rva = iat + 4 * k;
            if (v & 0x80000000u) {
                im->ordinal = (uint16_t)v;
            } else {
                const uint8_t *hn = at(pe, v, 2);
                im->name = str_at(pe, v + 2);
                if (!hn || !im->name) {
                    seterr(err, errsz, "bad import name of %s at RVA 0x%x", dll, v);
                    return false;
                }
                im->hint = u16at(hn);
            }
        }
    }
    return true;
}

static bool parse_exports(PEFile *pe, uint32_t rva, uint32_t size, char *err, size_t errsz)
{
    const uint8_t *d = at(pe, rva, 40);
    if (!d) {
        seterr(err, errsz, "export directory runs off the file");
        return false;
    }
    uint32_t base = u32at(d + 16), nfun = u32at(d + 20), nnames = u32at(d + 24);
    uint32_t funcs = u32at(d + 28), names = u32at(d + 32), ords = u32at(d + 36);
    if (nfun > 65536 || nnames > nfun) {
        seterr(err, errsz, "export directory is implausible (%u functions, %u names)", nfun, nnames);
        return false;
    }
    pe->exp = calloc(nfun ? nfun : 1, sizeof *pe->exp);
    for (uint32_t i = 0; i < nfun; i++) {
        const uint8_t *f = at(pe, funcs + 4 * i, 4);
        if (!f) {
            seterr(err, errsz, "export address table runs off the file");
            return false;
        }
        uint32_t frva = u32at(f);
        if (!frva)
            continue;
        PEExport *e = &pe->exp[pe->nexp++];
        e->ordinal = (uint16_t)(base + i);
        e->rva = frva;
        if (frva >= rva && frva < rva + size)
            e->forward = str_at(pe, frva);
        for (uint32_t k = 0; k < nnames; k++) {
            const uint8_t *o = at(pe, ords + 2 * k, 2), *n = at(pe, names + 4 * k, 4);
            if (o && n && u16at(o) == i) {
                e->name = str_at(pe, u32at(n));
                break;
            }
        }
    }
    return true;
}

bool pe_parse(PEFile *pe, const uint8_t *raw, size_t size, char *err, size_t errsz)
{
    memset(pe, 0, sizeof *pe);
    pe->raw = raw;
    pe->raw_size = size;
    if (size < 0x40 || raw[0] != 'M' || raw[1] != 'Z') {
        seterr(err, errsz, "not an MZ executable");
        return false;
    }
    uint32_t pe_off = u32at(raw + 0x3c);
    if ((uint64_t)pe_off + 24 + 96 > size || memcmp(raw + pe_off, "PE\0\0", 4)) {
        seterr(err, errsz, "no PE header");
        return false;
    }
    const uint8_t *fh = raw + pe_off + 4;
    if (u16at(fh) != 0x14c) {
        seterr(err, errsz, "machine 0x%x is not i386", u16at(fh));
        return false;
    }
    int nsec = u16at(fh + 2);
    uint16_t opt_size = u16at(fh + 16);
    pe->characteristics = u16at(fh + 18);
    pe->is_dll = (pe->characteristics & 0x2000) != 0;
    const uint8_t *oh = fh + 20;
    if (u16at(oh) != 0x10b || opt_size < 96 || (uint64_t)(oh - raw) + opt_size > size) {
        seterr(err, errsz, "optional header is not PE32");
        return false;
    }
    pe->entry_rva = u32at(oh + 16);
    pe->image_base = u32at(oh + 28);
    pe->size_of_image = u32at(oh + 56);
    pe->size_of_headers = u32at(oh + 60);
    pe->subsystem = u16at(oh + 68);
    uint32_t ndirs = u32at(oh + 92);
    uint32_t dir_rva[16] = {0}, dir_size[16] = {0};
    for (uint32_t i = 0; i < ndirs && i < 16 && 96 + 8 * i + 8 <= opt_size; i++) {
        dir_rva[i] = u32at(oh + 96 + 8 * i);
        dir_size[i] = u32at(oh + 100 + 8 * i);
    }
    const uint8_t *sh = oh + opt_size;
    if ((uint64_t)(sh - raw) + 40u * (uint64_t)nsec > size) {
        seterr(err, errsz, "section table runs off the file");
        return false;
    }
    pe->sec = calloc(nsec ? (size_t)nsec : 1, sizeof *pe->sec);
    pe->nsec = nsec;
    for (int i = 0; i < nsec; i++) {
        const uint8_t *s = sh + 40 * i;
        PESection *d = &pe->sec[i];
        memcpy(d->name, s, 8);
        d->vsize = u32at(s + 8);
        d->rva = u32at(s + 12);
        d->raw_size = u32at(s + 16);
        d->raw_off = u32at(s + 20);
        d->flags = u32at(s + 36);
        if ((uint64_t)d->rva + (d->vsize > d->raw_size ? d->vsize : d->raw_size) > pe->size_of_image + 0xfffull) {
            seterr(err, errsz, "section %s lies outside the image", d->name);
            return false;
        }
    }
    if (dir_rva[5]) {
        pe->has_reloc_dir = true;
        if (!parse_relocs(pe, dir_rva[5], dir_size[5], err, errsz))
            return false;
    }
    if (dir_rva[1] && !parse_imports(pe, dir_rva[1], err, errsz))
        return false;
    if (dir_rva[0] && !parse_exports(pe, dir_rva[0], dir_size[0], err, errsz))
        return false;
    pe->tls_rva = dir_rva[9];
    return true;
}

void pe_free(PEFile *pe)
{
    for (size_t i = 0; i < pe->nimp; i++) {
        free(pe->imp[i].name);
        /* one dll string per descriptor, shared by its imports */
        if (i + 1 == pe->nimp || pe->imp[i + 1].dll != pe->imp[i].dll)
            free(pe->imp[i].dll);
    }
    for (size_t i = 0; i < pe->nexp; i++) {
        free(pe->exp[i].name);
        free(pe->exp[i].forward);
    }
    free(pe->imp);
    free(pe->exp);
    free(pe->sec);
    free(pe->relocs);
    memset(pe, 0, sizeof *pe);
}

bool pe_map(const PEFile *pe, uint8_t *image, uint32_t base, char *err, size_t errsz)
{
    memset(image, 0, pe->size_of_image);
    uint32_t hdr = pe->size_of_headers < pe->raw_size ? pe->size_of_headers : (uint32_t)pe->raw_size;
    if (hdr > pe->size_of_image)
        hdr = pe->size_of_image;
    memcpy(image, pe->raw, hdr);
    for (int i = 0; i < pe->nsec; i++) {
        const PESection *s = &pe->sec[i];
        uint32_t n = s->raw_size;
        if (s->vsize && n > s->vsize)
            n = s->vsize;
        if ((uint64_t)s->raw_off + n > pe->raw_size)
            n = s->raw_off < pe->raw_size ? (uint32_t)(pe->raw_size - s->raw_off) : 0;
        if ((uint64_t)s->rva + n > pe->size_of_image)
            n = s->rva < pe->size_of_image ? pe->size_of_image - s->rva : 0;
        memcpy(image + s->rva, pe->raw + s->raw_off, n);
    }
    if (base == pe->image_base)
        return true;
    if (!pe->has_reloc_dir) {
        seterr(err, errsz, "the module has no relocations and cannot move from 0x%x to 0x%x", pe->image_base, base);
        return false;
    }
    uint32_t delta = base - pe->image_base;
    for (size_t i = 0; i < pe->nrelocs; i++) {
        uint32_t r = pe->relocs[i];
        if ((uint64_t)r + 4 > pe->size_of_image) {
            seterr(err, errsz, "relocation at RVA 0x%x lies outside the image", r);
            return false;
        }
        uint32_t v = u32at(image + r) + delta;
        image[r] = (uint8_t)v;
        image[r + 1] = (uint8_t)(v >> 8);
        image[r + 2] = (uint8_t)(v >> 16);
        image[r + 3] = (uint8_t)(v >> 24);
    }
    return true;
}

const PEExport *pe_export_by_name(const PEFile *pe, const char *name)
{
    for (size_t i = 0; i < pe->nexp; i++)
        if (pe->exp[i].name && !strcmp(pe->exp[i].name, name))
            return &pe->exp[i];
    return NULL;
}

const PEExport *pe_export_by_ordinal(const PEFile *pe, uint16_t ordinal)
{
    for (size_t i = 0; i < pe->nexp; i++)
        if (pe->exp[i].ordinal == ordinal)
            return &pe->exp[i];
    return NULL;
}
