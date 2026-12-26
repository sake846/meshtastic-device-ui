#include "graphics/view/TFT/PagerNavigation.h"

#if defined(INPUTDRIVER_ROTARY_TYPE)
#include "graphics/map/QzssMapPopup.h"
#include "lvgl_private.h"
#include "ui.h"
#include <cstdlib>

static lv_obj_t *pagerActiveMenuButton = nullptr;

void pagerSetActiveMenuButton(lv_obj_t *button)
{
    pagerActiveMenuButton = button;
}

static lv_obj_t *pagerMenuButtonAt(int index)
{
    switch (index) {
    case 0: return objects.home_button;
    case 1: return objects.nodes_button;
    case 2: return objects.groups_button;
    case 3: return objects.messages_button;
    case 4: return objects.map_button;
    case 5: return objects.settings_button;
    default: return nullptr;
    }
}

static int pagerMenuButtonIndex(lv_obj_t *obj)
{
    if (!obj)
        return -1;
    for (int i = 0; i < 6; ++i) {
        if (pagerMenuButtonAt(i) == obj)
            return i;
    }
    return -1;
}

static lv_obj_t *pagerNodeButtonInRow(lv_group_t *group, lv_obj_t *row)
{
    if (!row || lv_obj_get_parent(row) != objects.nodes_panel)
        return nullptr;
    for (lv_obj_t *parent = row; parent; parent = lv_obj_get_parent(parent)) {
        if (lv_obj_has_flag(parent, LV_OBJ_FLAG_HIDDEN))
            return nullptr;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(row); ++i) {
        lv_obj_t *child = lv_obj_get_child(row, i);
        if (lv_obj_check_type(child, &lv_button_class) && lv_obj_get_group(child) == group &&
            !(lv_obj_get_state(child) & LV_STATE_DISABLED))
            return child;
    }
    return nullptr;
}

static bool pagerMoveNodeFocus(lv_group_t *group, int16_t diff)
{
    lv_obj_t *focused = group ? lv_group_get_focused(group) : nullptr;
    lv_obj_t *focusedRow = focused ? lv_obj_get_parent(focused) : nullptr;
    if (pagerNodeButtonInRow(group, focusedRow) != focused)
        return false;

    int count = 0;
    int current = -1;
    for (uint32_t i = 0; i < lv_obj_get_child_count(objects.nodes_panel); ++i) {
        lv_obj_t *button = pagerNodeButtonInRow(group, lv_obj_get_child(objects.nodes_panel, i));
        if (!button)
            continue;
        if (button == focused)
            current = count;
        ++count;
    }
    if (current < 0 || count == 0)
        return false;

    int targetIndex = current + diff;
    if (lv_group_get_wrap(group)) {
        targetIndex %= count;
        if (targetIndex < 0)
            targetIndex += count;
    } else if (targetIndex < 0) {
        targetIndex = 0;
    } else if (targetIndex >= count) {
        targetIndex = count - 1;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(objects.nodes_panel); ++i) {
        lv_obj_t *button = pagerNodeButtonInRow(group, lv_obj_get_child(objects.nodes_panel, i));
        if (!button)
            continue;
        if (targetIndex-- == 0) {
            lv_group_focus_obj(button);
            break;
        }
    }
    return true;
}

static lv_obj_t *pagerMapFocusButtonAt(int index)
{
    switch (index) {
    case 0: return objects.gps_lock_button;
    case 1: return objects.zoom_in_button;
    case 2: return objects.zoom_out_button;
    case 3: return objects.arrow_up_button;
    case 4: return objects.arrow_left_button;
    case 5: return objects.nav_button;
    case 6: return objects.arrow_right_button;
    case 7: return objects.arrow_down_button;
    default: return nullptr;
    }
}

static int pagerMapFocusButtonIndex(lv_obj_t *obj)
{
    for (int i = 0; i < 8; ++i) {
        if (pagerMapFocusButtonAt(i) == obj)
            return i;
    }
    return -1;
}

static bool pagerMapFocusButtonAvailable(lv_group_t *group, lv_obj_t *button)
{
    if (!button || lv_obj_get_group(button) != group || (lv_obj_get_state(button) & LV_STATE_DISABLED))
        return false;
    for (lv_obj_t *parent = button; parent; parent = lv_obj_get_parent(parent)) {
        if (lv_obj_has_flag(parent, LV_OBJ_FLAG_HIDDEN))
            return false;
    }
    return true;
}

