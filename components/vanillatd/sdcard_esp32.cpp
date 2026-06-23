// SD card (TF card) mount for JC4880P443C board via SPI.
//
// GPIO45 = PMOS gate (A03401): drive LOW to power the card, HIGH to cut power.
// SPI pinout (reusing the SDMMC GPIO pads):
//   SCK=43  MOSI=44  MISO=39  CS=42
//
// We use SPI instead of SDMMC because the ESP32-P4 has a single SDMMC peripheral
// shared between slot 0 (SD card) and slot 1 (esp-hosted BLE transport to C6).
// Hardware slot switching disrupts esp-hosted's SDIO interrupt handling, causing
// BLE HCI timeouts. SPI avoids the SDMMC hardware entirely.
//
// Mounts FAT under /sdcard so the game can open CONQUER.MIX etc.

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdspi_host.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "sd_pwr_ctrl_by_on_chip_ldo.h"
#include "esp_log.h"

static const char* TAG = "sdcard";

static sdmmc_card_t* s_card = nullptr;

extern "C" int sdcard_mount(void)
{
    // Power on: drive GPIO45 LOW to enable PMOS
    gpio_config_t pwr_cfg = {};
    pwr_cfg.pin_bit_mask = (1ULL << 45);
    pwr_cfg.mode = GPIO_MODE_OUTPUT;
    gpio_config(&pwr_cfg);
    gpio_set_level(GPIO_NUM_45, 0);
    vTaskDelay(pdMS_TO_TICKS(100));

    esp_vfs_fat_sdmmc_mount_config_t mount_cfg = {};
    mount_cfg.format_if_mount_failed = false;
    mount_cfg.max_files = 16;
    mount_cfg.allocation_unit_size = 16 * 1024;

    // Enable ESP32-P4 internal LDO channel 4 (LDO_VO4) which powers the SD card.
    sd_pwr_ctrl_ldo_config_t ldo_cfg = { .ldo_chan_id = 4 };
    sd_pwr_ctrl_handle_t pwr_ctrl = nullptr;
    esp_err_t ldo_ret = sd_pwr_ctrl_new_on_chip_ldo(&ldo_cfg, &pwr_ctrl);
    if (ldo_ret != ESP_OK) {
        ESP_LOGW(TAG, "LDO init failed: %s (continuing)", esp_err_to_name(ldo_ret));
    }

    spi_bus_config_t bus_cfg = {};
    bus_cfg.mosi_io_num   = GPIO_NUM_44; // CMD pad → MOSI
    bus_cfg.miso_io_num   = GPIO_NUM_39; // D0 pad  → MISO
    bus_cfg.sclk_io_num   = GPIO_NUM_43; // CLK pad → SCK
    bus_cfg.quadwp_io_num = -1;
    bus_cfg.quadhd_io_num = -1;
    bus_cfg.max_transfer_sz = 4096;

    // SPI3_HOST (VSPI) — SPI2_HOST (HSPI) is used by the camera on some boards
    esp_err_t ret = spi_bus_initialize(SPI3_HOST, &bus_cfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "spi_bus_initialize failed: %s", esp_err_to_name(ret));
        return -1;
    }

    sdspi_device_config_t dev_cfg = SDSPI_DEVICE_CONFIG_DEFAULT();
    dev_cfg.host_id   = SPI3_HOST;
    dev_cfg.gpio_cs   = GPIO_NUM_42;  // D3 pad → CS
    dev_cfg.gpio_cd   = SDSPI_SLOT_NO_CD;
    dev_cfg.gpio_wp   = SDSPI_SLOT_NO_WP;

    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.max_freq_khz = SDMMC_FREQ_HIGHSPEED; // 40 MHz
    host.pwr_ctrl_handle = pwr_ctrl;

    ret = esp_vfs_fat_sdspi_mount("/sdcard", &host, &dev_cfg, &mount_cfg, &s_card);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "sdspi_mount failed: %s", esp_err_to_name(ret));
        return -1;
    }

    sdmmc_card_print_info(stdout, s_card);
    ESP_LOGI(TAG, "SD card mounted at /sdcard");
    return 0;
}
