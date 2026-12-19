#include "graphics/view/TFT/PagerNavigation.h"

#if defined(INPUTDRIVER_ROTARY_TYPE)
#include "ui.h"
#include "lvgl_private.h"

static lv_obj_t *pagerVisibleChatContainer()
{
    if (!objects.messages_panel || lv_obj_has_flag(objects.messages_panel, LV_OBJ_FLAG_HIDDEN) ||
        (objects.quick_chat_tab_view && !lv_obj_has_flag(objects.quick_chat_tab_view, LV_OBJ_FLAG_HIDDEN)) ||
        (objects.keyboard && !lv_obj_has_flag(objects.keyboard, LV_OBJ_FLAG_HIDDEN)))
        return nullptr;

    for (uint32_t i = 0; i < lv_obj_get_child_count(objects.messages_panel); ++i) {
        lv_obj_t *child = lv_obj_get_child(objects.messages_panel, i);
        if (child != objects.message_input_area && !lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN) &&
            lv_obj_has_flag(child, LV_OBJ_FLAG_SCROLLABLE) &&
            lv_obj_get_style_flex_flow(child, LV_PART_MAIN) == LV_FLEX_FLOW_COLUMN)
            return child;
    }
    return nullptr;
}

static lv_obj_t *pagerChatScrollTarget(lv_group_t *group)
{
    lv_obj_t *chat = pagerVisibleChatContainer();
    lv_obj_t *focused = lv_group_get_focused(group);
    for (lv_obj_t *parent = focused; chat && parent && parent != chat; parent = lv_obj_get_parent(parent)) {
        if (lv_obj_get_parent(parent) == chat)
            return chat;
    }
    return nullptr;
}

static int32_t pagerChatBubbleIndex(lv_obj_t *chat, lv_obj_t *object)
{
    for (lv_obj_t *bubble = object; bubble && bubble != chat; bubble = lv_obj_get_parent(bubble)) {
        if (lv_obj_get_parent(bubble) != chat)
            continue;

        for (uint32_t index = 0; index < lv_obj_get_child_count(chat); ++index) {
            if (lv_obj_get_child(chat, index) == bubble)
                return static_cast<int32_t>(index);
        }
        return -1;
    }
    return -1;
}

static lv_obj_t *pagerChatBubbleLabel(lv_group_t *group, lv_obj_t *bubble)
{
    lv_obj_t *label = bubble && lv_obj_get_child_count(bubble) ? lv_obj_get_child(bubble, 0) : nullptr;
    if (!label || lv_obj_get_group(label) != group || lv_obj_has_flag(label, LV_OBJ_FLAG_HIDDEN))
        return nullptr;
    return label;
}

static bool pagerFocusChatBubble(lv_group_t *group, lv_obj_t *bubble)
{
    lv_obj_t *label = pagerChatBubbleLabel(group, bubble);
    if (!label)
        return false;

    lv_group_focus_obj(label);
    return lv_group_get_focused(group) == label;
}

