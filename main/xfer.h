/* File transfer from the TF card to the PC. Portable C (stdio, dirent, stat):
 * the same code runs on the dongle and in the host test (tools/host/host_xfer.c).
 *
 * Wire format, both directions:
 *   A5 5A | type u8 | len u16 LE | payload[len] | crc16 u16 LE
 * crc16 = CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) over type, len, payload.
 *
 * Session (D = dongle, P = PC receiver, tools/receiver.py):
 *   D HELLO "LUPIN1"   P READY
 *   D BEGIN {u32 files, u64 bytes}
 *   per file: D FILE {u64 size, path}  D DATA...  D END {u32 crc32}  P ACK {u8 0=ok}
 *   D DONE             P ACK {u8 0=ok}
 * crc32 is the zlib CRC-32 of the file content. Integers are little endian. */
#pragma once
#include <stddef.h>
#include <stdint.h>

enum {
    XF_HELLO = 1, XF_READY, XF_BEGIN, XF_FILE, XF_DATA, XF_END, XF_ACK, XF_DONE,
};

enum {
    XFER_OK = 0,
    XFER_ERR_EMPTY = 2,  /* values match ui_error_t */
    XFER_ERR_NO_PC = 3,
    XFER_ERR_IO = 4,
};

#define XF_CHUNK 4096
#define XF_PATH_MAX 256

typedef struct {
    /* Write every byte or fail. Return 0 on success, -1 on error or timeout. */
    int (*write)(const uint8_t *buf, size_t len, uint32_t timeout_ms);
    /* Read up to len bytes, waiting at most timeout_ms.
     * Return the byte count, 0 on timeout, -1 on error. */
    int (*read)(uint8_t *buf, size_t len, uint32_t timeout_ms);
    uint32_t (*now_ms)(void);
} xfer_io_t;

typedef struct {
    uint32_t files_done;
    uint32_t files_total;
    uint64_t bytes_done;
    uint64_t bytes_total;
    uint32_t speed_kbs;
    char name[48];  /* tail of the current path, relative to the card root */
} xfer_progress_t;

typedef void (*xfer_progress_cb)(const xfer_progress_t *p, void *ctx);

/* Send every regular file below root (hidden entries and
 * "System Volume Information" are skipped). Returns XFER_OK or XFER_ERR_*. */
int xfer_run(const xfer_io_t *io, const char *root, xfer_progress_cb cb, void *ctx);

uint16_t xfer_crc16(uint16_t crc, const uint8_t *p, size_t n);
uint32_t xfer_crc32(uint32_t crc, const uint8_t *p, size_t n);
