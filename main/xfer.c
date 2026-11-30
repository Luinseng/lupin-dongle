#include "xfer.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#define SYNC0 0xA5
#define SYNC1 0x5A
#define WRITE_TIMEOUT_MS 3000u
#define ACK_TIMEOUT_MS 5000u
#define HELLO_TRIES 3
#define HELLO_WAIT_MS 700u
#define MAX_DEPTH 8

uint16_t xfer_crc16(uint16_t crc, const uint8_t *p, size_t n)
{
    while (n--) {
        crc ^= (uint16_t)(*p++ << 8);
        for (int k = 0; k < 8; k++) {
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

/* zlib-compatible: start with crc = 0, chain calls. */
uint32_t xfer_crc32(uint32_t crc, const uint8_t *p, size_t n)
{
    static uint32_t table[256];
    static int ready;

    if (!ready) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) {
                c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            }
            table[i] = c;
        }
        ready = 1;
    }
    crc = ~crc;
    while (n--) {
        crc = table[(crc ^ *p++) & 0xFFu] ^ (crc >> 8);
    }
    return ~crc;
}

static void put_u32(uint8_t *b, uint32_t v)
{
    for (int i = 0; i < 4; i++) {
        b[i] = (uint8_t)(v >> (8 * i));
    }
}

static void put_u64(uint8_t *b, uint64_t v)
{
    for (int i = 0; i < 8; i++) {
        b[i] = (uint8_t)(v >> (8 * i));
    }
}

static int send_frame(const xfer_io_t *io, uint8_t type, const uint8_t *p, uint16_t len)
{
    uint8_t hdr[5] = { SYNC0, SYNC1, type, (uint8_t)len, (uint8_t)(len >> 8) };
    uint16_t crc = xfer_crc16(0xFFFF, hdr + 2, 3);
    uint8_t tail[2];

    crc = xfer_crc16(crc, p, len);
    tail[0] = (uint8_t)crc;
    tail[1] = (uint8_t)(crc >> 8);
    if (io->write(hdr, sizeof hdr, WRITE_TIMEOUT_MS) != 0) {
        return -1;
    }
    if (len && io->write(p, len, WRITE_TIMEOUT_MS) != 0) {
        return -1;
    }
    return io->write(tail, sizeof tail, WRITE_TIMEOUT_MS);
}

/* Wait for one valid frame. Returns the payload length, -1 on timeout/error. */
static int recv_frame(const xfer_io_t *io, uint8_t *type, uint8_t *payload, uint16_t cap,
                      uint32_t timeout_ms)
{
    uint32_t start = io->now_ms();
    uint8_t hdr[3] = { 0 };
    uint8_t crc_lo = 0;
    uint16_t len = 0, got = 0;
    int state = 0;

    while (io->now_ms() - start < timeout_ms) {
        uint8_t b;
        int n = io->read(&b, 1, 20);
        if (n < 0) {
            return -1;
        }
        if (n == 0) {
            continue;
        }
        switch (state) {
        case 0: state = (b == SYNC0) ? 1 : 0; break;
        case 1: state = (b == SYNC1) ? 2 : (b == SYNC0 ? 1 : 0); break;
        case 2: hdr[0] = b; state = 3; break;
        case 3: hdr[1] = b; state = 4; break;
        case 4:
            hdr[2] = b;
            len = (uint16_t)(hdr[1] | (hdr[2] << 8));
            got = 0;
            state = (len > cap) ? 0 : (len ? 5 : 6);
            break;
        case 5:
            payload[got++] = b;
            if (got == len) {
                state = 6;
            }
            break;
        case 6: crc_lo = b; state = 7; break;
        default: {
            uint16_t crc = xfer_crc16(xfer_crc16(0xFFFF, hdr, 3), payload, len);
            state = 0;
            if (crc == (uint16_t)(crc_lo | (b << 8))) {
                *type = hdr[0];
                return len;
            }
            break;
        }
        }
    }
    return -1;
}