static bool pagerFocusChatBubbleWithoutScrolling(lv_group_t *group, lv_obj_t *bubble)
{
    lv_obj_t *label = pagerChatBubbleLabel(group, bubble);
    if (!label)
        return false;

    const bool scrollOnFocus = lv_obj_has_flag(label, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_remove_flag(label, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_group_focus_obj(label);
    if (scrollOnFocus)
        lv_obj_add_flag(label, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    return lv_group_get_focused(group) == label;
}

static lv_obj_t *pagerVisibleChatBubble(lv_obj_t *chat)
{
    const int32_t scrollTop = lv_obj_get_scroll_y(chat);
    const int32_t scrollBottom = scrollTop + lv_obj_get_height(chat);
    lv_obj_t *firstVisible = nullptr;
    for (uint32_t index = 0; index < lv_obj_get_child_count(chat); ++index) {
        lv_obj_t *bubble = lv_obj_get_child(chat, index);
        const int32_t top = lv_obj_get_y(bubble);
        const int32_t bottom = top + lv_obj_get_height(bubble);
        if (top >= scrollTop && bottom <= scrollBottom)
            return bubble;
        if (!firstVisible && top < scrollBottom && bottom > scrollTop)
            firstVisible = bubble;
    }
    return firstVisible;
}

bool pagerChatMessageFocused(lv_group_t *group)
{
    return group && pagerChatScrollTarget(group) != nullptr;
}

static bool pagerFocusChatInput(lv_group_t *group);

static void pagerScrollChatByMessage(lv_group_t *group, lv_obj_t *chat, int16_t diff)
{
    const uint32_t count = lv_obj_get_child_count(chat);
    const int32_t direction = diff > 0 ? 1 : -1;
    int32_t steps = diff > 0 ? diff : -static_cast<int32_t>(diff);
    int32_t currentIndex = pagerChatBubbleIndex(chat, lv_group_get_focused(group));
    if (currentIndex < 0)
        currentIndex = pagerChatBubbleIndex(chat, pagerVisibleChatBubble(chat));

    while (steps-- > 0) {
        if (currentIndex < 0)
            break;

        if (direction < 0 && currentIndex == 0) {
            if (lv_obj_get_scroll_y(chat) > 0)
                lv_obj_scroll_to_y(chat, 0, LV_ANIM_OFF);
            currentIndex = 0;
            break;
        }
        if (direction > 0 && currentIndex == static_cast<int32_t>(count) - 1) {
            if (lv_obj_get_scroll_bottom(chat) > 0)
                lv_obj_scroll_to_view(lv_obj_get_child(chat, count - 1), LV_ANIM_OFF);
            else {
                pagerFocusChatInput(group);
                return;
            }
            currentIndex = static_cast<int32_t>(count) - 1;
            break;
        }

        const int32_t targetIndex = currentIndex + direction;
        if (targetIndex < 0 || targetIndex >= static_cast<int32_t>(count))
            break;

        lv_obj_t *bubble = lv_obj_get_child(chat, static_cast<uint32_t>(targetIndex));
        if (direction > 0 && targetIndex == static_cast<int32_t>(count) - 1)
            lv_obj_scroll_to_view(bubble, LV_ANIM_OFF);
        else
            lv_obj_scroll_to_y(chat, lv_obj_get_y(bubble), LV_ANIM_OFF);
        currentIndex = targetIndex;
    }

    pagerFocusChatBubble(group, pagerVisibleChatBubble(chat));
}

bool pagerScrollChat(lv_group_t *group, int16_t diff)
{
    if (!group || !diff)
        return false;

    const bool inputFocused = lv_group_get_focused(group) == objects.message_input_area;
    lv_obj_t *chat = inputFocused ? pagerVisibleChatContainer() : pagerChatScrollTarget(group);
    if (!chat)
        return false;

    lv_obj_update_layout(chat);
    const uint32_t count = lv_obj_get_child_count(chat);
    const int32_t focusedIndex = pagerChatBubbleIndex(chat, lv_group_get_focused(group));
    if (diff > 0 && count > 0 && lv_obj_get_scroll_bottom(chat) <= 0) {
        if (lv_obj_get_scroll_top(chat) + lv_obj_get_scroll_bottom(chat) > 0) {
            lv_obj_t *lastBubble = lv_obj_get_child(chat, -1);
            lv_obj_send_event(chat, LV_EVENT_SCROLL_END, nullptr);
            if (lv_obj_get_child(chat, -1) != lastBubble) {
                if (inputFocused)
                    pagerFocusChatBubbleWithoutScrolling(group, pagerVisibleChatBubble(chat));
                return true;
            }
        }
        if (inputFocused) {
            pagerFocusChatBubbleWithoutScrolling(group, pagerVisibleChatBubble(chat));
            return true;
        }
        const int32_t lastIndex = static_cast<int32_t>(count) - 1;
        if (focusedIndex >= 0 && focusedIndex < lastIndex) {
            const int32_t nextIndex = focusedIndex + diff < lastIndex ? focusedIndex + diff : lastIndex;
            lv_obj_t *bubble = lv_obj_get_child(chat, static_cast<uint32_t>(nextIndex));
            lv_obj_scroll_to_view(bubble, LV_ANIM_OFF);
            pagerFocusChatBubble(group, bubble);
        } else if (focusedIndex == lastIndex) {
            pagerFocusChatInput(group);
        }
        return true;
    }

    if (lv_obj_get_scroll_top(chat) + lv_obj_get_scroll_bottom(chat) <= 0) {
        if (inputFocused && count > 0)
            pagerFocusChatBubbleWithoutScrolling(group, pagerVisibleChatBubble(chat));
        return true;
    }

    if (pagerFunctionModifierActive) {
        pagerScrollChatByMessage(group, chat, diff);
        return true;
    }

    lv_obj_t *label = lv_group_get_focused(group);
    while (label && label != chat && !lv_obj_check_type(label, &lv_label_class))
        label = lv_obj_get_parent(label);
    if (!lv_obj_check_type(label, &lv_label_class) && lv_obj_get_child_count(chat)) {
        lv_obj_t *bubble = lv_obj_get_child(chat, 0);
        label = bubble && lv_obj_get_child_count(bubble) ? lv_obj_get_child(bubble, 0) : nullptr;
    }

    int32_t lineHeight = 16;
    if (label) {
        const lv_font_t *font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
        if (font)
            lineHeight = lv_font_get_line_height(font);
    }
    lv_obj_scroll_by_bounded(chat, 0, -static_cast<int32_t>(diff) * lineHeight, LV_ANIM_OFF);
    pagerFocusChatBubbleWithoutScrolling(group, pagerVisibleChatBubble(chat));
    return true;
}

static bool pagerFocusChatInput(lv_group_t *group)
{
    if (!pagerChatScrollTarget(group))
        return false;
    lv_group_set_editing(group, false);
    lv_group_focus_obj(objects.message_input_area);
    return lv_group_get_focused(group) == objects.message_input_area;
}

bool pagerFocusChatInputFromKeyboard(lv_group_t *group)
{
    return pagerFocusChatInput(group);
}

#if defined(T_LORA_PAGER)
static bool pagerHasScrollableChatAncestor(lv_obj_t *obj)
{
    for (lv_obj_t *parent = lv_obj_get_parent(obj); parent && parent != objects.messages_panel;
         parent = lv_obj_get_parent(parent)) {
        if (lv_obj_has_flag(parent, LV_OBJ_FLAG_SCROLLABLE))
            return true;
    }
    return false;
}

static void pagerChatFocused(lv_event_t *event)
{
    lv_obj_t *target = static_cast<lv_obj_t *>(lv_event_get_target(event));
    lv_group_t *group = target ? lv_obj_get_group(target) : nullptr;
    if (group && pagerVisibleChatContainer())
        lv_group_set_editing(group, true);
}

static void pagerChatKey(lv_event_t *event)
{
    lv_indev_t *indev = lv_indev_active();
    if (!indev || lv_indev_get_type(indev) != LV_INDEV_TYPE_ENCODER)
        return;

    const uint32_t key = lv_event_get_key(event);
    if (key != LV_KEY_RIGHT && key != LV_KEY_LEFT)
        return;

    lv_obj_t *chat = pagerVisibleChatContainer();
    if (!chat)
        return;

    int32_t lineHeight = 16;
    if (lv_obj_get_child_count(chat)) {
        lv_obj_t *bubble = lv_obj_get_child(chat, 0);
        lv_obj_t *label = bubble && lv_obj_get_child_count(bubble) ? lv_obj_get_child(bubble, 0) : nullptr;
        if (label && lv_obj_get_child_count(label))
            label = lv_obj_get_child(label, 0);
        if (label) {
            const lv_font_t *font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
            if (font)
                lineHeight = lv_font_get_line_height(font);
        }
    }

    lv_obj_scroll_by_bounded(chat, 0, key == LV_KEY_RIGHT ? -lineHeight : lineHeight, LV_ANIM_OFF);
    lv_event_stop_processing(event);
}

void pagerSyncChatEncoderMode()
{
    static bool chatEncoderMode = false;
    lv_obj_t *input = objects.message_input_area;
    lv_group_t *group = input ? lv_obj_get_group(input) : nullptr;
    if (!group)
        return;

    lv_obj_t *chat = pagerVisibleChatContainer();
    lv_obj_t *focused = lv_group_get_focused(group);
    bool chatFocus = focused == input;
    for (lv_obj_t *parent = focused; chat && parent; parent = lv_obj_get_parent(parent)) {
        if (parent == chat) {
            chatFocus = true;
            break;
        }
    }
    if (chat && chatFocus) {
        lv_group_set_editing(group, true);
        chatEncoderMode = true;
    } else if (chatEncoderMode) {
        lv_group_set_editing(group, false);
        chatEncoderMode = false;
    }
}

static lv_obj_tree_walk_res_t pagerInstallChatScrollOnFocus(lv_obj_t *obj, void *);

static void pagerChatChildCreated(lv_event_t *event)
{
    auto *child = static_cast<lv_obj_t *>(lv_event_get_param(event));
    if (child)
        lv_obj_tree_walk(child, pagerInstallChatScrollOnFocus, nullptr);
}

static lv_obj_tree_walk_res_t pagerInstallChatScrollOnFocus(lv_obj_t *obj, void *)
{
    if (!obj)
        return LV_OBJ_TREE_WALK_NEXT;

    if (lv_obj_check_type(obj, &lv_label_class) && pagerHasScrollableChatAncestor(obj)) {
        lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_add_event_cb(obj, pagerChatFocused, LV_EVENT_FOCUSED, nullptr);
        lv_obj_add_event_cb(obj, pagerChatKey, LV_EVENT_KEY, nullptr);
    } else {
        lv_obj_add_event_cb(obj, pagerChatChildCreated, LV_EVENT_CHILD_CREATED, nullptr);
    }
    return LV_OBJ_TREE_WALK_NEXT;
}

void pagerInstallChatNavigation()
{
    lv_obj_add_event_cb(objects.message_input_area, pagerChatFocused, LV_EVENT_FOCUSED, nullptr);
    lv_obj_add_event_cb(objects.message_input_area, pagerChatKey, LV_EVENT_KEY, nullptr);
    if (objects.messages_panel)
        lv_obj_tree_walk(objects.messages_panel, pagerInstallChatScrollOnFocus, nullptr);
}
#endif
#endif
