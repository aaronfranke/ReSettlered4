/* Portable Executable reader, shared by the recompiler and the runtime so
 * that both lay out and relocate a module the same way. No Windows headers:
 * the runtime builds on Linux and macOS too. */
#ifndef S4R_PE_H
#define S4R_PE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PE_SCN_CODE 0x00000020u
#define PE_SCN_EXEC 0x20000000u
#define PE_SCN_WRITE 0x80000000u

typedef struct {
    char name[9];
    uint32_t rva, vsize, raw_off, raw_size, flags;
} PESection;

typedef struct {
    char *dll;                  /* as written in the import directory */
    char *name;                 /* NULL when imported by ordinal */
    uint16_t ordinal, hint;
    uint32_t iat_rva;           /* the slot the loader fills */
} PEImport;

typedef struct {
    char *name;                 /* NULL for ordinal-only exports */
    uint16_t ordinal;
    uint32_t rva;
    char *forward;              /* "DLL.Name" for forwarders, else NULL */
} PEExport;

typedef struct {
    const uint8_t *raw;
    size_t raw_size;
    uint32_t image_base, size_of_image, size_of_headers, entry_rva;
    uint16_t characteristics, subsystem;
    bool is_dll;
    PESection *sec;
    int nsec;
    uint32_t *relocs;           /* RVAs of IMAGE_REL_BASED_HIGHLOW entries */
    size_t nrelocs;
    bool has_reloc_dir;         /* false: the module cannot move */
    PEImport *imp;
    size_t nimp;
    PEExport *exp;
    size_t nexp;
    uint32_t tls_rva;           /* 0 without a TLS directory */
} PEFile;

/* Parses headers, sections, relocations, imports and exports. Returns false
 * with a message in err; raw must outlive the PEFile. */
bool pe_parse(PEFile *pe, const uint8_t *raw, size_t size, char *err, size_t errsz);
void pe_free(PEFile *pe);

/* The mapped image (size_of_image bytes: headers and sections at their RVAs,
 * the rest zero), relocated from image_base to base. */
bool pe_map(const PEFile *pe, uint8_t *image, uint32_t base, char *err, size_t errsz);

const PESection *pe_section_at(const PEFile *pe, uint32_t rva);
const PEExport *pe_export_by_name(const PEFile *pe, const char *name);
const PEExport *pe_export_by_ordinal(const PEFile *pe, uint16_t ordinal);

#endif
