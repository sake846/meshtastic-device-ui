#if __has_include("configuration.h")
#include "configuration.h"
#endif
#if HAS_TFT && (defined(VIEW_320x240) || defined(VIEW_240x320)) && defined(HAS_QZSS_DCR)

#include "graphics/map/AsyncTileService.h"
#include "graphics/map/CURLService.h"
#include "graphics/map/FallbackMap.h"
#include "graphics/map/MapTileSettings.h"
#include "graphics/map/PMTileService.h"
#include "graphics/map/QzssMapPopup.h"
#include "graphics/map/StorageTileService.h"
#include "graphics/map/URLService.h"
#include "lvgl.h"
#if defined(MESHTASTIC_DEVICE_UI_JAPANESE_FONT)
#include "device_ui_japanese_font.h"
#endif
#include "misc/cache/lv_cache.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#if defined(BOARD_HAS_PSRAM) && defined(ESP32)
#include <esp_heap_caps.h>
#endif
#include <memory>
#include <utility>

namespace QzssMap
{
namespace
{
struct Popup {
    lv_obj_t *root = nullptr;
    lv_group_t *group = nullptr;
    lv_timer_t *timer = nullptr;
    bool closing = false;
    std::vector<std::pair<lv_indev_t *, lv_group_t *>> previousGroups;
    std::unique_ptr<TileService> service;
    std::vector<lv_obj_t *> images;
    Viewport view;
    std::vector<WarningPage> warnings;
    std::vector<Location> locations;
    size_t page = 0;
    lv_obj_t *canvas = nullptr;
    lv_obj_t *title = nullptr;
};
Popup *activePopup = nullptr;

void drawFallback(lv_event_t *event)
{
    const auto &view = static_cast<Popup *>(lv_event_get_user_data(event))->view;
    FallbackMap::draw(event, view.center.x * view.worldPixels - view.width / 2.0,
                      view.center.y * view.worldPixels - view.height / 2.0, view.worldPixels, view.width, view.height);
}

void freeImage(lv_image_dsc_t *image)
{
    if (image && (image->header.flags & LV_IMAGE_FLAGS_USER1)) {
        lv_image_cache_drop(image);
        lv_free(const_cast<uint8_t *>(image->data));
        lv_free(image);
    }
}

void removeImage(lv_event_t *event)
{
    auto *obj = lv_event_get_target_obj(event);
    const auto *image = static_cast<const lv_image_dsc_t *>(lv_image_get_src(obj));
    if (image && lv_image_src_get_type(image) == LV_IMAGE_SRC_VARIABLE) {
        lv_image_set_src(obj, nullptr);
        freeImage(const_cast<lv_image_dsc_t *>(image));
    }
}

lv_obj_t *rectangle(lv_obj_t *parent, int x, int y, int width, int height, lv_color_t color)
{
    auto *object = lv_obj_create(parent);
    lv_obj_remove_style_all(object);
    lv_obj_set_pos(object, x, y);
    lv_obj_set_size(object, width, height);
    lv_obj_set_style_bg_color(object, color, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_remove_flag(object, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    return object;
}

lv_obj_t *mapLabel(lv_obj_t *parent, const char *text, int x, int y, lv_color_t color)
{
    auto *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_text_color(label, color, LV_PART_MAIN);
    lv_obj_set_style_bg_color(label, lv_color_hex(0x1b2b36), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(label, LV_OPA_90, LV_PART_MAIN);
    lv_obj_set_style_pad_all(label, 2, LV_PART_MAIN);
    lv_obj_remove_flag(label, LV_OBJ_FLAG_CLICKABLE);
    return label;
}

void closePopup(lv_event_t *event)
{
    auto *popup = static_cast<Popup *>(lv_event_get_user_data(event));
    const auto code = lv_event_get_code(event);
    if (!popup->closing && (code == LV_EVENT_CLICKED || code == LV_EVENT_CANCEL ||
                            (code == LV_EVENT_KEY && lv_event_get_key(event) == LV_KEY_ESC))) {
        popup->closing = true;
        lv_event_stop_processing(event);
        lv_obj_delete_async(popup->root);
    }
}

void deletePopup(lv_event_t *event)
{
    auto *popup = static_cast<Popup *>(lv_event_get_user_data(event));
    if (popup->timer)
        lv_timer_delete(popup->timer);
    for (const auto &[input, previous] : popup->previousGroups) {
        if (lv_indev_get_group(input) == popup->group)
            lv_indev_set_group(input, previous);
    }
    lv_group_delete(popup->group);
    activePopup = nullptr;
    delete popup;
}

void drainTiles(lv_timer_t *timer)
{
    auto *popup = static_cast<Popup *>(lv_timer_get_user_data(timer));
    popup->service->tick([popup](uint32_t index, uint32_t, lv_image_dsc_t *image) {
        if (!image)
            return;
        if (index >= popup->images.size()) {
            freeImage(image);
            return;
        }
        auto *obj = popup->images[index];
        lv_image_set_src(obj, image);
        if (lv_image_get_src(obj) == image)
            lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
        else
            freeImage(image);
    });
}

void drawTiles(Popup &popup, lv_obj_t *area, const Viewport &view, IStorage *storage)
{
    auto *local = storage ? new PMTileService(*storage, new StorageTileService(*storage)) : nullptr;
    popup.service = std::make_unique<TileService>(local);
#if defined(ARCH_PORTDUINO)
    popup.service->setBackupService(new AsyncTileService(new CURLService()));
#elif defined(ARDUINO_ARCH_ESP32) && !defined(CONFIG_IDF_TARGET_ESP32P4)
    popup.service->setBackupService(new AsyncTileService(new URLService()));
#endif
    const int tileSize = MapTileSettings::getTileSize();
    const int count = 1 << view.zoom;
    const double tileScreenSize = view.worldPixels / count;
    const double left = view.center.x * view.worldPixels - view.width / 2.0;
    const double top = view.center.y * view.worldPixels - view.height / 2.0;
    const int firstX = static_cast<int>(std::floor(left / tileScreenSize));
    const int firstY = std::max(0, static_cast<int>(std::floor(top / tileScreenSize)));
    const int lastX = static_cast<int>(std::floor((left + view.width - 1) / tileScreenSize));
    const int lastY = std::min(count - 1, static_cast<int>(std::floor((top + view.height - 1) / tileScreenSize)));
    bool queued = false;
    for (int x = firstX; x <= lastX; ++x) {
        for (int y = firstY; y <= lastY; ++y) {
            const int wrappedX = (x % count + count) % count;
            char path[128];
            std::snprintf(path, sizeof(path), "%s/%s%u/%d/%d.%s", MapTileSettings::getPrefix(), MapTileSettings::getTileDir(),
                          view.zoom, wrappedX, y, MapTileSettings::getTileFormat());
            auto *img = lv_image_create(area);
            lv_obj_set_pos(img, static_cast<int>(std::lround(x * tileScreenSize - left)),
                           static_cast<int>(std::lround(y * tileScreenSize - top)));
            lv_obj_set_size(img, tileSize, tileSize);
            if (tileScreenSize < tileSize) {
                lv_image_set_pivot(img, 0, 0);
                lv_image_set_scale(img, static_cast<uint32_t>(std::lround(LV_SCALE_NONE * tileScreenSize / tileSize)));
            }
            lv_obj_remove_flag(img, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_CLICK_FOCUSABLE));
            lv_obj_add_event_cb(img, removeImage, LV_EVENT_DELETE, nullptr);
            lv_obj_add_flag(img, LV_OBJ_FLAG_HIDDEN);
            const uint32_t index = popup.images.size();
            popup.images.push_back(img);
            if (popup.service->loadSyncOnly(path, img)) {
                lv_obj_remove_flag(img, LV_OBJ_FLAG_HIDDEN);
            } else if (popup.service->hasAsync()) {
                popup.service->loadAsync(index, 1, path);
                queued = true;
            }
        }
    }
    if (queued)
        popup.timer = lv_timer_create(drainTiles, 100, &popup);
}

lv_color_t locationColor(const Location &location)
{
    if (location.current)
        return lv_color_hex(0x4cebd0);
    if (std::string_view(location.label) == "Additional")
        return lv_color_hex(0xffbd00);
    return lv_color_hex(0xff646b);
}

void drawEllipse(lv_obj_t *area, const Viewport &view, const Location &location)
{
    if (!location.ellipse.valid())
        return;
    using Outline = std::array<lv_point_precise_t, ellipseSegments + 1>;
    auto *outline = new Outline;
    for (size_t i = 0; i < outline->size(); ++i) {
        const auto p = view.screenPosition(ellipsePoint(location, i));
        (*outline)[i].x = std::lround(p.x);
        (*outline)[i].y = std::lround(p.y);
    }
    auto *line = lv_line_create(area);
    lv_obj_remove_style_all(line);
    lv_obj_set_pos(line, 0, 0);
    lv_obj_set_size(line, view.width, view.height);
    lv_obj_set_style_line_color(line, locationColor(location), LV_PART_MAIN);
    lv_obj_set_style_line_width(line, 2, LV_PART_MAIN);
    lv_obj_set_style_line_opa(line, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_remove_flag(line, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_line_set_points(line, outline->data(), outline->size());
    lv_obj_add_event_cb(line, [](lv_event_t *event) {
        auto *object = lv_event_get_target_obj(event);
        lv_area_t bounds;
        lv_obj_get_coords(object, &bounds);
        const auto *points = lv_line_get_points(object);
        lv_draw_triangle_dsc_t triangle;
        lv_draw_triangle_dsc_init(&triangle);
        triangle.color = lv_obj_get_style_line_color(object, LV_PART_MAIN);
        triangle.opa = LV_OPA_20;
        auto vertex = [&](size_t i) {
            return lv_point_precise_t{lv_value_precise_t(bounds.x1 + points[i].x),
                                      lv_value_precise_t(bounds.y1 + points[i].y)};
        };
        triangle.p[0] = vertex(0);
        for (size_t i = 1; i + 1 < ellipseSegments; ++i) {
            triangle.p[1] = vertex(i);
            triangle.p[2] = vertex(i + 1);
            lv_draw_triangle(lv_event_get_layer(event), &triangle);
        }
    }, LV_EVENT_DRAW_MAIN_BEGIN, nullptr);
    lv_obj_add_event_cb(
        line, [](lv_event_t *event) { delete static_cast<Outline *>(lv_event_get_user_data(event)); }, LV_EVENT_DELETE, outline);
}

void drawScale(lv_obj_t *area, const Viewport &view)
{
    const double metersPerPixel = view.metersPerPixel();
    if (!(metersPerPixel > 0))
        return;
    const double rough = metersPerPixel * 65;
    const double order = std::pow(10.0, std::floor(std::log10(rough)));
    const double meters = (rough / order >= 5 ? 5 : rough / order >= 2 ? 2 : 1) * order;
    const int pixels = std::max(1, static_cast<int>(std::lround(meters / metersPerPixel)));
    char label[24];
    if (meters >= 1000)
        std::snprintf(label, sizeof(label), "%g km", meters / 1000);
    else
        std::snprintf(label, sizeof(label), "%g m", meters);
    auto *legend = mapLabel(area, label, 4, view.height - 31, lv_color_white());
    lv_obj_set_style_pad_bottom(legend, 5, LV_PART_MAIN);
    rectangle(area, 5, view.height - 9, pixels, 2, lv_color_white());
    rectangle(area, 5, view.height - 12, 2, 5, lv_color_white());
    rectangle(area, 5 + pixels - 2, view.height - 12, 2, 5, lv_color_white());
}

void showLocations(Popup *popup, lv_obj_t *area, lv_obj_t *panel, int width, const std::vector<Location> &locations,
                   IStorage *storage)
{
    const int mapWidth = lv_obj_get_width(area);
    const int mapHeight = lv_obj_get_height(area);
    const auto view = fit(locations, mapWidth, mapHeight, MapTileSettings::getTileSize());
    popup->view = view;
    lv_obj_add_event_cb(area, drawFallback, LV_EVENT_DRAW_MAIN_END, popup);
    for (int x = 24; x < mapWidth; x += 24)
        rectangle(area, x, 0, 1, mapHeight, lv_color_hex(0x252c32));
    for (int y = 24; y < mapHeight; y += 24)
        rectangle(area, 0, y, mapWidth, 1, lv_color_hex(0x252c32));
    drawTiles(*popup, area, view, storage);
    for (const auto &location : locations)
        drawEllipse(area, view, location);
    mapLabel(area, "N", mapWidth - 23, 1, lv_color_white());
    drawScale(area, view);
    for (size_t i = 0; i < locations.size(); ++i) {
        const auto &location = locations[i];
        const auto pos = view.screenPosition(location);
        const int x = static_cast<int>(std::lround(pos.x));
        const int y = static_cast<int>(std::lround(pos.y));
        const auto color = locationColor(location);
        const int markerSize = location.current ? 15 : 10;
        auto *marker = rectangle(area, x - markerSize / 2, y - markerSize / 2, markerSize, markerSize, color);
        lv_obj_set_style_radius(marker, LV_RADIUS_CIRCLE, LV_PART_MAIN);
        lv_obj_set_style_border_width(marker, location.current ? 3 : 1, LV_PART_MAIN);
        lv_obj_set_style_border_color(marker, location.current ? color : lv_color_white(), LV_PART_MAIN);
        if (location.current)
            lv_obj_set_style_bg_opa(marker, LV_OPA_TRANSP, LV_PART_MAIN);
        auto *label = mapLabel(area, location.label, x + 8, location.current ? y + 7 : y - 17, color);
        lv_obj_update_layout(label);
        const int labelWidth = lv_obj_get_width(label);
        if (x + 7 + labelWidth >= mapWidth)
            lv_obj_set_x(label, x - labelWidth - 7);
    }
    char summary[64] = "GPS unavailable";
    const auto current = std::find_if(locations.begin(), locations.end(), [](const auto &location) { return location.current; });
    if (current != locations.end()) {
        const double distance = distanceMeters(*current, locations.front());
        if (distance < 1000)
            std::snprintf(summary, sizeof(summary), "%s: %.0f m", locations.front().label, distance);
        else
            std::snprintf(summary, sizeof(summary), "%s: %.1f km", locations.front().label, distance / 1000);
    }
    auto *info = lv_label_create(panel);
    lv_label_set_text(info, summary);
    lv_obj_set_width(info, width - 75);
    lv_label_set_long_mode(info, LV_LABEL_LONG_DOT);
    lv_obj_align(info, LV_ALIGN_BOTTOM_LEFT, 6, -8);
}

void showWarning(Popup &popup)
{
    const std::span<const WarningPage> pages{popup.warnings.data() + popup.page, 1};
    auto *buffer = lv_canvas_get_draw_buf(popup.canvas);
    drawWarnings(pages, reinterpret_cast<uint16_t *>(buffer->data), buffer->header.w, buffer->header.h,
                 buffer->header.stride / sizeof(uint16_t), popup.locations);
    lv_obj_invalidate(popup.canvas);
    const auto &first = pages.front();
    if (popup.warnings.size() > 1) {
        lv_label_set_text_fmt(popup.title, "%u/%u %s", unsigned(popup.page + 1), unsigned(popup.warnings.size()),
                              first.title.c_str());
    } else {
        lv_label_set_text(popup.title, first.title.c_str());
    }
    lv_obj_set_style_text_color(popup.title, lv_color_hex(first.color), LV_PART_MAIN);
}
} // namespace

void showPopup(std::vector<Location> locations, IStorage *storage, std::vector<WarningPage> warnings, std::string issued)
{
    if ((locations.empty() && warnings.empty()) || activePopup)
        return;
    auto *popup = new Popup;
    activePopup = popup;
    auto *display = lv_display_get_default();
    const int width = lv_display_get_horizontal_resolution(display) - 12;
    const int height = lv_display_get_vertical_resolution(display) - 12;
    popup->root = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(popup->root);
    lv_obj_set_size(popup->root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(popup->root, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(popup->root, LV_OPA_70, LV_PART_MAIN);
    lv_obj_remove_flag(popup->root, LV_OBJ_FLAG_SCROLLABLE);
    auto *panel = lv_obj_create(popup->root);
    lv_obj_set_size(panel, width, height);
    lv_obj_center(panel);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(panel, 8, LV_PART_MAIN);
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x303030), LV_PART_MAIN);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x707070), LV_PART_MAIN);
    lv_obj_set_style_text_color(panel, lv_color_white(), LV_PART_MAIN);
    auto *title = lv_label_create(panel);
    lv_label_set_text(title, "QZSS Map");
    lv_label_set_long_mode(title, LV_LABEL_LONG_SCROLL);
    int titleWidth = width - 18;
    if (!issued.empty()) {
        auto *stamp = lv_label_create(panel);
#if defined(MESHTASTIC_DEVICE_UI_JAPANESE_FONT)
        lv_obj_set_style_text_font(stamp, &device_ui_japanese_font, LV_PART_MAIN);
        lv_label_set_text_fmt(stamp, "%s 発表", issued.c_str());
#else
        lv_label_set_text(stamp, issued.c_str());
#endif
        lv_obj_set_style_text_color(stamp, lv_color_hex(0xd0d8de), LV_PART_MAIN);
        lv_obj_align(stamp, LV_ALIGN_TOP_RIGHT, -6, 4);
        lv_obj_update_layout(stamp);
        titleWidth -= lv_obj_get_width(stamp) + 6;
    }
    lv_obj_set_width(title, titleWidth);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 6, 4);
    auto *area = lv_obj_create(panel);
    lv_obj_remove_style_all(area);
    constexpr int mapTop = 25;
    lv_obj_set_pos(area, 5, mapTop);
#if defined(T_LORA_PAGER)
    lv_obj_set_size(area, width - 14, height - 34);
#else
    constexpr int buttonWidth = 62;
    constexpr int buttonHeight = 26;
    constexpr int buttonGap = 6;
    const int bottomMargin = warnings.empty() ? 33 : 9;
    lv_obj_set_size(area, width - 14 - buttonWidth - buttonGap, height - mapTop - bottomMargin);
#endif
    lv_obj_remove_flag(area, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(area, lv_color_hex(0x1b2b36), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(area, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_update_layout(area);
    if (warnings.empty()) {
        showLocations(popup, area, panel, width, locations, storage);
    } else {
        popup->warnings = std::move(warnings);
        popup->locations = std::move(locations);
        popup->title = title;
#if defined(MESHTASTIC_DEVICE_UI_JAPANESE_FONT)
        lv_obj_set_style_text_font(title, &device_ui_japanese_font, LV_PART_MAIN);
#endif
        lv_label_set_long_mode(title, LV_LABEL_LONG_SCROLL);
        const auto w = lv_obj_get_width(area);
        const auto h = lv_obj_get_height(area);
        const auto bytes = lv_draw_buf_width_to_stride(w, LV_COLOR_FORMAT_RGB565) * h;
#if defined(BOARD_HAS_PSRAM) && defined(ESP32)
        auto *pixels = heap_caps_aligned_alloc(32, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
        auto *pixels = std::malloc(bytes);
#endif
        if (pixels) {
            popup->canvas = lv_canvas_create(area);
            lv_canvas_set_buffer(popup->canvas, pixels, w, h, LV_COLOR_FORMAT_RGB565);
            lv_obj_add_event_cb(popup->canvas, [](lv_event_t *event) {
                std::free(lv_event_get_user_data(event));
            }, LV_EVENT_DELETE, pixels);
            showWarning(*popup);
        } else {
            lv_label_set_text(title, "Map memory unavailable");
        }
    }
    popup->group = lv_group_create();
#if defined(T_LORA_PAGER)
    lv_obj_add_flag(area, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_CLICK_FOCUSABLE));
    lv_group_add_obj(popup->group, area);
    lv_obj_add_event_cb(area, [](lv_event_t *event) {
        auto &popup = *static_cast<Popup *>(lv_event_get_user_data(event));
        const int32_t diff = lv_event_get_rotary_diff(event);
        const size_t count = popup.warnings.size();
        if (diff == 0 || count < 2)
            return;
        if (diff > 0)
            popup.page = (popup.page + static_cast<size_t>(diff)) % count;
        else
            popup.page = (popup.page + count - static_cast<size_t>(-diff) % count) % count;
        showWarning(popup);
        lv_event_stop_processing(event);
    }, LV_EVENT_ROTARY, popup);
    lv_obj_add_event_cb(area, closePopup, LV_EVENT_CLICKED, popup);
    lv_obj_add_event_cb(area, closePopup, LV_EVENT_KEY, popup);
    lv_obj_add_event_cb(area, closePopup, LV_EVENT_CANCEL, popup);
#else
    auto mapButton = [&](const char *text, int y) {
        auto *button = lv_button_create(panel);
        lv_obj_set_size(button, buttonWidth, buttonHeight);
        lv_obj_remove_flag(button, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_align(button, LV_ALIGN_TOP_RIGHT, -5, y);
        lv_obj_set_style_bg_color(button, lv_color_hex(0x46505a), LV_PART_MAIN);
        lv_obj_set_style_bg_color(button, lv_color_hex(0x286653), LV_STATE_FOCUSED);
        lv_obj_set_style_text_color(button, lv_color_white(), LV_PART_MAIN);
        auto *label = lv_label_create(button);
        lv_label_set_text(label, text);
        lv_obj_center(label);
        lv_group_add_obj(popup->group, button);
        lv_obj_add_event_cb(button, closePopup, LV_EVENT_KEY, popup);
        lv_obj_add_event_cb(button, closePopup, LV_EVENT_CANCEL, popup);
        return button;
    };
    constexpr int buttonStep = buttonHeight + buttonGap;
    int closeY = mapTop;
    if (popup->canvas && popup->warnings.size() > 1) {
        auto *prev = mapButton("Prev", mapTop);
        auto *next = mapButton("Next", mapTop + buttonStep);
        lv_obj_add_event_cb(prev, [](lv_event_t *event) {
            auto &popup = *static_cast<Popup *>(lv_event_get_user_data(event));
            popup.page = popup.page == 0 ? popup.warnings.size() - 1 : popup.page - 1;
            showWarning(popup);
        }, LV_EVENT_CLICKED, popup);
        lv_obj_add_event_cb(next, [](lv_event_t *event) {
            auto &popup = *static_cast<Popup *>(lv_event_get_user_data(event));
            popup.page = (popup.page + 1) % popup.warnings.size();
            showWarning(popup);
        }, LV_EVENT_CLICKED, popup);
        closeY += 2 * buttonStep;
    }
    auto *close = mapButton("Close", closeY);
    lv_obj_add_event_cb(close, closePopup, LV_EVENT_CLICKED, popup);
#endif
    lv_obj_add_event_cb(popup->root, deletePopup, LV_EVENT_DELETE, popup);
    for (auto *input = lv_indev_get_next(nullptr); input; input = lv_indev_get_next(input)) {
        const auto type = lv_indev_get_type(input);
        if (type == LV_INDEV_TYPE_KEYPAD || type == LV_INDEV_TYPE_ENCODER) {
            popup->previousGroups.emplace_back(input, lv_indev_get_group(input));
            lv_indev_set_group(input, popup->group);
        }
    }
#if defined(T_LORA_PAGER)
    lv_group_focus_obj(area);
    lv_group_set_editing(popup->group, true);
#else
    lv_group_focus_obj(close);
#endif
}
} // namespace QzssMap
#endif
