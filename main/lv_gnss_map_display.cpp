#include "lv_gnss_map_display.hpp"

#include "generic_nvsflash.hpp"

#include "bsp/esp-bsp.h"

static std::string tag("lv_gnss_map_display");

LV_IMAGE_DECLARE(arrow_up_11_20_a);
LV_FONT_DECLARE(my_montserrat_14);

static double currentLatPosition = 0.;
static double currentLonPosition = 0.;

// LVGL object for route
static map_route_handle_t s_route;

// LVGL object for map
static lv_obj_t *s_map;

static lv_obj_t* marker = NULL;

static lv_obj_t * copyright = NULL;
static lv_obj_t * plusButton = NULL;
static lv_obj_t * minusButton = NULL;

static lv_obj_t * reCenterButton = NULL;

static lv_obj_t * tacho = NULL;
static lv_obj_t * hoehe = NULL;
static lv_obj_t * arrow = NULL;
static lv_obj_t * time = NULL;
static lv_obj_t * zoomlevel = NULL;

static lv_style_t style_plusActive;
static lv_style_t style_minusActive;
static lv_style_t style_reCenterActive;
// Style für ganz große Schrift erstellen
static lv_style_t style_very_large;
// Style für große Schrift erstellen
static lv_style_t style_large;

// Callback function for mapDrag event disabling follow mode
void reCenterButtonCb(lv_event_t * e);
void mapDragCb(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_VALUE_CHANGED && !map_view_get_follow(s_map)) {
        ESP_LOGI(tag.c_str(), "Map dragged!");
        map_view_set_follow(s_map, false);
        ESP_LOGI(tag.c_str(), "-> follow disabled!");
        // reCenter button
        if(reCenterButton == NULL) {
            reCenterButton = lv_btn_create(lv_obj_get_parent(s_map));
            lv_obj_set_pos(reCenterButton, 270, 80);
            lv_obj_set_size(reCenterButton, 40, 40);

            // Event-Callback an den Button hängen
            lv_obj_add_event_cb(reCenterButton, reCenterButtonCb, LV_EVENT_ALL, NULL);

            // Text auf dem Button platzieren
            lv_obj_t * label = lv_label_create(reCenterButton);
            lv_label_set_text(label, "o");
            lv_obj_center(label);

            lv_style_init(&style_reCenterActive);
            // Grüne Hintergrundfarbe, wenn der Schalter "EIN" ist
            lv_style_set_bg_color(&style_reCenterActive, lv_palette_main(LV_PALETTE_GREEN));
            // Style explizit für den PRESSED-Zustand zuweisen
            lv_obj_add_style(plusButton, &style_reCenterActive, LV_STATE_PRESSED);
        }
    }
}

// Callback function for reCenter Button click
void reCenterButtonCb(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_CLICKED) {
        ESP_LOGI(tag.c_str(), "reCenterButton clicked!");
        map_view_set_follow(s_map, true);

        if (reCenterButton) {
            lv_obj_delete(reCenterButton);
            reCenterButton = NULL;
        }
    }
}

// Callback function for Plus Button click
void plusButtonCb(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_CLICKED) {
        ESP_LOGI(tag.c_str(), "PlusButton clicked!");

        int new_zoom = map_view_get_zoom(s_map) + 1;
        lv_label_set_text_fmt(zoomlevel, "%2d", new_zoom);
        {
            // set current value of zoomlevel in nvsFlash
            GenericNvsFlash nvsGnss(std::string("nvsGnss"), std::string("gnss"), NVS_READWRITE);
            nvsGnss.SetU8("zoomlevel", new_zoom);
        }

        ESP_LOGI(tag.c_str(), "Zoom in!");
        map_view_zoom_in(s_map);
    }
}

void minusButtonCb(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code == LV_EVENT_CLICKED) {
        ESP_LOGI(tag.c_str(), "MinusButton clicked!");

        int new_zoom = map_view_get_zoom(s_map) - 1;
        lv_label_set_text_fmt(zoomlevel, "%2d", new_zoom);
        {
            // set current value of zoomlevel in nvsFlash
            GenericNvsFlash nvsGnss(std::string("nvsGnss"), std::string("gnss"), NVS_READWRITE);
            nvsGnss.SetU8("zoomlevel", new_zoom);
        }

        ESP_LOGI(tag.c_str(), "Zoom out!");
        map_view_zoom_out(s_map);
    }
}

/**
 * @brief Initialize the map display
 */
