#include "JapanMapData.h"
#include "SurroundingMapData.h"
#include "graphics/map/FallbackMap.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <vector>

namespace FallbackMap
{
namespace
{
constexpr double PI = 3.14159265358979323846;

struct Point {
    double x;
    double y;
};

struct Segment {
    float lon0, lat0, lon1, lat1;
    uint16_t point0, point1;
};

template <typename MapPoint>
Point projectPoint(const MapPoint &p, double top, double world)
{
    const double latitude = p.lat * PI / 180.0;
    return {(p.lon + 180.0) / 360.0 * world, (0.5 - std::asinh(std::tan(latitude)) / (2 * PI)) * world - top};
}

void placeSegment(Point &a, Point &b, double left, double centerX, double world)
{
    b.x += std::round((a.x - b.x) / world) * world;
    const double shift = std::round((centerX - (a.x + b.x) / 2.0) / world) * world - left;
    a.x += shift;
    b.x += shift;
}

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
    for (const auto &ring : rings) {
        for (unsigned i = 1; i < ring.count; ++i) {
            const auto &a = points[ring.start + i - 1];
            const auto &b = points[ring.start + i];
            if ((a.lat < south && b.lat < south) || (a.lat > north && b.lat > north))
                continue;
            Point p = projectPoint(a, top, world), q = projectPoint(b, top, world);
            placeSegment(p, q, left, centerX, world);
            if (clipLine(p, q, width, height))
                callback(context, p.x, p.y, q.x, q.y);
        }
    }
}

const std::vector<Segment> &japanCoastline()
{
    static const std::vector<Segment> edges = [] {
        std::vector<Segment> segments;
        for (const auto &ring : JapanMapData::rings) {
            for (unsigned i = 1; i < ring.count; ++i) {
                uint16_t point0 = ring.start + i - 1;
                uint16_t point1 = ring.start + i;
                const auto &a = JapanMapData::points[point0];
                const auto &b = JapanMapData::points[point1];
                if (std::tie(b.lon, b.lat) < std::tie(a.lon, a.lat))
                    std::swap(point0, point1);
                const auto &first = JapanMapData::points[point0];
                const auto &second = JapanMapData::points[point1];
                segments.push_back({first.lon, first.lat, second.lon, second.lat, point0, point1});
            }
        }
        const auto key = [](const Segment &segment) { return std::tie(segment.lon0, segment.lat0, segment.lon1, segment.lat1); };
        std::sort(segments.begin(), segments.end(), [&](const Segment &a, const Segment &b) { return key(a) < key(b); });
        std::vector<Segment> coast;
        for (size_t i = 0; i < segments.size();) {
            size_t end = i + 1;
            while (end < segments.size() && key(segments[i]) == key(segments[end]))
                ++end;
            if (end == i + 1)
                coast.push_back(segments[i]);
            i = end;
        }
        return coast;
    }();
    return edges;
}

void visitCoastline(const std::vector<Segment> &edges, double left, double top, double world, int width, int height,
                    LineCallback callback, void *context)
{
    const double centerX = left + width / 2.0;
    const double north = std::atan(std::sinh(PI * (1 - 2 * top / world))) * 180 / PI;
    const double south = std::atan(std::sinh(PI * (1 - 2 * (top + height) / world))) * 180 / PI;
    for (const auto &edge : edges) {
        const auto &a = JapanMapData::points[edge.point0];
        const auto &b = JapanMapData::points[edge.point1];
        if ((a.lat < south && b.lat < south) || (a.lat > north && b.lat > north))
            continue;
        Point p = projectPoint(a, top, world), q = projectPoint(b, top, world);
        placeSegment(p, q, left, centerX, world);
        if (clipLine(p, q, width, height))
            callback(context, p.x, p.y, q.x, q.y);
    }
}

template <typename Points, typename Rings>
void visitLandSpans(const Points &points, const Rings &rings, double left, double top, double world, int width, int height,
                    LandSpanCallback callback, void *context)
{
    const double centerX = left + width / 2.0;
    std::vector<Point> polygon;
    std::vector<double> crossings;
    for (const auto &ring : rings) {
        if (ring.count < 3)
            continue;
        polygon.clear();
        polygon.reserve(ring.count);
        double minY = height, maxY = 0;
        double minX = 0, maxX = 0;
        for (unsigned i = 0; i < ring.count; ++i) {
            auto point = projectPoint(points[ring.start + i], top, world);
            if (i == 0) {
                point.x += std::round((centerX - point.x) / world) * world;
                minX = maxX = point.x;
            } else {
                point.x += std::round((polygon.back().x - point.x) / world) * world;
                minX = std::min(minX, point.x);
                maxX = std::max(maxX, point.x);
            }
            polygon.push_back(point);
            minY = std::min(minY, point.y);
            maxY = std::max(maxY, point.y);
        }
        const double shift = std::round((centerX - (minX + maxX) / 2.0) / world) * world - left;
        for (auto &point : polygon)
            point.x += shift;
        const int firstY = std::max(0, static_cast<int>(std::ceil(minY - 0.5)));
        const int lastY = std::min(height, static_cast<int>(std::ceil(maxY - 0.5)));
        crossings.reserve(ring.count);
        for (int y = firstY; y < lastY; ++y) {
            crossings.clear();
            const double scanY = y + 0.5;
            auto a = polygon.back();
            for (const auto b : polygon) {
                if ((a.y <= scanY && b.y > scanY) || (b.y <= scanY && a.y > scanY))
                    crossings.push_back(a.x + (scanY - a.y) * (b.x - a.x) / (b.y - a.y));
                a = b;
            }
            std::sort(crossings.begin(), crossings.end());
            for (size_t i = 1; i < crossings.size(); i += 2) {
                const int x0 = std::max(0, static_cast<int>(std::ceil(crossings[i - 1] - 0.5)));
                const int x1 = std::min(width - 1, static_cast<int>(std::ceil(crossings[i] - 0.5)) - 1);
                if (x0 <= x1)
                    callback(context, y, x0, x1);
            }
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
}

void forEachCoastline(double left, double top, double worldSize, int width, int height, LineCallback callback, void *context)
{
    if (!(worldSize > 0) || width <= 0 || height <= 0 || !callback)
        return;
    visitCoastline(japanCoastline(), left, top, worldSize, width, height, callback, context);
}

void forEachLandSpan(double left, double top, double worldSize, int width, int height, LandSpanCallback callback,
                     void *context)
{
    if (!(worldSize > 0) || width <= 0 || height <= 0 || !callback)
        return;
    visitLandSpans(JapanMapData::points, JapanMapData::rings, left, top, worldSize, width, height, callback, context);
    visitLandSpans(SurroundingMapData::points, SurroundingMapData::rings, left, top, worldSize, width, height, callback,
                   context);
}

} // namespace FallbackMap
