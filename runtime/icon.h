/* The window icon, in several sizes: assets/icon-*.png, which
 * tools/pngtoc.c turns into build/icon.c. The largest comes first. */
#ifndef S4R_ICON_H
#define S4R_ICON_H

typedef struct {
    int w, h;
    const unsigned char *rgba;  /* w * h pixels, 4 bytes each, R G B A */
} IconImage;

extern const IconImage icon_images[];
extern const int icon_count;

#endif
