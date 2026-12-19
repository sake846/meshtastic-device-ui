#pragma once

#include "lvgl.h"
#include <cstddef>
#include <cstdint>

#if defined(INPUTDRIVER_ROTARY_TYPE) || defined(MESHTASTIC_DEVICE_UI_JAPANESE_IME)
void initializeChatInputUi(lv_color_t background);
#endif

#if defined(MESHTASTIC_DEVICE_UI_JAPANESE_IME)
void showJapaneseInput(const char *error = nullptr);
void hideJapaneseInput();
void showChatLengthError();
bool isJapaneseInputComposing();
bool commitJapaneseInput(lv_obj_t *textarea, size_t byteLimit);
void handleJapaneseInputEvent(lv_event_t *event, uint32_t key, size_t (*byteLimit)());
#endif