/* Late duplicate READY frames (HELLO retries) are skipped, not treated as errors. */
static int wait_ack(const xfer_io_t *io)
{
    uint32_t start = io->now_ms();
    uint8_t type, buf[8];

    for (;;) {
        uint32_t elapsed = io->now_ms() - start;
        int n;
        if (elapsed >= ACK_TIMEOUT_MS) {
            return -1;
        }
        n = recv_frame(io, &type, buf, sizeof buf, ACK_TIMEOUT_MS - elapsed);
        if (n < 0) {
            return -1;
        }
        if (type == XF_ACK) {
            return (n == 1 && buf[0] == 0) ? 0 : -1;
        }
    }
}

typedef int (*visit_fn)(const char *full, const char *rel, uint64_t size, void *ctx);

/* Visit regular files below path. Sizes are filled only when want_size is set;
 * otherwise fn gets size 0. FatFs answers stat() by scanning the folder again,
 * so stat() is skipped whenever readdir() already reports the entry type. */
static int walk_dir(char *path, size_t len, size_t rel_off, int depth, int want_size,
                    visit_fn fn, void *ctx)
{
    DIR *d = opendir(path);
    struct dirent *e;
    int rc = 0;

    if (d == NULL) {
        return 0;
    }
    while (rc == 0 && (e = readdir(d)) != NULL) {
        const char *name = e->d_name;
        size_t nl = strlen(name);
        int type = 0;  /* 1 = directory, 2 = regular file */
        uint64_t size = 0;

        if (name[0] == '.' || strcmp(name, "System Volume Information") == 0) {
            continue;
        }
        if (len + 1 + nl >= XF_PATH_MAX) {
            continue;
        }
        path[len] = '/';
        memcpy(path + len + 1, name, nl + 1);
#ifdef DT_DIR
        type = e->d_type == DT_DIR ? 1 : (e->d_type == DT_REG ? 2 : 0);
#endif
        if (type == 0 || (type == 2 && want_size)) {
            struct stat st;
            type = 0;
            if (stat(path, &st) == 0) {
                type = S_ISDIR(st.st_mode) ? 1 : (S_ISREG(st.st_mode) ? 2 : 0);
                size = (uint64_t)(unsigned long)st.st_size;
            }
        }
        if (type == 1 && depth < MAX_DEPTH) {
            rc = walk_dir(path, len + 1 + nl, rel_off, depth + 1, want_size, fn, ctx);
        } else if (type == 2) {
            rc = fn(path, path + rel_off, size, ctx);
        }
        path[len] = '\0';
    }
    closedir(d);
    return rc;
}

static int walk(const char *root, int want_size, visit_fn fn, void *ctx)
{
    char path[XF_PATH_MAX];
    size_t len = strlen(root);

    if (len + 2 >= sizeof path) {
        return 0;
    }
    memcpy(path, root, len + 1);
    return walk_dir(path, len, len + 1, 0, want_size, fn, ctx);
}

typedef struct {
    const xfer_io_t *io;
    xfer_progress_cb cb;
    void *cb_ctx;
    xfer_progress_t p;
    uint32_t speed_t0;
    uint64_t speed_b0;
    uint8_t buf[XF_CHUNK];
} send_ctx_t;

static int count_visit(const char *full, const char *rel, uint64_t size, void *ctx)
{
    xfer_progress_t *p = ctx;
    (void)full;
    (void)rel;
    p->files_total++;
    p->bytes_total += size;
    return 0;
}

static void report(send_ctx_t *s)
{
    uint32_t now = s->io->now_ms();
    uint32_t dt = now - s->speed_t0;

    if (dt >= 500u) {
        s->p.speed_kbs = (uint32_t)((s->p.bytes_done - s->speed_b0) * 1000u / dt / 1024u);
        s->speed_t0 = now;
        s->speed_b0 = s->p.bytes_done;
    }
    if (s->cb) {
        s->cb(&s->p, s->cb_ctx);
    }
}

