#pragma once

struct QzssSettingsUiCallbacks;

void serviceQzssSettings(const QzssSettingsUiCallbacks &callbacks);
void createQzssStatus();
void startQzssStatus();
void refreshQzssStatus();
