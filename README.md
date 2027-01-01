# CORE2 GNSS Display

This project uses an M5STACK CORE2 V1.1 SoC together with a Waveshare LC76G GNSS Module to display Satellite data.

![picture](IMG_6242.png "CORE2 GNSS Display Cockpit View")

On the left side of the picture you see the Waveshare LC76G GNSS Module and on the right side the CORE2 V1.1 SoC, which displays the satellite data in the Cockpit tabview.

The Cockpit view shows 

on the right from top to bottom:

* the velocity in km/h
* a compass showing the direction of movement

on the left from top to bottom:

* the altitude im meters above sea level: 408 m asl
* the latitude and longitude in degrees, minutes and seconds: 49°28'12.1908"N and 008°45'21.2669"E
* the latitude and longitude in degrees: 49.47005463 and 008.75590706
* the local date: 13.09.26
* the local time: 14:18:29 CEST
* the nr of satellites: 19

The Map view can be activated by pressing the tab "Map".

![picture](IMG_6246.png "CORE2 GNSS Display Map View")

The Map view shows an OpenStreetMap with a marker at the current location. The map data must be available on the SD card in the CORE2.

![picture](IMG_5951Arrow2.png "Marker with arrow")

The direction of movement is shown with a darkred arrow at the marker position. It is only shown, when the velocity is greater than 2 km/h.

The velocity is shown at the top.

The altitude is shown at the bottom.

The current zoom level is shown in the top left corner.

With the `in` and `out` buttons on the right side the map can be zoomed in and out.

The initial mode for the map is "follow". In this mode, the map is centered to the current GPS location.

![picture](IMG_6247.png "CORE2 GNSS Display Settings View")

When the map is panned, "follow" mode is disabled. Now the map is no more centered to the current GPS location. The marker is removed and an additional button is shown, which can be used to recenter the map to the current GPS location.

The "Settings" view can be activated by pressing the tab "Settings".

![picture](IMG_6248.png "CORE2 GNSS Display Settings View")

Currently a slider ist shown to change the brightness of the display between 15 and 100%

The system can be powered off with the "Off" button at the top left corner.

At the top right a battery and charging indicator is shown.

The Waveshare LC76G GNSS Module receives the satellite signals and as soon as it has enough information it signals the availability on a PPS (puls per second) pin and transmits the data through a UART connection to the SoC.
 
The standard setting of the LC76G is to send one puls per second. The standard baud rate of the UART is 115200 baud.

In this project we transmit commands to the LC76G GNSS module to perform a hot start after boot, to disable unused NMEA sentences (to save bandwidth) and to set the data rate to 5 Hz. We use four lines of the LC76G connector and we can use the Grove port on the CORE2 SoC:

| LC76G GNSS Module | Port A of CORE2 | Connection information        |
|:------------------|:----------------|:------------------------------|
| VCC               | 5V              | 5V                            |
| GND               | G               | Ground                        |
| RX                | G32             | connected to TX line of UART  |
| TX                | G33             | connected to RX line of UART  |

To transmit commands to the LC76G device and receive the GNSS data it uses the component `elrebo-de/lc76g_receiver`. 

To communicate with the power management unit (PMU) of the M5STACK CORE2 V1.1 (an AXP2101 chip) to disable the speaker amplifier and to power off the system it uses the component `elrebo-de/axp2101_pmu`.

To store and retrieve data from non volatile flash storage it uses the component `elrebo-de/generic_nvsflash`.

To set the system date and time to the values from the GNSS device it uses the component `elrebo-de/esp_time_adjust`. 