static bool pagerMoveMapFocus(lv_group_t *group, int16_t diff)
{
    lv_obj_t *focused = group ? lv_group_get_focused(group) : nullptr;
    if (pagerMapFocusButtonIndex(focused) < 0)
        return false;

    int count = 0;
    int current = -1;
    for (int i = 0; i < 8; ++i) {
        lv_obj_t *button = pagerMapFocusButtonAt(i);
        if (!pagerMapFocusButtonAvailable(group, button))
            continue;
        if (button == focused)
            current = count;
        ++count;
    }
    if (current < 0 || count == 0)
        return false;

    int targetIndex = (current + diff % count + count) % count;
    for (int i = 0; i < 8; ++i) {
        lv_obj_t *button = pagerMapFocusButtonAt(i);
        if (!pagerMapFocusButtonAvailable(group, button))
            continue;
        if (targetIndex-- == 0) {
            lv_group_focus_obj(button);
            break;
        }
    }
    return true;
}

static bool pagerMenuButtonAvailable(lv_obj_t *button)
{
    return button && !lv_obj_has_flag(button, LV_OBJ_FLAG_HIDDEN) && !lv_obj_has_state(button, LV_STATE_DISABLED);
}

static bool pagerFocusTargetAvailable(lv_obj_t *obj)
{
    if (!obj || obj == objects.home_container)
        return false;

    uint32_t activeTabIndex = lv_tabview_get_tab_active(objects.controller_tab_view);
    lv_obj_t *tabBar = lv_tabview_get_tab_bar(objects.controller_tab_view);
    lv_obj_t *activeTabButton = lv_obj_get_child_by_type(tabBar, activeTabIndex, &lv_button_class);
    if (obj == activeTabButton)
        return false;

    lv_obj_t *inactiveTab = activeTabIndex == 0 ? objects.tab_page_tools : objects.tab_page_basic_settings;
    bool inScrollablePanel = false;
    for (lv_obj_t *parent = obj; parent; parent = lv_obj_get_parent(parent)) {
        if (parent == inactiveTab || lv_obj_has_flag(parent, LV_OBJ_FLAG_HIDDEN))
            return false;
        if (parent != obj && lv_obj_has_flag(parent, LV_OBJ_FLAG_SCROLLABLE))
            inScrollablePanel = true;
    }
    return lv_obj_is_visible(obj) ||
           (lv_obj_get_screen(obj) == lv_screen_active() && inScrollablePanel);
}

static void pagerFocusContentStep(lv_group_t *group, int direction)
{
    const uint32_t count = lv_group_get_obj_count(group);
    if (!count)
        return;

    int current = -1;
    lv_obj_t *focused = lv_group_get_focused(group);
    for (uint32_t i = 0; i < count; ++i) {
        if (lv_group_get_obj_by_index(group, i) == focused) {
            current = static_cast<int>(i);
            break;
        }
    }
    if (current < 0)
        current = direction > 0 ? -1 : 0;

    for (uint32_t step = 1; step <= count; ++step) {
        int index = current + direction * static_cast<int>(step);
        if (lv_group_get_wrap(group)) {
            index %= static_cast<int>(count);
            if (index < 0)
                index += static_cast<int>(count);
        } else if (index < 0 || index >= static_cast<int>(count)) {
            break;
        }
        lv_obj_t *candidate = lv_group_get_obj_by_index(group, static_cast<uint32_t>(index));
        if (!candidate || (lv_obj_get_state(candidate) & LV_STATE_DISABLED) ||
            pagerMenuButtonIndex(candidate) >= 0 || !pagerFocusTargetAvailable(candidate))
            continue;
        lv_group_focus_obj(candidate);
        return;
    }
}

static void pagerFocusMenuStep(lv_group_t *group, int direction)
{
    int index = pagerMenuButtonIndex(lv_group_get_focused(group));
    if (index < 0)
        index = pagerMenuButtonIndex(pagerActiveMenuButton);
    if (index < 0)
        index = 0;

    for (int i = 0; i < 6; ++i) {
        index = (index + direction + 6) % 6;
        lv_obj_t *button = pagerMenuButtonAt(index);
        if (pagerMenuButtonAvailable(button)) {
            lv_group_focus_obj(button);
            return;
        }
    }
}

