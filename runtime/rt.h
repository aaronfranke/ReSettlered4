/* Declarations shared by the runtime's files. */
#ifndef S4R_RT_H
#define S4R_RT_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "cpu.h"
#include "module.h"

#ifdef __MINGW32__
#define RT_PRINTF(a, b) __attribute__((format(gnu_printf, a, b)))
#else
#define RT_PRINTF(a, b) __attribute__((format(printf, a, b)))
#endif

/* ---- guest memory map ---- */
#define STACK_TOP 0x00200000u           /* main thread, grows down */
#define STACK_SIZE 0x00100000u
#define TEB_ADDR 0x7ffde000u
#define PEB_ADDR 0x7ffdf000u
#define REGION_LO 0x40000000u           /* VirtualAlloc and the heaps */
#define REGION_HI 0x78000000u
#define NATIVE_LO 0xfff00000u           /* magic addresses of native functions */
#define NATIVE_SLOT 4u
#define NATIVE_MAX ((0u - NATIVE_LO) / NATIVE_SLOT)
#define RT_RETURN 0xffeffff0u           /* return address of calls the runtime makes */
#define NATIVE_HMODULE 0x7f000000u      /* pseudo handles of native DLLs, 64 KiB apart */

/* Where the game believes it is installed: paths below it map to the game
 * folder (read-only) and the user folder. */
#define GUEST_ROOT "C:\\Settlers4"

/* ---- main.c ---- */
typedef struct {
    const char *game_dir;
    const char *user_dir;
    bool headless;
    int verbose;
} Options;
extern Options opt;
_Noreturn void fatal(const char *fmt, ...) RT_PRINTF(1, 2);
void rt_log(const char *fmt, ...) RT_PRINTF(1, 2);
#define LOGV(...) do { if (opt.verbose) rt_log(__VA_ARGS__); } while (0)
/* The guest call stack (shadow stack) for error messages. */
void print_backtrace(void);

/* ---- mem.c ---- */
void mem_init(void);
void mem_commit(uint32_t base, uint32_t size);
/* VirtualAlloc-style regions at 64 KiB granularity; 0 when full */
uint32_t region_alloc(uint32_t want_base, uint32_t size);
bool region_free(uint32_t base);
/* the heaps HeapCreate hands out; 0 is the process heap */
uint32_t heap_create(void);
uint32_t heap_alloc(uint32_t heap, uint32_t size, bool zero);
bool heap_free(uint32_t heap, uint32_t p);
uint32_t heap_realloc(uint32_t heap, uint32_t p, uint32_t size, bool zero);
uint32_t heap_size(uint32_t heap, uint32_t p);
/* HEAP_REALLOC_IN_PLACE_ONLY: false when the block cannot grow */
bool heap_resize(uint32_t p, uint32_t size);
uint32_t process_heap(void);
/* runtime allocations in guest memory that live as long as the process */
uint32_t guest_alloc(uint32_t size);
uint32_t guest_strdup(const char *s);
/* guest string helpers (bounded by the 4 GiB space) */
const char *gstr(uint32_t p);
void gstrcpy(uint32_t dst, const char *src);

/* ---- loader.c ---- */
typedef struct {
    const ModuleInfo *info;
    void *pe;                   /* PEFile *, opaque here */
    uint8_t *raw;
    size_t raw_size;
} LoadedModule;
extern LoadedModule loaded[];
extern size_t nloaded;
void load_modules(void);
/* HMODULE of a module by file name (case-insensitive, with or without
 * ".dll"), or 0 */
uint32_t module_by_name(const char *name);
const char *module_name_at(uint32_t addr);
/* an export of a translated module, or 0 */
uint32_t module_export(uint32_t hmodule, const char *name, uint16_t ordinal);
/* what GetProcAddress needs for any DLL: translated export, native
 * function, or a stub that stops with the name when called */
uint32_t resolve_import(const char *dll, const char *name, uint16_t ordinal);
void run_dll_mains(void);
_Noreturn void run_entry(void);

/* ---- vfs.c: guest paths to host paths ---- */
const char *vfs_cwd(void);
/* the host file for a guest path: user folder first, then game folder */
bool vfs_lookup(const char *guest, char *host, size_t n);
/* where a guest path is written: always the user folder; false without one
 * or outside the game's root */
bool vfs_write_path(const char *guest, char *host, size_t n);
uint32_t vfs_attributes(const char *guest);
bool vfs_chdir(const char *guest);
/* names in the directory of a wildcard pattern, user and game folder
 * merged; the directory part of the pattern goes to guest_dir */
size_t vfs_find(const char *guest_pattern, char ***names, char *guest_dir, size_t dirn);
/* before writing: copy a game file into the user folder; host is the copy */
bool vfs_copy_up(const char *guest, char *host, size_t n);
bool vfs_mkdir(const char *guest);
bool vfs_delete(const char *guest);

/* ---- dispatch.c ---- */
GuestFn find_function(uint32_t addr);
/* call guest code at target with the arguments already pushed; returns
 * when it returns */
void guest_call(uint32_t target);

/* ---- win32/native.c ---- */
typedef void (*NativeFn)(void);
typedef struct {
    const char *dll, *name;
    NativeFn fn;
} NativeExport;
/* the magic address for dll!name: always succeeds; calling an address
 * whose function is not implemented stops with its name */
uint32_t native_address(const char *dll, const char *name, uint16_t ordinal);
void native_call(uint32_t addr);
bool is_native(uint32_t addr);
const char *native_name(uint32_t addr);

/* Arguments of a stdcall or cdecl native function: ARG(0) is the first. */
#define ARG(n) RD(ESP + 4 + 4 * (n))
/* return from a stdcall function with nargs dword arguments */
#define RET_STD(nargs, val) do { EAX = (uint32_t)(val); cpu.last_ret = RD(ESP); ESP += 4 + 4 * (nargs); } while (0)
#define RET_CDECL(val) do { EAX = (uint32_t)(val); cpu.last_ret = RD(ESP); ESP += 4; } while (0)

/* ---- win32/: the native DLLs ---- */
extern const NativeExport winmm_exports[];
extern const NativeExport version_exports[];

/* ---- win32/kernel32.c ---- */
extern const NativeExport kernel32_exports[];
void kernel32_init(void);
uint32_t win_last_error(void);
void win_set_last_error(uint32_t e);
/* TEB of the running guest thread */
uint32_t current_teb(void);

#endif
