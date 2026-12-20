#if HAS_TFT && defined(VIEW_320x240) || defined(VIEW_240x320)

#if __has_include("configuration.h")
#include "configuration.h"
#endif
#include "graphics/view/TFT/SettingsLayout.h"
#include "images.h"
#include "lvgl_private.h"
#include "ui.h"
#include <algorithm>
#include <vector>

#if !defined(T_DECK) && !defined(T_LORA_PAGER)
static void centerSettingsDescription(lv_obj_t *label)
{
    if (!label)
        return;

    const lv_coord_t y = lv_obj_get_y(label);
    lv_obj_set_width(label, LV_PCT(90));
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
}

#endif

#if !defined(T_DECK)
static void centerSettingsControlText(lv_obj_t *control)
{
    lv_obj_set_style_text_align(control, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    for (uint32_t i = 0; i < lv_obj_get_child_count(control); ++i) {
        lv_obj_t *child = lv_obj_get_child(control, i);
        if (lv_obj_check_type(child, &lv_label_class))
            lv_obj_set_style_text_align(child, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    }

    if (lv_obj_check_type(control, &lv_dropdown_class)) {
        if (lv_obj_t *list = lv_dropdown_get_list(control)) {
            lv_obj_set_style_text_align(list, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            for (uint32_t i = 0; i < lv_obj_get_child_count(list); ++i) {
                lv_obj_t *item = lv_obj_get_child(list, i);
                lv_obj_set_style_text_align(item, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
            }
        }
    }
}
#endif

#if !defined(T_DECK)
void compactSettingsDropdownList(lv_event_t *event)
{
    lv_obj_t *dropdown = lv_event_get_target_obj(event);
    if (lv_obj_t *list = lv_dropdown_get_list(dropdown)) {
#if defined(T_LORA_PAGER)
        lv_obj_set_style_pad_top(list, 1, LV_PART_MAIN);
        lv_obj_set_style_pad_bottom(list, 1, LV_PART_MAIN);
        if (const lv_font_t *font = lv_obj_get_style_text_font(list, LV_PART_MAIN))
            lv_obj_set_style_text_line_space(list, 22 - lv_font_get_line_height(font), LV_PART_MAIN);
        if (const lv_font_t *font = lv_obj_get_style_text_font(list, LV_PART_SELECTED))
            lv_obj_set_style_text_line_space(list, 22 - lv_font_get_line_height(font), LV_PART_SELECTED);
#else
        lv_obj_set_style_text_line_space(list, lv_obj_get_style_text_line_space(list, LV_PART_MAIN), LV_PART_SELECTED);
#endif
    }
}

#endif

void applySettingsSwitchStyle(lv_obj_t *toggle, bool highlightPressed)
{
    lv_obj_set_style_bg_color(toggle, lv_color_hex(0xb4b4b4), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(toggle, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(toggle, lv_color_hex(0x606060), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(toggle, lv_color_white(), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(toggle, lv_color_hex(0x67ea94), LV_PART_INDICATOR | LV_STATE_CHECKED);
    if (highlightPressed)
        lv_obj_set_style_bg_color(toggle, lv_color_hex(0x67ea94), LV_PART_INDICATOR | LV_STATE_PRESSED);
}

void applySettingsSliderStyle(lv_obj_t *slider)
{
    const lv_style_selector_t knob = LV_PART_KNOB | LV_STATE_DEFAULT;
    const lv_style_selector_t indicator = LV_PART_INDICATOR | LV_STATE_DEFAULT;
    const lv_style_selector_t track = LV_PART_MAIN | LV_STATE_DEFAULT;

    lv_obj_set_style_bg_image_src(slider, &img_knob_logo_image, knob);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0x67ea94), knob);
    lv_obj_set_style_bg_image_recolor(slider, lv_color_hex(0x000000), knob);
    lv_obj_set_style_bg_image_recolor_opa(slider, 255, knob);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0x436c70), indicator);
    lv_obj_set_style_bg_grad_dir(slider, LV_GRAD_DIR_HOR, indicator);
    lv_obj_set_style_bg_grad_color(slider, lv_color_hex(0xa8cacd), indicator);
    lv_obj_set_style_border_color(slider, lv_color_hex(0x67ea94), indicator);
    lv_obj_set_style_border_width(slider, 1, indicator);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0x436c70), track);
    lv_obj_set_style_border_color(slider, lv_color_hex(0x67ea94), track);
    lv_obj_set_style_border_width(slider, 1, track);
#if defined(T_LORA_PAGER)
    bool compactSlider = false;
    for (lv_obj_t *parent = lv_obj_get_parent(slider); parent; parent = lv_obj_get_parent(parent)) {
        if (parent == objects.settings_brightness_panel || parent == objects.settings_screen_timeout_panel ||
            parent == objects.settings_alert_buzzer_panel ||
            parent == objects.settings_modem_preset_panel) {
            compactSlider = true;
            break;
        }
    }
    if (compactSlider) {
        constexpr int knobDiameter = 22;
        constexpr int trackHeight = 10;
        constexpr int trackInset = (knobDiameter - trackHeight) / 2;
        // Keep the knob inside the flex row's clipping bounds.
        lv_obj_set_height(slider, knobDiameter);
        lv_obj_set_style_transform_height(slider, -trackInset, track);
        lv_obj_set_style_pad_all(slider, 0, knob);
        lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, knob);
    }

    const lv_color_t focusColor = lv_color_hex(0x00e5ff);
    for (lv_style_selector_t state : {LV_STATE_FOCUSED, LV_STATE_FOCUS_KEY}) {
        if (compactSlider)
            lv_obj_set_style_border_color(slider, focusColor, indicator | state);
        lv_obj_set_style_outline_width(slider, 0, track | state);
        lv_obj_set_style_border_width(slider, 1, track | state);
        lv_obj_set_style_border_color(slider, focusColor, track | state);
        lv_obj_set_style_bg_color(slider, focusColor, indicator | state);
        lv_obj_set_style_bg_grad_color(slider, focusColor, indicator | state);
        lv_obj_set_style_bg_color(slider, focusColor, knob | state);
    }
#endif
}

#if !defined(T_DECK)
lv_obj_tree_walk_res_t applySettingsControlStyle(lv_obj_t *obj, void *)
{
    if (!obj)
        return LV_OBJ_TREE_WALK_NEXT;
    if (lv_obj_check_type(obj, &lv_slider_class))
        applySettingsSliderStyle(obj);

#if defined(T_LORA_PAGER)
    const bool button = lv_obj_check_type(obj, &lv_button_class);
    const bool textarea = lv_obj_check_type(obj, &lv_textarea_class);
    const bool dropdown = lv_obj_check_type(obj, &lv_dropdown_class);
    const bool toggle = lv_obj_check_type(obj, &lv_switch_class);
    if (button || textarea || dropdown || toggle) {
        lv_obj_set_height(obj, 22);
        if (button || textarea || dropdown) {
            lv_obj_set_style_pad_top(obj, textarea ? 1 : 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_pad_bottom(obj, textarea ? 1 : 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
#endif
    return LV_OBJ_TREE_WALK_NEXT;
}

#if !defined(T_LORA_PAGER)
void centerSettingsPanelDescriptions(lv_obj_t *panel)
{
    if (!panel)
        return;

    lv_obj_update_layout(panel);
    const uint32_t childCount = lv_obj_get_child_count(panel);
    const lv_coord_t panelWidth = lv_obj_get_width(panel);
    for (uint32_t i = 0; i < childCount; ++i) {
        lv_obj_t *label = lv_obj_get_child(panel, i);
        if (!lv_obj_check_type(label, &lv_label_class))
            continue;

        const bool isValueLabel = label == objects.frequency_slot_label || label == objects.settings_brightness_label ||
                                  label == objects.settings_screen_timeout_label;
        const bool isWideCaption = lv_obj_get_width(label) * 10 >= panelWidth * 7;
        const bool isTimezoneCaption = panel == objects.settings_timezone && label == lv_obj_get_child(panel, 0);
        if (!isValueLabel && !isWideCaption && !isTimezoneCaption)
            continue;

        const lv_coord_t labelY = lv_obj_get_y(label);
        for (uint32_t j = 0; j < childCount; ++j) {
            lv_obj_t *control = lv_obj_get_child(panel, j);
            const bool isField = lv_obj_check_type(control, &lv_slider_class) ||
                                 lv_obj_check_type(control, &lv_textarea_class) ||
                                 lv_obj_check_type(control, &lv_dropdown_class);
            if (isField && lv_obj_get_y(control) > labelY) {
                centerSettingsDescription(label);
                break;
            }
        }
    }

    for (uint32_t i = 0; i < childCount; ++i) {
        lv_obj_t *control = lv_obj_get_child(panel, i);
        const bool isTextarea = lv_obj_check_type(control, &lv_textarea_class);
        const bool isDropdown = lv_obj_check_type(control, &lv_dropdown_class);
        const bool isField = isTextarea || isDropdown || lv_obj_check_type(control, &lv_slider_class);
        if (!isField)
            continue;

        if (isTextarea || isDropdown)
            centerSettingsControlText(control);

        const lv_coord_t controlY = lv_obj_get_y(control);
        const lv_coord_t controlWidth = lv_obj_get_width(control);
        const lv_coord_t centeredX = (panelWidth - controlWidth) / 2;
        bool hasSideLabel = false;
        bool overlapsAccessory = false;
        for (uint32_t j = 0; j < childCount; ++j) {
            lv_obj_t *sibling = lv_obj_get_child(panel, j);
            if (lv_obj_has_flag(sibling, LV_OBJ_FLAG_HIDDEN))
                continue;
            if (lv_obj_check_type(sibling, &lv_label_class)) {
                if (lv_obj_get_width(sibling) * 10 >= panelWidth * 7)
                    continue;

                lv_coord_t labelDelta = lv_obj_get_y(sibling) - controlY;
                if (labelDelta < 0)
                    labelDelta = -labelDelta;
                if (labelDelta <= 12) {
                    hasSideLabel = true;
                    break;
                }
            }

            const bool isAccessory = lv_obj_check_type(sibling, &lv_button_class) ||
                                     lv_obj_check_type(sibling, &lv_imagebutton_class);
            if (isAccessory && sibling != control) {
                lv_coord_t rowDelta = lv_obj_get_y(sibling) - controlY;
                if (rowDelta < 0)
                    rowDelta = -rowDelta;
                const lv_coord_t siblingX = lv_obj_get_x(sibling);
                const lv_coord_t siblingRight = siblingX + lv_obj_get_width(sibling);
                if (rowDelta <= 3 && centeredX < siblingRight && centeredX + controlWidth > siblingX)
                    overlapsAccessory = true;
            }
        }

        if (!hasSideLabel && !overlapsAccessory)
            lv_obj_align(control, LV_ALIGN_TOP_MID, 0, controlY);
    }
}

void normalizeSettingsTwoRowForm(lv_obj_t *panel)
{
    if (!panel)
        return;

    for (uint32_t i = 0; i < lv_obj_get_child_count(panel); ++i) {
        lv_obj_t *child = lv_obj_get_child(panel, i);
        const lv_coord_t y = lv_obj_get_y(child);
        if (y >= 15 && y <= 24)
            lv_obj_set_y(child, 20);
        else if (y >= 50 && y <= 64)
            lv_obj_set_y(child, 55);
        else if (y >= 70 && y <= 84)
            lv_obj_set_y(child, 75);
    }
}
#endif
#endif

#if !defined(T_DECK)
struct SettingsFlexChild {
    lv_obj_t *object;
    lv_coord_t x;
    lv_coord_t y;
};

static bool settingsFlexLayoutInProgress = false;
static constexpr lv_coord_t settingsFooterOrder = 30000;

static uint32_t countSettingsFlexButtons(lv_obj_t *object)
{
    uint32_t count = lv_obj_check_type(object, &lv_button_class) ? 1 : 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(object); ++i)
        count += countSettingsFlexButtons(lv_obj_get_child(object, i));
    return count;
}

static lv_coord_t settingsFlexRowOrder(lv_obj_t *row)
{
    return static_cast<lv_coord_t>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(row)) - 1);
}

void settingsFlexPanelLayout(lv_obj_t *panel)
{
    if (!panel)
        return;

    settingsFlexLayoutInProgress = true;
#if !defined(T_LORA_PAGER)
    lv_obj_set_style_layout(panel, LV_LAYOUT_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_update_layout(panel);
#endif

    std::vector<SettingsFlexChild> children;
    for (uint32_t i = 0; i < lv_obj_get_child_count(panel); ++i) {
        lv_obj_t *child = lv_obj_get_child(panel, i);
        if (lv_obj_has_flag(child, LV_OBJ_FLAG_USER_1))
            continue;
#if defined(T_LORA_PAGER)
        if (lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN) || lv_obj_has_flag(child, LV_OBJ_FLAG_FLOATING))
            continue;
        // Settings panels start hidden, so use the assigned positions before layout has run.
        const auto y = countSettingsFlexButtons(child) == 2 ? settingsFooterOrder : lv_obj_get_style_y(child, LV_PART_MAIN);
        children.push_back({child, lv_obj_get_style_x(child, LV_PART_MAIN), y});
#else
        children.push_back({child, lv_obj_get_x(child), lv_obj_get_y(child)});
#endif
    }
    std::stable_sort(children.begin(), children.end(), [](const auto &left, const auto &right) {
        return left.y == right.y ? left.x < right.x : left.y < right.y;
    });

    for (size_t first = 0; first < children.size();) {
        size_t last = first + 1;
        while (last < children.size() && children[last].y - children[first].y <= 7)
            ++last;

#if defined(T_LORA_PAGER)
        const lv_coord_t order = children[first].y;
        auto isLabel = [](const SettingsFlexChild &child) { return lv_obj_check_type(child.object, &lv_label_class); };
        std::stable_partition(children.begin() + first, children.begin() + last, isLabel);
        const bool singleSwitch = last - first == 1 && lv_obj_check_type(children[first].object, &lv_switch_class);
        const auto alignment =
            singleSwitch ? LV_FLEX_ALIGN_END : (last - first > 1 ? LV_FLEX_ALIGN_SPACE_BETWEEN : LV_FLEX_ALIGN_CENTER);
#else
        bool isFooter = false;
        for (size_t i = first; i < last; ++i)
            isFooter |= countSettingsFlexButtons(children[i].object) == 2;
        const lv_coord_t order = isFooter ? settingsFooterOrder : children[first].y;
        const auto alignment = last - first > 1 ? LV_FLEX_ALIGN_SPACE_BETWEEN : LV_FLEX_ALIGN_CENTER;
#endif

        lv_obj_t *row = lv_obj_create(panel);
#if defined(T_LORA_PAGER)
        // Inherit the panel's theme text color through the transparent row.
        lv_obj_remove_style_all(row);
#endif
        lv_obj_add_flag(
            row, lv_obj_flag_t(LV_OBJ_FLAG_USER_1 | LV_OBJ_FLAG_EVENT_BUBBLE));
        lv_obj_remove_flag(row, lv_obj_flag_t(LV_OBJ_FLAG_SCROLLABLE |
                                              LV_OBJ_FLAG_CLICKABLE |
                                              LV_OBJ_FLAG_CLICK_FOCUSABLE |
                                              LV_OBJ_FLAG_GESTURE_BUBBLE));
        lv_obj_set_user_data(row, reinterpret_cast<void *>(static_cast<intptr_t>(order) + 1));
        lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_layout(row, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_flex_flow(row, LV_FLEX_FLOW_ROW, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_flex_align(row, alignment, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_all(row, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_column(row, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(row, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(row, 0, LV_PART_MAIN | LV_STATE_DEFAULT);

#if defined(T_LORA_PAGER)
        if (order == settingsFooterOrder)
            lv_obj_set_style_pad_top(row, 5, LV_PART_MAIN);
#endif
        for (size_t i = first; i < last; ++i) {
            lv_obj_t *child = children[i].object;
            lv_obj_set_y(child, 0);
            lv_obj_set_parent(child, row);
            lv_obj_move_to_index(child, static_cast<int32_t>(i - first));
#if defined(T_LORA_PAGER)
            if (lv_obj_check_type(child, &lv_textarea_class) || lv_obj_check_type(child, &lv_dropdown_class))
                centerSettingsControlText(child);
            if (isLabel(children[i])) {
                const bool single = last - first == 1;
                lv_obj_set_width(child, single ? LV_PCT(100) : 0);
                if (!single)
                    lv_obj_set_flex_grow(child, 1);
                lv_obj_set_height(child, LV_SIZE_CONTENT);
                lv_label_set_long_mode(child, LV_LABEL_LONG_WRAP);
                lv_obj_set_style_text_align(child, single ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
            }
#endif
        }
        first = last;
    }

    std::vector<lv_obj_t *> rows;
    for (uint32_t i = 0; i < lv_obj_get_child_count(panel); ++i) {
        lv_obj_t *child = lv_obj_get_child(panel, i);
        if (lv_obj_has_flag(child, LV_OBJ_FLAG_USER_1))
            rows.push_back(child);
    }
    std::stable_sort(rows.begin(), rows.end(), [](lv_obj_t *left, lv_obj_t *right) {
        return settingsFlexRowOrder(left) < settingsFlexRowOrder(right);
    });
    for (size_t i = 0; i < rows.size(); ++i)
        lv_obj_move_to_index(rows[i], static_cast<int32_t>(i));

#if defined(T_LORA_PAGER)
    lv_obj_set_height(panel, LV_SIZE_CONTENT);
#else
    const lv_coord_t width = lv_obj_get_width(panel);
    lv_obj_set_size(panel, width, LV_SIZE_CONTENT);
#endif
    lv_obj_set_style_max_height(panel, LV_PCT(92), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_layout(panel, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_flow(panel, LV_FLEX_FLOW_COLUMN, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START);
#if defined(T_LORA_PAGER)
    lv_obj_set_style_pad_top(panel, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(panel, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_row(panel, 4, LV_PART_MAIN);
#else
    lv_obj_set_style_pad_top(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(panel, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
#endif
    lv_obj_set_style_pad_left(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(panel, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(panel, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_update_layout(panel);
    lv_obj_align(panel, LV_ALIGN_CENTER, 0, 0);
    settingsFlexLayoutInProgress = false;
}

static void settingsFlexPanelChildCreatedAsync(void *userData)
{
    auto *panel = static_cast<lv_obj_t *>(userData);
    if (!panel)
        return;
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_USER_2);
    settingsFlexPanelLayout(panel);
}

void settingsFlexPanelChildCreated(lv_event_t *event)
{
    lv_obj_t *child = static_cast<lv_obj_t *>(lv_event_get_param(event));
    if (child)
        lv_obj_tree_walk(child, applySettingsControlStyle, nullptr);

    lv_obj_t *panel = lv_event_get_target_obj(event);
    if (!panel || settingsFlexLayoutInProgress || lv_obj_has_flag(panel, LV_OBJ_FLAG_USER_2))
        return;
    lv_obj_add_flag(panel, LV_OBJ_FLAG_USER_2);
    lv_async_call(settingsFlexPanelChildCreatedAsync, panel);
}
#endif

#if defined(T_LORA_PAGER)
static lv_obj_tree_walk_res_t pagerCompactSettingsControls(lv_obj_t *obj, void *);

static void pagerSettingsChildCreated(lv_event_t *event)
{
    auto *child = static_cast<lv_obj_t *>(lv_event_get_param(event));
    if (child)
        lv_obj_tree_walk(child, pagerCompactSettingsControls, nullptr);
}

static lv_obj_tree_walk_res_t pagerCompactSettingsControls(lv_obj_t *obj, void *)
{
    if (!obj)
        return LV_OBJ_TREE_WALK_NEXT;

    applySettingsControlStyle(obj, nullptr);
    if (!lv_obj_check_type(obj, &lv_button_class) && !lv_obj_check_type(obj, &lv_dropdown_class)) {
        uint32_t buttonCount = 0;
        for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i)
            buttonCount += lv_obj_check_type(lv_obj_get_child(obj, i), &lv_button_class);
        lv_obj_t *parent = lv_obj_get_parent(obj);
        if (buttonCount == 2 && lv_obj_get_style_height(obj, LV_PART_MAIN) == 50 && parent &&
            lv_obj_get_style_height(parent, LV_PART_MAIN) == 50) {
            lv_obj_set_height(parent, 26);
            lv_obj_set_height(obj, 26);
            lv_obj_align(obj, LV_ALIGN_TOP_MID, 0, 0);
            lv_obj_set_style_pad_top(obj, 0, LV_PART_MAIN);
            lv_obj_set_style_pad_bottom(obj, 0, LV_PART_MAIN);
            lv_obj_set_style_pad_column(obj, 6, LV_PART_MAIN);
            lv_obj_set_flex_align(obj, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        }
        if (lv_obj_check_type(obj, &lv_label_class) && parent && lv_obj_check_type(parent, &lv_button_class))
            lv_obj_align(obj, LV_ALIGN_CENTER, 0, 0);
        lv_obj_add_event_cb(obj, pagerSettingsChildCreated, LV_EVENT_CHILD_CREATED, nullptr);
    }
    return LV_OBJ_TREE_WALK_NEXT;
}

static lv_obj_tree_walk_res_t pagerRestoreMenuItemHeight(lv_obj_t *obj, void *)
{
    if (obj && lv_obj_check_type(obj, &lv_button_class))
        lv_obj_set_height(obj, 30);
    return LV_OBJ_TREE_WALK_NEXT;
}

void pagerApplySettingsLayout()
{
    lv_obj_set_height(ui_AdvancedSettingsPanel, LV_PCT(92));
    lv_obj_set_height(ui_SettingsTabView, LV_PCT(100));
    lv_tabview_set_tab_bar_size(ui_SettingsTabView, 22);

    for (lv_obj_t *page :
         {objects.tab_page_basic_settings, objects.tab_page_tools, ui_TabPageGeneral, ui_TabPageRadio, ui_TabPageModules}) {
        lv_obj_set_flex_align(page, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_top(page, 4, LV_PART_MAIN);
        lv_obj_set_style_pad_bottom(page, 4, LV_PART_MAIN);
        lv_obj_set_style_pad_left(page, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_right(page, 0, LV_PART_MAIN);
        lv_obj_set_style_pad_row(page, 2, LV_PART_MAIN);
        lv_obj_tree_walk(page, pagerRestoreMenuItemHeight, nullptr);
    }

    for (lv_obj_t *panel : {objects.settings_channel_panel, objects.settings_about_panel}) {
        lv_obj_set_style_pad_top(panel, 6, LV_PART_MAIN);
        lv_obj_set_style_pad_bottom(panel, 6, LV_PART_MAIN);
    }
    lv_obj_set_style_pad_row(objects.settings_channel_panel, 4, LV_PART_MAIN);
    lv_obj_set_style_margin_top(objects.obj5, 5, LV_PART_MAIN);
    lv_obj_set_style_pad_right(objects.settings_channel_panel, 5, LV_PART_MAIN);
    lv_obj_add_flag(objects.settings_modify_channel_qr_panel, LV_OBJ_FLAG_FLOATING);
    lv_obj_set_style_pad_row(objects.settings_about_panel, 8, LV_PART_MAIN);

    lv_obj_t *settingsPanels[] = {
        objects.settings_reboot_panel,      objects.settings_username_panel,    objects.settings_channel_panel,
        objects.settings_region_panel,      objects.settings_modem_preset_panel, objects.settings_device_role_panel,
        objects.settings_wifi_panel,        objects.settings_brightness_panel, objects.settings_theme_panel,
        objects.settings_screen_timeout_panel, objects.settings_screen_lock_panel, objects.settings_input_control_panel,
        objects.settings_alert_buzzer_panel, objects.settings_language_panel, objects.settings_backup_restore_panel,
        objects.settings_reset_panel, objects.settings_modify_channel_panel, objects.settings_about_panel,
        objects.settings_timezone};
    for (lv_obj_t *panel : settingsPanels) {
        if (panel)
            lv_obj_tree_walk(panel, pagerCompactSettingsControls, nullptr);
    }
    lv_obj_remove_flag(objects.basic_settings_timezone_button, LV_OBJ_FLAG_HIDDEN);
}

#endif
#endif