bool pagerHandleBack(lv_indev_t *indev)
{
    lv_group_t *group = indev ? lv_indev_get_group(indev) : nullptr;
    if (!group)
        return false;
    if (QzssMap::ownsInputGroup(group)) {
        lv_group_send_data(group, LV_KEY_ESC);
        return true;
    }

    lv_obj_t *focused = lv_group_get_focused(group);
    lv_obj_t *screen = lv_screen_active();

    lv_obj_t *cancelButtons[] = {
        objects.obj2__cancel_button_w, objects.obj3__cancel_button_w, objects.obj4__cancel_button_w,
        objects.obj5__cancel_button_w, objects.obj6__cancel_button_w, objects.obj7__cancel_button_w,
        objects.obj8__cancel_button_w, objects.obj9__cancel_button_w, objects.obj10__cancel_button_w,
        objects.obj11__cancel_button_w, objects.obj12__cancel_button_w, objects.obj13__cancel_button_w,
        objects.obj14__cancel_button_w, objects.obj15__cancel_button_w, objects.obj16__cancel_button_w,
        objects.obj17__cancel_button_w, objects.obj18__cancel_button_w, objects.obj19__cancel_button_w,
        objects.obj22__cancel_button_w, objects.obj28__cancel_button_w,
    };
    for (lv_obj_t *parent = focused; parent && parent != screen; parent = lv_obj_get_parent(parent)) {
        for (lv_obj_t *button : cancelButtons) {
            for (lv_obj_t *ancestor = button; ancestor && ancestor != screen; ancestor = lv_obj_get_parent(ancestor)) {
                if (lv_obj_has_flag(ancestor, LV_OBJ_FLAG_HIDDEN) || lv_obj_has_state(ancestor, LV_STATE_DISABLED))
                    break;
                if (ancestor == parent) {
                    lv_obj_send_event(button, LV_EVENT_CLICKED, nullptr);
                    return true;
                }
            }
        }
    }

    if (!lv_obj_has_flag(objects.map_panel, LV_OBJ_FLAG_HIDDEN)) {
        for (lv_obj_t *parent = focused; parent && parent != screen; parent = lv_obj_get_parent(parent)) {
            if (parent == objects.map_panel) {
                uint32_t key = LV_KEY_ESC;
                lv_obj_send_event(objects.main_screen, LV_EVENT_KEY, &key);
                return true;
            }
        }
    }

    // Let the screen handler restore the menu group and clear panel overlays.
    return false;
}

bool pagerMoveFocus(lv_group_t *group, int16_t diff)
{
    if (!group || !diff || QzssMap::ownsInputGroup(group))
        return false;

    lv_obj_t *focused = lv_group_get_focused(group);
    if (focused && lv_obj_check_type(focused, &lv_dropdown_class) && lv_dropdown_is_open(focused))
        return false;

    if (lv_screen_active() == objects.blank_screen)
        return true;

    if (pagerScrollChat(group, diff))
        return true;

    lv_obj_t *scrollPanel = nullptr;
    if (!lv_obj_has_flag(objects.settings_about_panel, LV_OBJ_FLAG_HIDDEN))
        scrollPanel = objects.settings_about_panel;
    else if (!lv_obj_has_flag(objects.tools_statistics_panel, LV_OBJ_FLAG_HIDDEN))
        scrollPanel = objects.tools_statistics_panel;
    else if (!lv_obj_has_flag(objects.tools_packet_log_panel, LV_OBJ_FLAG_HIDDEN))
        scrollPanel = objects.tools_packet_log_panel;
    if (scrollPanel) {
        for (int16_t step = 0; step < abs(diff); ++step)
            lv_obj_scroll_by_bounded(scrollPanel, 0, diff > 0 ? -80 : 80, LV_ANIM_ON);
        return true;
    }

    if (pagerMoveMapFocus(group, diff))
        return true;

    if (pagerMoveNodeFocus(group, diff))
        return true;

    if (pagerMenuButtonIndex(lv_group_get_focused(group)) >= 0) {
        lv_group_set_editing(group, false);
        while (diff > 0) {
            pagerFocusMenuStep(group, 1);
            --diff;
        }
        while (diff < 0) {
            pagerFocusMenuStep(group, -1);
            ++diff;
        }
        return true;
    }

    if (lv_group_get_editing(group))
        return false;

    while (diff > 0) {
        pagerFocusContentStep(group, 1);
        --diff;
    }
    while (diff < 0) {
        pagerFocusContentStep(group, -1);
        ++diff;
    }
    return true;
}

