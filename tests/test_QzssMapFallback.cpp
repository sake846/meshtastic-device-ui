#if __has_include("configuration.h")
#include "configuration.h"
#endif
#if HAS_TFT && (defined(VIEW_320x240) || defined(VIEW_240x320)) && defined(HAS_QZSS_DCR)

#include "graphics/map/QzssMapPopup.h"
#include "../source/graphics/map/QzssRegionData.h"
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

TEST_CASE("QZSS warnings keep the regions of each heading separate")
{
    const auto pages = QzssMap::parseWarnings("【通常】 12/11 14:32 発表\n気象情報（訂正）\n\n🌧 大雨特別警報\n東京都\n千葉県\n"
                                              "\n🌪 竜巻注意情報\n神奈川県 [QZSS ID=12345]");
    REQUIRE(pages.size() == 2);
    CHECK(pages[0].title == "（訂正）大雨特別警報");
    CHECK(pages[0].regions.size() == 2);
    CHECK(pages[1].regions.size() == 1);
    CHECK(pages[0].color != pages[1].color);
    CHECK(QzssMap::parseWarnings("気象情報\n🌧 大雨特別警報\n未登録").empty());
    CHECK(QzssMap::parseWarnings("気象情報\n🌧 大雨特別警報\n[1234 2/3] 未受信\n千葉県").empty());
}

TEST_CASE("QZSS warning popup cycles through local maps on both displays")
{
    if (!lv_is_initialized())
        lv_init();
    auto *previous = lv_display_get_default();
    for (int width : {320, 480}) {
        const int height = width == 320 ? 240 : 222;
        auto *display = lv_display_create(width, height);
        lv_display_set_default(display);
        std::vector<uint32_t> pixels(width * height);
        lv_display_set_color_format(display, LV_COLOR_FORMAT_ARGB8888);
        lv_display_set_buffers(display, pixels.data(), nullptr, pixels.size() * sizeof(uint32_t), LV_DISPLAY_RENDER_MODE_FULL);
        lv_display_set_flush_cb(display, [](lv_display_t *disp, const lv_area_t *, uint8_t *) { lv_display_flush_ready(disp); });
        auto pages = QzssMap::parseWarnings("気象情報\n🌧 大雨特別警報\n神奈川県\n\n🌪 竜巻注意情報\n千葉県");
        REQUIRE(pages.size() == 2);
        QzssMap::showPopup({}, nullptr, pages);
        lv_refr_now(display);
        auto *panel = lv_obj_get_child(lv_obj_get_child(lv_layer_top(), -1), 0);
        auto *next = lv_obj_get_child(panel, -1);
        for (const auto &page : pages) {
            const auto color = lv_color_to_u16(lv_color_hex(page.color));
            CHECK(std::count_if(pixels.begin(), pixels.end(), [color](uint32_t p) {
                return lv_color_to_u16(lv_color_hex(p)) == color;
            }) > 100);
            lv_obj_send_event(next, LV_EVENT_CLICKED, nullptr);
            lv_refr_now(display);
        }
        lv_display_delete(display);
    }
    if (previous)
        lv_display_set_default(previous);
}


TEST_CASE("Every packed warning region draws at both TFT sizes")
{
    for (int width : {294, 454}) {
        const int height = width == 294 ? 170 : 152;
        std::vector<uint16_t> pixels(width * height);
        for (const auto &region : QzssMap::regions) {
            CAPTURE(width);
            CAPTURE(region.name);
            const QzssMap::WarningPage page{"", 0xe83b40, {&region}};
            const auto color = lv_color_to_u16(lv_color_hex(page.color));
            const auto name = QzssMap::drawWarning(page, pixels.data(), width, height, width, {});
            CHECK(name == region.name);
            CHECK(std::find(pixels.begin(), pixels.end(), color) != pixels.end());
        }
    }
}
#endif
