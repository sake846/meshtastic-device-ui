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
    bool pager = false;
    bool suppressClick = false;
    int navigations = 0;
    int clicksOnNext = 0;
    int mapClicks = 0;

    explicit Fixture(lv_indev_type_t type, bool usePager = false, bool mapMessage = false) : pager(usePager)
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
        if (mapMessage) {
            lv_obj_add_event_cb(
                message, [](lv_event_t *event) { ++static_cast<Fixture *>(lv_event_get_user_data(event))->mapClicks; },
                LV_EVENT_CLICKED, this);
        } else {
            attachChatNodeLongPress(
                message,
                [](lv_event_t *event) {
                    auto *self = static_cast<Fixture *>(lv_event_get_user_data(event));
                    ++self->navigations;
                    finishChatNodePress();
                    lv_group_focus_obj(self->next);
                },
                this);
        }
        if (pager)
            lv_group_set_editing(group, true);
        lv_obj_update_layout(screen);

        indev = lv_indev_create();
        lv_indev_set_type(indev, type);
        lv_indev_set_display(indev, display);
        lv_indev_set_user_data(indev, this);
        lv_indev_set_group(indev, group);
        lv_indev_set_long_press_time(indev, 10);
        lv_indev_set_read_cb(indev, [](lv_indev_t *device, lv_indev_data_t *data) {
            auto *self = static_cast<Fixture *>(lv_indev_get_user_data(device));
            if (self->pager && self->state == LV_INDEV_STATE_PRESSED && !self->suppressClick) {
                lv_obj_t *focused = lv_group_get_focused(self->group);
                if (focused == self->message)
                    handlePagerChatPress(self->group, focused, device, self->suppressClick);
            }
            data->state = self->suppressClick ? LV_INDEV_STATE_RELEASED : self->state;
            data->key = self->suppressClick ? 0 : LV_KEY_ENTER;
            if (self->state == LV_INDEV_STATE_RELEASED)
                self->suppressClick = false;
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

TEST_CASE("Pager rotary uses long press for a node and short press for a QZSS map")
{
    SUBCASE("node")
    {
        Fixture fixture(LV_INDEV_TYPE_ENCODER, true);
        fixture.press();
        fixture.release();
        CHECK(fixture.navigations == 0);
        fixture.press();
        fixture.hold();
        CHECK(fixture.navigations == 1);
        fixture.hold();
        fixture.release();
        CHECK(fixture.navigations == 1);
        CHECK(fixture.clicksOnNext == 0);
    }
    SUBCASE("QZSS map")
    {
        Fixture fixture(LV_INDEV_TYPE_ENCODER, true, true);
        fixture.press();
        CHECK(fixture.mapClicks == 1);
        fixture.hold();
        fixture.release();
        CHECK(fixture.mapClicks == 1);
        CHECK(fixture.navigations == 0);
    }
}
