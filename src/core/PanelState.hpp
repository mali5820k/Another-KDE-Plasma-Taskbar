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
    std::string plugin; // widget ID
    std::string regionId; // logical placement region, independent of orientation
    bool operator==(const PanelElement&) const = default;
};
struct PanelRegion {
    std::string id;
    std::string name;
    std::uint16_t start{0}; // normalized basis points, 0..10000
    std::uint16_t end{10000};
    std::string alignment{"start"}; // start, center, end, stretch
    bool operator==(const PanelRegion&) const = default;
};
struct PanelStyle {
    std::string background{"#ed1a1d24"};
    std::string accent; // Empty follows the desktop portal.
    int radius{-1}; // Automatic for floating panels.
    bool operator==(const PanelStyle&) const = default;
};
struct Panel {
    std::string id;
    std::string name;
    std::string display;
    std::string edge{"bottom"};
    std::uint32_t height{44};
    std::vector<std::string> launchers;
    std::vector<PanelElement> elements;
    std::vector<PanelRegion> regions;
    std::string lengthMode{"fill"}; // fill, percent, fixed, fit
    std::uint32_t lengthValue{10000}; // basis points for percent, pixels for fixed
    std::string alignment{"center"}; // panel alignment on its display edge
    std::uint32_t floatingMargin{0};
    std::string visibility{"always"}; // always, autohide, dodge-windows
    PanelStyle style;
    bool operator==(const Panel&) const = default;
};
struct SyncGroup {
    std::string id;
    std::string name;
    std::vector<std::string> panelIds;
    std::vector<std::string> properties;
};
struct Layout {
    std::vector<Panel> panels;
    std::vector<SyncGroup> groups;
};
class PanelState {
public:
    PanelState();
    bool addPanel(Panel panel);
    bool clonePanel(const std::string& sourceId, const std::string& newId, const std::string& newName, const std::string& display);
    bool setPanelDisplay(const std::string& panelId, const std::string& display);
    bool renamePanel(const std::string& panelId, const std::string& name);
    bool setPanelGeometry(const std::string& panelId, const std::string& edge, std::uint32_t height);
    bool setPanelBehavior(const std::string& panelId, const std::string& lengthMode,
                          std::uint32_t lengthValue, const std::string& alignment,
                          std::uint32_t floatingMargin, const std::string& visibility);
    bool setThreeRegionLayout(const std::string& panelId, std::uint16_t leftEnd,
                              std::uint16_t rightStart, const std::string& leftAlignment,
                              const std::string& centerAlignment, const std::string& rightAlignment);
    bool removePanel(const std::string& panelId);
    bool renameGroup(const std::string& groupId, const std::string& name);
    bool removeGroup(const std::string& groupId);
    bool setGroupProperties(const std::string& groupId, std::vector<std::string> properties);
    bool setGroupMembers(const std::string& groupId, std::vector<std::string> panelIds);
    bool addElement(const std::string& panelId, PanelElement element);
    bool setElementRegion(const std::string& panelId, const std::string& elementId,
                          const std::string& regionId);
    bool removeElement(const std::string& panelId, const std::string& elementId);
    bool moveElement(const std::string& panelId, const std::string& elementId, int delta);
    bool setLaunchers(const std::string& panelId, std::vector<std::string> launchers);
    bool addGroup(SyncGroup group);
    bool synchronizeGroup(const std::string& groupId, const std::string& sourcePanelId);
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
