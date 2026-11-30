/* LILYGO T-Dongle-S3 wiring and LCD setup.
 * Source: official factory example, github.com/Xinyuan-LilyGO/T-Dongle-S3
 * (examples/factory_screen) and the board README. */
#pragma once

/* ST7735 0.96" 80x160 IPS LCD on SPI2 */
#define PIN_LCD_MOSI 3
#define PIN_LCD_SCLK 5
#define PIN_LCD_CS 4
#define PIN_LCD_DC 2
#define PIN_LCD_RST 1
#define PIN_LCD_BL 38
#define LCD_BL_ON 0                 /* backlight is active low */
#define LCD_SPI_HZ (20 * 1000 * 1000)

/* Same panel setup as the factory firmware: swap_xy + mirror_y, BGR order,
 * inverted colors, gap (1, 26). If the image looks wrong on your unit:
 *   colors negative     -> LCD_INVERT 0
 *   red and blue swapped -> clear the 0x08 bit of LCD_MADCTL
 *   upside down          -> LCD_MADCTL 0x68 (MX | MV | BGR)
 *   shifted / garbage row -> check LCD_X_GAP / LCD_Y_GAP */
#define LCD_MADCTL 0xA8             /* MY | MV | BGR */
#define LCD_INVERT 1
#define LCD_X_GAP 1
#define LCD_Y_GAP 26

/* TF card slot, SDMMC (4-bit, falls back to 1-bit) */
#define PIN_SD_CLK 12
#define PIN_SD_CMD 16
#define PIN_SD_D0 14
#define PIN_SD_D1 17
#define PIN_SD_D2 21
#define PIN_SD_D3 18

/* APA102 RGB LED */
#define PIN_LED_DATA 40
#define PIN_LED_CLK 39

/* BOOT button, active low */
#define PIN_BUTTON 0
