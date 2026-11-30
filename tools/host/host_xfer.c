/* Host build of the firmware transfer code (main/xfer.c).
 * Plays the dongle side over stdin/stdout instead of USB, sending every file
 * below <root>. Exit code = XFER_OK or XFER_ERR_*. Used by tools/test_xfer.py. */
#include "xfer.h"
#include <stdio.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>

static uint32_t now_ms(void)
{
    return (uint32_t)GetTickCount64();
}

static int io_read(uint8_t *buf, size_t len, uint32_t timeout_ms)
{
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    uint32_t start = now_ms();

    for (;;) {
        DWORD avail = 0, got = 0;
        if (!PeekNamedPipe(h, NULL, 0, NULL, &avail, NULL)) {
            return -1;
        }
        if (avail > 0) {
            DWORD want = (DWORD)(len < avail ? len : avail);
            if (!ReadFile(h, buf, want, &got, NULL)) {
                return -1;
            }
            return (int)got;
        }
        if (now_ms() - start >= timeout_ms) {
            return 0;
        }
        Sleep(1);
    }
}
#else
#include <poll.h>
#include <time.h>
#include <unistd.h>

static uint32_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
}

static int io_read(uint8_t *buf, size_t len, uint32_t timeout_ms)
{
    struct pollfd pfd = { 0, POLLIN, 0 };
    int r = poll(&pfd, 1, (int)timeout_ms);
    if (r <= 0) {
        return r;
    }
    r = (int)read(0, buf, len);
    return r == 0 ? -1 : r;
}
#endif

static int io_write(const uint8_t *buf, size_t len, uint32_t timeout_ms)
{
    (void)timeout_ms;
    if (fwrite(buf, 1, len, stdout) != len) {
        return -1;
    }
    return fflush(stdout) == 0 ? 0 : -1;
}

int main(int argc, char **argv)
{
    const xfer_io_t io = { io_write, io_read, now_ms };
    int rc;

    if (argc != 2) {
        fprintf(stderr, "usage: host_xfer <root>\n");
        return 64;
    }
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    rc = xfer_run(&io, argv[1], NULL, NULL);
    fprintf(stderr, "host_xfer: result %d\n", rc);
    return rc;
}
