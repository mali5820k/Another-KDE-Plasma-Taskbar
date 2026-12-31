// SPDX-License-Identifier: MIT
#include "core/Version.hpp"
#include "core/PanelState.hpp"
#include <iostream>
#include <string_view>
int main(int argc, char** argv) {
    if (akpt::printVersionIfRequested(argc, argv))
        return 0;
    if (argc != 2 || std::string_view(argv[1]) != "--demo") {
        std::cout << "Another KDE Plasma Taskbar safe core CLI\nUsage: akpt-cli --demo\nNo KDE state is read "
                     "or changed.\n";
        return argc == 1 ? 0 : 2;
    }
    akpt::PanelState state;
    state.addPanel({"panel-1", "Main Taskbar", "Mock Display 1", "bottom", 44, {"org.kde.dolphin.desktop"}});
    state.addPanel({"panel-2", "Gaming Taskbar", "Mock Display 2", "bottom", 44, {}});
    state.addGroup({"group-1", "Shared Launchers", {"panel-1", "panel-2"}, {"launchers"}});
    state.synchronizeGroup("group-1", "panel-1");
    for (const auto& panel : state.layout().panels)
        std::cout << panel.name << " on " << panel.display << ": " << panel.launchers.size()
                  << " launcher(s)\n";
    std::cout << "revision=" << state.revision() << " (layout model)\n";
}
