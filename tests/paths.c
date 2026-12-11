/* Names outside ASCII through compat.h's file functions and through vfs.c.
 * test-paths [DIR] works in DIR, by default the current one. */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "rt.h"

Options opt;
void rt_log(const char *fmt, ...) { (void)fmt; }

/* split where a hex escape would take the next letter */
#define SCHOENE "Sch\xc3\xb6" "ne"            /* o with diaeresis */
#define LODZ "\xc5\x81\xc3\xb3" "d\xc5\xba"   /* outside the Western code page */
#define GRUESSE "Gr\xc3\xbc\xc3\x9f" "e"      /* u with diaeresis, sharp s */

static int failures;

static void check(bool ok, const char *what)
{
    printf("%s %s\n", ok ? "pass" : "FAIL", what);
    if (!ok) {
        failures++;
    }
}

static int make_dir(const char *path)
{
#ifdef _WIN32
    return mkdir(path);
#else
    return mkdir(path, 0755);
#endif // _WIN32
}

/* the files in dir, each of which must open under the name it is listed with */
static int listed(const char *dir)
{
    DIR *d = opendir(dir);
    int n = 0;
    for (struct dirent *e; d && (e = readdir(d));) {
        char path[2048];
        struct stat st;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (!stat(path, &st) && !S_ISDIR(st.st_mode)) {
            n++;
        }
    }
    if (d) {
        closedir(d);
    }
    return n;
}

static void files(const char *dir)
{
    char file[640], moved[640], got[8] = {0};
    struct stat st;
    snprintf(file, sizeof file, "%s/%s.txt", dir, GRUESSE);
    snprintf(moved, sizeof moved, "%s/%s-2.txt", dir, GRUESSE);
    remove(file);
    remove(moved);
    check(!make_dir(dir) || errno == EEXIST, "mkdir");
    check(!stat(dir, &st) && S_ISDIR(st.st_mode), "stat of the directory");
    snprintf(file, sizeof file, "%s/", dir);
    check(!stat(file, &st) && S_ISDIR(st.st_mode), "stat of the directory with a slash");
    snprintf(file, sizeof file, "%s/%s.txt", dir, GRUESSE);
    FILE *f = fopen(file, "wb");
    check(f && fputs("12345", f) >= 0 && !fclose(f), "fopen to write");
    check(!stat(file, &st) && st.st_size == 5 && !S_ISDIR(st.st_mode), "stat of the file");
    check(listed(dir) == 1, "opendir and readdir");
    check(!rename(file, moved) && stat(file, &st) && errno == ENOENT, "rename");
    f = fopen(moved, "rb");
    check(f && fread(got, 1, sizeof got, f) == 5 && !strcmp(got, "12345") && !fclose(f), "fopen to read");
    check(!remove(moved) && stat(moved, &st) && errno == ENOENT, "remove");
}

static void vfs_paths(char *dir)
{
    static const char guest[] = GUEST_ROOT "\\Save\\Gr\xfc\xdf" "e.dat";
    char host[VFS_HOST_MAX], found[640], **names;
    struct stat st;
    opt.user_dir = opt.game_dir = dir;
    bool path = vfs_write_path(guest, host, sizeof host);
    FILE *f = path ? fopen(host, "wb") : NULL;
    check(f && !fclose(f), "VFS writes a file");
    check(vfs_lookup(guest, host, sizeof host) && !stat(host, &st), "VFS finds it");
    size_t n = vfs_find(GUEST_ROOT "\\Save\\*.dat", &names, found, sizeof found);
    check(n == 1 && !strcmp(names[0], "Gr\xfc\xdf" "e.dat"), "VFS lists it under the game's name");
    check(path && !remove(host), "VFS file removed");
}

int main(int argc, char **argv)
{
    static const char *const names[] = {SCHOENE, LODZ};
    int n = 2;
#ifdef _WIN32
    if (s4r_win9x()) {
        n = 1;  /* it has only the names its code page holds */
    }
#endif // _WIN32
    for (int i = 0; i < n; i++) {
        char dir[512];
        snprintf(dir, sizeof dir, "%s/%s", argc > 1 ? argv[1] : ".", names[i]);
        printf("in %s\n", dir);
        files(dir);
        vfs_paths(dir);
    }
    printf("%d failed\n", failures);
    return failures != 0;
}
