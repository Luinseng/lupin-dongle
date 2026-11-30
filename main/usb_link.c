#include "usb_link.h"
#include "driver/usb_serial_jtag.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

void usb_link_init(void)
{
    usb_serial_jtag_driver_config_t cfg = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    cfg.tx_buffer_size = 2 * XF_CHUNK;  /* must hold one whole DATA payload */
    cfg.rx_buffer_size = 1024;
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&cfg));
}

static uint32_t link_now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static int link_write(const uint8_t *buf, size_t len, uint32_t timeout_ms)
{
    uint32_t start = link_now_ms();

    while (len > 0) {
        uint32_t elapsed = link_now_ms() - start;
        int n;
        if (elapsed >= timeout_ms) {
            return -1;  /* PC stopped reading */
        }
        n = usb_serial_jtag_write_bytes(buf, len, pdMS_TO_TICKS(timeout_ms - elapsed));
        if (n < 0) {
            return -1;
        }
        buf += n;
        len -= (size_t)n;
    }
    return 0;
}

static int link_read(uint8_t *buf, size_t len, uint32_t timeout_ms)
{
    return usb_serial_jtag_read_bytes(buf, (uint32_t)len, pdMS_TO_TICKS(timeout_ms));
}

const xfer_io_t usb_link_io = { link_write, link_read, link_now_ms };
