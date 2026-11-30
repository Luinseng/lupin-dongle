#include "led.h"
#include "board.h"
#include "driver/gpio.h"

#define LED_BRIGHTNESS 6  /* APA102 global brightness, 0..31 */

static void put_byte(uint8_t b)
{
    for (int i = 7; i >= 0; i--) {
        gpio_set_level(PIN_LED_DATA, (b >> i) & 1);
        gpio_set_level(PIN_LED_CLK, 1);
        gpio_set_level(PIN_LED_CLK, 0);
    }
}

void led_init(void)
{
    const gpio_config_t out = {
        .pin_bit_mask = (1ULL << PIN_LED_DATA) | (1ULL << PIN_LED_CLK),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&out));
    gpio_set_level(PIN_LED_CLK, 0);
    led_set(0, 0, 0);
}

void led_set(uint8_t r, uint8_t g, uint8_t b)
{
    for (int i = 0; i < 4; i++) {
        put_byte(0x00);  /* start frame */
    }
    put_byte(0xE0 | LED_BRIGHTNESS);
    put_byte(b);
    put_byte(g);
    put_byte(r);
    for (int i = 0; i < 4; i++) {
        put_byte(0xFF);  /* end frame */
    }
}
