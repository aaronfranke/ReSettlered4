/* Updates of the launcher program from GitHub, as in ReSettlered II.
 *
 * Two channels: stable reads the latest release, nightly the pre-release tagged
 * "nightly" that the CI makes anew for every push to main (.github/workflows/build.yml).
 * Each release's notes end with a line the CI writes,
 *   <!-- resettlered-build sha=abc1234 time=1733420000 version=v0.2.0 -->
 * so a build knows whether a release is newer than itself: a commit other than its
 * own, made later than its own. A package carries its version in version.txt
 * (tools/package.sh); which channel it follows by default comes from there.
 *
 * The system's curl talks to GitHub (Windows 10 and 11 ship it, Linux systems nearly
 * always have it), so the program needs no TLS code. It runs as a background process,
 * which opens no console window on Windows and gives no exit code, so curl writes what
 * it fetched and its error message into files.
 *
 * Installing: on Windows the installer runs silently over the installed program and
 * starts it again; the launcher quits at once so the installer can replace its files.
 * On Linux the new tar.gz is unpacked next to the program's folder, the folders are
 * swapped and the new program is started; the next start removes the old folder. A
 * zip on Windows, or a folder this user cannot write, is not replaced: the launcher
 * offers the release's page instead. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "../recomp/recomp.h"
#include "rt.h"
#include "update.h"

#define API "https://api.github.com/repos/fthomys/ReSettlered4"

#if defined(_WIN32)
#define ASSET_SUFFIX "-windows-x86_64-setup.exe"
#else
#define ASSET_SUFFIX "-linux-x86_64.tar.gz"
#define PROGRAM "resettlered4"
#define PACKAGE_FOLDER "ReSettlered4" /* the tar.gz's top folder */
#endif

static SDL_AtomicInt state;
static SDL_Thread *thread;
static int channel;
static char dir[1100];              /* <data folder>/update/ */
static char version[96], page[400], err[600];
static char url[1200], file[1400];
static long long size;

static void fail(const char *fmt, const char *arg)
{
    snprintf(err, sizeof err, fmt, arg ? arg : "");
    rt_log("update: %s", err);
    SDL_SetAtomicInt(&state, UPD_FAILED);
}

#ifndef _WIN32
/* the program's folder without its last separator */
static void program_folder(char *out, size_t n)
{
    snprintf(out, n, "%s", SDL_GetBasePath());
    size_t len = strlen(out);
    while (len > 1 && out[len - 1] == '/')
        out[--len] = 0;
}
#endif

/* version.txt beside the program, "" without one */
static const char *package_version(void)
{
    static char v[96];
    static bool read;
    if (!read) {
        read = true;
        char path[1200];
        snprintf(path, sizeof path, "%sversion.txt", SDL_GetBasePath());
        char *text = SDL_LoadFile(path, NULL);
        if (text) {
            snprintf(v, sizeof v, "%s", text);
            v[strcspn(v, "\r\n")] = 0;
            SDL_free(text);
        }
    }
    return v;
}

bool update_packaged(void)
{
    return SDL_getenv("S4R_UPDATE_URL") || package_version()[0];
}

int update_default_channel(void)
{
    /* v0.1.0 is a release; nightly-..., and a tag with a hyphen, are pre-releases */
    const char *v = package_version();
    return v[0] == 'v' && !strchr(v, '-') ? UPDATE_STABLE : UPDATE_NIGHTLY;
}

bool update_possible(void)
{
    if (SDL_getenv("S4R_UPDATE_URL"))
        return true;            /* a stand-in for tests */
    if (!package_version()[0])
        return false;
#if defined(_WIN32)
    /* the installer leaves its uninstaller next to the program; a zip has none */
    char path[1200];
    snprintf(path, sizeof path, "%sunins000.exe", SDL_GetBasePath());
    return SDL_GetPathInfo(path, NULL);
#else
    char base[1200], parent[1200];
    program_folder(base, sizeof base);
    snprintf(parent, sizeof parent, "%s", base);
    char *slash = strrchr(parent, '/');
    if (!slash || slash == parent)
        return false;
    *slash = 0;
    return access(base, W_OK) == 0 && access(parent, W_OK) == 0;
#endif
}

/* Runs a program in the background and waits for it; false when it could not start. */
static bool run(const char *const *args)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    SDL_Process *p = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!p)
        return false;
    SDL_WaitProcess(p, true, NULL);
    SDL_DestroyProcess(p);
    return true;
}

