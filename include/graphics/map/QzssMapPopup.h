#pragma once

#include "graphics/map/QzssMapGeometry.h"
#include <cstdint>
#include <functional>
#include <span>

class IStorage;
typedef struct _lv_group_t lv_group_t;

namespace QzssMap
{
struct Region;
struct WarningPage {
    std::string title;
    uint32_t color;
    std::vector<const Region *> regions;
    uint8_t titlePriority = 1;
    uint32_t titleColor = 0x68b7ff;
};

std::vector<WarningPage> parseWarnings(std::string_view text);
struct ReportMap {
    std::string issued;
    bool training = false;
    std::vector<Location> locations;
    std::vector<WarningPage> warnings;

    void addReport(std::string_view body);
};

std::string_view issueTime(std::string_view body);
bool hasMapCandidate(std::string_view body);
std::string drawWarnings(std::span<const WarningPage> pages, uint16_t *pixels, int width, int height, int stride,
                         const std::vector<Location> &locations);
inline std::string drawWarning(const WarningPage &page, uint16_t *pixels, int width, int height, int stride,
                        const std::vector<Location> &locations)
{
    return drawWarnings({&page, 1}, pixels, width, height, stride, locations);
}
bool ownsInputGroup(const lv_group_t *group);
void showPopup(std::vector<Location> locations, IStorage *storage, std::vector<WarningPage> warnings = {},
               std::string issued = {}, bool showAggregationNotice = false);
void showReportPopup(std::function<ReportMap()> loadReport, IStorage *storage, std::string issued,
                     bool showAggregationNotice = false);
}
