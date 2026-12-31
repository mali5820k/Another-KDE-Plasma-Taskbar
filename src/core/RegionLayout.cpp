// SPDX-License-Identifier: MIT
#include "core/RegionLayout.hpp"

namespace akpt {
std::vector<ResolvedRegion> resolveRegions(const Panel& panel, std::uint32_t panelLength) {
    std::vector<ResolvedRegion> result;
    result.reserve(panel.regions.size());
    // Round shared boundaries once in the same coordinate system. Rounding each
    // region's width separately would leave gaps on odd-sized displays.
    for (const auto& region : panel.regions) {
        const auto start =
            static_cast<std::uint32_t>((static_cast<std::uint64_t>(panelLength) * region.start) / 10000);
        const auto end =
            region.end == 10000
                ? panelLength
                : static_cast<std::uint32_t>((static_cast<std::uint64_t>(panelLength) * region.end) / 10000);
        result.push_back({region.id, start, end - start});
    }
    return result;
}
} // namespace akpt
