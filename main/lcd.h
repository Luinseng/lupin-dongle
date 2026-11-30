#pragma once
#include <stdint.h>

/* Initialise the ST7735, clear it and switch the backlight on. */
void lcd_init(void);

/* Send a full 160x80 RGB565 frame (gfx_fb layout) to the panel. */
void lcd_flush(const uint16_t *fb);
