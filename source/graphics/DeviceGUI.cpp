#include "graphics/DeviceGUI.h"
#include "graphics/driver/DisplayDriver.h"
#include "graphics/driver/DisplayDriverConfig.h"
#include "input/I2CKeyboardScanner.h"
#include "input/InputDriver.h"

#include "input/I2CKeyboardInputDriver.h"
static I2CKeyboardInputDriver *keyboardDriver = nullptr;

#if LV_USE_LIBINPUT
#include "input/LinuxInputDriver.h"
static LinuxInputDriver *linuxInputDriver = nullptr;
#else
#if defined(INPUTDRIVER_ENCODER_TYPE)
#include "input/EncoderInputDriver.h"
static EncoderInputDriver *encoderDriver = nullptr;
#endif
#if defined(INPUTDRIVER_MATRIX_TYPE)
#include "input/KeyMatrixInputDriver.h"
static KeyMatrixInputDriver *keyMatrixDriver = nullptr;
#endif
#if defined(INPUTDRIVER_BUTTON_TYPE)
#include "input/ButtonInputDriver.h"
static ButtonInputDriver *buttonDriver = nullptr;
#endif
#if defined(INPUTDRIVER_DIRECTIONALPAD_TYPE)
#include "input/DirectionalPadInputDriver.h"
static DirectionalPadInputDriver *padDriver = nullptr;
#endif
#endif
#include "lvgl.h"
#include "ui.h"
#if defined(INPUTDRIVER_ROTARY_TYPE)
#include "graphics/view/TFT/PagerNavigation.h"
static InputDriver *pagerRotaryDriver = nullptr;
#endif

#include "util/ILog.h"

DeviceGUI::DeviceGUI(const DisplayDriverConfig *cfg, DisplayDriver *driver) : displaydriver(driver), inputdriver(nullptr)
{

#if LV_USE_LIBINPUT
    if (cfg) {
        linuxInputDriver = new LinuxInputDriver(cfg->keyboard(), cfg->pointer(), cfg->keyboardNavigation(), cfg->cursorMode());
        inputdriver = linuxInputDriver;
    }
#endif
#if defined(INPUTDRIVER_ENCODER_TYPE)
    encoderDriver = new EncoderInputDriver;
#endif
#if defined(INPUTDRIVER_MATRIX_TYPE)
    keyMatrixDriver = new KeyMatrixInputDriver;
#endif
#if defined(INPUTDRIVER_BUTTON_TYPE)
    buttonDriver = new ButtonInputDriver;
#endif
#if defined(INPUTDRIVER_DIRECTIONALPAD_TYPE)
    padDriver = new DirectionalPadInputDriver;
#endif

#if defined(INPUTDRIVER_ROTARY_TYPE)
    pagerRotaryDriver = createPagerRotaryInputDriver(displaydriver);
#endif

    if (!inputdriver)
        inputdriver = InputDriver::instance();
}

void DeviceGUI::init(IClientBase *client)
{
    ILOG_DEBUG("Display driver init...");
    displaydriver->init(this);

    ILOG_DEBUG("Input driver init...");
    I2CKeyboardScanner scanner;
    keyboardDriver = scanner.scan();
    if (keyboardDriver)
        keyboardDriver->init();
#if LV_USE_LIBINPUT
    if (linuxInputDriver)
        linuxInputDriver->init();
#endif
#if defined(INPUTDRIVER_ENCODER_TYPE)
    if (encoderDriver)
        encoderDriver->init();
#endif
#if defined(INPUTDRIVER_MATRIX_TYPE)
    if (keyMatrixDriver)
        keyMatrixDriver->init();
#endif
#if defined(INPUTDRIVER_BUTTON_TYPE)
    if (buttonDriver)
        buttonDriver->init();
#endif
#if defined(INPUTDRIVER_DIRECTIONALPAD_TYPE)
    if (padDriver)
        padDriver->init();
#endif

#if defined(INPUTDRIVER_ROTARY_TYPE)
    if (pagerRotaryDriver)
        pagerRotaryDriver->init();
#endif

    displaydriver->printConfig();
}

void DeviceGUI::toggleDisplay(void)
{
    displaydriver->toggleDisplay();
}

