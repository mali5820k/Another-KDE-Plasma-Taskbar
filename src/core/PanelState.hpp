// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace akpt {
struct PanelElement {
    std::string id;
    std::string type; // launchers, spacer, clock, tray, widget
    std::string label;
    std::string plugin;         // widget ID
    std::string regionId{};     // logical placement region, independent of orientation
    std::string presentation{}; // Optional validated widget root, compact JSON
    std::string options{};      // Optional native component presentation settings
    std::string syncId{};       // One peer per panel. Placement and identity stay local.
    bool operator==(const PanelElement&) const = default;
};
struct PanelRegion {
    std::string id;
    std::string name;
    std::uint16_t start{0}; // normalized basis points, 0..10000
    std::uint16_t end{10000};
    std::string alignment{"start"}; // start, center, end, stretch
    std::string background{"#00000000"};
    bool operator==(const PanelRegion&) const = default;
};
struct PanelStyle {
    std::string background{"#ed1a1d24"};
    std::string accent; // Empty follows the desktop portal.
    int radius{-1};     // Automatic for floating panels.
    std::string borderColor{"#686f80"};
    int borderWidth{1};
    bool distributed{false};
    std::string artwork{};               // Validated local surface artwork, empty for solid panels.
    std::string secondary{}, tertiary{}; // Empty derives the shade from the background.
    bool slidePopups{false};
    bool adaptiveFloat{false};
    bool glass{false};
    bool operator==(const PanelStyle&) const = default;
};
struct Panel {
    std::string id;
    std::string name;
    std::string display;
    std::string edge{"bottom"};
    std::uint32_t height{44};
    std::vector<std::string> launchers;
    std::vector<PanelElement> elements{};
    std::vector<PanelRegion> regions{};
    std::string lengthMode{"fill"};   // fill, percent, fixed, fit
    std::uint32_t lengthValue{10000}; // basis points for percent, pixels for fixed
    std::string alignment{"center"};  // panel alignment on its display edge
    std::uint32_t floatingMargin{0};
    std::string visibility{"always"}; // always, overlay, autohide, dodge-windows
    PanelStyle style{};
    int revealDelay{0};
    int concealDelay{650};
    bool syncTaskOrder{true};
    bool mirrorDisplays{false};
    bool allDisplayTasks{false};
    std::vector<std::string> excludedDisplays{};
    bool operator==(const Panel&) const = default;
};
struct SyncGroup {
    bool operator==(const SyncGroup&) const = default;
    std::string id;
    std::string name;
    std::vector<std::string> panelIds;
    std::vector<std::string> properties;
    std::vector<std::string> linkIds{}; // Separate live component sets within this group.
};
struct Layout {
    bool operator==(const Layout&) const = default;
    std::vector<Panel> panels;
    std::vector<SyncGroup> groups;
};
// Edits work on a candidate layout. Commit the whole change once so that undo
// also restores every peer touched by synchronization.
class PanelState {
  public:
    PanelState();
    bool addPanel(Panel panel);
    bool clonePanel(const std::string& sourceId, const std::string& newId, const std::string& newName,
                    const std::string& display, bool linkComponents = false);
    bool setPanelDisplay(const std::string& panelId, const std::string& display);
    bool renamePanel(const std::string& panelId, const std::string& name);
    bool setPanelGeometry(const std::string& panelId, const std::string& edge, std::uint32_t height);
    bool setPanelBehavior(const std::string& panelId, const std::string& lengthMode,
                          std::uint32_t lengthValue, const std::string& alignment,
                          std::uint32_t floatingMargin, const std::string& visibility);
    bool setThreeRegionLayout(const std::string& panelId, std::uint16_t leftEnd, std::uint16_t rightStart,
                              const std::string& leftAlignment, const std::string& centerAlignment,
                              const std::string& rightAlignment);
    bool removePanel(const std::string& panelId);
    bool renameGroup(const std::string& groupId, const std::string& name);
    bool removeGroup(const std::string& groupId);
    bool setGroupProperties(const std::string& groupId, std::vector<std::string> properties);
    bool setGroupMembers(const std::string& groupId, std::vector<std::string> panelIds);
    static void propagate(Layout& layout, const PanelElement& source);
    bool addElement(const std::string& panelId, PanelElement element);
    bool setElementRegion(const std::string& panelId, const std::string& elementId,
                          const std::string& regionId);
    bool removeElement(const std::string& panelId, const std::string& elementId);
    bool moveElement(const std::string& panelId, const std::string& elementId, int delta);
    bool setLaunchers(const std::string& panelId, std::vector<std::string> launchers);
    bool addGroup(SyncGroup group);
    bool synchronizeGroup(const std::string& groupId, const std::string& sourcePanelId);
    void clearHistory();
    bool undo();
    bool redo();
    bool loadLayout(Layout layout);
    bool replaceLayout(Layout layout);
    const Layout& layout() const noexcept;
    std::size_t revision() const noexcept;
    bool redoAvailable() const noexcept;

  private:
    std::vector<Layout> history_;
    std::size_t index_{0};
    void commit(Layout next);
};

std::vector<PanelRegion> defaultRegions();
std::string defaultRegionForElement(const PanelElement& element);
} // namespace akpt
