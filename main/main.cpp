#include <string>
#include <vector>
#include <sstream>

#include <stdio.h>
#include <stdlib.h>

#include <time.h>
#include <sys/time.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "bsp/esp-bsp.h"

#include "lv_gnss_cockpit.hpp" // cockpit components
#include "lv_gnss_settings.hpp" // settings components
#include "lv_gnss_map_display.hpp" // map components

#include "lc76g_receiver.hpp"
#include "axp2101_pmu.hpp"
#include "generic_uart.hpp"
GenericUart *gnssUart; // pointer to GenericUart class

#include "i2c_master.hpp"
I2cMaster* i2c = NULL;

#include "generic_nvsflash.hpp"
uint32_t active_tab;
uint8_t zoomlevel;
std::string latitude;
std::string longitude;
uint32_t brightness_value;

// GNSS raw data for date/time
std::string xdate = std::string("");
std::string xtime = std::string("");
// date/time according to timezone
std::string xdate_tz = std::string("");
std::string xtime_tz = std::string("");

// counter for GNSS date/time updates
uint32_t gnssTimeCounter = 0;

#include "time_adjust.hpp"

// all objects in tabview
static lv_obj_t * tv;
static lv_obj_t * t1 = NULL;
static lv_obj_t * t2 = NULL;
static lv_obj_t * t3 = NULL;


#define LOG_MEM_INFO (0)

static std::string tag("CORE2 GNSS Display");

bool sd_card = false; // flag to indicate a mounted SD card

extern "C" void my_gnss_lvgl_updater(lv_timer_t * timer) {
    ESP_LOGD(tag.c_str(), "my_gnss_lvgl_updater called!");

    Lc76gReceiver * lc76gReceiver = &Lc76gReceiver::getInstance();

    // increment gnssTimeCounter
    gnssTimeCounter++;
    ESP_LOGD(tag.c_str(), "gnssTimeCounter = %lu", gnssTimeCounter);

    // set current timestamp
    TimeAdjust* timeAdjust = &TimeAdjust::getInstance();
    bool isSynchronized = timeAdjust->isSynchronized();
    xdate = lc76gReceiver->getDate();
    xtime = lc76gReceiver->getTime();

    ESP_LOGD(tag.c_str(), "xdate.length() = %d", xdate.length());
    ESP_LOGD(tag.c_str(), "xtime.length() = %d", xtime.length());
    ESP_LOGD(tag.c_str(), "isSynchronized = %s", isSynchronized ? "true" : "false");
    ESP_LOGD(tag.c_str(), "xtime_tz.length() = %d", xtime_tz.length());

    if( ( !isSynchronized && xdate.length() == 8 && xtime.length() == 8 ) ||
        ( isSynchronized && ( (xtime_tz.length() == 0) || (gnssTimeCounter > 5 * 60 * 5) ) ) ) {
        // reset counter
        gnssTimeCounter = 0;

        if(xdate.length() == 8 && xtime.length() == 8) {
            bsp_display_lock(0);
            std::string localTimestamp = timeAdjust->adjustTime(xdate, xtime);
            bsp_display_unlock();

            ESP_LOGD(tag.c_str(), "Local time: %s", localTimestamp.c_str());

            if(localTimestamp.length() >= 19) {
                xdate_tz = localTimestamp.substr(0,6).append(localTimestamp.substr(8,2));
                xtime_tz = localTimestamp.substr(11);
            }
            else {
                xdate_tz = "";
                xtime_tz = "";
            }
        }
    }
    else {
        time_t now;
        struct tm tm;
        char buf[64];

        time(&now);
        localtime_r(&now, &tm);

        snprintf(buf, 64, "%02d.%02d.%02d", tm.tm_mday, tm.tm_mon + 1, tm.tm_year - 100);
        xdate_tz = std::string(buf);

        snprintf(buf, 64, "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
        xtime_tz = std::string(buf);
    }

    // set current cockpit values
    lv_gnss_cockpit_set_current_values(
        lc76gReceiver->getAngle(),
        lc76gReceiver->getSpeed(),
        lc76gReceiver->getAltitude(),
        lc76gReceiver->getLatitudeDegMinSec().c_str(),
        lc76gReceiver->getLatitudeDeg().c_str(),
        lc76gReceiver->getLongitudeDegMinSec().c_str(),
        lc76gReceiver->getLongitudeDeg().c_str(),
        xdate_tz.c_str(),
        xtime_tz.c_str(),
        lc76gReceiver->getNrOfSats()
    );

    // set marker position, angle and speed and altitude in map
    if(sd_card) {
        double lat = 0.0;
        double lon = 0.0;
        if(lc76gReceiver->getLatitudeDeg().length() > 7 && lc76gReceiver->getLongitudeDeg().length() > 7) {
            {
                // set current values of lat, lon in nvsFlash
                GenericNvsFlash nvsGnss(std::string("nvsGnss"), std::string("gnss"), NVS_READWRITE);
                nvsGnss.SetStr("latitude", lc76gReceiver->getLatitudeDeg());
                nvsGnss.SetStr("longitude", lc76gReceiver->getLongitudeDeg());
            }
            lat = std::stof(lc76gReceiver->getLatitudeDeg());
            lon = std::stof(lc76gReceiver->getLongitudeDeg());
        }
        lv_gnss_map_display_set_current_values(lc76gReceiver->getAngle(), lc76gReceiver->getSpeed(), lc76gReceiver->getAltitude(), lat, lon, xtime_tz.substr(0,5).c_str());
    }
}

// Callback function for Power Off Button click
extern "C" void powerOffCb(lv_event_t * e) {
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_CLICKED) {
        ESP_LOGI(tag.c_str(), "PowerOff button clicked!");

        ESP_LOGI(tag.c_str(), "Power Off!");
        // wait a moment ...
        vTaskDelay(500 / portTICK_PERIOD_MS); // delay 0.5 seconds

        // AXP2101: disconnect VBUS and power off
        Axp2101Pmu *pmu = &Axp2101Pmu::getInstance();
        pmu->disconnectVbus();
        vTaskDelay(100 / portTICK_PERIOD_MS); // delay 0.1 seconds
        pmu->powerOff();
    }
}

