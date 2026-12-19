#pragma once

#include "lvgl.h"
#include <cstdint>

#if defined(INPUTDRIVER_ROTARY_TYPE)
class DisplayDriver;
class InputDriver;

InputDriver *createPagerRotaryInputDriver(DisplayDriver *display);
void pagerSetActiveMenuButton(lv_obj_t *button);
void pagerApplyInsetFocus(lv_obj_t *obj);
void pagerInstallFocusStyles();
void pagerApplyScrollOnFocus(lv_obj_t *panel);
bool pagerMoveFocus(lv_group_t *group, int16_t diff);
bool pagerHandleBack(lv_indev_t *indev);
bool pagerScrollChat(lv_group_t *group, int16_t diff);
bool pagerChatMessageFocused(lv_group_t *group);
bool pagerFocusChatInputFromKeyboard(lv_group_t *group);
void pagerSetMessageUnitScrollIndicator(bool active);
extern bool pagerFunctionModifierActive;
void pagerClearFunctionModifier();
#endif

#if defined(T_LORA_PAGER)
void pagerInstallChatNavigation();
void pagerSyncChatEncoderMode();
#endif
