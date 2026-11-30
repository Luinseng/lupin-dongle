/* Host build of the firmware renderer (main/gfx.c + main/ui.c).
 * Reads one case per line on stdin:
 *   screen t progress_pm files_done files_total mb10_done mb10_total speed_kbs demo error name
 * ("-" as name means empty) and writes each 160x80 RGB565 frame (little
 * endian) to stdout. Used by tools/parity.js. */
#include "gfx.h"
#include "ui.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main(void)
{
    char line[256];

#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    while (fgets(line, sizeof line, stdin)) {
        ui_model_t m;
        int screen, demo, err, n;
        unsigned t, pm, fd, ft, mbd, mbt, spd;
        char name[48] = "";

        n = sscanf(line, "%d %u %u %u %u %u %u %u %d %d %47[^\n]",
                   &screen, &t, &pm, &fd, &ft, &mbd, &mbt, &spd, &demo, &err, name);
        if (n < 10) {
            continue;
        }
        memset(&m, 0, sizeof m);
        m.progress_pm = pm;
        m.files_done = fd;
        m.files_total = ft;
        m.mb10_done = mbd;
        m.mb10_total = mbt;
        m.speed_kbs = spd;
        m.demo = demo;
        m.error = err;
        if (n == 11 && strcmp(name, "-") != 0) {
            memcpy(m.name, name, sizeof m.name);
        }
        ui_render(screen, t, &m);
        fwrite(gfx_fb, sizeof gfx_fb[0], GFX_W * GFX_H, stdout);
    }
    return 0;
}