// SD card
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"

// Configuration parameters for the SD Card Virtual File System
esp_vfs_fat_sdmmc_mount_config_t mount_config = {
    .format_if_mount_failed = false,      // Do not erase map data if mount fails
    .max_files = 5,                       // Must allow at least 2-3 open files for map streaming
    .allocation_unit_size = 16 * 1024,    // Large allocation units optimize binary streaming
    .disk_status_check_enable = 0,
    .use_one_fat = 0,
};

extern "C" void tabview_event_cb(lv_event_t * e) {
    lv_obj_t * tv = (lv_obj_t*) lv_event_get_target(e);

    // Den aktuell aktiven Tab-Index auslesen
    uint32_t new_active_tab = lv_tabview_get_tab_act(tv); // Für LVGL v9+

    ESP_LOGI("tabview_event_cb", "active_tab: %ld, new_active_tab: %ld", active_tab, new_active_tab);

    // store active tab only for cockpit and map tab, not for settings tab
    if(new_active_tab != (1 + (int) sd_card) ) {
        if(active_tab != new_active_tab) {
            GenericNvsFlash nvsGnss(std::string("nvsGnss"), std::string("gnss"), NVS_READWRITE);
            nvsGnss.SetU32("active_tab", new_active_tab);
        }
    }
}

extern "C" void my_pmu_lvgl_updater(lv_timer_t * timer) {
    /* no user_data */
    Axp2101Pmu *pmu = &Axp2101Pmu::getInstance();

    ESP_LOGI(tag.c_str(),
             "%s %s Battery Voltage: %d mV, Charge State: %s(%d) (%d %%)",
             xdate_tz.c_str(),
             xtime_tz.c_str(),
             pmu->getBatteryVoltageMv(),
             pmu->isCharging() ? "Charging" : "Discharging",
             pmu->getChargeStatus(),
             pmu->getBatteryPercentage());

    ESP_LOGI(tag.c_str(), "heap %u KB internal / %u KB PSRAM",
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));

    lv_gnss_settings_set_battery_values(pmu->getBatteryPercentage(), pmu->isCharging());
}

