#include "graphics/view/TFT/PagerNavigation.h"

#if defined(INPUTDRIVER_ROTARY_TYPE)
#include "RotaryEncoder.h"
#include "graphics/driver/DisplayDriver.h"
#include "graphics/view/TFT/ChatMessageInteraction.h"
#include "input/InputDriver.h"
#include "ui.h"
#include <Arduino.h>

namespace
{
class PagerRotaryInputDriver final : public InputDriver
{
  public:
    PagerRotaryInputDriver(DisplayDriver *display)
        : displayDriver(display),
          rotary(INPUTDRIVER_ROTARY_UP, INPUTDRIVER_ROTARY_DOWN, INPUTDRIVER_ROTARY_BTN)
    {
        rotaryInstance = &rotary;
    }

    void init() override
    {
        encoder = lv_indev_create();
        lv_indev_set_type(encoder, LV_INDEV_TYPE_ENCODER);
        lv_indev_set_read_cb(encoder, encoder_read);
        lv_indev_set_user_data(encoder, this);
        if (!inputGroup) {
            inputGroup = lv_group_create();
            lv_group_set_default(inputGroup);
        }
        lv_indev_set_group(encoder, inputGroup);
        attachInterrupt(INPUTDRIVER_ROTARY_UP, rotary_interrupt, CHANGE);
        attachInterrupt(INPUTDRIVER_ROTARY_DOWN, rotary_interrupt, CHANGE);
    }

  private:
    static void rotary_interrupt()
    {
        portENTER_CRITICAL_ISR(&rotaryLock);
        switch (rotaryInstance->process()) {
        case RotaryEncoder::DIRECTION_CW:
            if (encoderDiff < INT16_MAX)
                encoderDiff++;
            break;
        case RotaryEncoder::DIRECTION_CCW:
            if (encoderDiff > INT16_MIN)
                encoderDiff--;
            break;
        default:
            break;
        }
        portEXIT_CRITICAL_ISR(&rotaryLock);
    }

    static void encoder_read(lv_indev_t *indev, lv_indev_data_t *data)
    {
        const bool buttonPressed = rotaryInstance && rotaryInstance->readButton() == RotaryEncoder::BUTTON_PRESSED;
        const bool blankScreen = lv_screen_active() == objects.blank_screen;
        if (blankScreen && buttonPressed)
            suppressEncoderClick = true;
        lv_group_t *group = indev ? lv_indev_get_group(indev) : nullptr;
        if (buttonPressed && !suppressEncoderClick && pagerFunctionModifierActive) {
            if (pagerChatMessageFocused(group)) {
                pagerClearFunctionModifier();
            } else {
                pagerClearFunctionModifier();
                if (!pagerHandleBack(indev) && group) {
                    lv_group_send_data(group, LV_KEY_ESC);
                    lv_obj_t *target = lv_group_get_focused(group);
                    if (target)
                        lv_obj_send_event(target, LV_EVENT_CANCEL, indev);
                }
                suppressEncoderClick = true;
            }
        }
        lv_obj_t *focused = group ? lv_group_get_focused(group) : nullptr;
        if (buttonPressed && !suppressEncoderClick && group && focused && pagerChatMessageFocused(group)) {
            if (pagerFunctionModifierActive)
                pagerClearFunctionModifier();
            handlePagerChatPress(group, focused, indev, suppressEncoderClick);
        }
        if (buttonPressed && !suppressEncoderClick && group && focused && lv_obj_check_type(focused, &lv_textarea_class)) {
            lv_group_set_editing(group, false);
            lv_group_focus_next(group);
            suppressEncoderClick = true;
        }
        portENTER_CRITICAL(&rotaryLock);
        const int16_t diff = encoderDiff;
        encoderDiff = 0;
        portEXIT_CRITICAL(&rotaryLock);
        if (blankScreen && (diff || buttonPressed)) {
            auto *driver = static_cast<PagerRotaryInputDriver *>(lv_indev_get_user_data(indev));
            if (driver && driver->displayDriver)
                driver->displayDriver->forceWakeup();
        }
        if (diff || buttonPressed)
            lv_display_trigger_activity(lv_indev_get_display(indev));
        data->key = suppressEncoderClick ? 0 : LV_KEY_ENTER;
        lv_obj_t *focusTarget = group ? lv_group_get_focused(group) : nullptr;
        const bool editingSlider = group && lv_group_get_editing(group) && focusTarget &&
                                   lv_obj_check_type(focusTarget, &lv_slider_class);
        const int16_t adjustedDiff = diff == INT16_MIN ? INT16_MAX : -diff;
        int32_t encDiff = pagerMoveFocus(group, diff) ? 0 : (editingSlider ? adjustedDiff : diff);
        if (editingSlider && focusTarget == objects.screen_timeout_slider &&
            lv_slider_get_value(focusTarget) + encDiff > 5) {
            if (encDiff > INT16_MAX / 5)
                encDiff = INT16_MAX / 5;
            else if (encDiff < INT16_MIN / 5)
                encDiff = INT16_MIN / 5;
            encDiff *= 5;
        }
        data->enc_diff = static_cast<int16_t>(encDiff);
        data->state = buttonPressed && !suppressEncoderClick ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        if (!buttonPressed)
            suppressEncoderClick = false;
    }

    DisplayDriver *displayDriver;
    RotaryEncoder rotary;
    inline static RotaryEncoder *rotaryInstance = nullptr;
    inline static int16_t encoderDiff = 0;
    inline static portMUX_TYPE rotaryLock = portMUX_INITIALIZER_UNLOCKED;
    inline static bool suppressEncoderClick = false;
};
} // namespace

InputDriver *createPagerRotaryInputDriver(DisplayDriver *display)
{
    return new PagerRotaryInputDriver(display);
}
#endif
