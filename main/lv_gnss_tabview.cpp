#include "lvgl.h"
#include "bsp/esp-bsp.h"
//#if LV_USE_SCALE && LV_BUILD_EXAMPLES

// all objects in tabview
static lv_obj_t * tv;
static lv_obj_t * t1 = NULL;
static lv_obj_t * t2 = NULL;
static lv_obj_t * t3 = NULL;

extern "C" void lv_gnss_tabview_init(lv_obj_t *parent, uint32_t active_tab, lv_event_cb_t tabview_event_cb)
{
    bsp_display_lock(0);

    //********************
    // display the TabView
    //********************

    tv = lv_tabview_create(parent);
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
}

extern "C" lv_obj_t* lv_gnss_tabview_get_t1() {
    return t1;
}

extern "C" lv_obj_t* lv_gnss_tabview_get_t2() {
    return t2;
}

extern "C" lv_obj_t* lv_gnss_tabview_get_t3() {
    return t3;
}

//#endif