void DeviceGUI::wakeDisplayForMessage(uint32_t durationMs)
{
    if (durationMs)
        messageDisplayWakeRequestMs.store(durationMs, std::memory_order_release);
}

void DeviceGUI::cancelMessageDisplayWake()
{
    messageDisplayWakeRequestMs.store(0, std::memory_order_release);
    cancelMessageDisplayWakeRequest.store(true, std::memory_order_release);
}

void DeviceGUI::serviceMessageDisplayWake()
{
    if (!displaydriver)
        return;

    if (cancelMessageDisplayWakeRequest.exchange(false, std::memory_order_acq_rel)) {
        messageDisplayWakeRequestMs.store(0, std::memory_order_release);
        if (messageDisplayWakeActive && displaydriver->getScreenTimeout() == messageDisplayWakeTimeout)
            displaydriver->setScreenTimeout(messageDisplayWakeOriginalTimeout);
        messageDisplayWakeActive = false;
        messageDisplayWakeAwaitingWake = false;
        messageDisplayWakeTimedOut = false;
        return;
    }

    const uint32_t requestedDuration = messageDisplayWakeRequestMs.exchange(0, std::memory_order_acq_rel);
    if (requestedDuration && displaydriver->isPowersaving()) {
        const uint32_t requestedSeconds = requestedDuration / 1000U + (requestedDuration % 1000U != 0);
        const uint16_t timeout = static_cast<uint16_t>(requestedSeconds > 65535U ? 65535U : requestedSeconds);
        if (!messageDisplayWakeActive || displaydriver->getScreenTimeout() != timeout)
            messageDisplayWakeOriginalTimeout = displaydriver->getScreenTimeout();
        messageDisplayWakeTimeout = timeout;
        messageDisplayWakeDurationMs = requestedDuration;
        messageDisplayWakeActive = true;
        messageDisplayWakeAwaitingWake = true;
        messageDisplayWakeTimedOut = false;
        displaydriver->setScreenTimeout(timeout);
        if (auto *display = displaydriver->getDisplay())
            lv_display_trigger_activity(display);
        displaydriver->forceWakeup();
    }

    if (!messageDisplayWakeActive)
        return;

    const bool powersaving = displaydriver->isPowersaving();
    if (messageDisplayWakeAwaitingWake && !powersaving) {
        messageDisplayWakeAwaitingWake = false;
        messageDisplayWakeStartedAt = lv_tick_get();
    } else if (messageDisplayWakeTimedOut && powersaving) {
        if (displaydriver->getScreenTimeout() == messageDisplayWakeTimeout)
            displaydriver->setScreenTimeout(messageDisplayWakeOriginalTimeout);
        messageDisplayWakeActive = false;
        messageDisplayWakeTimedOut = false;
    } else if (!messageDisplayWakeAwaitingWake &&
               lv_tick_elaps(messageDisplayWakeStartedAt) >= messageDisplayWakeDurationMs) {
        if (powersaving) {
            if (displaydriver->getScreenTimeout() == messageDisplayWakeTimeout)
                displaydriver->setScreenTimeout(messageDisplayWakeOriginalTimeout);
            messageDisplayWakeActive = false;
            messageDisplayWakeTimedOut = false;
        } else {
            messageDisplayWakeTimedOut = true;
        }
    }
}

void DeviceGUI::wakeDisplayForMotion()
{
    motionDisplayWakeRequested.store(true);
}

void DeviceGUI::task_handler(void)
{
    if (motionDisplayWakeRequested.exchange(false)) {
        cancelMessageDisplayWake();
        displaydriver->forceWakeup();
    }
    displaydriver->task_handler();
    serviceMessageDisplayWake();
    displaySleeping.store(displaydriver->isPowersaving());
#if defined(INPUTDRIVER_ROTARY_TYPE)
    if (pagerRotaryDriver)
        pagerRotaryDriver->task_handler();
#endif
}

DeviceGUI::~DeviceGUI()
{
    delete inputdriver;
}

void DeviceGUI::prepareSleep(void)
{
    if (inputdriver)
        inputdriver->prepareSleep();
}

void DeviceGUI::wakeUp(void)
{
    if (inputdriver)
        inputdriver->wakeUp();
}
