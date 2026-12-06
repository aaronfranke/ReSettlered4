/* Interface for patches and mods: C files linked into the game that
 * replace or wrap recompiled game functions (patches/s4/, as in
 * ReSettlered II).
 *
 * A game function is named after its address, f_<8 hex digits>, and keeps
 * the game's conventions: stdcall and cdecl take their arguments on the
 * stack, thiscall passes `this` in ECX, results come back in EAX.
 * Registers and guest memory are accessed with the macros from cpu.h. */
#ifndef S4R_MOD_H
#define S4R_MOD_H

#include "cpu.h"
#include "rt.h"

typedef struct Mod {
    const char *name;
    void (*init)(void);         /* modules loaded, before their DllMains; may be NULL */
    struct Mod *next;
} Mod;

void mod_register(Mod *m);
void mod_note_replace(uint32_t addr, GuestFn fn, const char *file, int line);

/* Once per file: MOD("name", init function or NULL); */
#define MOD(name_, init_) \
    static Mod mod_self_ = {name_, init_, 0}; \
    __attribute__((constructor)) static void mod_self_register_(void) { mod_register(&mod_self_); }

/* Replace the game function at an address, 8 hex digits without 0x, or a
 * macro from patches/s4/<version>/addr.h that stands for them (each macro
 * hands its argument on, so the name is replaced before pasting). The
 * replacement ends with MOD_ORIGINAL or MOD_RETURN. */
#define MOD_REPLACE(addr) MOD_REPLACE_(addr)
#define MOD_REPLACE_(addr) \
    void f_##addr(void); \
    void f_##addr##_orig(void); \
    __attribute__((constructor)) static void mod_note_##addr(void) \
    { mod_note_replace(0x##addr##u, f_##addr, __FILE__, __LINE__); } \
    void f_##addr(void)

/* Run code before the game's instruction at an address (8 hex digits)
 * that a config lists under "hooks", with the registers as they are
 * there. The hook returns 0 for the game to go on with that instruction,
 * or one of the targets the config lists for it to continue there; any
 * other address stops. Several patches may hook one place: the first that
 * returns a target wins. */
typedef uint32_t (*HookFn)(void);
void mod_note_hook(uint32_t addr, HookFn fn, const char *file, int line);
#define MOD_HOOK(addr) MOD_HOOK_(addr)
#define MOD_HOOK_(addr) \
    static uint32_t mod_hook_##addr(void); \
    __attribute__((constructor)) static void mod_note_hook_##addr(void) \
    { mod_note_hook(0x##addr##u, mod_hook_##addr, __FILE__, __LINE__); } \
    static uint32_t mod_hook_##addr(void)

/* Run the original with the current registers and stack; code after it
 * still runs, and the game's caller sees the original's return. */
#define MOD_ORIGINAL(addr) MOD_ORIGINAL_(addr)
#define MOD_ORIGINAL_(addr) f_##addr##_orig()

/* Return to the caller without the original, removing n bytes of stack
 * arguments (stdcall; 0 for cdecl and functions without arguments). */
#define MOD_RETURN(n, value) do { EAX = (uint32_t)(value); RET(n); } while (0)

/* Runtime preferences (settings.c): key=value lines in settings.ini in the
 * user folder, overridden by --set key=value */
int settings_get(const char *key, int fallback);

#endif
