#include "graphics/map/FallbackMap.h"
#include <cmath>
#include <doctest/doctest.h>
#include <vector>

namespace
{
struct Line {
    float x0, y0, x1, y1;
};

std::vector<Line> linesAt(double latitude, double longitude, int zoom, int wrap = 0)
{
    constexpr double pi = 3.14159265358979323846;
    const double world = std::ldexp(256.0, zoom);
    const double x = (longitude + 180.0) / 360.0 * world + wrap * world;
    const double y = (0.5 - std::asinh(std::tan(latitude * pi / 180.0)) / (2 * pi)) * world;
    std::vector<Line> result;
    FallbackMap::forEachLine(
        x - 160, y - 120, world, 320, 240,
        [](void *context, float x0, float y0, float x1, float y1) {
            static_cast<std::vector<Line> *>(context)->push_back({x0, y0, x1, y1});
        },
        &result);
    return result;
}
} // namespace

TEST_CASE("Fallback map clips Japan boundaries and wraps the world")
{
    const auto lines = linesAt(35.68, 139.76, 8);
    REQUIRE(!lines.empty());
    for (const auto &line : lines) {
        CHECK(line.x0 >= 0);
        CHECK(line.x0 <= 319);
        CHECK(line.x1 >= 0);
        CHECK(line.x1 <= 319);
        CHECK(line.y0 >= 0);
        CHECK(line.y0 <= 239);
        CHECK(line.y1 >= 0);
        CHECK(line.y1 <= 239);
    }
    const auto wrapped = linesAt(35.68, 139.76, 8, 1);
    REQUIRE(wrapped.size() == lines.size());
    for (size_t i = 0; i < lines.size(); ++i) {
        CHECK(wrapped[i].x0 == doctest::Approx(lines[i].x0));
        CHECK(wrapped[i].y0 == doctest::Approx(lines[i].y0));
        CHECK(wrapped[i].x1 == doctest::Approx(lines[i].x1));
        CHECK(wrapped[i].y1 == doctest::Approx(lines[i].y1));
    }
    CHECK(linesAt(0, 0, 8).empty());
    CHECK(FallbackMap::covers(227 * 256, 100 * 256, 256 * 256, 256, 256));
    CHECK_FALSE(FallbackMap::covers(0, 0, 256 * 256, 256, 256));
    CHECK(FallbackMap::covers((227 + 256) * 256, 100 * 256, 256 * 256, 256, 256));
}
