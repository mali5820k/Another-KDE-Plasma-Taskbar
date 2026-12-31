// SPDX-License-Identifier: MIT
#pragma once

#include <cstdio>
#include <string_view>

namespace akpt {
// Answer before opening a display, connecting to the session bus or loading a profile.
inline bool printVersionIfRequested(int argc, char** argv) {
    if (argc != 2 || std::string_view(argv[1]) != "--version")
        return false;
    std::puts("AKPT " AKPT_VERSION);
    return true;
}
} // namespace akpt