/* Fetches from into out with the system's curl, waiting for it; false with the
 * reason in e. accept: the Accept header's value. */
static bool net_fetch(const char *from, const char *out, const char *accept, char *e, size_t esz)
{
    char errfile[1300];
    snprintf(errfile, sizeof errfile, "%s.err", out);
    SDL_RemovePath(out);
    SDL_RemovePath(errfile);
    char header[200];
    snprintf(header, sizeof header, "Accept: %s", accept);
    const char *args[] = {"curl", "-fsSL", "--connect-timeout", "15", "-A", "ReSettlered4",
                          "-H", header, "-o", out, "--stderr", errfile, from, NULL};
    if (!run(args)) {
        snprintf(e, esz, "curl: %s", SDL_GetError());
        return false;
    }
    SDL_PathInfo info;
    bool ok = SDL_GetPathInfo(out, &info) && info.size > 0;
    char *msg = ok ? NULL : SDL_LoadFile(errfile, NULL);
    if (!ok) {
        if (msg)
            msg[strcspn(msg, "\r\n")] = 0;
        snprintf(e, esz, "%s", msg && msg[0] ? msg : "curl gave nothing");
    }
    SDL_free(msg);
    SDL_RemovePath(errfile);
    return ok;
}

/* false with err set when nothing came */
static bool fetch(const char *from, const char *out, bool json)
{
    char e[600];
    if (net_fetch(from, out, json ? "application/vnd.github+json" : "*/*", e, sizeof e))
        return true;
    fail("%s", e);
    return false;
}

static int SDLCALL check_thread(void *data)
{
    (void)data;
    const char *base = SDL_getenv("S4R_UPDATE_URL");
    snprintf(url, sizeof url, "%s/releases/%s", base ? base : API, channel == UPDATE_NIGHTLY ? "tags/nightly" : "latest");
    char out[1200];
    snprintf(out, sizeof out, "%srelease.json", dir);
    if (!fetch(url, out, true))
        return 0;
    char *text = SDL_LoadFile(out, NULL);
    char perr[200];
    snprintf(perr, sizeof perr, "%s", SDL_GetError());
    Json *j = text ? json_parse(text, perr, sizeof perr) : NULL;
    SDL_free(text);
    if (!j) {
        fail("GitHub's answer: %s", perr);
        return 0;
    }
    const Json *body = json_get(j, "body"), *assets = json_get(j, "assets"), *html = json_get(j, "html_url");
    const char *mark = body && body->type == J_STR ? strstr(body->str, "resettlered-build ") : NULL;
    char sha[16] = "";
    long long t = 0;
    version[0] = 0;
    snprintf(page, sizeof page, "%s", html && html->type == J_STR ? html->str : "");
    if (!mark || sscanf(mark, "resettlered-build sha=%15s time=%lld version=%95s", sha, &t, version) != 3) {
        json_free(j);
        fail("%s", "the release does not say which build it is");
        return 0;
    }
    url[0] = 0;
    size = 0;
    for (size_t i = 0; assets && assets->type == J_ARR && i < assets->n; i++) {
        const Json *name = json_get(assets->items[i], "name"), *link = json_get(assets->items[i], "browser_download_url");
        size_t len = name && name->type == J_STR ? strlen(name->str) : 0;
        if (len > strlen(ASSET_SUFFIX) && !strcmp(name->str + len - strlen(ASSET_SUFFIX), ASSET_SUFFIX) && link &&
            link->type == J_STR) {
            snprintf(url, sizeof url, "%s", link->str);
            size = json_int(json_get(assets->items[i], "size"));
            snprintf(file, sizeof file, "%s%s", dir, name->str);
        }
    }
    json_free(j);
    /* the same commit, or one older than this build: nothing to do */
    size_t own = strcspn(rt_revision, "+");
    bool same = own >= 7 && !strncmp(sha, rt_revision, own < strlen(sha) ? own : strlen(sha));
    rt_log("update: %s offers %s (%s), this is %s", channel == UPDATE_NIGHTLY ? "nightly" : "stable", version, sha,
           rt_revision);
    SDL_SetAtomicInt(&state, same || t <= rt_revision_time || !url[0] ? UPD_CURRENT : UPD_AVAILABLE);
    return 0;
}

static bool start_detached(const char *const *args)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    SDL_Process *p = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!p)
        return false;
    SDL_DestroyProcess(p);      /* it runs on after this program quits */
    return true;
}

