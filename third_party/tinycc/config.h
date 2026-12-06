/* ReSettlered: libtcc for the system it runs on, compiling into memory
 * only (runtime/module_tcc.c). Replaces the file TinyCC's configure
 * writes. Sources: TinyCC mob 79ba990875c3 (2026-11-27), trimmed to the
 * x86-64 and ARM64 targets; include/ holds TinyCC's own headers, lib/ its
 * helper functions, chkstk.S from its win32/lib for Windows. */
#define TCC_VERSION "0.9.28rc"

#if defined(__aarch64__)
#define TCC_TARGET_ARM64 1
#elif defined(__x86_64__)
#define TCC_TARGET_X86_64 1
#else
#error "libtcc is set up here for x86-64 and ARM64 only"
#endif

#if defined(__APPLE__)
#define TCC_TARGET_MACHO 1
#elif defined(_WIN32)
#define TCC_TARGET_PE 1
#endif

/* no backtraces, bounds checking or locking: one compile on one thread */
#define CONFIG_TCC_BACKTRACE 0
#define CONFIG_TCC_BCHECK 0
#define CONFIG_TCC_SEMLOCK 0
#define CONFIG_TCC_PREDEFS 1

/* the runtime passes every include path; nothing comes from the system */
#define CONFIG_TCCDIR "."
#define CONFIG_TCC_SYSINCLUDEPATHS ""
#define CONFIG_TCC_LIBPATHS ""
#define CONFIG_TCC_CRTPREFIX ""
