#if HAS_TFT && defined(VIEW_320x240) || defined(VIEW_240x320)
#include "graphics/view/TFT/ChatInputUi.h"
#include "lvgl_private.h"
#include "ui.h"
#if defined(MESHTASTIC_DEVICE_UI_JAPANESE_IME)
#include "input/JapaneseIme.h"
#include "device_ui_japanese_dictionary.h"
#include "device_ui_japanese_font.h"
#include "input/I2CKeyboardInputDriver.h"
#include <cstring>
#include <string>
#endif

#if defined(INPUTDRIVER_ROTARY_TYPE) || defined(MESHTASTIC_DEVICE_UI_JAPANESE_IME)
namespace
{
lv_obj_t *chatInputModeIndicator = nullptr;
#if defined(INPUTDRIVER_ROTARY_TYPE)
bool messageUnitScrollActive = false;
#endif
#if defined(MESHTASTIC_DEVICE_UI_JAPANESE_IME)
bool japaneseInputIndicatorVisible = false;
#endif

void updateChatInputModeIndicator()
{
    const char *text = nullptr;
#if defined(MESHTASTIC_DEVICE_UI_JAPANESE_IME)
    if (japaneseInputIndicatorVisible)
        text = "日本語";
#endif
#if defined(INPUTDRIVER_ROTARY_TYPE)
    if (!text && messageUnitScrollActive)
        text = "高速";
#endif
    if (!chatInputModeIndicator)
        return;
    lv_obj_set_height(chatInputModeIndicator, lv_obj_get_height(objects.message_input_area));
    lv_obj_align_to(chatInputModeIndicator, objects.message_input_area, LV_ALIGN_OUT_RIGHT_MID, 0, 0);
    if (text) {
        lv_label_set_text(chatInputModeIndicator, text);
        lv_obj_set_hidden(chatInputModeIndicator, false);
        lv_obj_move_foreground(chatInputModeIndicator);
    } else {
        lv_obj_set_hidden(chatInputModeIndicator, true);
    }
}
} // namespace
#endif

#if defined(INPUTDRIVER_ROTARY_TYPE)
void pagerSetMessageUnitScrollIndicator(bool active)
{
    messageUnitScrollActive = active;
    updateChatInputModeIndicator();
}
#endif

#if defined(MESHTASTIC_DEVICE_UI_JAPANESE_IME)
namespace
{
JapaneseIme japaneseIme(japaneseDictionary);
bool japaneseInputEnabled = false;
lv_obj_t *japaneseInputStatus = nullptr;
} // namespace

void showJapaneseInput(const char *error)
{
    japaneseInputIndicatorVisible = japaneseInputEnabled;
    updateChatInputModeIndicator();

    if (!japaneseInputEnabled && !error) {
        lv_obj_set_hidden(japaneseInputStatus, true);
        return;
    }
    if (!error && !japaneseIme.composing()) {
        lv_obj_set_hidden(japaneseInputStatus, true);
        return;
    }

    std::string status;
    if (error) {
        status = error;
    } else {
        if (japaneseIme.composing()) {
            if (japaneseIme.candidateCount()) {
                status += std::to_string(japaneseIme.candidateNumber()) + "/" + std::to_string(japaneseIme.candidateCount());
                status += "  ";
            }
            status += japaneseIme.text();
        }
    }
    lv_label_set_text(japaneseInputStatus, status.c_str());
    lv_obj_move_foreground(japaneseInputStatus);
    lv_obj_set_hidden(japaneseInputStatus, false);
}

void showChatLengthError()
{
    showJapaneseInput(japaneseInputEnabled ? "メッセージが長すぎます" : "Message too long");
}

bool commitJapaneseInput(lv_obj_t *textarea, size_t byteLimit)
{
    const auto text = japaneseIme.text(true);
    const char *draft = lv_textarea_get_text(textarea);
    const auto charLimit = lv_textarea_get_max_length(textarea);
    if (std::strlen(draft) + text.size() > byteLimit ||
        (charLimit && lv_text_get_encoded_length(draft) + lv_text_get_encoded_length(text.c_str()) > charLimit)) {
        showChatLengthError();
        return false;
    }
    lv_textarea_add_text(textarea, text.c_str());
    japaneseIme.clear();
    showJapaneseInput();
    return true;
}

#endif

