#include "lcd.h"
#include "board.h"
#include "gfx.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <assert.h>
#include <string.h>

static spi_device_handle_t s_spi;
static uint16_t *s_dma;  /* big-endian copy of the frame, DMA capable */
static uint8_t s_param[16] __attribute__((aligned(4)));  /* init params copied out of flash */

static void send(int dc, const uint8_t *data, size_t len)
{
    spi_transaction_t t;

    if (len == 0) {
        return;
    }
    memset(&t, 0, sizeof t);
    t.length = len * 8;
    if (len <= 4) {
        t.flags = SPI_TRANS_USE_TXDATA;
        memcpy(t.tx_data, data, len);
    } else if (len <= sizeof s_param) {
        memcpy(s_param, data, len);
        t.tx_buffer = s_param;
    } else {
        t.tx_buffer = data;  /* the frame: s_dma, already DMA capable */
    }
    gpio_set_level(PIN_LCD_DC, dc);
    ESP_ERROR_CHECK(spi_device_polling_transmit(s_spi, &t));
}

static void cmd(uint8_t c, const uint8_t *data, size_t len)
{
    send(0, &c, 1);
    send(1, data, len);
}

typedef struct {
    uint8_t cmd;
    uint8_t len;
    uint8_t data[16];
    uint16_t delay_ms;
} init_cmd_t;

/* ST7735S init for the 0.96" 80x160 IPS panel. */
static const init_cmd_t k_init[] = {
    { 0x01, 0, { 0 }, 150 },                                       /* SWRESET */
    { 0x11, 0, { 0 }, 120 },                                       /* SLPOUT */
    { 0xB1, 3, { 0x01, 0x2C, 0x2D }, 0 },                          /* FRMCTR1 */
    { 0xB2, 3, { 0x01, 0x2C, 0x2D }, 0 },                          /* FRMCTR2 */
    { 0xB3, 6, { 0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D }, 0 },        /* FRMCTR3 */
    { 0xB4, 1, { 0x07 }, 0 },                                      /* INVCTR */
    { 0xC0, 3, { 0xA2, 0x02, 0x84 }, 0 },                          /* PWCTR1 */
    { 0xC1, 1, { 0xC5 }, 0 },                                      /* PWCTR2 */
    { 0xC2, 2, { 0x0A, 0x00 }, 0 },                                /* PWCTR3 */
    { 0xC3, 2, { 0x8A, 0x2A }, 0 },                                /* PWCTR4 */
    { 0xC4, 2, { 0x8A, 0xEE }, 0 },                                /* PWCTR5 */
    { 0xC5, 1, { 0x0E }, 0 },                                      /* VMCTR1 */
    { 0x3A, 1, { 0x05 }, 0 },                                      /* COLMOD: 16 bit */
    { 0xE0, 16, { 0x02, 0x1C, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2D,
                  0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10 }, 0 }, /* GMCTRP1 */
    { 0xE1, 16, { 0x03, 0x1D, 0x07, 0x06, 0x2E, 0x2C, 0x29, 0x2D,
                  0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10 }, 0 }, /* GMCTRN1 */
    { 0x36, 1, { LCD_MADCTL }, 0 },                                /* MADCTL */
    { LCD_INVERT ? 0x21 : 0x20, 0, { 0 }, 0 },                     /* INVON / INVOFF */
    { 0x13, 0, { 0 }, 10 },                                        /* NORON */
};

void lcd_init(void)
{
    const spi_bus_config_t bus = {
        .mosi_io_num = PIN_LCD_MOSI,
        .miso_io_num = -1,
        .sclk_io_num = PIN_LCD_SCLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = GFX_W * GFX_H * 2,
    };
    const spi_device_interface_config_t dev = {
        .clock_speed_hz = LCD_SPI_HZ,
        .mode = 0,
        .spics_io_num = PIN_LCD_CS,
        .queue_size = 1,
    };
    const gpio_config_t out = {
        .pin_bit_mask = (1ULL << PIN_LCD_DC) | (1ULL << PIN_LCD_RST) | (1ULL << PIN_LCD_BL),
        .mode = GPIO_MODE_OUTPUT,
    };

    ESP_ERROR_CHECK(gpio_config(&out));
    gpio_set_level(PIN_LCD_BL, !LCD_BL_ON);
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &s_spi));
    s_dma = heap_caps_malloc(GFX_W * GFX_H * 2, MALLOC_CAP_DMA);
    assert(s_dma != NULL);

    gpio_set_level(PIN_LCD_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(PIN_LCD_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(120));
    for (size_t i = 0; i < sizeof k_init / sizeof k_init[0]; i++) {
        cmd(k_init[i].cmd, k_init[i].data, k_init[i].len);
        if (k_init[i].delay_ms) {
            vTaskDelay(pdMS_TO_TICKS(k_init[i].delay_ms));
        }
    }
    gfx_clear(0);
    lcd_flush(gfx_fb);
    cmd(0x29, NULL, 0);  /* DISPON */
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(PIN_LCD_BL, LCD_BL_ON);
}

void lcd_flush(const uint16_t *fb)
{
    const uint8_t ca[4] = { 0, LCD_X_GAP, 0, LCD_X_GAP + GFX_W - 1 };
    const uint8_t ra[4] = { 0, LCD_Y_GAP, 0, LCD_Y_GAP + GFX_H - 1 };

    for (int i = 0; i < GFX_W * GFX_H; i++) {
        s_dma[i] = (uint16_t)((fb[i] >> 8) | (fb[i] << 8));
    }
    cmd(0x2A, ca, sizeof ca);  /* CASET */
    cmd(0x2B, ra, sizeof ra);  /* RASET */
    cmd(0x2C, NULL, 0);        /* RAMWR */
    send(1, (const uint8_t *)s_dma, GFX_W * GFX_H * 2);
}
