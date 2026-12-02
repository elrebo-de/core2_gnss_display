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

#include "lv_gnss_cockpit.h" // cockpit components
#include "lv_gnss_settings.h" // settings components
#include "basic_map_display.hpp" // map components

#include "generic_button.hpp"
#include "generic_uart.hpp"
GenericUart *gnssUart; // pointer to GenericUart class

std::string allMessages;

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

extern "C" void my_timer(lv_timer_t * timer)
{
    ESP_LOGD(tag.c_str(), "Callback for reading data from LC76G GNSS receiver called!");

    /* Use the user_data */
    std::string *allMessages = (std::string *)lv_timer_get_user_data(timer);
    ESP_LOGD(tag.c_str(), "my_timer called with user data (length=%d):\n%s", allMessages->length(), allMessages->c_str());

    int i;

    int angle = 0;
    int speed = 0;
    int altitude = 0;
    std::string latitudeDeg;
    std::string longitudeDeg;
    std::string latitudeDegMin;
    std::string longitudeDegMin;
    std::string latitudeDegMinSec;
    std::string longitudeDegMinSec;
    int nrOfSats = 0;

    if (allMessages->length() > 0) {
        // parse message $PAIR001
        {
            std::size_t position = allMessages->find("$PAIR001");
            if(position != std::string::npos) {
                std::stringstream pair010(allMessages->substr(position));

                std::string segment;
                std::getline(pair010, segment);

                ESP_LOGI(tag.c_str(), "%s", segment.c_str());
            }
        }

        // parse message $GNVTG
        std::size_t position = allMessages->find("$GNVTG");
        if(position != std::string::npos) {
            std::stringstream gnvtg(allMessages->substr(position));

            std::string segment;
            std::vector<std::string> seglist;

            i = 0;
            while(std::getline(gnvtg, segment, ','))
            {
               i++;
               seglist.push_back(segment);

               if(i>7) break;
            }

            std::string trueTrackAngle(seglist[1]);
            std::string magneticTrackAngle(seglist[3]);
            std::string speedOverGroundKnots(seglist[5]);
            std::string speedOverGroundKilometers(seglist[7]);

            // print data
            ESP_LOGD(tag.c_str(),
                     "$GNVTG\n TrueTrackAngle: %s,\n MagneticTrackAngle: %s,\n SpeedOverGround(Knots): %s,\n SpeedOverGround(km/h): %s",
                     trueTrackAngle.c_str(),
                     magneticTrackAngle.c_str(),
                     speedOverGroundKnots.c_str(),
                     speedOverGroundKilometers.c_str());

            // verwende trueTrackAngle im scale widget (Compass)
            if(trueTrackAngle.length() > 0) {
                angle = std::stoi(trueTrackAngle);

            }
            // verwende speedOverGroundKilometers im label widget (tacho)
            if(speedOverGroundKilometers.length() > 0) {
                speed = std::stoi(speedOverGroundKilometers);
            }
            ESP_LOGD(tag.c_str(), "GNVTG: speed: %d, angle: %d", speed, angle);
        }

        // parse message $GNRMC
        position = allMessages->find("$GNRMC");
        if(position != std::string::npos) {
            std::stringstream gnrmc(allMessages->substr(position));

            std::string segment;
            std::vector<std::string> seglist;

            i = 0;
            while(std::getline(gnrmc, segment, ','))
            {
               i++;
               seglist.push_back(segment);

               if(i>11) break;
            }

            std::string time(seglist[1]);
            std::string validity(seglist[2]);
            std::string latitude(seglist[3].append(",").append(seglist[4]));
            std::string longitude(seglist[5].append(",").append(seglist[6]));
            std::string speedOverGroundKnots(seglist[7]);
            std::string trueTrackAngle(seglist[8]);
            std::string date(seglist[9]);
            std::string variation(seglist[10].append(",").append(seglist[11]));

            if(validity == std::string("A")) {
                // print data
                ESP_LOGD(tag.c_str(),
                         "$GNRMC\n Time: %s,\n Validity: %s,\n Latitude: %s,\n Longitude: %s,\n SpeedOverGround(Knots): %s,\n TrueTrackAngle: %s,\n Date: %s,\n Variation: %s",
                         time.c_str(),
                         validity.c_str(),
                         latitude.c_str(),
                         longitude.c_str(),
                         speedOverGroundKnots.c_str(),
                         trueTrackAngle.c_str(),
                         date.c_str(),
                         variation.c_str());
                // verwende latitude im label widget breite (latitude)
                // format is: ddmm.ffffff,{N|S}
                if(latitude.length() >= 13) {
                    latitudeDegMin = latitude.substr(0,2).append("°").append(latitude.substr(2,9)).append("'").append(latitude.substr(12,1));
                    float floatDeg = std::stof(latitude.substr(0,2)) + std::stof(latitude.substr(2,9)) / 60;
                    char deg[20];
                    sprintf(deg, "%011.8f", floatDeg);
                    if(0 == latitude.substr(12,1).compare("S")) strcpy(deg, std::string("-").append(deg).c_str());
                    latitudeDeg = std::string(deg);
                    float sec = std::stof(latitude.substr(4,7)) * 60;
                    char degMinSec[20];
                    sprintf(degMinSec, "%s°%s'%7.4f\"%s", latitude.substr(0,2).c_str(), latitude.substr(2,2).c_str(), sec, latitude.substr(12,1).c_str());
                    latitudeDegMinSec = std::string(degMinSec);
                    ESP_LOGD(tag.c_str(), "Deg: %s, Min: %s, Sec: %7.4f, LatitudeDegMinSec: %s, LatitudeDegMin: %s, LatitudeDeg: %s", latitude.substr(0,2).c_str(), latitude.substr(2,2).c_str(), sec, latitudeDegMinSec.c_str(), latitudeDegMin.c_str(), latitudeDeg.c_str());
                }
                // verwende longitude im label widget laenge (longitude)
                // format is: dddmm.ffffff,{W|E}
                if(longitude.length() >= 14) {
                    longitudeDegMin = longitude.substr(0,3).append("°").append(longitude.substr(3,9)).append("'").append(longitude.substr(13,1));
                    float floatDeg = std::stof(longitude.substr(0,3)) + std::stof(longitude.substr(3,9)) / 60;
                    char deg[20];
                    sprintf(deg, "%012.8f", floatDeg);
                    if(0 == longitude.substr(13,1).compare("W")) strcpy(deg, std::string("-").append(deg).c_str());
                    longitudeDeg = std::string(deg);
                    float sec = std::stof(longitude.substr(5,7)) * 60;
                    char degMinSec[20];
                    sprintf(degMinSec,"%s°%s'%7.4f\"%s", longitude.substr(0,3).c_str(), longitude.substr(3,2).c_str(), sec, longitude.substr(13,1).c_str());
                    longitudeDegMinSec = std::string(degMinSec);
                    ESP_LOGD(tag.c_str(), "Deg: %s, Min: %s, Sec: %7.4f, LongitudeDegMinSec: %s, LongitudeDegMin: %s, LongitudeDeg: %s", longitude.substr(0,3).c_str(), longitude.substr(3,2).c_str(), sec, longitudeDegMinSec.c_str(), longitudeDegMin.c_str(), longitudeDeg.c_str());
                }
                // verwende time im label widget uhrzeit (time)
                if(time.length() >= 6) {
                    xtime = time.substr(0,2).append(":").append(time.substr(2,2)).append(":").append(time.substr(4,2));
                }
                // verwende date im label widget datum (date)
                if(date.length() >= 6) {
                    xdate = date.substr(0,2).append(".").append(date.substr(2,2)).append(".").append(date.substr(4,2));
                }
                ESP_LOGD(tag.c_str(), "GNRMC: latDegMinSec: %s, latDeg: %s, lonDegMinSec: %s, lonDeg: %s, date: %s, time: %s", latitudeDegMinSec.c_str(), latitudeDeg.c_str(), longitudeDegMinSec.c_str(), longitudeDeg.c_str(), xdate.c_str(), xtime.c_str());
            }
            else {
                ESP_LOGD(tag.c_str(),"$GNRMC not valid!");
            }
        }

        // parse message $GNGGA
        position = allMessages->find("$GNGGA");
        if(position != std::string::npos) {
            std::stringstream gngga(allMessages->substr(position));

            std::string segment;
            std::vector<std::string> seglist;

            i = 0;
            while(std::getline(gngga, segment, ','))
            {
               i++;
               seglist.push_back(segment);

               if(i>11) break;
            }

            std::string time(seglist[1]);
            std::string latitude(seglist[2].append(",").append(seglist[3]));
            std::string longitude(seglist[4].append(",").append(seglist[5]));
            std::string quality(seglist[6]);
            std::string numberOfSatellites(seglist[7]);
            std::string hdop(seglist[8]);
            std::string orthometricHeight(seglist[9]);
            std::string geoidSeparation(seglist[11]);

            // print data
            ESP_LOGD(tag.c_str(),
                     "$GNGGA\n Time: %s,\n Latitude: %s,\n Longitude: %s,\n Quality: %s,\n NrOfSatellites: %s,\n HDOP: %s,\n OrthometricHeight: %s,\n GeoidSeparation: %s",
                     time.c_str(),
                     latitude.c_str(),
                     longitude.c_str(),
                     quality.c_str(),
                     numberOfSatellites.c_str(),
                     hdop.c_str(),
                     orthometricHeight.c_str(),
                     geoidSeparation.c_str());

            // verwende orthometricHeight im label widget hoehe (altitude)
            if(orthometricHeight.length() > 0) {
                altitude = std::stoi(orthometricHeight);
            }
            // verwende nrOfSatellites im label widget anzSat (nrOfSats)
            if(numberOfSatellites.length() > 0) {
                nrOfSats = std::stoi(numberOfSatellites);
            }
            ESP_LOGD(tag.c_str(), "GNGGA: alt: %d, nrOfSats: %d", altitude, nrOfSats);
        }

        // 2. Das automatische Vormerken von Änderungen stoppen (Freeze)
//*******        bsp_display_lock(0);
//*******        lv_display_t *disp = lv_display_get_default();
//*******        lv_display_enable_invalidation(disp, false);
//*******        bsp_display_unlock();

        // increment gnssTimeCounter
        gnssTimeCounter++;
        ESP_LOGD(tag.c_str(), "gnssTimeCounter = %lu", gnssTimeCounter);

        // set current timestamp
        TimeAdjust* timeAdjust = &TimeAdjust::getInstance();
        bool isSynchronized = timeAdjust->isSynchronized();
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
        lv_gnss_cockpit_set_current_values(angle, speed, altitude, latitudeDegMinSec.c_str(), latitudeDeg.c_str(), longitudeDegMinSec.c_str(), longitudeDeg.c_str(), xdate_tz.c_str(), xtime_tz.c_str(), nrOfSats);

        // 2. Das automatische Vormerken von Änderungen stoppen (Freeze)
        bsp_display_lock(0);
        lv_display_t *disp = lv_display_get_default();
        lv_display_enable_invalidation(disp, false);
        bsp_display_unlock();

        // set marker position, angle and speed and altitude in map
        if(sd_card) {
            double lat = 0.0;
            double lon = 0.0;
            if(latitudeDeg.length() > 7 && longitudeDeg.length() > 7) {
                {
                    // set current values of lat, lon in nvsFlash
                    GenericNvsFlash nvsGnss(std::string("nvsGnss"), std::string("gnss"), NVS_READWRITE);
                    nvsGnss.SetStr("latitude", latitudeDeg);
                    nvsGnss.SetStr("longitude", longitudeDeg);
                }
                lat = std::stof(latitudeDeg);
                lon = std::stof(longitudeDeg);
            }
            map_display_set_current_values(angle, speed, altitude, lat, lon, xtime_tz.substr(0,5).c_str());
        }

        // 3. Invalidation wieder erlauben
        bsp_display_lock(0);
        lv_display_enable_invalidation(disp, true);
        // 4. Einmalig manuell das Neuzeichnen aller geänderten Bereiche erzwingen
        lv_refr_now(disp);
        bsp_display_unlock();

    }
}

