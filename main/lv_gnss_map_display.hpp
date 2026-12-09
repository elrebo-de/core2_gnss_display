#ifndef LV_GNSS_MAP_DISPLAY_HPP
#define LV_GNSS_MAP_DISPLAY_HPP

#ifdef __cplusplus
extern "C" {
#endif

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#include "map_tiles.h"
#include "lvgl.h"
#include "esp_log.h"

void lv_gnss_map_display_init(lv_obj_t * parent, uint8_t current_zoomlevel);
void lv_gnss_map_display_set_current_values(int angle, int speed, int altitude, double lat, double lon, const char * xtime);
void lv_gnss_map_display_load_location(double lat, double lon);
void lv_gnss_map_display_set_tile_type(int tile_type, double lat, double lon);
void lv_gnss_map_display_set_zoom(int zoom, double lat, double lon);
void lv_gnss_map_display_set_center_from_gps(double lat, double lon);
void lv_gnss_map_display_cleanup(void);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_GNSS_MAP_DISPLAY_HPP*/
