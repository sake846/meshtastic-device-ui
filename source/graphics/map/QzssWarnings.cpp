#if __has_include("configuration.h")
#include "configuration.h"
#endif
#if HAS_TFT && (defined(VIEW_320x240) || defined(VIEW_240x320)) && defined(HAS_QZSS_DCR)

#include "graphics/map/QzssMapPopup.h"
#include "graphics/map/FallbackMap.h"
#include "QzssRegionData.h"
#include "JapanMapData.h"
#include "gps/QzssDcrCodeTables.h"

namespace QzssMap
{
namespace
{
constexpr unsigned earthquake = 1, tsunami = 5, weather = 10, flood = 11, marine = 14;

uint32_t warningColor(std::string_view name, bool training)
{
    if (training)
        return 0xabb8cb;
    if (name.find("解除") != name.npos || name.find("取消") != name.npos || name.find("津波なし") != name.npos)
        return 0x50d699;
    if (name.find("注意") != name.npos || name.find("警戒情報") != name.npos || name.find("記録的") != name.npos)
        return 0xffbd00;
    if (name.find("警報") != name.npos || name.find("危険") != name.npos || name.find("発生") != name.npos ||
        name.find("緊急地震速報") != name.npos)
        return 0xff646b;
    return 0x68b7ff;
}

struct PriorityStyle {
    uint8_t priority;
    uint32_t color;
};

PriorityStyle messagePriorityStyle(std::string_view text)
{
    const auto firstLine = text.substr(0, text.find('\n'));
    if (firstLine.starts_with("【訓練・試験】") || firstLine.starts_with("【訓練/試験】") ||
        firstLine.starts_with("【試験】"))
        return {4, 0xabb8cb};
    if (firstLine.starts_with("【最優先】"))
        return {3, 0xff646b};
    if (firstLine.starts_with("【優先】"))
        return {2, 0xffbd00};
    return {1, 0x68b7ff};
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

    void span(int y, int x0, int x1, uint16_t color)
    {
        if (y < 0 || y >= height)
            return;
        x0 = std::max(0, x0);
        x1 = std::min(width - 1, x1);
        for (int x = x0; x <= x1; ++x)
            pixels[y * stride + x] = color;
    }

    void fill(const std::vector<Pixel> &ring, uint16_t color, bool blend = true)
    {
        if (ring.size() < 3)
            return;
        const auto bounds = std::minmax_element(ring.begin(), ring.end(), [](Pixel a, Pixel b) { return a.y < b.y; });
        std::vector<int> crossings;
        for (int y = std::max(0, bounds.first->y); y < std::min(height, bounds.second->y); ++y) {
            crossings.clear();
            auto a = ring.back();
            for (auto b : ring) {
                if ((a.y > y) != (b.y > y))
                    crossings.push_back(a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y));
                a = b;
            }
            std::sort(crossings.begin(), crossings.end());
            for (size_t i = 1; i < crossings.size(); i += 2)
                for (int x = std::max(0, crossings[i - 1]); x < std::min(width, crossings[i]); ++x) {
                    auto &pixel = pixels[y * stride + x];
                    if (blend) {
                        // Blend one quarter of the alert color into the RGB565 background.
                        pixel = (((pixel & 0xf81f) * 3 + (color & 0xf81f)) / 4 & 0xf81f) |
                                (((pixel & 0x07e0) * 3 + (color & 0x07e0)) / 4 & 0x07e0);
                    } else {
                        pixel = color;
                    }
                }
        }
    }
};

uint16_t rgb(uint32_t color)
{
    return ((color >> 8) & 0xf800) | ((color >> 5) & 0x7e0) | ((color >> 3) & 31);
}

std::vector<Location> parseMunicipalityLocations(std::string_view text)
{
    size_t count = 0;
    const auto *entries = QzssDcrCodeTables::getEntries(QzssDcrCodeTables::Id::LocalGovernment, count);
    constexpr size_t pointCount = sizeof(municipalityPoints) / sizeof(municipalityPoints[0]);
    std::vector<Location> locations;
    while (!text.empty()) {
        const auto end = text.find('\n');
        auto line = text.substr(0, end);
        if (line.ends_with('\r'))
            line.remove_suffix(1);
        line = line.substr(0, line.find(" [QZSS ID="));
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t'))
            line.remove_prefix(1);
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t'))
            line.remove_suffix(1);
        for (size_t i = 0; i < count && i * 2 + 1 < pointCount; ++i) {
            if (line != entries[i].text)
                continue;
            const auto x = municipalityPoints[i * 2];
            const auto y = municipalityPoints[i * 2 + 1];
            if (x != 32767 || y != 32767)
                locations.push_back({35 + y * 0.001, 136 + x * 0.001, entries[i].text});
            break;
        }
        if (end == text.npos)
            break;
        text.remove_prefix(end + 1);
    }
    return locations;
}
} // namespace

