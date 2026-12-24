#pragma once

#include "lvgl.h"

constexpr lv_obj_flag_t chatNodeActionFlag = LV_OBJ_FLAG_USER_3;

inline void attachChatNodeLongPress(lv_obj_t *message, lv_event_cb_t callback, void *node)
{
    lv_obj_remove_flag(message, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(message, chatNodeActionFlag);
    lv_obj_add_event_cb(message, callback, LV_EVENT_LONG_PRESSED, node);
}

inline void handlePagerChatPress(lv_group_t *group, lv_obj_t *message, lv_indev_t *indev, bool &suppressClick)
{
    if (lv_obj_has_flag(message, chatNodeActionFlag))
        return;
    lv_group_set_editing(group, false);
    suppressClick = true;
    lv_obj_send_event(message, LV_EVENT_CLICKED, indev);
}

inline void finishChatNodePress()
{
    if (lv_indev_t *indev = lv_indev_active())
        lv_indev_wait_release(indev);
}
