#if __has_include("configuration.h")
#include "configuration.h"
#endif
#if HAS_TFT && (defined(VIEW_320x240) || defined(VIEW_240x320)) && defined(HAS_QZSS_DCR)

#include "graphics/map/QzssMapPopup.h"
#include "graphics/map/FallbackMap.h"
#include "QzssRegionData.h"
#include "JapanMapData.h"

namespace QzssMap
{
namespace
{
constexpr unsigned earthquake = 1, tsunami = 5, weather = 10, flood = 11, marine = 14;

uint32_t warningColor(std::string_view name, bool training)
{
    if (training)
        return 0x778294;
    if (name.find("解除") != name.npos || name.find("取消") != name.npos || name.find("津波なし") != name.npos)
        return 0x16976b;
    if (name.find("注意") != name.npos || name.find("警戒情報") != name.npos || name.find("記録的") != name.npos)
        return 0xffbd00;
    if (name.find("警報") != name.npos || name.find("危険") != name.npos || name.find("発生") != name.npos ||
        name.find("緊急地震速報") != name.npos)
        return 0xe83b40;
    return 0x448acb;
}

// A local origin and step let each coordinate pair fit in one 16-bit word.
struct PackedPath {
    const uint16_t *data = nullptr;
    const JapanMapData::Point *shared = nullptr;
    int sharedCount = 0;

    int count() const { return shared ? sharedCount : data[2] & 0x1ff; }

    Location point(int i) const
    {
        if (shared)
            return {shared[i].lat, shared[i].lon, ""};
        const int step = data[2] >> 9;
        const int xy = data[3 + i];
        const int x = static_cast<int16_t>(data[0]) + (xy & 255) * step;
        const int y = static_cast<int16_t>(data[1]) + (xy >> 8) * step;
        return {35 + y * 0.001, 136 + x * 0.001, ""};
    }
};

template <typename Callback> void visitPaths(const WarningPage &page, Callback visit)
{
    for (const auto *region : page.regions) {
        if (!region->count) {
            for (const auto &ring : JapanMapData::rings)
                if (ring.prefecture == region->start)
                    visit(PackedPath{nullptr, JapanMapData::points + ring.start, ring.count});
            continue;
        }
        for (unsigned i = 0; i < region->count; ++i)
            visit(PackedPath{paths + pathOffsets[region->start + i]});
    }
}

struct Pixel {
    int x, y;
};

struct Raster {
    uint16_t *pixels;
    int width, height, stride;

    void line(Pixel a, Pixel b, uint16_t color, int radius = 0)
    {
        const int dx = b.x - a.x, dy = b.y - a.y;
        const int steps = std::max({1, std::abs(dx), std::abs(dy)});
        for (int i = 0; i <= steps; ++i) {
            const int x = a.x + dx * i / steps, y = a.y + dy * i / steps;
            for (int row = std::max(0, y - radius); row <= std::min(height - 1, y + radius); ++row)
                for (int col = std::max(0, x - radius); col <= std::min(width - 1, x + radius); ++col)
                    pixels[row * stride + col] = color;
        }
    }

    void fill(const std::vector<Pixel> &ring, uint16_t color)
    {
        const auto bounds = std::minmax_element(ring.begin(), ring.end(), [](Pixel a, Pixel b) { return a.y < b.y; });
        std::vector<int> crossings;
        for (int y = bounds.first->y; y < bounds.second->y; ++y) {
            crossings.clear();
            auto a = ring.back();
            for (auto b : ring) {
                if ((a.y > y) != (b.y > y))
                    crossings.push_back(a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y));
                a = b;
            }
            std::sort(crossings.begin(), crossings.end());
            for (size_t i = 1; i < crossings.size(); i += 2)
                std::fill(pixels + y * stride + crossings[i - 1], pixels + y * stride + crossings[i], color);
        }
    }
};

uint16_t rgb(uint32_t color)
{
    return ((color >> 8) & 0xf800) | ((color >> 5) & 0x7e0) | ((color >> 3) & 31);
}
} // namespace