std::vector<WarningPage> parseWarnings(std::string_view text)
{
    std::vector<WarningPage> pages;
    const auto priorityStyle = messagePriorityStyle(text);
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
                pages.push_back({heading, warningColor(heading, training), {}, priorityStyle.priority, priorityStyle.color});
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

std::string_view issueTime(std::string_view body)
{
    auto header = body.substr(0, body.find('\n'));
    if (header.ends_with('\r'))
        header.remove_suffix(1);
    constexpr std::string_view separator = "】 ";
    constexpr std::string_view suffix = " 発表";
    const auto start = header.find(separator);
    if (!header.starts_with("【") || start == header.npos || !header.ends_with(suffix))
        return {};
    header.remove_prefix(start + separator.size());
    constexpr std::string_view pattern = "00/00 00:00";
    if (header.size() != pattern.size() + suffix.size())
        return {};
    const auto stamp = header.substr(0, pattern.size());
    for (size_t i = 0; i < pattern.size(); ++i)
        if (pattern[i] == '0' ? (stamp[i] < '0' || stamp[i] > '9') : stamp[i] != pattern[i])
            return {};
    const auto number = [&](size_t i) { return (stamp[i] - '0') * 10 + stamp[i + 1] - '0'; };
    if (!number(0) || number(0) > 12 || !number(3) || number(3) > 31 || number(6) > 23 || number(9) > 59)
        return {};
    return stamp;
}

bool hasMapCandidate(std::string_view body)
{
    constexpr std::string_view markers[] = {"震源座標 ", "台風中心 ", "主範囲中心 ", "追加範囲中心 ",
                                            "気象情報", "海洋情報", "洪水情報", "津波情報", "緊急地震速報"};
    constexpr std::string_view endings[] = {"都", "道", "府", "県", "市", "区", "町", "村", "郡"};
    while (!body.empty()) {
        const auto end = body.find('\n');
        auto line = body.substr(0, end);
        if (line.ends_with('\r'))
            line.remove_suffix(1);
        line = line.substr(0, line.find(" [QZSS ID="));
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t'))
            line.remove_prefix(1);
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t'))
            line.remove_suffix(1);
        for (const auto marker : markers)
            if (line.starts_with(marker))
                return true;
        if (line.find_first_of(" \t") == line.npos)
            for (const auto ending : endings)
                if (line.ends_with(ending))
                    return true;
        if (end == body.npos)
            break;
        body.remove_prefix(end + 1);
    }
    return false;
}

void ReportMap::addReport(std::string_view body)
{
    if (issueTime(body) != issued || training != body.starts_with("【訓練・試験】"))
        return;
    for (const auto &point : parseLocations(body)) {
        const auto same = [&](const Location &other) {
            return point.lat == other.lat && point.lon == other.lon && std::string_view(point.label) == other.label &&
                   point.ellipse.majorKm == other.ellipse.majorKm && point.ellipse.minorKm == other.ellipse.minorKm &&
                   point.ellipse.angleDegrees == other.ellipse.angleDegrees;
        };
        if (std::none_of(locations.begin(), locations.end(), same))
            locations.push_back(point);
    }
    for (const auto &point : parseMunicipalityLocations(body)) {
        const auto same = [&](const Location &other) {
            return point.lat == other.lat && point.lon == other.lon && std::string_view(point.label) == other.label;
        };
        if (std::none_of(locations.begin(), locations.end(), same))
            locations.push_back(point);
    }
    for (auto &page : parseWarnings(body)) {
        auto existing = std::find_if(warnings.begin(), warnings.end(), [&](const auto &other) {
            return page.title == other.title && page.regions.front()->hazard == other.regions.front()->hazard;
        });
        if (existing == warnings.end()) {
            warnings.push_back(std::move(page));
            continue;
        }
        if (page.titlePriority > existing->titlePriority) {
            existing->titlePriority = page.titlePriority;
            existing->titleColor = page.titleColor;
        }
        auto &selected = existing->regions;
        for (auto *region : page.regions)
            if (std::find(selected.begin(), selected.end(), region) == selected.end())
                selected.push_back(region);
    }
}

std::string drawWarnings(std::span<const WarningPage> pages, uint16_t *pixels, int width, int height, int stride,
                         const std::vector<Location> &locations)
{
    Viewport view;
    view.width = width;
    view.height = height;
    view.referenceX = 0.88;
    Point lo{2, 1}, hi{-1, 0};
    auto include = [&](const Location &location) {
        const auto pos = worldPosition(location, view.referenceX);
        lo.x = std::min(lo.x, pos.x);
        lo.y = std::min(lo.y, pos.y);
        hi.x = std::max(hi.x, pos.x);
        hi.y = std::max(hi.y, pos.y);
    };
    for (const auto &page : pages)
        visitPaths(page, [&](PackedPath path) {
            for (int i = 0; i < path.count(); ++i)
                include(path.point(i));
        });
    for (const auto &location : locations) {
        include(location);
        if (location.ellipse.valid())
            for (size_t i = 0; i < ellipseSegments; ++i)
                include(ellipsePoint(location, i));
    }
    view.center = {(lo.x + hi.x) / 2, (lo.y + hi.y) / 2};
    view.worldPixels = std::min((width - 24) / std::max(0.001, hi.x - lo.x), (height - 24) / std::max(0.001, hi.y - lo.y));
    auto project = [&](const Location &location) {
        const auto pos = view.screenPosition(location);
        return Pixel{int(std::lround(pos.x)), int(std::lround(pos.y))};
    };
    Raster raster{pixels, width, height, stride};
    std::fill_n(pixels, height * stride, rgb(0x1b2b36));
    std::vector<Pixel> points;
    const double left = view.center.x * view.worldPixels - width / 2.0;
    const double top = view.center.y * view.worldPixels - height / 2.0;
    FallbackMap::forEachLandSpan(left, top, view.worldPixels, width, height,
        [](void *context, int y, int x0, int x1) { static_cast<Raster *>(context)->span(y, x0, x1, rgb(0x293a32)); }, &raster);
    const bool coastlineOnly = !pages.empty() && !pages.front().regions.empty() && pages.front().regions.front()->hazard == marine;
    const auto drawBaseLines = coastlineOnly ? FallbackMap::forEachCoastline : FallbackMap::forEachLine;
    drawBaseLines(left, top, view.worldPixels, width, height, [](void *context, float x, float y, float u, float v) {
        static_cast<Raster *>(context)->line({int(x), int(y)}, {int(u), int(v)}, rgb(0x526873));
    }, &raster);
    auto paint = [&](uint32_t color, bool lineOnly, bool outline) {
        if (!outline) {
            if (!lineOnly && points.size() >= 3)
                raster.fill(points, rgb(color));
            return;
        }
        for (size_t i = 1; i < points.size(); ++i)
            raster.line(points[i - 1], points[i], rgb(color), lineOnly ? 1 : 0);
        if (!lineOnly && !points.empty())
            raster.line(points.back(), points.front(), rgb(color));
    };
    for (bool outline : {false, true}) {
        for (const auto &page : pages) {
            const auto hazard = page.regions.front()->hazard;
            const bool lineOnly = hazard == tsunami || hazard == flood;
            if (!outline && lineOnly)
                continue;
            visitPaths(page, [&](PackedPath path) {
                points.clear();
                for (int i = 0; i < path.count(); ++i)
                    points.push_back(project(path.point(i)));
                paint(page.color, lineOnly, outline);
            });
        }
        for (const auto &location : locations) {
            if (!location.ellipse.valid())
                continue;
            points.clear();
            for (size_t i = 0; i < ellipseSegments; ++i)
                points.push_back(project(ellipsePoint(location, i)));
            paint(std::string_view(location.label) == "Additional" ? 0xffbd00 : 0xff646b, false, outline);
        }
    }
    for (const auto &location : locations) {
        const auto pos = project(location);
        if (location.current) {
            for (int radius : {2, 1}) {
                const auto color = rgb(radius == 2 ? 0x101318 : 0x4cebd0);
                raster.line({pos.x - 5, pos.y}, {pos.x + 5, pos.y}, color, radius);
                raster.line({pos.x, pos.y - 5}, {pos.x, pos.y + 5}, color, radius);
            }
        } else {
            raster.line(pos, pos, rgb(0xffffff), 4);
            raster.line(pos, pos, rgb(0xff646b), 2);
        }
    }
    std::string names;
    for (const auto &page : pages) {
        if (!names.empty())
            names += " ／ ";
        if (pages.size() > 1)
            names += page.title + " ";
        for (size_t i = 0; i < page.regions.size(); ++i) {
            if (i)
                names += "、";
            names += page.regions[i]->name;
        }
    }
    return names;
}
} // namespace QzssMap
#endif