#if defined(INPUTDRIVER_ROTARY_TYPE) || defined(MESHTASTIC_DEVICE_UI_JAPANESE_IME)
void initializeChatInputUi(lv_color_t background)
{
#if defined(MESHTASTIC_DEVICE_UI_JAPANESE_IME)
    lv_obj_set_style_text_font(objects.message_input_area, &device_ui_japanese_font, LV_PART_MAIN);
    japaneseInputStatus = lv_label_create(objects.messages_panel);
    lv_obj_set_width(japaneseInputStatus, LV_PCT(85));
    lv_obj_align(japaneseInputStatus, LV_ALIGN_BOTTOM_LEFT, 6, -27);
    lv_obj_set_style_text_font(japaneseInputStatus, &device_ui_japanese_font, LV_PART_MAIN);
#endif
#if defined(INPUTDRIVER_ROTARY_TYPE) || defined(MESHTASTIC_DEVICE_UI_JAPANESE_IME)
    chatInputModeIndicator = lv_label_create(objects.messages_panel);
    lv_obj_set_size(chatInputModeIndicator, LV_PCT(13), 28);
    lv_obj_set_floating(chatInputModeIndicator, true);
    lv_obj_set_style_text_align(chatInputModeIndicator, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
#if defined(MESHTASTIC_DEVICE_UI_JAPANESE_IME)
    lv_obj_set_style_text_font(chatInputModeIndicator, &device_ui_japanese_font, LV_PART_MAIN);
#endif
    lv_obj_set_style_text_color(chatInputModeIndicator, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_bg_color(chatInputModeIndicator, background, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(chatInputModeIndicator, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_hor(chatInputModeIndicator, 0, LV_PART_MAIN);
    lv_obj_set_hidden(chatInputModeIndicator, true);
    updateChatInputModeIndicator();
#endif
#if defined(MESHTASTIC_DEVICE_UI_JAPANESE_IME)
    lv_obj_set_style_text_color(japaneseInputStatus, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_bg_color(japaneseInputStatus, background, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(japaneseInputStatus, LV_OPA_COVER, LV_PART_MAIN);
    lv_label_set_long_mode(japaneseInputStatus, LV_LABEL_LONG_DOT);
    lv_obj_set_floating(japaneseInputStatus, true);
    lv_obj_set_hidden(japaneseInputStatus, true);
    TLoraPagerKeyboardInputDriver::setJapaneseImeTarget(objects.message_input_area);
    TDeckKeyboardInputDriver::setJapaneseImeTarget(objects.message_input_area);
#endif
}
#endif

#if defined(MESHTASTIC_DEVICE_UI_JAPANESE_IME)
bool isJapaneseInputComposing()
{
    return japaneseIme.composing();
}

void hideJapaneseInput()
{
    japaneseInputIndicatorVisible = false;
    updateChatInputModeIndicator();
    lv_obj_set_hidden(japaneseInputStatus, true);
}

void handleJapaneseInputEvent(lv_event_t *e, uint32_t key, size_t (*byteLimit)())
{
    auto *textarea = lv_event_get_target_obj(e);
    const auto commit = [textarea, byteLimit]() { return commitJapaneseInput(textarea, byteLimit()); };
    if (key == JapaneseIme::toggleKey) {
        lv_event_stop_processing(e);
        if (!japaneseIme.composing() || commit()) {
            japaneseInputEnabled = !japaneseInputEnabled;
            showJapaneseInput();
        }
    } else if (japaneseInputEnabled && key <= 0x7F && japaneseIme.accepts(static_cast<char>(key))) {
        lv_event_stop_processing(e);
        if (japaneseIme.candidateNumber() && !commit())
            return;
        if (japaneseIme.append(static_cast<char>(key)))
            showJapaneseInput();
        else
            showChatLengthError();
    } else if (japaneseInputEnabled && japaneseIme.composing()) {
        if (key == ' ' || key == LV_KEY_BACKSPACE) {
            lv_event_stop_processing(e);
            if (key == ' ')
                japaneseIme.cycleCandidate();
            else
                japaneseIme.backspace();
            showJapaneseInput();
        } else if (key != LV_KEY_ENTER && key != LV_KEY_ESC && !commit()) {
            lv_event_stop_processing(e);
        }
    } else {
        showJapaneseInput();
    }
}
#endif
#endif
