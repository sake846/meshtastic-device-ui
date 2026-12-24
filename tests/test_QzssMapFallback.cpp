#if __has_include("configuration.h")
#include "configuration.h"
#endif
#if HAS_TFT && (defined(VIEW_320x240) || defined(VIEW_240x320)) && defined(HAS_QZSS_DCR)

#include "graphics/map/QzssMapPopup.h"
#include "lvgl.h"
#include <doctest/doctest.h>
#include <vector>

TEST_CASE("QZSS popup renders the fallback map without storage")
{
    if (!lv_is_initialized())
        lv_init();
    auto *previousDisplay = lv_display_get_default();
    auto *display = lv_display_create(320, 240);
    lv_display_set_default(display);
    std::vector<uint32_t> pixels(320 * 240);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_ARGB8888);
    lv_display_set_buffers(display, pixels.data(), nullptr, pixels.size() * sizeof(uint32_t), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, [](lv_display_t *disp, const lv_area_t *, uint8_t *) { lv_display_flush_ready(disp); });

    QzssMap::showPopup({{35.68, 139.76, "Tokyo"}, {34.69, 135.50, "Osaka"}}, nullptr);
    lv_refr_now(display);
    size_t linePixels = 0;
    for (const auto pixel : pixels)
        if ((pixel & 0xffffff) == 0x747e80)
            ++linePixels;
    CHECK(linePixels > 0);

    lv_display_delete(display);
    if (previousDisplay)
        lv_display_set_default(previousDisplay);
}
#endif
