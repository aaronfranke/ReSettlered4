#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "../recomp/recomp.h"
#include "inno.h"
#include "launcher.h"
#include "module.h"

#ifdef _WIN32
static wchar_t *wide_path(const char *path)
{
    return (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", path, strlen(path) + 1);
}
#endif

/* The process owns the lock, so cancellation releases it without any cleanup. */
static bool lock_setup(const char *path)
{
#ifdef _WIN32
    wchar_t *wide = wide_path(path);
    HANDLE lock = wide ? CreateFileW(wide, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL)
                       : INVALID_HANDLE_VALUE;
    SDL_free(wide);
    return lock != INVALID_HANDLE_VALUE;
#else
    int lock = open(path, O_WRONLY | O_CREAT | O_CLOEXEC, 0600);
    return lock >= 0 && flock(lock, LOCK_EX | LOCK_NB) == 0;
#endif
}

static bool is_link(const char *path)
{
#ifdef _WIN32
    wchar_t *wide = wide_path(path);
    DWORD attrs = wide ? GetFileAttributesW(wide) : INVALID_FILE_ATTRIBUTES;
    SDL_free(wide);
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT);
#else
    struct stat st;
    return lstat(path, &st) == 0 && S_ISLNK(st.st_mode);
#endif
}

static SDL_EnumerationResult SDLCALL remove_entry(void *data, const char *dir, const char *name);

static bool remove_tree(const char *path)
{
    if (is_link(path))
        return SDL_RemovePath(path);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info))
        return true;
    if (info.type == SDL_PATHTYPE_DIRECTORY && !SDL_EnumerateDirectory(path, remove_entry, NULL))
        return false;
    return SDL_RemovePath(path);
}

static SDL_EnumerationResult SDLCALL remove_entry(void *data, const char *dir, const char *name)
{
    (void)data;
    char *path = NULL;
    SDL_asprintf(&path, "%s%s", dir, name);
    bool ok = path && remove_tree(path);
    SDL_free(path);
    return ok ? SDL_ENUM_CONTINUE : SDL_ENUM_FAILURE;
}

static SDL_EnumerationResult SDLCALL copy_entry(void *data, const char *dir, const char *name);

static bool copy_path(const char *source, const char *dest)
{
    if (is_link(source))
        return SDL_SetError("copy the linked game file or folder in place first: %s", source);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(source, &info))
        return false;
    if (info.type == SDL_PATHTYPE_DIRECTORY)
        return SDL_CreateDirectory(dest) && SDL_EnumerateDirectory(source, copy_entry, (void *)dest);
    if (info.type == SDL_PATHTYPE_FILE)
        return SDL_CopyFile(source, dest);
    return SDL_SetError("not a regular game file: %s", source);
}

static SDL_EnumerationResult SDLCALL copy_entry(void *data, const char *dir, const char *name)
{
    char *source = NULL, *dest = NULL;
    SDL_asprintf(&source, "%s%s", dir, name);
    SDL_asprintf(&dest, "%s/%s", (const char *)data, name);
    bool ok = source && dest && copy_path(source, dest);
    SDL_free(source);
    SDL_free(dest);
    return ok ? SDL_ENUM_CONTINUE : SDL_ENUM_FAILURE;
}

static void progress(const char *fraction, const char *message)
{
    printf("progress %s %s\n", fraction, message);
    fflush(stdout);
}

static bool copy_game(const char *input, const char *staging)
{
    /* Only the game uses these paths. In particular, never import Save/ or Log/. */
    const char *const paths[] = {"Config", "Exe", "Gfx", "Logo", "Map", "Snd", "Video", "game.lib", "gfx.lib"};
    for (size_t i = 0; i < sizeof paths / sizeof paths[0]; i++) {
        char *source = find_file(input, paths[i]);
        if (!source)
            continue;
        char *dest = NULL;
        SDL_asprintf(&dest, "%s/%s", staging, paths[i]);
        bool ok = dest && copy_path(source, dest);
        SDL_free(dest);
        free(source);
        if (!ok)
            return false;
    }
    return true;
}

static int fail(const char *message, const char *detail)
{
    fprintf(stderr, "%s%s%s\n", message, detail && *detail ? ": " : "", detail ? detail : "");
    return 1;
}

