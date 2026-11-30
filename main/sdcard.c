#include "sdcard.h"
#include "board.h"
#include "driver/sdmmc_host.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"

static sdmmc_card_t *s_card;

static esp_err_t try_mount(int width)
{
    const esp_vfs_fat_sdmmc_mount_config_t mount = {
        .format_if_mount_failed = false,  /* never erase the user's card */
        .max_files = 4,
        .allocation_unit_size = 16 * 1024,
    };
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();

    slot.width = width;
    slot.clk = PIN_SD_CLK;
    slot.cmd = PIN_SD_CMD;
    slot.d0 = PIN_SD_D0;
    if (width == 4) {
        slot.d1 = PIN_SD_D1;
        slot.d2 = PIN_SD_D2;
        slot.d3 = PIN_SD_D3;
    }
    slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
    return esp_vfs_fat_sdmmc_mount(SDCARD_ROOT, &host, &slot, &mount, &s_card);
}

bool sdcard_mount(void)
{
    if (s_card != NULL) {
        return true;
    }
    if (try_mount(4) == ESP_OK) {
        return true;
    }
    s_card = NULL;
    return try_mount(1) == ESP_OK;
}

void sdcard_unmount(void)
{
    if (s_card != NULL) {
        esp_vfs_fat_sdcard_unmount(SDCARD_ROOT, s_card);
        s_card = NULL;
    }
}
