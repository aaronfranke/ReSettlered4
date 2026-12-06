/* ReSettlered IV: options, logging, and the start of the game. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "rt.h"

Options opt = {.game_dir = "."};
static FILE *log_file;

static void log_line(FILE *f, const char *tag, const char *msg)
{
    fprintf(f, "[%s] %s\n", tag, msg);
    fflush(f);
}

void rt_log(const char *fmt, ...)
{
    char msg[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    log_line(stderr, "s4r", msg);
    if (log_file)
        log_line(log_file, "s4r", msg);
}

void fatal(const char *fmt, ...)
{
    char msg[4096];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    log_line(stderr, "fatal", msg);
    if (log_file)
        log_line(log_file, "fatal", msg);
    video_save_screenshot();
    fprintf(stderr, "registers: eax=%08x ebx=%08x ecx=%08x edx=%08x esi=%08x edi=%08x ebp=%08x esp=%08x\n", EAX,
            EBX, ECX, EDX, ESI, EDI, EBP, ESP);
    print_backtrace();
    exit(2);
}

static void fault_report(uint64_t a, int sig)
{
    if (a >= MEMBASE && a < MEMBASE + 0x100000000ULL)
        fatal("guest memory fault (signal %d) at guest address 0x%08llx", sig, (unsigned long long)(a - MEMBASE));
    fatal("host fault (signal %d) at 0x%llx", sig, (unsigned long long)a);
}

static void usage(void)
{
    fprintf(stderr,
            "usage: resettlered4 [options]\n"
            "  -g DIR          the game's install folder, holding Exe/ and Gfx/ (default: .)\n"
            "  --user-dir DIR  folder for saved games and settings (default: the system's\n"
            "                  per-user data folder, none when headless)\n"
            "  --headless      no window, and sound plays to nowhere\n"
            "  --log FILE      also write the log to FILE\n"
            "  --screenshot F  write the last frame to F (BMP) at exit and on a stop\n"
            "  --exit-after MS leave after MS milliseconds (for tests)\n"
            "  --click MS:X,Y  left click at X,Y after MS milliseconds (for tests, repeatable)\n"
            "  --drag MS:X,Y:DX,DY  hold the right button at X,Y and move by DX,DY every 16 ms\n"
            "                  for a second (for tests, repeatable)\n"
            "  --type MS:TEXT type TEXT after MS milliseconds, '|' is Enter (for tests, repeatable)\n"
            "  --wav FILE      also write the sound to FILE (WAV, for tests)\n"
            "  --display N     open the window on display N (1 is the first SDL lists)\n"
            "  --set KEY=N    a runtime setting or patch switch, over settings.ini (repeatable)\n"
            "  -v              log every native call\n");
    exit(1);
}

int main(int argc, char **argv)
{
    const char *log_path = NULL;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-g") && i + 1 < argc)
            opt.game_dir = argv[++i];
        else if (!strcmp(a, "--user-dir") && i + 1 < argc)
            opt.user_dir = argv[++i];
        else if (!strcmp(a, "--headless"))
            opt.headless = true;
        else if (!strcmp(a, "--screenshot") && i + 1 < argc)
            opt.screenshot = argv[++i];
        else if (!strcmp(a, "--exit-after") && i + 1 < argc)
            opt.exit_after_ms = (unsigned)strtoul(argv[++i], NULL, 10);
        else if (!strcmp(a, "--click") && i + 1 < argc) {
            unsigned ms;
            int x, y;
            if (sscanf(argv[++i], "%u:%d,%d", &ms, &x, &y) != 3)
                usage();
            video_add_click(ms, x, y);
        } else if (!strcmp(a, "--drag") && i + 1 < argc) {
            unsigned ms;
            int x, y, dx, dy;
            if (sscanf(argv[++i], "%u:%d,%d:%d,%d", &ms, &x, &y, &dx, &dy) != 5)
                usage();
            video_add_drag(ms, x, y, dx, dy);
        } else if (!strcmp(a, "--type") && i + 1 < argc) {
            char *colon = strchr(argv[++i], ':');
            if (!colon)
                usage();
            video_add_typing((unsigned)strtoul(argv[i], NULL, 10), colon + 1);
        } else if (!strcmp(a, "--gen") && i + 1 < argc) {
            opt.gen_dir = argv[++i];
        } else if (!strcmp(a, "--profile") && i + 1 < argc) {
            char *colon = strchr(argv[++i], ':');
            if (!colon)
                usage();
            profile_start((unsigned)strtoul(argv[i], NULL, 10), colon + 1);
        } else if (!strcmp(a, "--wav") && i + 1 < argc) {
            opt.wav = argv[++i];
        } else if (!strcmp(a, "--fps")) {
            opt.fps = true;
        } else if (!strcmp(a, "--display") && i + 1 < argc) {
            opt.display = atoi(argv[++i]);
        } else if (!strcmp(a, "--set") && i + 1 < argc)
            settings_override(argv[++i]);
        else if (!strcmp(a, "--log") && i + 1 < argc)
            log_path = argv[++i];
        else if (!strcmp(a, "-v"))
            opt.verbose++;
        else
            usage();
    }
    if (log_path && !(log_file = fopen(log_path, "w")))
        fatal("cannot write the log %s", log_path);
    /* Everything the game writes goes to the user folder: settings, saves,
     * and the graphics set a campaign copies into place. Without
     * --user-dir a player's run uses the system's folder for per-user
     * data; a headless run keeps none, so tests never touch real data. */
    if (!opt.user_dir && !opt.headless)
        opt.user_dir = video_pref_path();
    if (opt.user_dir)
        rt_log("user folder %s", opt.user_dir);

    /* ExitProcess ends in exit() */
    atexit(video_save_screenshot);
    module_load();
    mem_init();
    host_fault_handler(fault_report);
    load_modules();
    settings_load();
    mods_init();
    run_dll_mains();
    run_entry();
}