static void pagerNodeFocusEvent(lv_event_t *e)
{
    lv_obj_t *row = lv_obj_get_parent(lv_event_get_target_obj(e));
    if (!row)
        return;
    if (lv_event_get_code(e) == LV_EVENT_FOCUSED)
        lv_obj_add_state(row, LV_STATE_FOCUS_KEY);
    else
        lv_obj_remove_state(row, LV_STATE_FOCUS_KEY);
}

void pagerApplyInsetFocus(lv_obj_t *obj)
{
    if (!obj)
        return;
    if (obj == objects.boot_logo_button) {
        const lv_style_selector_t focusSelectors[] = {
            (lv_style_selector_t)LV_PART_MAIN | (lv_style_selector_t)LV_STATE_FOCUSED,
            (lv_style_selector_t)LV_PART_MAIN | (lv_style_selector_t)LV_STATE_FOCUS_KEY,
            (lv_style_selector_t)LV_PART_MAIN | (lv_style_selector_t)LV_STATE_FOCUSED | (lv_style_selector_t)LV_STATE_FOCUS_KEY};
        for (lv_style_selector_t selector : focusSelectors) {
            lv_obj_set_style_outline_width(obj, 0, selector);
            lv_obj_set_style_border_width(obj, 0, selector);
        }
    } else if (obj == objects.bluetooth_button) {
        const lv_style_selector_t markSelectors[] = {
            (lv_style_selector_t)LV_PART_MAIN | (lv_style_selector_t)LV_STATE_DEFAULT,
            (lv_style_selector_t)LV_PART_MAIN | (lv_style_selector_t)LV_STATE_FOCUSED,
            (lv_style_selector_t)LV_PART_MAIN | (lv_style_selector_t)LV_STATE_FOCUS_KEY,
            (lv_style_selector_t)LV_PART_MAIN | (lv_style_selector_t)LV_STATE_PRESSED};
        for (lv_style_selector_t selector : markSelectors) {
            lv_obj_set_style_outline_width(obj, 0, selector);
            lv_obj_set_style_border_width(obj, 0, selector);
        }
    } else if (lv_obj_check_type(obj, &lv_buttonmatrix_class)) {
        const lv_style_selector_t focus = (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_FOCUS_KEY;
        lv_obj_set_style_outline_width(obj, 0, focus);
        lv_obj_set_style_border_width(obj, 2, focus);
        lv_obj_set_style_border_color(obj, lv_color_hex(0xaafbff), focus);
    } else if (lv_obj_check_type(obj, &lv_button_class) && lv_obj_get_parent(obj) &&
               lv_obj_get_parent(lv_obj_get_parent(obj)) == objects.nodes_panel) {
        const lv_style_selector_t focus = (lv_style_selector_t)LV_PART_MAIN | (lv_style_selector_t)LV_STATE_FOCUS_KEY;
        const lv_style_selector_t pressed = (lv_style_selector_t)LV_PART_MAIN | (lv_style_selector_t)LV_STATE_PRESSED;
        lv_obj_t *row = lv_obj_get_parent(obj);
        lv_obj_set_style_border_width(obj, 0, focus);
        lv_obj_set_style_outline_width(obj, 0, focus);
        lv_obj_set_style_border_width(row, 2, focus);
        lv_obj_set_style_border_color(row, lv_color_hex(0xaafbff), focus);
        lv_obj_add_event_cb(obj, pagerNodeFocusEvent, LV_EVENT_FOCUSED, nullptr);
        lv_obj_add_event_cb(obj, pagerNodeFocusEvent, LV_EVENT_DEFOCUSED, nullptr);
        lv_obj_set_style_transform_width(obj, 0, pressed);
        lv_obj_set_style_transform_height(obj, 0, pressed);
    } else if (lv_obj_check_type(obj, &lv_button_class) || lv_obj_check_type(obj, &lv_imagebutton_class) ||
               lv_obj_check_type(obj, &lv_textarea_class) || lv_obj_check_type(obj, &lv_dropdown_class) ||
               lv_obj_check_type(obj, &lv_switch_class) || lv_obj_check_type(obj, &lv_checkbox_class)) {
        const lv_style_selector_t focus = (lv_style_selector_t)LV_PART_MAIN | (lv_style_selector_t)LV_STATE_FOCUS_KEY;
        lv_obj_set_style_outline_width(obj, 0, focus);
        lv_obj_set_style_border_width(obj, 2, focus);
        lv_obj_set_style_border_color(obj, lv_color_hex(0xaafbff), focus);
    } else if (lv_obj_check_type(obj, &lv_slider_class)) {
        const lv_style_selector_t focus = (lv_style_selector_t)LV_PART_MAIN | (lv_style_selector_t)LV_STATE_FOCUS_KEY;
        const lv_style_selector_t indicator = (lv_style_selector_t)LV_PART_INDICATOR |
                                              (lv_style_selector_t)LV_STATE_FOCUS_KEY;
        const lv_style_selector_t knobFocus = (lv_style_selector_t)LV_PART_KNOB | (lv_style_selector_t)LV_STATE_FOCUS_KEY;
        lv_obj_set_style_outline_width(obj, 0, focus);
        lv_obj_set_style_border_color(obj, lv_color_hex(0x00e5ff), focus);
        lv_obj_set_style_bg_color(obj, lv_color_hex(0x00e5ff), indicator);
        lv_obj_set_style_bg_grad_color(obj, lv_color_hex(0x00e5ff), indicator);
        lv_obj_set_style_bg_color(obj, lv_color_hex(0x00e5ff), knobFocus);
    }
}

static void pagerScrollPanelKey(lv_event_t *e)
{
    const void *param = lv_event_get_param(e);
    lv_obj_t *target = static_cast<lv_obj_t *>(lv_event_get_target(e));
    if (!param || !target || lv_obj_check_type(target, &lv_textarea_class))
        return;

    const uint32_t key = *static_cast<const uint32_t *>(param);
    lv_obj_t *panel = target;
    while (panel && panel != objects.settings_about_panel && panel != objects.tools_statistics_panel &&
           panel != objects.tools_packet_log_panel)
        panel = lv_obj_get_parent(panel);
    if (!panel)
        return;

    if (key == LV_KEY_DOWN)
        lv_obj_scroll_by_bounded(panel, 0, -80, LV_ANIM_ON);
    else if (key == LV_KEY_UP)
        lv_obj_scroll_by_bounded(panel, 0, 80, LV_ANIM_ON);
    else if (key == LV_KEY_ESC || key == LV_KEY_LEFT)
        lv_obj_send_event(objects.settings_button, LV_EVENT_CLICKED, nullptr);
    else
        return;
    lv_event_stop_processing(e);
}

static lv_obj_tree_walk_res_t pagerApplyInsetFocusWalk(lv_obj_t *obj, void *)
{
    pagerApplyInsetFocus(obj);
    if (obj)
        lv_obj_add_event_cb(obj, pagerScrollPanelKey, LV_EVENT_KEY, nullptr);
    return LV_OBJ_TREE_WALK_NEXT;
}

static void pagerApplyInsetFocusChildCreated(lv_event_t *e)
{
    lv_obj_t *obj = static_cast<lv_obj_t *>(lv_event_get_param(e));
    pagerApplyInsetFocus(obj);
    if (obj)
        lv_obj_add_event_cb(obj, pagerScrollPanelKey, LV_EVENT_KEY, nullptr);
}

static lv_obj_tree_walk_res_t pagerApplyScrollOnFocusWalk(lv_obj_t *obj, void *data)
{
    lv_group_t *group = static_cast<lv_group_t *>(data);
    if (obj && group && lv_obj_get_group(obj) == group)
        lv_obj_add_flag(obj, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    return LV_OBJ_TREE_WALK_NEXT;
}

void pagerApplyScrollOnFocus(lv_obj_t *panel)
{
    lv_group_t *group = lv_group_get_default();
    if (panel && group)
        lv_obj_tree_walk(panel, pagerApplyScrollOnFocusWalk, group);
}


void pagerInstallFocusStyles()
{
    lv_obj_t *pagerFocusScreens[] = {objects.main_screen, objects.boot_screen, objects.blank_screen,
                                      objects.lock_screen, objects.calibration_screen};
    for (lv_obj_t *screen : pagerFocusScreens) {
        if (screen) {
            lv_obj_tree_walk(screen, pagerApplyInsetFocusWalk, nullptr);
            lv_obj_add_event_cb(screen, pagerApplyInsetFocusChildCreated, LV_EVENT_CHILD_CREATED, nullptr);
        }
    }
}
#endif
