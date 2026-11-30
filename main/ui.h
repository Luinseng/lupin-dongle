/* Lupin screens. Pure function of (screen, time on screen, model): the same
 * inputs always draw the same pixels, on the dongle and in the emulator.
 * emulator/ui.js mirrors this file; keep both in sync. */
#pragma once
#include <stdint.h>

typedef enum {
    SCR_SPLASH = 0,  /* boot: book fades in, title types in */
    SCR_IDLE,        /* waiting for the BOOT button */
    SCR_OPEN,        /* book opens, then waits for the PC handshake */
    SCR_LOADING,     /* green progress bar */
    SCR_DONE,        /* book + COMPLETE + calling card */
    SCR_ERROR,
} ui_screen_t;

typedef enum {
    UI_ERR_NONE = 0,
    UI_ERR_NO_CARD,  /* TF card missing, unreadable or not FAT (exFAT) */
    UI_ERR_EMPTY,    /* card has no files */
    UI_ERR_NO_PC,    /* receiver.py not answering */
    UI_ERR_IO,       /* transfer broke halfway */
} ui_error_t;

typedef struct {
    uint32_t progress_pm;  /* 0..1000 */
    uint32_t files_done;
    uint32_t files_total;
    uint32_t mb10_done;    /* megabytes x 10 */
    uint32_t mb10_total;
    uint32_t speed_kbs;
    int demo;
    int error;             /* ui_error_t */
    char name[48];         /* file being sent, path relative to the card */
} ui_model_t;

#define UI_SPLASH_MS 3200u
#define UI_OPEN_MS 800u

void ui_render(int screen, uint32_t t, const ui_model_t *m);
