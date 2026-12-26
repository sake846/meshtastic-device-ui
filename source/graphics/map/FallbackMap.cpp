#include "graphics/map/FallbackMap.h"
#include "lvgl.h"
#include <cmath>

namespace FallbackMap
{
void draw(lv_event_t *event, double left, double top, double worldSize, int width, int height)
{
    struct DrawContext {
        lv_layer_t *layer;
        lv_area_t area;
    } context{lv_event_get_layer(event), {}};
    lv_obj_get_coords(lv_event_get_target_obj(event), &context.area);
    const auto land = [](void *opaque, int y, int x0, int x1) {
        auto &ctx = *static_cast<DrawContext *>(opaque);
        lv_draw_line_dsc_t descriptor;
        lv_draw_line_dsc_init(&descriptor);
        descriptor.color = lv_color_hex(0x293a32);
        descriptor.width = 1;
        descriptor.p1 = {static_cast<lv_value_precise_t>(ctx.area.x1 + x0), static_cast<lv_value_precise_t>(ctx.area.y1 + y)};
        descriptor.p2 = {static_cast<lv_value_precise_t>(ctx.area.x1 + x1), static_cast<lv_value_precise_t>(ctx.area.y1 + y)};
        lv_draw_line(ctx.layer, &descriptor);
    };
    const auto line = [](void *opaque, float x0, float y0, float x1, float y1) {
        auto &ctx = *static_cast<DrawContext *>(opaque);
        lv_draw_line_dsc_t descriptor;
        lv_draw_line_dsc_init(&descriptor);
        descriptor.color = lv_color_hex(0x747e80);
        descriptor.width = 1;
        descriptor.p1 = {static_cast<lv_value_precise_t>(ctx.area.x1 + std::lround(x0)),
                         static_cast<lv_value_precise_t>(ctx.area.y1 + std::lround(y0))};
        descriptor.p2 = {static_cast<lv_value_precise_t>(ctx.area.x1 + std::lround(x1)),
                         static_cast<lv_value_precise_t>(ctx.area.y1 + std::lround(y1))};
        lv_draw_line(ctx.layer, &descriptor);
    };
    forEachLandSpan(left, top, worldSize, width, height, land, &context);
    forEachLine(left, top, worldSize, width, height, line, &context);
}
} // namespace FallbackMap
