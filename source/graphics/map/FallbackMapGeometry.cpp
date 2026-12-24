#include "JapanMapData.h"
#include "SurroundingMapData.h"
#include "graphics/map/FallbackMap.h"

#include <algorithm>
#include <cmath>

namespace FallbackMap
{
namespace
{
constexpr double PI = 3.14159265358979323846;

struct Point {
    double x;
    double y;
};

bool clipLine(Point &a, Point &b, int width, int height)
{
    const double dx = b.x - a.x, dy = b.y - a.y;
    double first = 0, last = 1;
    const auto clip = [&](double p, double q) {
        if (p == 0)
            return q >= 0;
        const double t = q / p;
        if (p < 0)
            first = std::max(first, t);
        else
            last = std::min(last, t);
        return first <= last;
    };
    if (!clip(-dx, a.x) || !clip(dx, width - 1 - a.x) || !clip(-dy, a.y) || !clip(dy, height - 1 - a.y))
        return false;
    b = {a.x + last * dx, a.y + last * dy};
    a = {a.x + first * dx, a.y + first * dy};
    return true;
}

template <typename Points, typename Rings>
void visitPaths(const Points &points, const Rings &rings, double left, double top, double world, int width, int height,
                LineCallback callback, void *context)
{
    const double centerX = left + width / 2.0;
    const double north = std::atan(std::sinh(PI * (1 - 2 * top / world))) * 180 / PI;
    const double south = std::atan(std::sinh(PI * (1 - 2 * (top + height) / world))) * 180 / PI;
    const auto project = [&](const auto &p) {
        double x = (p.lon + 180.0) / 360.0 * world;
        x += std::round((centerX - x) / world) * world;
        const double latitude = p.lat * PI / 180.0;
        return Point{x - left, (0.5 - std::asinh(std::tan(latitude)) / (2 * PI)) * world - top};
    };
    for (const auto &ring : rings) {
        for (unsigned i = 1; i < ring.count; ++i) {
            const auto &a = points[ring.start + i - 1];
            const auto &b = points[ring.start + i];
            if ((a.lat < south && b.lat < south) || (a.lat > north && b.lat > north))
                continue;
            Point p = project(a), q = project(b);
            if (clipLine(p, q, width, height))
                callback(context, p.x, p.y, q.x, q.y);
        }
    }
}
} // namespace

bool covers(double left, double top, double worldSize, int width, int height)
{
    if (!(worldSize > 0) || width <= 0 || height <= 0)
        return false;
    const auto yAt = [&](double latitude) { return (0.5 - std::asinh(std::tan(latitude * PI / 180)) / (2 * PI)) * worldSize; };
    if (top + height < yAt(52) || top > yAt(20))
        return false;
    const double west = (116.0 + 180) / 360 * worldSize;
    const double east = (155.0 + 180) / 360 * worldSize;
    const double center = left + width / 2.0;
    const double shift = std::round((center - (west + east) / 2) / worldSize) * worldSize;
    return left + width >= west + shift && left <= east + shift;
}

void forEachLine(double left, double top, double worldSize, int width, int height, LineCallback callback, void *context)
{
    if (!(worldSize > 0) || width <= 0 || height <= 0 || !callback)
        return;
    visitPaths(JapanMapData::points, JapanMapData::rings, left, top, worldSize, width, height, callback, context);
    visitPaths(SurroundingMapData::points, SurroundingMapData::rings, left, top, worldSize, width, height, callback, context);
}

} // namespace FallbackMap