#ifndef _WIN32
/* where an update unpacks, and the folder it moves the old version to */
static void swap_folders(char *staging, size_t sn, char *old, size_t on)
{
    char base[1200];
    program_folder(base, sizeof base);
    const char *name = strrchr(base, '/');
    snprintf(staging, sn, "%.*s/.%s.update", (int)(name - base), base, name + 1);
    snprintf(old, on, "%s.old", base);
}

static void remove_tree(const char *path)
{
    const char *args[] = {"rm", "-rf", path, NULL};
    if (SDL_GetPathInfo(path, NULL))
        run(args);
}
#endif

void update_tidy(void)
{
#ifndef _WIN32
    if (!package_version()[0])
        return;
    char staging[1300], old[1300];
    swap_folders(staging, sizeof staging, old, sizeof old);
    remove_tree(staging);
    remove_tree(old);
#endif
}

static bool install(void)
{
#if defined(_WIN32)
    /* /RELAUNCH=1 makes packaging/windows/installer.iss start the program after a
     * silent install */
    const char *args[] = {file, "/SILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/SP-", "/CLOSEAPPLICATIONS",
                          "/RELAUNCH=1", NULL};
    if (!start_detached(args)) {
        fail("cannot start the installer: %s", SDL_GetError());
        return false;
    }
    return true;
#else
    char base[1200], staging[1300], old[1300], fresh[1400], program[1300];
    program_folder(base, sizeof base);
    swap_folders(staging, sizeof staging, old, sizeof old);
    remove_tree(staging);
    remove_tree(old);
    SDL_CreateDirectory(staging);
    const char *unpack[] = {"tar", "-xzf", file, "-C", staging, NULL};
    snprintf(fresh, sizeof fresh, "%s/%s", staging, PACKAGE_FOLDER);
    snprintf(program, sizeof program, "%s/%s", fresh, PROGRAM);
    if (!run(unpack) || !SDL_GetPathInfo(program, NULL)) {
        fail("%s", "cannot unpack the download");
        return false;
    }
    /* a running program may lose its folder on Linux: what it has open stays */
    if (rename(base, old) != 0) {
        fail("cannot move %s", base);
        return false;
    }
    if (rename(fresh, base) != 0) {
        rename(old, base);
        fail("cannot put the new version into %s", base);
        return false;
    }
    snprintf(program, sizeof program, "%s/%s", base, PROGRAM);
    const char *args[] = {program, NULL};
    start_detached(args);
    return true;
#endif
}

static int SDLCALL install_thread(void *data)
{
    (void)data;
    if (!fetch(url, file, false))
        return 0;
    SDL_PathInfo info;
    if (size > 0 && (!SDL_GetPathInfo(file, &info) || (long long)info.size != size)) {
        fail("%s", "the download is incomplete");
        return 0;
    }
    SDL_SetAtomicInt(&state, UPD_INSTALLING);
    rt_log("update: installing %s", version);
    if (install())
        SDL_SetAtomicInt(&state, UPD_RESTART);
    return 0;
}

static void start(SDL_ThreadFunction fn, UpdateState s)
{
    if (thread)
        return;
    SDL_SetAtomicInt(&state, s);
    thread = SDL_CreateThread(fn, "update", NULL);
    if (!thread)
        fail("cannot start a thread: %s", SDL_GetError());
}

void update_check(int ch, const char *data_dir)
{
    if (ch == UPDATE_OFF || thread)
        return;
    channel = ch;
    snprintf(dir, sizeof dir, "%s/update/", data_dir);
    SDL_CreateDirectory(dir);
    start(check_thread, UPD_CHECKING);
}

void update_start(void)
{
    if (update_state() == UPD_AVAILABLE && update_possible())
        start(install_thread, UPD_DOWNLOADING);
}

UpdateState update_state(void)
{
    UpdateState s = SDL_GetAtomicInt(&state);
    if (thread && s != UPD_CHECKING && s != UPD_DOWNLOADING && s != UPD_INSTALLING) {
        SDL_WaitThread(thread, NULL);
        thread = NULL;
    }
    return s;
}

const char *update_version(void) { return version; }
const char *update_page(void) { return page; }
const char *update_error(void) { return err; }

float update_progress(void)
{
    SDL_PathInfo info;
    if (SDL_GetAtomicInt(&state) != UPD_DOWNLOADING || size <= 0 || !SDL_GetPathInfo(file, &info))
        return -1;
    return (float)info.size / (float)size;
}
