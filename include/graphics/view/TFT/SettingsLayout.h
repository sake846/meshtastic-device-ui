#pragma once

#include "lvgl.h"

void applySettingsSwitchStyle(lv_obj_t *toggle, bool highlightPressed = true);
void applySettingsSliderStyle(lv_obj_t *slider);
#if !defined(T_DECK)
void compactSettingsDropdownList(lv_event_t *event);
lv_obj_tree_walk_res_t applySettingsControlStyle(lv_obj_t *obj, void *);
void settingsFlexPanelLayout(lv_obj_t *panel);
void settingsFlexPanelChildCreated(lv_event_t *event);
#if !defined(T_LORA_PAGER)
void centerSettingsPanelDescriptions(lv_obj_t *panel);
void normalizeSettingsTwoRowForm(lv_obj_t *panel);
#endif
#endif

#if defined(T_LORA_PAGER)
void pagerApplySettingsLayout();
#endif
