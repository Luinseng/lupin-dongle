/* Lupin Dongle: custom firmware for the LILYGO T-Dongle-S3.
 *
 * Short press on BOOT: copy every file on the TF card to the PC
 * (tools/receiver.py must be running). Long press (1 s): demo animation,
 * no card or PC needed. Press again on COMPLETE / ERRORE to go back.
 *
 * The UI task (this file, app_main) draws 30 frames per second; a second
 * task runs the transfer and publishes progress through s_model. */
#include "board.h"
#include "gfx.h"
#include "lcd.h"
#include "led.h"
#include "sdcard.h"
#include "ui.h"
#include "usb_link.h"
#include "xfer.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define FRAME_MS 33
#define LONG_PRESS_MS 1000u
#define DEMO_FILES 24u
#define DEMO_BYTES (6ull * 1024u * 1024u)
#define DEMO_MS 7000u

typedef enum { JOB_IDLE, JOB_CHECKING, JOB_RUNNING, JOB_OK, JOB_FAIL } job_phase_t;
typedef enum { EV_NONE, EV_SHORT, EV_LONG } button_event_t;

static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static ui_model_t s_model;          /* guarded by s_lock */
static job_phase_t s_phase;         /* guarded by s_lock */
static bool s_demo;
static TaskHandle_t s_job_task;

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void on_progress(const xfer_progress_t *p, void *ctx)
{
    (void)ctx;
    taskENTER_CRITICAL(&s_lock);
    s_model.files_done = p->files_done;
    s_model.files_total = p->files_total;
    s_model.progress_pm = p->bytes_total ? (uint32_t)(p->bytes_done * 1000u / p->bytes_total) : 1000u;
    s_model.mb10_done = (uint32_t)(p->bytes_done * 10u / 1048576u);
    s_model.mb10_total = (uint32_t)(p->bytes_total * 10u / 1048576u);
    s_model.speed_kbs = p->speed_kbs;
    memcpy(s_model.name, p->name, sizeof s_model.name);
    s_phase = JOB_RUNNING;
    taskEXIT_CRITICAL(&s_lock);
}

static int run_transfer(void)
{
    int rc;

    if (!sdcard_mount()) {
        return UI_ERR_NO_CARD;
    }
    rc = xfer_run(&usb_link_io, SDCARD_ROOT, on_progress, NULL);
    sdcard_unmount();  /* the card can be removed safely afterwards */
    return rc;         /* XFER_* values equal ui_error_t values */
}