std::vector<WarningPage> parseWarnings(std::string_view text)
{
    std::vector<WarningPage> pages;
    const bool training = text.find("【訓練・試験】") != text.npos;
    unsigned hazard = 0;
    std::string status;
    std::string heading;
    bool newGroup = false;
    auto add = [&](std::string_view name) {
        if (heading.empty())
            return;
        for (const auto &region : regions) {
            if (region.hazard != hazard || (name != region.name && !(hazard == earthquake && name == "全国")))
                continue;
            if (newGroup) {
                pages.push_back({heading, warningColor(heading, training), {}});
                newGroup = false;
            }
            auto &selected = pages.back().regions;
            if (std::find(selected.begin(), selected.end(), &region) == selected.end())
                selected.push_back(&region);
        }
    };
    while (!text.empty()) {
        const auto end = text.find('\n');
        auto line = text.substr(0, end);
        text.remove_prefix(end == text.npos ? text.size() : end + 1);
        if (line.ends_with('\r'))
            line.remove_suffix(1);
        line = line.substr(0, line.find(" [QZSS ID="));
        if (line.empty())
            continue;
        if (!hazard) {
            if (line.starts_with("気象情報"))
                hazard = weather;
            else if (line.starts_with("海洋情報"))
                hazard = marine;
            else if (line.starts_with("洪水情報"))
                hazard = flood;
            else if (line.starts_with("津波情報"))
                hazard = tsunami;
            else if (line.starts_with("緊急地震速報"))
                hazard = earthquake;
            else
                continue;
            if (training)
                status = "【訓練・試験】";
            if (hazard == tsunami || hazard == earthquake) {
                heading = status + std::string(line);
                newGroup = true;
            } else if (line.find("取消") != line.npos)
                status += "（取消）";
            else if (line.find("訂正") != line.npos)
                status += "（訂正）";
            continue;
        }
        if (hazard == earthquake) {
            while (!line.empty()) {
                const auto split = line.find("・");
                add(line.substr(0, split));
                if (split == line.npos)
                    break;
                line.remove_prefix(split + std::string_view("・").size());
            }
        } else if (hazard != tsunami && line.find(' ') != line.npos) {
            const auto space = line.find(' ');
            heading.clear();
            if (space >= 3 && static_cast<unsigned char>(line.front()) >= 0xe0) {
                heading = status + std::string(line.substr(space + 1));
                newGroup = true;
            }
        } else {
            add(line);
        }
    }
    return pages;
}

std::string drawWarning(const WarningPage &page, uint16_t *pixels, int width, int height, int stride,
                        const std::vector<Location> &locations)
{
    Viewport view;
    view.width = width;
    view.height = height;
    view.referenceX = 0.88;
    Point lo{1, 1}, hi{0, 0};
    visitPaths(page, [&](PackedPath path) {
        for (int i = 0; i < path.count(); ++i) {
            const auto pos = worldPosition(path.point(i), view.referenceX);
            lo.x = std::min(lo.x, pos.x);
            lo.y = std::min(lo.y, pos.y);
            hi.x = std::max(hi.x, pos.x);
            hi.y = std::max(hi.y, pos.y);
        }
    });
    view.center = {(lo.x + hi.x) / 2, (lo.y + hi.y) / 2};
    view.worldPixels = std::min((width - 24) / std::max(0.001, hi.x - lo.x), (height - 24) / std::max(0.001, hi.y - lo.y));
    auto project = [&](const Location &location) {
        const auto pos = view.screenPosition(location);
        return Pixel{int(std::lround(pos.x)), int(std::lround(pos.y))};
    };
    Raster raster{pixels, width, height, stride};
    std::fill_n(pixels, height * stride, rgb(0xf2f6fa));
    const auto hazard = page.regions.front()->hazard;
    const bool lines = hazard == tsunami || hazard == flood;
    std::vector<Pixel> points;
    auto overlay = [&](PackedPath path) {
        points.clear();
        for (int i = 0; i < path.count(); ++i)
            points.push_back(project(path.point(i)));
        if (!lines && path.count() >= 3)
            raster.fill(points, rgb(page.color));
        for (int i = 1; i < path.count(); ++i)
            raster.line(points[i - 1], points[i], rgb(page.color), lines ? 1 : 0);
    };
    if (!lines)
        visitPaths(page, overlay);
    FallbackMap::forEachLine(view.center.x * view.worldPixels - width / 2.0, view.center.y * view.worldPixels - height / 2.0,
        view.worldPixels, width, height, [](void *context, float x, float y, float u, float v) {
            static_cast<Raster *>(context)->line({int(x), int(y)}, {int(u), int(v)}, rgb(0x536577));
        }, &raster);
    if (lines)
        visitPaths(page, overlay);
    for (const auto &location : locations) {
        const auto pos = project(location);
        raster.line(pos, pos, rgb(0xffffff), 4);
        raster.line(pos, pos, rgb(location.current ? 0x0055ff : 0x222222), 2);
    }
    std::string names;
    for (auto *region : page.regions) {
        if (!names.empty())
            names += "、";
        names += region->name;
    }
    return names;
}
} // namespace QzssMap
#endif