int recomplauncher_prepare(const char *data, const char *input)
{
    if (!data || !*data || strlen(data) > 1023)
        return fail("Give a data folder with RECOMPLAUNCHER_DATA or --user-dir (at most 1023 bytes)", NULL);

    char cache[1100], lock[1120], game[1100], gen[1120], stage[1120], backup[1120];
    char done[1160], pending[1160], err[1400];
    snprintf(cache, sizeof cache, "%s/cache", data);
    snprintf(game, sizeof game, "%s/game", data);
    snprintf(lock, sizeof lock, "%s/setup.lock", cache);
    snprintf(gen, sizeof gen, "%s/gen", cache);
    snprintf(stage, sizeof stage, "%s/game.new", cache);
    snprintf(backup, sizeof backup, "%s/game.previous", cache);
    snprintf(done, sizeof done, "%s/.recomplauncher-prepared", game);
    snprintf(pending, sizeof pending, "%s/.recomplauncher-prepared.new", game);
    if (!SDL_CreateDirectory(cache))
        return fail("Cannot create the setup cache", SDL_GetError());
    if (!lock_setup(lock))
        return fail("Cannot lock the setup cache. Close any other setup and try again", NULL);

    if (!SDL_GetPathInfo(game, NULL) && SDL_GetPathInfo(backup, NULL) && !SDL_RenamePath(backup, game))
        return fail("Cannot restore the previous game copy", SDL_GetError());
    if (!remove_tree(stage) || !remove_tree(backup))
        return fail("Cannot clean up the previous setup run", SDL_GetError());

    if (!input && !launcher_is_game_folder(game))
        return fail("wrong-input game Choose your GOG installation folder or offline installer", NULL);
    if (!input && SDL_GetPathInfo(done, NULL) && module_translated(game, gen) && !module_hot_wanted(gen)) {
        progress("1", "Already built");
        return 0;
    }

    const char *build_from = game;
    if (input) {
        SDL_PathInfo info;
        if (!SDL_GetPathInfo(input, &info) || (info.type != SDL_PATHTYPE_FILE && !launcher_is_game_folder(input)))
            return fail("wrong-input game Choose the GOG folder containing Exe/S4_Main.exe or its offline installer",
                        NULL);
        if (!SDL_CreateDirectory(stage))
            return fail("Cannot create the staging folder", SDL_GetError());
        if (info.type == SDL_PATHTYPE_DIRECTORY) {
            progress("0.05", "Copying game files");
            if (!copy_game(input, stage))
                return fail("Cannot copy the game", SDL_GetError());
        } else {
            progress("0.05", "Unpacking the GOG installer");
            if (!inno_unpack(input, stage, NULL, err, sizeof err))
                return fail("Cannot unpack the GOG installer", err);
        }
        build_from = stage;
    }

    if (SDL_GetPathInfo(done, NULL) && !SDL_RemovePath(done))
        return fail("Cannot clear the previous build marker", SDL_GetError());
    if (input || !module_translated(build_from, gen)) {
        progress("0.40", "Translating the game");
        if (!module_translate(build_from, gen, err, sizeof err))
            return fail("Cannot translate the game", err);
    }
    if (module_hot_wanted(gen)) {
        progress("0.75", "Optimizing the translated code");
        if (!module_build_hot(gen, err, sizeof err))
            fprintf(stderr, "Using TinyCC without the optimized module: %s\n", err);
    }

    if (input) {
        bool had_game = SDL_GetPathInfo(game, NULL);
        if (had_game && !SDL_RenamePath(game, backup))
            return fail("Cannot set aside the previous game copy", SDL_GetError());
        if (!SDL_RenamePath(stage, game)) {
            fail("Cannot put the new game copy in place", SDL_GetError());
            if (had_game && !SDL_RenamePath(backup, game))
                return fail("Cannot restore the previous game copy", SDL_GetError());
            return 1;
        }
        if (!remove_tree(backup))
            return fail("Cannot remove the previous game copy", SDL_GetError());
    }
    if (!SDL_SaveFile(pending, "ready\n", 6) || !SDL_RenamePath(pending, done))
        return fail("Cannot write the build marker", SDL_GetError());
    progress("1", "Ready to play");
    return 0;
}
