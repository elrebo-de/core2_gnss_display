#ifndef LV_GNSS_TABVIEW_HPP
#define LV_GNSS_TABVIEW_HPP

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"

void lv_gnss_tabview_init(lv_obj_t *parent, uint32_t active_tab, lv_event_cb_t tabview_event_cb);

lv_obj_t* lv_gnss_tabview_get_t1();
lv_obj_t* lv_gnss_tabview_get_t2();
lv_obj_t* lv_gnss_tabview_get_t3();

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LV_GNSS_TABVIEW_HPP*/