``` log
I (1296) main_task: Calling app_main()
I (1821) CORE2 GNSS Display: Configure TimeAdjust
I (1822) TimeAdjust: setTimezone: CET-1CEST,M3.5.0,M10.5.0
I (1822) CORE2 GNSS Display: Configure SD card
W (1973) M5Stack: Warning: Long filenames on SD card are disabled in menuconfig!
I (1975) sdspi_transaction: cmd=52, R1 response: command not supported
I (2018) sdspi_transaction: cmd=5, R1 response: command not supported
I (2043) CORE2 GNSS Display: SD card successfully mounted at /sdcard!
I (2043) CORE2 GNSS Display: Configure AXP2101 PMU
I (2043) CORE2 GNSS Display: I2cMaster
I (2044) CORE2 GNSS Display: AXP2101 PMU Detected (M5Stack Core2 v1.1)
I (2046) CORE2 GNSS Display: AXP2101 I2C interface successfully established via esp_bsp!
I (2047) CORE2 GNSS Display: Configure Display
PSRAM successfully activated! Free storage: 4187696 Bytes
I (2049) CORE2 GNSS Display: Configure Lc76gReceiver
I (2051) Lc76gReceiver: setUartNum: 2
I (2051) Lc76gReceiver: setUartBufferSize: 2048
I (2053) Lc76gReceiver: setUartTxPin: 32
I (2053) Lc76gReceiver: setUartRxPin: 33
I (2054) Lc76gReceiver: setGnssRefreshRate: 200
I (2055) Lc76gReceiver: initialize: Configure GenericUart gnssUart
I (2057) gnssUart: constructor with readCb, internal rx_task_for_pattern_detection and pattern detection
I (2060) uart: queue free spaces: 20
I (2061) gnssUart: Starting RX task for pattern detection ...
I (2061) gnssUart: Tag: gnssUart
I (2062) gnssUart: UartNum: 2
I (2063) gnssUart: UartBufferSize: 2048
I (2064) gnssUart: Command written: $PAIR004*3E

I (2315) gnssUart: Command written: $PAIR062,0,1*3F

I (2415) gnssUart: Command written: $PAIR062,4,1*3B

I (2515) gnssUart: Command written: $PAIR062,5,1*3A

I (2615) gnssUart: Command written: $PAIR062,1,0*3F

I (2715) gnssUart: Command written: $PAIR062,2,0*3C

I (2815) gnssUart: Command written: $PAIR062,3,0*3D

I (2915) gnssUart: Command written: $PAIR050,200*21

I (3015) LVGL: Starting LVGL task
I (3048) M5Stack: Install panel IO
I (3049) M5Stack: Install LCD driver
I (3049) ili9341: LCD panel create success, version: 2.1.0
I (3216) CORE2 GNSS Display: Axp2101Pmu: Disable Speaker amplifier (ALDO3)
I (3217) M5Stack: Setting LCD backlight: 30%
I (3312) map_tile_cache: Cache ready: 12 slots (1536 KB) from /sdcard//tiles1
I (3320) map_tile_cache: /sdcard/tiles1 holds 9 zoom level(s): z9 to z17
I (3320) lv_gnss_map_display: Card holds z9 to z17
I (3342) lv_gnss_map_display: Map display initialized
I (3374) lv_gnss_map_display: Location set to GPS coordinates: latitude 49.470047, longitude 8.755940
I (3479) main_task: Returned from app_main()
W (3566) map_tile_cache: Tile not on card: /sdcard//tiles1/16/32767/32767.bin
I (3678) TimeAdjust: adjustTime: Local time: 01.01.2027 20:07:09 CET
I (3688) lv_gnss_map_display: Time: 20:07, Latitude: 49.470074, Longitude: 8.755939, Altitude: 403, Speed: 2  
W (3778) map_tile_cache: Tile not on card: /sdcard//tiles1/16/32768/32767.bin
I (3883) lv_gnss_map_display: Time: 20:07, Latitude: 49.470074, Longitude: 8.755939, Altitude: 403, Speed: 2  
W (3985) map_tile_cache: Tile not on card: /sdcard//tiles1/16/32767/32768.bin
I (4083) lv_gnss_map_display: Time: 20:07, Latitude: 49.470074, Longitude: 8.755939, Altitude: 403, Speed: 2  
W (4196) map_tile_cache: Tile not on card: /sdcard//tiles1/16/32768/32768.bin (further misses logged at DEBUG)
I (4282) lv_gnss_map_display: Time: 20:07, Latitude: 49.470074, Longitude: 8.755939, Altitude: 403, Speed: 2  
I (4486) lv_gnss_map_display: Time: 20:07, Latitude: 49.470074, Longitude: 8.755939, Altitude: 403, Speed: 2  
I (4716) lv_gnss_map_display: Time: 20:07, Latitude: 49.470074, Longitude: 8.755939, Altitude: 403, Speed: 2  
I (4921) lv_gnss_map_display: Time: 20:07, Latitude: 49.470074, Longitude: 8.755939, Altitude: 403, Speed: 2  
I (5121) lv_gnss_map_display: Time: 20:07, Latitude: 49.470074, Longitude: 8.755939, Altitude: 403, Speed: 2  
...
I (32789) lv_gnss_map_display: Time: 20:07, Latitude: 49.470066, Longitude: 8.755965, Altitude: 401, Speed: 0  
I (32988) lv_gnss_map_display: Time: 20:07, Latitude: 49.470066, Longitude: 8.755967, Altitude: 400, Speed: 0  
I (33188) lv_gnss_map_display: Time: 20:07, Latitude: 49.470066, Longitude: 8.755968, Altitude: 400, Speed: 0  
I (33388) lv_gnss_map_display: Time: 20:07, Latitude: 49.470066, Longitude: 8.755969, Altitude: 400, Speed: 0  
I (33476) CORE2 GNSS Display: 01.01.27 20:07:38 Battery Voltage: 4158 mV, Charge State: Discharging(4) (100 %)
I (33477) CORE2 GNSS Display: heap 222 KB internal / 2543 KB PSRAM
I (33588) lv_gnss_map_display: Time: 20:07, Latitude: 49.470066, Longitude: 8.755964, Altitude: 400, Speed: 0  
I (33788) lv_gnss_map_display: Time: 20:07, Latitude: 49.470066, Longitude: 8.755960, Altitude: 399, Speed: 0  
```

# Known problems

* There are UART FIFO buffer overflows. Possible solution: run LC76G UART on core 1 and use IRAM.

# Next steps

Done: Strictly separate the data gathering from the lvgl rendering.

* Done: Data gathering should be event driven or timer driven.
* Done: The rendering of the gathered data should be driven by LVGL timer tasks.

## Cockpit view

## Map view

* Done: Switch map_tiles functionality to the new version 2.0.
* Done: Implement mode where the display does not follow the GPS signal and a button to re-focus (see new map_tiles functionality).

## Settings view

* Implement a "record" function to record a route on the SD card.
