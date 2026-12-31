// SPDX-License-Identifier: MIT
#pragma once

#include "core/PanelState.hpp"
#include <cstdint>
#include <vector>

namespace akpt {
struct ResolvedRegion {
    std::string id;
    std::uint32_t start{};
    std::uint32_t length{};
};

std::vector<ResolvedRegion> resolveRegions(const Panel& panel, std::uint32_t panelLength);
} // namespace akpt
