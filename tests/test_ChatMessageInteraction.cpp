#include "graphics/view/TFT/ChatMessageInteraction.h"
#include <doctest/doctest.h>

namespace
{
struct Fixture {
    lv_display_t *previousDisplay;
    lv_display_t *display;
    lv_obj_t *screen;
    lv_obj_t *message;
    lv_obj_t *next;
    lv_group_t *group;
    lv_indev_t *indev;
    lv_indev_state_t state = LV_INDEV_STATE_RELEASED;
    int navigations = 0;
    int clicksOnNext = 0;

    explicit Fixture(lv_indev_type_t type)
    {
        if (!lv_is_initialized())
            lv_init();
        previousDisplay = lv_display_get_default();
        display = lv_display_create(320, 240);
        lv_display_set_default(display);
        screen = lv_obj_create(nullptr);
        lv_obj_set_style_pad_all(screen, 0, LV_PART_MAIN);
        lv_screen_load(screen);
        message = lv_label_create(screen);
        lv_label_set_text(message, "Received message");
        lv_obj_set_pos(message, 10, 10);
        lv_obj_set_size(message, 160, 35);
        lv_obj_add_flag(message, LV_OBJ_FLAG_CLICKABLE);
        next = lv_button_create(screen);
        lv_obj_set_pos(next, 200, 10);
        lv_obj_add_event_cb(
            next, [](lv_event_t *event) { ++static_cast<Fixture *>(lv_event_get_user_data(event))->clicksOnNext; },
            LV_EVENT_CLICKED, this);

        group = lv_group_create();
        lv_group_add_obj(group, message);
        lv_group_add_obj(group, next);
        lv_group_focus_obj(message);
        attachChatNodeLongPress(
            message,
            [](lv_event_t *event) {
                auto *self = static_cast<Fixture *>(lv_event_get_user_data(event));
                ++self->navigations;
                finishChatNodePress();
                lv_group_focus_obj(self->next);
            },
            this);
        lv_obj_update_layout(screen);

        indev = lv_indev_create();
        lv_indev_set_type(indev, type);
        lv_indev_set_display(indev, display);
        lv_indev_set_user_data(indev, this);
        lv_indev_set_group(indev, group);
        lv_indev_set_long_press_time(indev, 10);
        lv_indev_set_read_cb(indev, [](lv_indev_t *device, lv_indev_data_t *data) {
            auto *self = static_cast<Fixture *>(lv_indev_get_user_data(device));
            data->state = self->state;
            data->key = LV_KEY_ENTER;
            data->point = {20, 20};
        });
    }

    ~Fixture()
    {
        lv_indev_delete(indev);
        lv_group_delete(group);
        lv_display_delete(display);
        if (previousDisplay)
            lv_display_set_default(previousDisplay);
    }

    void press()
    {
        state = LV_INDEV_STATE_PRESSED;
        lv_indev_read(indev);
    }
    void hold()
    {
        lv_tick_inc(50);
        lv_indev_read(indev);
    }
    void release()
    {
        state = LV_INDEV_STATE_RELEASED;
        lv_indev_read(indev);
    }
};
} // namespace

TEST_CASE("Received chat opens its node only on long press")
{
    lv_indev_type_t type = LV_INDEV_TYPE_POINTER;
    SUBCASE("touch")
    {
        type = LV_INDEV_TYPE_POINTER;
    }
    SUBCASE("keyboard")
    {
        type = LV_INDEV_TYPE_KEYPAD;
    }
    SUBCASE("encoder")
    {
        type = LV_INDEV_TYPE_ENCODER;
    }
    Fixture fixture(type);
    CHECK_FALSE(lv_obj_has_flag(fixture.message, LV_OBJ_FLAG_SCROLLABLE));
    fixture.press();
    fixture.release();
    CHECK(fixture.navigations == 0);
    fixture.press();
    fixture.hold();
    CHECK(fixture.navigations == 1);
    fixture.release();
    CHECK(fixture.navigations == 1);
    CHECK(fixture.clicksOnNext == 0);
}