extern "C" void app_main(void) {
    vTaskDelay(500 / portTICK_PERIOD_MS); // delay 0.5 seconds

    /* Open NVS flash Namespace "gnss" for read/write operations */
    {
        // read current values or initialize, if not already set
        GenericNvsFlash nvsGnss(std::string("nvsGnss"), std::string("gnss"), NVS_READWRITE);
        esp_err_t ret;
        active_tab = nvsGnss.GetU32("active_tab", &ret);
        if(ret != ESP_OK) {
            active_tab = 0;
            ret = nvsGnss.SetU32("active_tab", active_tab);
        }
        zoomlevel = nvsGnss.GetU8("zoomlevel", &ret);
        if(ret != ESP_OK) {
            zoomlevel = 13;
            ret = nvsGnss.SetU8("zoomlevel", zoomlevel);
        }
        latitude = nvsGnss.GetStr("latitude", &ret);
        if(ret != ESP_OK) {
            latitude = "0.0";
            ret = nvsGnss.SetStr("latitude", latitude);
        }
        longitude = nvsGnss.GetStr("longitude", &ret);
        if(ret != ESP_OK) {
            longitude = "0.0";
            ret = nvsGnss.SetStr("longitude", longitude);
        }
        brightness_value = nvsGnss.GetU32("brightness", &ret);
        if(ret != ESP_OK) {
            brightness_value = 25;
            ret = nvsGnss.SetU32("brightness", brightness_value);
        }
    }

    // set log level to DEBUG for selected TAGs
    //esp_log_level_set("CORE2 GNSS Display", ESP_LOG_DEBUG);
    //esp_log_level_set("basic_map_display", ESP_LOG_DEBUG);

    ESP_LOGI(tag.c_str(), "Configure TimeAdjust");
    TimeAdjust* timeAdjust = &TimeAdjust::getInstance();
    // set timezone für Germany (CET/CEST incl. rules for switching)
    // "CET-1CEST,M3.5.0,M10.5.0" bedeutet:
    // - Normal time is CET (UTC+1)
    // - Daylight saving time is CEST (UTC+2)
    // - switch to CEST: March (3), last sunday (.5.0)
    // - switch to CET: October (10), last sunday (.5.0)
    timeAdjust->setTimezone("CET-1CEST,M3.5.0,M10.5.0");

    ESP_LOGI(tag.c_str(), "Configure SD card");
    // Initialise BSP (incl. I2C/PMU)
    ESP_ERROR_CHECK(bsp_i2c_init());

    vTaskDelay(150 / portTICK_PERIOD_MS); // delay 150 ms before using i2c

    // integrate SD card via SPI
    bsp_sdcard_cfg_t sd_cfg = {
        .mount = &mount_config,
        .host = 0,
        .slot = 0,
    };

    if (bsp_sdcard_sdspi_mount(&sd_cfg) != ESP_OK) {
        ESP_LOGE(tag.c_str(), "Error mounting SD card -> Map display disabled!");
        sd_card = false;
    }
    else {
        ESP_LOGI(tag.c_str(), "SD card successfully mounted at %s!", BSP_SD_MOUNT_POINT);
        sd_card = true;
    }

    ESP_LOGI(tag.c_str(), "Configure AXP2101 PMU");

    /* Configure the I2C Master Bus */
    ESP_LOGI(tag.c_str(), "I2cMaster");
    // set i2c_master_bus_handle from already initialized i2c_master_bus
    i2c = new I2cMaster(std::string("I2C Master Bus"), bsp_i2c_get_handle());

    // Initialize the PMU hardware configuration
    #if CONFIG_BSP_PMU_AXP2101
    ESP_LOGI(tag.c_str(), "AXP2101 PMU Detected (M5Stack Core2 v1.1)");
    Axp2101Pmu *pmu = &Axp2101Pmu::getInstance();
    pmu->setI2cMaster(i2c);
    pmu->initialize();
    ESP_LOGI(tag.c_str(), "AXP2101 I2C interface successfully established via esp_bsp!");
    #endif

    ESP_LOGI(tag.c_str(), "Configure Display");

    // PSRAM Kapazität abfragen
    size_t psram_size = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);

    if (psram_size > 0) {
        printf("PSRAM successfully activated! Free storage: %d Bytes\n", psram_size);
    } else {
        printf("Error: PSRAM could not be initialised.\n");
    }

    ESP_LOGI(tag.c_str(), "Configure Lc76gReceiver");
    Lc76gReceiver *lc76gReceiver = &Lc76gReceiver::getInstance();

    lc76gReceiver->setUartNum(UART_NUM_2);
    lc76gReceiver->setUartBufferSize(2048);
    lc76gReceiver->setUartTxPin(32);
    lc76gReceiver->setUartRxPin(33);
    lc76gReceiver->setGnssDataRefreshRate(200);
    lc76gReceiver->initialize();

    //bsp_display_start(); // Initialize display and LVGL
    bsp_display_cfg_t cfg = {
        .lvgl_port_cfg = ESP_LVGL_PORT_INIT_CONFIG(),
        /* 1/5 bis 1/4 der Bildschirmfläche (320x240) im schnellen internen DMA-RAM */
        .buffer_size = BSP_LCD_H_RES * 48,
        .double_buffer = true,
        .flags = {
            .buff_dma = true,
            .buff_spiram = false,
        }
    };

    /* Stack für LVGL v9 auf 10 KB erhöhen */
    cfg.lvgl_port_cfg.task_stack = 10240;

    bsp_display_start_with_config(&cfg);

    ESP_LOGI(tag.c_str(), "Axp2101Pmu: Disable Speaker amplifier (ALDO3)");
    pmu->disableSpeakerAmplifier();

    bsp_display_brightness_set(brightness_value);

    bsp_display_lock(0);

    //********************
    // display the TabView
    //********************

    tv = lv_tabview_create(lv_screen_active());
    lv_tabview_set_tab_bar_position(tv, LV_DIR_BOTTOM);
    lv_tabview_set_tab_bar_size(tv, 30);

    t1 = lv_tabview_add_tab(tv, "Cockpit");
    //if (sd_card) {
    t2 = lv_tabview_add_tab(tv, "Map");
    //}
    t3 = lv_tabview_add_tab(tv, "Settings");

    // set padding to 0 in all tabs
    lv_obj_set_style_pad_top(t1, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(t1, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_left(t1, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_right(t1, 0, LV_PART_MAIN);

    //if(sd_card) {
    lv_obj_set_style_pad_top(t2, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(t2, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_left(t2, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_right(t2, 0, LV_PART_MAIN);
    //}

    lv_obj_set_style_pad_top(t3, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(t3, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_left(t3, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_right(t3, 0, LV_PART_MAIN);

    lv_tabview_set_active(tv, active_tab, LV_ANIM_OFF);
    lv_obj_add_event_cb(tv, tabview_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    bsp_display_unlock();

    //***************************
    // display cockpit and/or map
    //***************************

    // Initialize cockpit display
    lv_gnss_cockpit_init(t1);

    if(sd_card) {
        // Initialize map display
        lv_gnss_map_display_init(t2, zoomlevel);
        // set center to Lat=0,0, Lon=0.0 and position marker and arrow
        double lat = std::stof(latitude);
        double lon = std::stof(longitude);
        lv_gnss_map_display_set_center_from_gps(lat, lon);
    }

    // Initialize settings display
    lv_gnss_settings_init(t3, powerOffCb, brightness_value);
    set_brightness(brightness_value);

    // lv_timer to update current values from LC76G in lvgl every 200 ms
    lv_timer_create(my_gnss_lvgl_updater, 200, NULL);

    // lv_timer to update battery values from PMU in lvgl every 30 s
    lv_timer_create(my_pmu_lvgl_updater, 30000, NULL);
}
