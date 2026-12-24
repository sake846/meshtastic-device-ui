#include "graphics/map/MapTile.h"
#include "graphics/map/MapTileSettings.h"
#include <cstring>
#include <doctest/doctest.h>
#include <vector>

extern OSMTiles<lv_obj_t> *osm;

class TestFallbackTile : public MapTile
{
  public:
    TestFallbackTile(uint32_t x = 227, uint32_t y = 100) : MapTile(x, y) {}
    bool isFallback() const { return fallbackActive; }
    const void *source() const { return lv_image_get_src(img); }
};

TEST_CASE("Map tile uses fallback until a tile is available")
{
    if (!lv_is_initialized())
        lv_init();
    if (!lv_display_get_default())
        lv_display_create(320, 240);
    auto *screen = lv_obj_create(nullptr);
    auto *previous = osm;
    bool available = false;
    osm = OSMTiles<lv_obj_t>::create([&](const char *, lv_obj_t *) { return available; });
    const uint8_t previousZoom = MapTileSettings::getZoomLevel();
    MapTileSettings::setZoomLevel(8);
    {
        TestFallbackTile tile;
        CHECK_FALSE(tile.load(screen, 0, 0, nullptr));
        CHECK(tile.isFallback());

        auto *invalid = static_cast<lv_image_dsc_t *>(lv_malloc(sizeof(lv_image_dsc_t)));
        std::memset(invalid, 0, sizeof(*invalid));
        tile.applyImage(invalid);
        CHECK(tile.isFallback());

        auto *image = static_cast<lv_image_dsc_t *>(lv_malloc(sizeof(lv_image_dsc_t)));
        std::memset(image, 0, sizeof(*image));
        image->header.magic = LV_IMAGE_HEADER_MAGIC;
        image->header.flags = LV_IMAGE_FLAGS_USER1;
        image->header.cf = LV_COLOR_FORMAT_RGB565;
        image->header.w = 1;
        image->header.h = 1;
        image->header.stride = 2;
        image->data_size = 2;
        image->data = static_cast<uint8_t *>(lv_malloc(2));
        tile.applyImage(image);
        CHECK_FALSE(tile.isFallback());

        available = true;
        CHECK(tile.load(screen, 0, 0, nullptr));
        CHECK_FALSE(tile.isFallback());
    }
    {
        available = false;
        uint16_t pixel = 0;
        lv_image_dsc_t placeholder{};
        placeholder.header.magic = LV_IMAGE_HEADER_MAGIC;
        placeholder.header.cf = LV_COLOR_FORMAT_RGB565;
        placeholder.header.w = 1;
        placeholder.header.h = 1;
        placeholder.header.stride = 2;
        placeholder.data_size = 2;
        placeholder.data = reinterpret_cast<const uint8_t *>(&pixel);
        TestFallbackTile outside(0, 0);
        CHECK_FALSE(outside.load(screen, 0, 0, &placeholder));
        CHECK_FALSE(outside.isFallback());
        CHECK(outside.source() == &placeholder);
    }
    delete osm;
    osm = previous;
    MapTileSettings::setZoomLevel(previousZoom);
    lv_obj_delete(screen);
}

TEST_CASE("Missing Tokyo tile renders the fallback map")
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
    auto *screen = lv_obj_create(nullptr);
    lv_obj_set_style_pad_all(screen, 0, LV_PART_MAIN);
    lv_screen_load(screen);
    auto *previous = osm;
    osm = OSMTiles<lv_obj_t>::create([](const char *, lv_obj_t *) { return false; });
    const uint8_t previousZoom = MapTileSettings::getZoomLevel();
    MapTileSettings::setZoomLevel(8);
    {
        TestFallbackTile tile;
        REQUIRE_FALSE(tile.load(screen, 0, 0, nullptr));
        lv_refr_now(display);
        size_t linePixels = 0;
        for (const auto pixel : pixels)
            if ((pixel & 0xffffff) == 0x747e80)
                ++linePixels;
        CHECK(linePixels > 0);
    }
    MapTileSettings::setZoomLevel(previousZoom);
    delete osm;
    osm = previous;
    lv_display_delete(display);
    if (previousDisplay)
        lv_display_set_default(previousDisplay);
}