void lv_gnss_map_display_init(lv_obj_t * parent, uint8_t current_zoomlevel)
{
    bsp_display_lock(0);

    s_map = map_view_create(parent);
    if (!s_map) {
        bsp_display_unlock();
        return;
    }
    lv_obj_set_size(s_map, /* size_px */ 320, /* size_px */ 210);
    lv_obj_center(s_map);

    // mapDragEvent-Callback an die Map hängen
    lv_obj_add_event_cb(s_map, mapDragCb, LV_EVENT_VALUE_CHANGED, NULL);

    if (!map_view_set_tile_source(s_map, "/sdcard", "/tiles1", 12, true)) {
        ESP_LOGE(tag.c_str(), "No tile cache at %s/%s", "/sdcard", "/tiles1");
        return;
    }

    /* Clamp the view to what the card actually holds. A corridor download
     * covers a few zoom levels and nothing else, and asking for another one is
     * not an error anywhere in the stack - it just draws placeholders, which
     * looks like a broken map rather than a missing download. */
    int card_min = 0, card_max = 0;
    if (map_tile_cache_probe_zooms("/sdcard", "tiles1", &card_min, &card_max) > 0) {
        ESP_LOGI(tag.c_str(), "Card holds z%d to z%d", card_min, card_max);
        map_view_set_zoom_range(s_map, card_min, card_max);
        map_view_set_zoom(s_map, 16);
    }

    // initialize follow = true
    map_view_set_follow(s_map, true);

    // + button
    if(plusButton == NULL) {
        plusButton = lv_btn_create(parent);
        lv_obj_set_pos(plusButton, 270, 10);
        lv_obj_set_size(plusButton, 40, 40);

        // Event-Callback an den Button hängen
        lv_obj_add_event_cb(plusButton, plusButtonCb, LV_EVENT_ALL, NULL);

        // Text auf dem Button platzieren
        lv_obj_t * label = lv_label_create(plusButton);
        lv_label_set_text(label, "in");
        lv_obj_center(label);

        lv_style_init(&style_plusActive);
        // Grüne Hintergrundfarbe, wenn der Schalter "EIN" ist
        lv_style_set_bg_color(&style_plusActive, lv_palette_main(LV_PALETTE_GREEN));
        // Style explizit für den PRESSED-Zustand zuweisen
        lv_obj_add_style(plusButton, &style_plusActive, LV_STATE_PRESSED);

    }

    // - button
    if(minusButton == NULL) {
        minusButton = lv_btn_create(parent);
        lv_obj_set_pos(minusButton, 270, 150);
        lv_obj_set_size(minusButton, 40, 40);

        // Event-Callback an den Button hängen
        lv_obj_add_event_cb(minusButton, minusButtonCb, LV_EVENT_ALL, NULL);

        // Text auf dem Button platzieren
        lv_obj_t * label = lv_label_create(minusButton);
        lv_label_set_text(label, "out");
        lv_obj_center(label);

        lv_style_init(&style_minusActive);
        // Grüne Hintergrundfarbe, wenn der Schalter "EIN" ist
        lv_style_set_bg_color(&style_minusActive, lv_palette_main(LV_PALETTE_GREEN));
        // Style explizit für den PRESSED-Zustand zuweisen
        lv_obj_add_style(minusButton, &style_minusActive, LV_STATE_PRESSED);
    }

    // Copyright notice
    uint32_t width = 320;
    uint32_t height = 210;
    if(copyright == NULL) {
        copyright = lv_label_create(parent);
        lv_obj_set_width(copyright, width);
        lv_obj_set_height(copyright, 15);
        lv_obj_set_style_text_font(copyright, &my_montserrat_14, 0);
        lv_label_set_text(copyright, "© OpenStreetMap Contributors ");
        lv_obj_set_style_text_align(copyright, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_pos(copyright, 0, height - 15);
    }

    if(!tacho) {
        // Tacho mit Geschwindigkeit
        // Style für ganz große Schrift erstellen
        lv_style_init(&style_very_large);

        // Eingebaute 48px-Schriftart zuweisen (Standard ist meist 14px)
        lv_style_set_text_font(&style_very_large, &lv_font_montserrat_48);

        tacho = lv_label_create(parent);
        lv_obj_add_style(tacho, &style_very_large, LV_PART_MAIN);
        lv_obj_set_width(tacho, 250);
        lv_obj_set_height(tacho, 50);
        // x: 0 + Rand
        // y: Bildschirmhöhe - Schrifthöhe - Rand
        //lv_obj_set_pos(tacho, 10, 240-48-10); // V1.0.0
        lv_obj_set_pos(tacho, 10, 5); // V1.0.1
        lv_label_set_text_fmt(tacho, "%3d km/h", 0);
        lv_obj_set_style_text_align(tacho, LV_TEXT_ALIGN_RIGHT, 0);
    }

    if(!hoehe) {
        // Meereshöhe
        // Style für große Schrift erstellen
        lv_style_init(&style_large);

        // Eingebaute 24px-Schriftart zuweisen (Standard ist meist 14px)
        lv_style_set_text_font(&style_large, &lv_font_montserrat_24);

        hoehe = lv_label_create(parent);
        lv_obj_add_style(hoehe, &style_large, LV_PART_MAIN);
        lv_obj_set_width(hoehe, 250);
        lv_obj_set_height(hoehe, 30);
        // x: 0 + Rand
        // y: 0 + Rand
        lv_obj_set_pos(hoehe, 10, 165);
        lv_label_set_text_fmt(hoehe, "%3d m asl", 0);
        lv_obj_set_style_text_align(hoehe, LV_TEXT_ALIGN_RIGHT, 0);
    }

    if(!time) {
        // Uhrzeit
        // Style für große Schrift erstellen
        //lv_style_init(&style_large);

        // Eingebaute 24px-Schriftart zuweisen (Standard ist meist 14px)
        //lv_style_set_text_font(&style_large, &lv_font_montserrat_24);

        time = lv_label_create(parent);
        lv_obj_add_style(time, &style_large, LV_PART_MAIN);
        lv_obj_set_width(time, 300);
        lv_obj_set_height(time, 30);
        // x: 0 + Rand
        // y: 0 + Rand
        lv_obj_set_pos(time, 10, 165);
        lv_label_set_text_fmt(time, "%s", "11:55:00");
        lv_obj_set_style_text_align(time, LV_TEXT_ALIGN_LEFT, 0);
    }

    if(!zoomlevel) {
        // zoom level
        // Style für große Schrift erstellen
        //lv_style_init(&style_large);

        // Eingebaute 24px-Schriftart zuweisen (Standard ist meist 14px)
        //lv_style_set_text_font(&style_large, &lv_font_montserrat_24);

        zoomlevel = lv_label_create(parent);
        lv_obj_add_style(zoomlevel, &style_large, LV_PART_MAIN);
        lv_obj_set_width(zoomlevel, 30);
        lv_obj_set_height(zoomlevel, 30);
        lv_obj_set_pos(zoomlevel, 10, 10);
        lv_label_set_text_fmt(zoomlevel, "%2d", 16);
        lv_obj_set_style_text_align(time, LV_TEXT_ALIGN_LEFT, 0);
    }

    bsp_display_unlock();

    ESP_LOGI(tag.c_str(), "Map display initialized");
}

void lv_gnss_map_display_set_current_values(int angle, int speed, int altitude, double lat, double lon, const char* xtime)
{
    lv_label_set_text_fmt(tacho, "%3d km/h", speed);
    lv_obj_invalidate(tacho);
    lv_label_set_text_fmt(hoehe, "%3d m asl", altitude);
    lv_obj_invalidate(hoehe);
    lv_label_set_text_fmt(time, "%s", xtime);
    lv_obj_invalidate(time);
    lv_label_set_text_fmt(zoomlevel, "%2d", map_view_get_zoom(s_map));
    lv_obj_invalidate(zoomlevel);

    if(lat != 0 && lon != 0 && map_view_get_follow(s_map)) {
        map_view_set_center(s_map, lat, lon);

        if (!marker) {
            marker = lv_obj_create(s_map);
            lv_obj_set_size(marker, 11, 11);
            lv_obj_set_style_bg_color(marker, lv_color_hex(0xFF0000), 0);
            lv_obj_set_style_radius(marker, 5, 0);
            lv_obj_set_style_border_width(marker, 1, 0);
            lv_obj_set_style_border_color(marker, lv_color_hex(0xFFFFFF), 0);

            // set marker object to center
            //lv_obj_set_pos(marker, grid_cols * MAP_TILES_TILE_SIZE / 2 - 5, grid_rows * MAP_TILES_TILE_SIZE / 2 - 5);
            lv_obj_set_pos(marker, 160 - 5, 105 - 5);
        }

        // show arrow only if speed > 2 km/h
        if(!arrow && speed > 2) {
            arrow = lv_image_create(s_map);
            lv_image_set_src(arrow, &arrow_up_11_20_a);

            // 3. Define the widget dimension constraints explicitly
            lv_obj_set_size(arrow, 11, 20);

            // 5. Establish the center pivot point for rotation
            // For a 11x20 icon, the exact center point is (5, 19)
            lv_image_set_pivot(arrow, 5, 19);

            // 4. Set the exact coordinates
            // set marker object to center  minus (11/2, 20)
            //lv_obj_set_pos(arrow, grid_cols * MAP_TILES_TILE_SIZE / 2 - 5, grid_rows * MAP_TILES_TILE_SIZE / 2 - 19);
            lv_obj_set_pos(arrow, 160 - 5, 105 - 19);

            // 6. Set the angle (LVGL v9 uses 0.1-degree precision units)
            // Formula: angle_value = degrees * 10
            // Example: For 45°, pass 450. For 120.5°, pass 1205.
            lv_image_set_rotation(arrow, angle * 10);
        }
        if(arrow && speed < 2) {
            lv_obj_delete(arrow);
            arrow = NULL;
        }
    }
    else {
        if (arrow) {
            lv_obj_delete(arrow);
            arrow = NULL;
        }
        if (marker) {
            lv_obj_delete(marker);
            marker = NULL;
        }
    }
    char buffer [10];
    itoa (angle,buffer,10);
    ESP_LOGI(tag.c_str(), "Time: %s, Latitude: %lf, Longitude: %lf, Altitude: %d, Speed: %d %s %s",
             xtime, lat, lon, altitude, speed, arrow ? ", Angle: " : "", arrow ? buffer : "");
}

/**
 * @brief Set the map tile type and reload tiles
 * 
 * @param tile_type Tile type index (0=street, 1=satellite, 2=terrain, 3=hybrid)
 * @param lat Current latitude
 * @param lon Current longitude
 */
void lv_gnss_map_display_set_tile_type(int tile_type)
{
    bsp_display_lock(0);

    if (!s_map) {
        ESP_LOGE(tag.c_str(), "Map not initialized");
        bsp_display_unlock();
        return;
    }
    
    // ToDo: // Validate tile type
    // ToDo: int max_types = map_tiles_get_tile_type_count(map_handle);
    // ToDo: if (tile_type < 0 || tile_type >= max_types) {
    // ToDo:     ESP_LOGW(tag.c_str(), "Invalid tile type %d (valid range: 0-%d)", tile_type, max_types - 1);
    // ToDo:     bsp_display_unlock();
    // ToDo:     return;
    // ToDo: }
    
    // ToDo: ESP_LOGI(tag.c_str(), "Setting tile type to %d (%s)", tile_type,
    // ToDo:          map_tiles_get_tile_type_folder(map_handle, tile_type));
    
    // Set tile type
    if (!map_view_set_tile_source(s_map, /* MOUNT_POINT */ "/sdcard", /* folder */ "tiles1", /* CACHE_SLOTS */ 12, true)) {
        ESP_LOGE(tag.c_str(), "No tile cache at %s/%s", "/sdcard", "tiles1");
        bsp_display_unlock();
        return;
    }
    bsp_display_unlock();
 }

/**
 * @brief Set the zoom level and reload tiles
 * 
 * @param zoom New zoom level
 * @param lat Current latitude
 * @param lon Current longitude
 */
void lv_gnss_map_display_set_zoom(int zoom)
{
    if (!s_map) {
        ESP_LOGE(tag.c_str(), "Map not initialized");
        return;
    }
    
    ESP_LOGI(tag.c_str(), "Setting zoom to %d", zoom);

    bsp_display_lock(0);
    map_view_set_zoom(s_map, zoom);
    bsp_display_unlock();
}

/**
 * @brief Load and display map tiles for a GPS location
 *
 * @param lat Latitude in degrees
 * @param lon Longitude in degrees
 */
void lv_gnss_map_display_set_location(double lat, double lon)
{
    if (!s_map) {
        ESP_LOGE(tag.c_str(), "Map not initialized");
        return;
    }

    ESP_LOGI(tag.c_str(), "Location set to GPS coordinates: latitude %.6f, longitude %.6f", lat, lon);

    currentLatPosition = lat;
    currentLonPosition = lon;

    bsp_display_lock(0);
    map_view_set_center(s_map, lat, lon);
    bsp_display_unlock();
}

/**
 * @brief Clean up map display resources
 */
void lv_gnss_map_display_cleanup(void)
{
    bsp_display_lock(0);

    /* Deleting the view destroys its tile cache and stops the loader task. The
     * route is ours, so it is freed after the view that was drawing it. */
    if (s_map) {
        lv_obj_delete(s_map);
        s_map = NULL;
    }
    if (s_route) {
        map_route_free(s_route);
        s_route = NULL;
    }

    bsp_display_unlock();

    ESP_LOGI(tag.c_str(), "Map display cleaned up");
}