static int run_demo(void)
{
    xfer_progress_t p;
    uint32_t t0 = now_ms();

    memset(&p, 0, sizeof p);
    p.files_total = DEMO_FILES;
    p.bytes_total = DEMO_BYTES;
    p.speed_kbs = (uint32_t)(DEMO_BYTES / 1024u * 1000u / DEMO_MS);
    for (;;) {
        uint32_t el = now_ms() - t0;
        if (el > DEMO_MS) {
            el = DEMO_MS;
        }
        p.bytes_done = DEMO_BYTES * el / DEMO_MS;
        p.files_done = (uint32_t)(p.bytes_done * DEMO_FILES / DEMO_BYTES);
        snprintf(p.name, sizeof p.name, "DEMO/COLPO_%02u.DAT",
                 (unsigned)(p.files_done < DEMO_FILES ? p.files_done + 1 : DEMO_FILES));
        on_progress(&p, NULL);
        if (el >= DEMO_MS) {
            return UI_ERR_NONE;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

static void job_task(void *arg)
{
    (void)arg;
    for (;;) {
        int err;
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        err = s_demo ? run_demo() : run_transfer();
        taskENTER_CRITICAL(&s_lock);
        s_model.error = err;
        s_phase = err == UI_ERR_NONE ? JOB_OK : JOB_FAIL;
        taskEXIT_CRITICAL(&s_lock);
    }
}

static void start_job(bool demo)
{
    taskENTER_CRITICAL(&s_lock);
    memset(&s_model, 0, sizeof s_model);
    s_model.demo = demo;
    s_phase = JOB_CHECKING;
    taskEXIT_CRITICAL(&s_lock);
    s_demo = demo;
    xTaskNotifyGive(s_job_task);
}

/* A press counts only on the screen where it started: holding BOOT through the
 * end of a transfer must not skip the COMPLETE screen on release. */
static button_event_t poll_button(uint32_t now, int screen)
{
    static bool pressed, long_sent;
    static uint32_t t_down;
    static int press_screen;
    bool down = gpio_get_level(PIN_BUTTON) == 0;

    if (down && !pressed) {
        pressed = true;
        long_sent = false;
        t_down = now;
        press_screen = screen;
    } else if (down && !long_sent && now - t_down >= LONG_PRESS_MS) {
        long_sent = true;
        return press_screen == screen ? EV_LONG : EV_NONE;
    } else if (!down && pressed) {
        pressed = false;
        if (!long_sent && press_screen == screen) {
            return EV_SHORT;
        }
    }
    return EV_NONE;
}

static void update_led(int screen, uint32_t t)
{
    switch (screen) {
    case SCR_SPLASH:
    case SCR_IDLE: {  /* gold, breathing */
        uint32_t ph = t % 3000u;
        uint32_t k = ph < 1500u ? ph : 3000u - ph;
        uint8_t v = (uint8_t)(20u + k * 140u / 1500u);
        led_set(v, (uint8_t)(v * 2u / 3u), 0);
        break;
    }
    case SCR_OPEN:
    case SCR_LOADING:
        led_set(0, 180, 40);
        break;
    case SCR_DONE:
        led_set(0, 60, 255);
        break;
    default:
        led_set((t / 300u) % 2u ? 0 : 200, 0, 0);
        break;
    }
}

void app_main(void)
{
    const gpio_config_t btn = {
        .pin_bit_mask = 1ULL << PIN_BUTTON,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    int screen = SCR_SPLASH;
    uint32_t screen_t0;
    TickType_t wake;

    ESP_ERROR_CHECK(gpio_config(&btn));
    lcd_init();
    led_init();
    usb_link_init();
    xTaskCreatePinnedToCore(job_task, "job", 8192, NULL, 5, &s_job_task, 1);

    screen_t0 = now_ms();
    wake = xTaskGetTickCount();
    for (;;) {
        uint32_t now = now_ms();
        button_event_t ev = poll_button(now, screen);
        uint32_t t = now - screen_t0;
        int next = screen;
        job_phase_t phase;
        ui_model_t m;

        taskENTER_CRITICAL(&s_lock);
        m = s_model;
        phase = s_phase;
        taskEXIT_CRITICAL(&s_lock);

        switch (screen) {
        case SCR_SPLASH:
            if (t >= UI_SPLASH_MS || ev != EV_NONE) {
                next = SCR_IDLE;
            }
            break;
        case SCR_IDLE:
            if (ev != EV_NONE) {
                start_job(ev == EV_LONG);
                next = SCR_OPEN;
            }
            break;
        case SCR_OPEN:
            if (t >= UI_OPEN_MS) {
                if (phase == JOB_FAIL) {
                    next = SCR_ERROR;
                } else if (phase == JOB_RUNNING) {
                    next = SCR_LOADING;
                } else if (phase == JOB_OK) {
                    next = SCR_DONE;
                }
            }
            break;
        case SCR_LOADING:
            if (phase == JOB_OK) {
                next = SCR_DONE;
            } else if (phase == JOB_FAIL) {
                next = SCR_ERROR;
            }
            break;
        default:  /* SCR_DONE, SCR_ERROR */
            if (ev != EV_NONE) {
                next = SCR_IDLE;
            }
            break;
        }
        if (next != screen) {
            screen = next;
            screen_t0 = now;
            t = 0;
        }
        ui_render(screen, t, &m);
        lcd_flush(gfx_fb);
        update_led(screen, t);
        xTaskDelayUntil(&wake, pdMS_TO_TICKS(FRAME_MS));
    }
}