extern "C" void rx_task(void *arg)
{
    GenericUart* uart = (GenericUart *) arg;
    uart_event_t event;

    while (1) {
        // Wait for UART events with timeout to allow task yielding
        if (xQueueReceive(uart->getUartQueue(), (void *)&event, pdMS_TO_TICKS(100))) {
            switch (event.type) {
                case UART_DATA:
                {
                    if(event.timeout_flag) {
                        // read received data into allMessages
                        allMessages = uart->readString(100);
                }
                    break;
                }

                case UART_FIFO_OVF:
                    ESP_LOGW(uart->getTag().c_str(), "UART FIFO overflow");
                    uart_flush_input(uart->getUartNum());
                    xQueueReset(uart->getUartQueue());
                    break;

                case UART_BUFFER_FULL:
                    ESP_LOGW(uart->getTag().c_str(), "UART ring buffer full");
                    uart_flush_input(uart->getUartNum());
                    xQueueReset(uart->getUartQueue());
                    break;

                default:
                    break;
            }
        }
        // Yield to other tasks periodically
        taskYIELD();
    }
    vTaskDelete(NULL);
}

// Callback-Funktion für den PowerOff Button click
extern "C" void powerOffCb(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_CLICKED) {
        ESP_LOGI(tag.c_str(), "PowerOff button clicked!");

        ESP_LOGI(tag.c_str(), "Power Off!");
        // wait a moment ...
        vTaskDelay(500 / portTICK_PERIOD_MS); // delay 0.5 seconds

        // AXP2101: VBUS trennen und PowerOff
        I2cDevice *device = i2c->GetDevice("AXP2101");
        // disconnectVbus
        uint8_t disconnectVbus[2] = {0x18, 0x0f};
        ESP_ERROR_CHECK(device->Write(disconnectVbus, 2));
        vTaskDelay(100 / portTICK_PERIOD_MS); // delay 0.1 seconds
        // powerOff
        uint8_t powerOff[2] = {0x10, 0x31};
        ESP_ERROR_CHECK(device->Write(powerOff, 2));
    }
}

