#pragma once
#include <stdint.h>

void led_init(void);

/* Set the APA102 RGB LED. Global brightness is kept low: the LED is bright. */
void led_set(uint8_t r, uint8_t g, uint8_t b);
