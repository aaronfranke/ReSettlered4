/* recomp GAME_DIR OUT_DIR [CONFIG_DIR] */
#include <stdio.h>

#include "recomp.h"

int main(int argc, char **argv)
{
    if (argc < 3 || argc > 4) {
        fprintf(stderr, "usage: %s GAME_DIR OUT_DIR [CONFIG_DIR]\n", argv[0]);
        return 2;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    recomp_run(argv[1], argv[2], argc > 3 ? argv[3] : "config");
    return 0;
}
