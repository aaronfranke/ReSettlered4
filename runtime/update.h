/* Updates of the launcher program from GitHub (update.c), as in ReSettlered II. */
#ifndef UPDATE_H
#define UPDATE_H

#include <stdbool.h>
#include <stddef.h>

/* settings.ini "update_channel"; unset, the channel the package came from */
enum { UPDATE_OFF, UPDATE_STABLE, UPDATE_NIGHTLY };

typedef enum {
    UPD_IDLE,
    UPD_CHECKING,
    UPD_CURRENT,                /* nothing newer on the channel */
    UPD_AVAILABLE,
    UPD_DOWNLOADING,
    UPD_INSTALLING,
    UPD_RESTART,                /* the new version starts: quit now */
    UPD_FAILED,
} UpdateState;

bool update_managed(void);
/* A package the CI made (version.txt beside the program) looks for updates; a
 * program built from the source does not. */
bool update_packaged(void);
/* the releases for a package from a release, the nightly for one from the nightly */
int update_default_channel(void);
/* This package can replace itself: the Windows installer put it there, Linux runs an
 * AppImage or a tar.gz folder that can be swapped, or macOS runs from a writable folder.
 * Otherwise the release's page is offered instead. */
bool update_possible(void);
/* Looks on GitHub on a thread of its own; data_dir takes the download. */
void update_check(int channel, const char *data_dir);
/* What the last step came to; the thread's result is taken here, so call it once a
 * frame. */
UpdateState update_state(void);
const char *update_version(void);   /* the version on offer */
const char *update_page(void);      /* its release's page on GitHub */
const char *update_error(void);     /* after UPD_FAILED */
/* bytes of the download so far and in all; false before it starts or without a known size */
bool update_downloaded(long long *done, long long *total);
/* Downloads the version on offer and installs it; ends in UPD_RESTART or UPD_FAILED. */
void update_start(void);
/* Linux: removes the folder of the version an update replaced. */
void update_tidy(void);

#endif