static int send_visit(const char *full, const char *rel, uint64_t unused, void *ctx)
{
    send_ctx_t *s = ctx;
    size_t rl = strlen(rel);
    uint64_t size, sent = 0;
    uint32_t crc = 0;
    struct stat st;
    FILE *f;

    (void)unused;
    if (rl >= sizeof s->p.name) {
        memcpy(s->p.name, rel + rl - (sizeof s->p.name - 1), sizeof s->p.name);
    } else {
        memcpy(s->p.name, rel, rl + 1);
    }
    report(s);

    /* fstat on the open file is cheap; stat by path would rescan the folder. */
    f = fopen(full, "rb");
    if (f == NULL) {
        return XFER_ERR_IO;
    }
    if (fstat(fileno(f), &st) != 0) {
        fclose(f);
        return XFER_ERR_IO;
    }
    size = (uint64_t)(unsigned long)st.st_size;
    put_u64(s->buf, size);
    memcpy(s->buf + 8, rel, rl);
    if (send_frame(s->io, XF_FILE, s->buf, (uint16_t)(8 + rl)) != 0) {
        fclose(f);
        return XFER_ERR_IO;
    }
    while (sent < size) {
        size_t want = (size - sent) > XF_CHUNK ? XF_CHUNK : (size_t)(size - sent);
        size_t n = fread(s->buf, 1, want, f);
        if (n == 0) {
            break;
        }
        crc = xfer_crc32(crc, s->buf, n);
        if (send_frame(s->io, XF_DATA, s->buf, (uint16_t)n) != 0) {
            fclose(f);
            return XFER_ERR_IO;
        }
        sent += n;
        s->p.bytes_done += n;
        report(s);
    }
    fclose(f);
    if (sent != size) {
        return XFER_ERR_IO;
    }
    put_u32(s->buf, crc);
    if (send_frame(s->io, XF_END, s->buf, 4) != 0 || wait_ack(s->io) != 0) {
        return XFER_ERR_IO;
    }
    s->p.files_done++;
    report(s);
    return 0;
}

static int handshake(const xfer_io_t *io)
{
    static const uint8_t hello[] = { 'L', 'U', 'P', 'I', 'N', '1' };
    uint8_t junk[64], type, buf[8];

    while (io->read(junk, sizeof junk, 0) > 0) {
        /* drop stale input */
    }
    for (int i = 0; i < HELLO_TRIES; i++) {
        if (send_frame(io, XF_HELLO, hello, sizeof hello) != 0) {
            continue;
        }
        if (recv_frame(io, &type, buf, sizeof buf, HELLO_WAIT_MS) >= 0 && type == XF_READY) {
            return 0;
        }
    }
    return -1;
}

int xfer_run(const xfer_io_t *io, const char *root, xfer_progress_cb cb, void *ctx)
{
    static send_ctx_t s;
    uint8_t begin[12];
    int rc;

    memset(&s, 0, sizeof s);
    s.io = io;
    s.cb = cb;
    s.cb_ctx = ctx;
    walk(root, 1, count_visit, &s.p);
    if (s.p.files_total == 0) {
        return XFER_ERR_EMPTY;
    }
    if (handshake(io) != 0) {
        return XFER_ERR_NO_PC;
    }
    put_u32(begin, s.p.files_total);
    put_u64(begin + 4, s.p.bytes_total);
    if (send_frame(io, XF_BEGIN, begin, sizeof begin) != 0) {
        return XFER_ERR_IO;
    }
    s.speed_t0 = io->now_ms();
    rc = walk(root, 0, send_visit, &s);
    if (rc != 0) {
        return rc;
    }
    if (s.p.files_done != s.p.files_total) {
        return XFER_ERR_IO;  /* card content changed during the transfer */
    }
    if (send_frame(io, XF_DONE, NULL, 0) != 0 || wait_ack(io) != 0) {
        return XFER_ERR_IO;
    }
    return XFER_OK;
}
