#pragma once

#include "graphics/map/QzssMapGeometry.h"
#include <cstdint>

class IStorage;

namespace QzssMap
{
struct Region;
struct WarningPage {
    std::string title;
    uint32_t color;
    std::vector<const Region *> regions;
};

std::vector<WarningPage> parseWarnings(std::string_view text);
std::string drawWarning(const WarningPage &page, uint16_t *pixels, int width, int height, int stride,
                        const std::vector<Location> &locations);
void showPopup(std::vector<Location> locations, IStorage *storage, std::vector<WarningPage> warnings = {});
}