// Callback-Funktion für den Brightness slider release
extern "C" void brightnessSliderCb(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_RELEASED) {
        lv_obj_t * slider = lv_event_get_target_obj(e);
        brightness_value = lv_slider_get_value(slider);

        bsp_display_brightness_set(brightness_value);

        GenericNvsFlash nvsGnss(std::string("nvsGnss"), std::string("gnss"), NVS_READWRITE);
        nvsGnss.SetU32("brightness", brightness_value);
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

extern "C" void tabview_event_cb(lv_event_t * e)
{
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

extern "C" void app_main(void)
{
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

    // 1. Initialize the PMU hardware configuration
    // This auto-configures the AXP2101 ADC for battery current and voltage monitoring
    #if CONFIG_BSP_PMU_AXP2101
    ESP_LOGI(tag.c_str(), "AXP2101 PMU Detected (M5Stack Core2 v1.1)");
    #endif

    /* Configure the I2C Master Bus */
    ESP_LOGI(tag.c_str(), "I2cMaster");
    // set i2c_master_bus_handle from already initialized i2c_master_bus
    i2c = new I2cMaster(std::string("I2C Master Bus"), bsp_i2c_get_handle());

    #if CONFIG_BSP_PMU_AXP2101
    // Add the AXP2101 PMU device
    ESP_LOGI(tag.c_str(), "I2cDevice AXP2101 PMU");
    i2c->AddDevice(new I2cDevice(
        std::string("AXP2101 PMU"), // tag
        std::string("AXP2101"), // deviceName
        (i2c_addr_bit_len_t) I2C_ADDR_BIT_LEN_7, // devAddrLength
        (uint16_t) 0x34, // deviceAddress of AXP2101 PMU
        (uint32_t) 400000 // sclSpeedHz
        )
    );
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

    ESP_LOGI(tag.c_str(), "Configure GenericUart gnssUart");

    // set UART configuration
    const uart_port_t uart_num = UART_NUM_2;
    uint32_t uart_buffer_size = 2048;

    uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .rx_flow_ctrl_thresh = 0,
#if ESP_IDF_VERSION_MAJOR == 6
        .rx_glitch_filt_thresh = 0,
#endif
        .source_clk = UART_SCLK_DEFAULT,
        .flags = {
           .allow_pd = 0,
           .backup_before_sleep = 0,
        },
    };
    // we use the TX pin to set the data frequency to 5 Hz

    // M5STACK CORE2 V1.1
    const int uart_tx_pin = 32;
    const int uart_rx_pin = 33;

    gnssUart = new GenericUart(
                 "gnssUart",
                 uart_num,
                 &uart_config,
                 uart_tx_pin,
                 uart_rx_pin,
                 uart_buffer_size,
                 rx_task);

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

    // Disable Speaker amplifier in PMU (to stop noise from speaker)
    {
        I2cDevice * pmu = i2c->GetDevice("AXP2101");
        ESP_LOGI(tag.c_str(), "I2cDevice AXP2101: Disable Speaker amplifier (ALDO3)");
        // ** Disable speaker amplifier **
        // Read current LDO enable register (0x90) so LCD/Touch rails stay untouched
        uint8_t reg_val = pmu->ReadRegister(0x90);
        ESP_LOGI(tag.c_str(), "%x", reg_val);
        // Clear bit 2 to turn off ALDO3 (speaker amplifier enable)
        reg_val &= ~(1 << 2);
        ESP_LOGI(tag.c_str(), "%x", reg_val);
        ESP_ERROR_CHECK(pmu->WriteRegister(0x90, reg_val));
    }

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
        map_display_init(t2, zoomlevel);
        // set center to Lat=0,0, Lon=0.0 and position marker and arrow
        double lat = std::stof(latitude);
        double lon = std::stof(longitude);
        map_display_set_center_from_gps(lat, lon);
    }

    // Initialize settings display
    lv_gnss_settings_init(t3, powerOffCb, brightnessSliderCb, brightness_value);
    set_brightness(brightness_value);

    // read LC76G data at 5 Hz rate
    lv_timer_t * timer = lv_timer_create(my_timer, 200, (void *)&allMessages);

    // send PAIR command hot start (using all available data)
    ESP_ERROR_CHECK(gnssUart->writeString("$PAIR004*3E\r\n"));
    vTaskDelay(250 / portTICK_PERIOD_MS); // delay 250 ms

    // send PAIR command to disable GLL records
    ESP_ERROR_CHECK(gnssUart->writeString("$PAIR062,1,0*3F\r\n"));
    vTaskDelay(10 / portTICK_PERIOD_MS); // delay 10 ms

    // send PAIR command to disable GSA records
    ESP_ERROR_CHECK(gnssUart->writeString("$PAIR062,2,0*3C\r\n"));
    vTaskDelay(10 / portTICK_PERIOD_MS); // delay 10 ms


    // send PAIR command to disable GSV records
    ESP_ERROR_CHECK(gnssUart->writeString("$PAIR062,3,0*3D\r\n"));
    vTaskDelay(10 / portTICK_PERIOD_MS); // delay 10 ms

    // send PAIR command to set 5Hz update rate
    ESP_ERROR_CHECK(gnssUart->writeString("$PAIR050,200*21\r\n"));
    vTaskDelay(10 / portTICK_PERIOD_MS); // delay 10 ms

    // alternative: send PAIR command to set 1Hz update rate
    //ESP_ERROR_CHECK(gnssUart->writeString("$PAIR050,1000*12\r\n"));
    //vTaskDelay(10 / portTICK_PERIOD_MS); // delay 10 ms

    // log charging state every 30 seconds
    /*
        I2cDevice *device = i2c->GetDevice("AXP2101");

        uint8_t msb = device->ReadRegister(0x34);
        uint8_t lsb = device->ReadRegister(0x35);

        uint16_t battery_voltage_mv = (msb << 8) | (lsb);

        uint8_t battery_percentage = device->ReadRegister(0xA4); // Value directly represents %

        uint8_t status_reg = device->ReadRegister(0x01);
        uint8_t charge_status = status_reg & 0x07;

        // It is actively charging if the status state is between 0 and 3
        bool is_charging = (charge_status <= 3);

        ESP_LOGI(tag.c_str(), "%s %s Battery Voltage: %d mV, Charge State: %s(%d) (%d %%)", xdate_tz.c_str(), xtime_tz.c_str(),
        battery_voltage_mv, is_charging ? "Charging" : "Discharging", charge_status, battery_percentage);

        ESP_LOGI(tag.c_str(), "heap %u KB internal / %u KB PSRAM",
                 (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                 (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));

        lv_gnss_settings_set_battery_values(battery_percentage, is_charging);

        vTaskDelay(30000 / portTICK_PERIOD_MS); // delay 30 seconds
    }
    */
}
