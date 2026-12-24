#pragma once

#include "lvgl.h"

inline void attachChatNodeLongPress(lv_obj_t *message, lv_event_cb_t callback, void *node)
{
    lv_obj_remove_flag(message, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(message, callback, LV_EVENT_LONG_PRESSED, node);
}

inline void finishChatNodePress()
{
    if (lv_indev_t *indev = lv_indev_active())
        lv_indev_wait_release(indev);
}
