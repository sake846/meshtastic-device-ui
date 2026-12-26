#pragma once

#include <cstdint>

struct _lv_event_t;
typedef struct _lv_event_t lv_event_t;

namespace FallbackMap
{
using LineCallback = void (*)(void *context, float x0, float y0, float x1, float y1);
using LandSpanCallback = void (*)(void *context, int y, int x0, int x1);

bool covers(double left, double top, double worldSize, int width, int height);
void forEachLine(double left, double top, double worldSize, int width, int height, LineCallback callback, void *context);
void forEachCoastline(double left, double top, double worldSize, int width, int height, LineCallback callback, void *context);
void forEachLandSpan(double left, double top, double worldSize, int width, int height, LandSpanCallback callback,
                     void *context);
void draw(lv_event_t *event, double left, double top, double worldSize, int width, int height);
} // namespace FallbackMap
