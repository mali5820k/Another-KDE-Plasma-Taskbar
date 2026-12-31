// SPDX-License-Identifier: MIT
#include "core/PanelState.hpp"
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace akpt {
namespace {
constexpr size_t maxLaunchers = 512;
constexpr size_t maxUndoSteps = 100;
std::string pinId(std::string id) {
    if (id.starts_with("applications:"))
        id.erase(0, 13);
    if (id.ends_with(".desktop"))
        id.resize(id.size() - 8);
    return id;
}
Panel* findPanel(Layout& layout, const std::string& id) {
    auto it =
        std::find_if(layout.panels.begin(), layout.panels.end(), [&](const auto& p) { return p.id == id; });
    return it == layout.panels.end() ? nullptr : &*it;
}
bool has(const std::vector<std::string>& strings, const std::string& value) {
    return std::find(strings.begin(), strings.end(), value) != strings.end();
}
bool validName(const std::string& name) {
    return !name.empty() && name.find_first_not_of(" \t\r\n") != std::string::npos;
}
bool validColor(const std::string& color) {
    return (color.size() == 7 || color.size() == 9) && color[0] == '#' &&
           color.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos;
}
bool validAlignment(const std::string& alignment, bool allowStretch = false) {
    return alignment == "start" || alignment == "center" || alignment == "end" ||
           (allowStretch && alignment == "stretch");
}
bool validRegions(const std::vector<PanelRegion>& regions) {
    if (regions.empty())
        return false;
    std::uint16_t previousEnd = 0;
    std::vector<std::string> ids;
    for (const auto& region : regions) {
        if (!validColor(region.background) || region.id.empty() || !validName(region.name) ||
            region.start >= region.end || region.end > 10000 || region.start < previousEnd ||
            !validAlignment(region.alignment, true) || has(ids, region.id))
            return false;
        ids.push_back(region.id);
        previousEnd = region.end;
    }
    return true;
}
bool hasRegion(const Panel& panel, const std::string& id) {
    return std::any_of(panel.regions.begin(), panel.regions.end(), [&](const auto& r) { return r.id == id; });
}
bool validElement(const PanelElement& element);
} // namespace
std::vector<PanelRegion> defaultRegions() {
    return {{"left", "Left", 0, 2000, "start"},
            {"center", "Center", 2000, 8000, "center"},
            {"right", "Right", 8000, 10000, "end"}};
}
std::string defaultRegionForElement(const PanelElement& element) {
    if (element.type == "tray" || element.type == "clock")
        return "right";
    if (element.type == "launchers")
        return "center";
    return "left";
}
PanelState::PanelState() : history_{Layout{}} {}
void PanelState::propagate(Layout& layout, const PanelElement& source) {
    if (source.syncId.empty())
        return;
    for (auto& panel : layout.panels)
        for (auto& peer : panel.elements)
            if (&peer != &source && peer.syncId == source.syncId) {
                peer.presentation = source.presentation;
                peer.options = source.options;
            }
}

static void clearOrphanLinks(Layout& next) {
    // Deletion and unlinking leave the last member independent.
    std::unordered_map<std::string, int> counts;
    for (const auto& panel : next.panels)
        for (const auto& element : panel.elements)
            if (!element.syncId.empty())
                ++counts[element.syncId];
    for (auto& panel : next.panels)
        for (auto& element : panel.elements)
            if (!element.syncId.empty() && counts.at(element.syncId) == 1)
                element.syncId.clear();
    for (auto& group : next.groups)
        std::erase_if(group.linkIds, [&](const auto& key) { return counts[key] < 2; });
}

void PanelState::commit(Layout next) {
    clearOrphanLinks(next);
    // A new edit replaces the redo branch. The current layout occupies one extra slot.
    history_.erase(history_.begin() + static_cast<std::ptrdiff_t>(index_ + 1), history_.end());
    history_.push_back(std::move(next));
    ++index_;
    if (history_.size() > maxUndoSteps + 1) {
        history_.erase(history_.begin());
        --index_;
    }
}
const Layout& PanelState::layout() const noexcept {
    return history_[index_];
}
std::size_t PanelState::revision() const noexcept {
    return index_;
}
bool PanelState::redoAvailable() const noexcept {
    return index_ + 1 < history_.size();
}
namespace {
bool preparePanel(Panel& panel) {
    if (panel.excludedDisplays.size() > 128 || std::ranges::any_of(panel.excludedDisplays, [](const auto& s) {
            return s.size() > 256 || !validName(s);
        }))
        return false;
    if (panel.elements.size() > 256 || panel.regions.size() > 128 || panel.launchers.size() > maxLaunchers ||
        panel.lengthValue > 16384 || !validName(panel.display))
        return false;
    if (panel.id.empty() || !validName(panel.name) || panel.height < 16 || panel.height > 256 ||
        (panel.edge != "top" && panel.edge != "bottom" && panel.edge != "left" && panel.edge != "right"))
        return false;
    if (!validColor(panel.style.borderColor) || panel.style.borderWidth < 0 || panel.style.borderWidth > 16 ||
        (!panel.style.secondary.empty() && !validColor(panel.style.secondary)) ||
        (!panel.style.tertiary.empty() && !validColor(panel.style.tertiary)) ||
        !validColor(panel.style.background) ||
        (!panel.style.accent.empty() && !validColor(panel.style.accent)) || panel.style.radius < -1 ||
        panel.style.radius > 128)
        return false;
    if (panel.regions.empty())
        panel.regions = defaultRegions();
    if (!validRegions(panel.regions) || !validAlignment(panel.alignment) ||
        (panel.lengthMode != "fill" && panel.lengthMode != "percent" && panel.lengthMode != "fixed" &&
         panel.lengthMode != "fit") ||
        (panel.lengthMode == "percent" && (panel.lengthValue < 1000 || panel.lengthValue > 10000)) ||
        (panel.lengthMode == "fixed" && (panel.lengthValue < 64 || panel.lengthValue > 16384)) ||
        panel.floatingMargin > 256 || panel.revealDelay < 0 || panel.revealDelay > 2000 ||
        panel.concealDelay < 100 || panel.concealDelay > 5000 ||
        (panel.visibility != "always" && panel.visibility != "autohide" &&
         panel.visibility != "dodge-windows" && panel.visibility != "overlay"))
        return false;
    for (auto& element : panel.elements) {
        if (element.regionId.empty())
            element.regionId = defaultRegionForElement(element);
        if (!validElement(element) || !hasRegion(panel, element.regionId))
            return false;
    }
    for (std::size_t i = 0; i < panel.elements.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (panel.elements[i].id == panel.elements[j].id)
                return false;
    return true;
}
} // namespace
bool PanelState::addPanel(Panel panel) {
    if (std::ranges::any_of(panel.elements, [](const auto& e) { return !e.syncId.empty(); }))
        return false;
    if (layout().panels.size() >= 128 || !preparePanel(panel))
        return false;
    auto next = layout();
    if (findPanel(next, panel.id))
        return false;
    next.panels.push_back(std::move(panel));
    commit(std::move(next));
    return true;
}
bool PanelState::setPanelBehavior(const std::string& panelId, const std::string& lengthMode,
                                  std::uint32_t lengthValue, const std::string& alignment,
                                  std::uint32_t floatingMargin, const std::string& visibility) {
    if ((lengthMode != "fill" && lengthMode != "percent" && lengthMode != "fixed" && lengthMode != "fit") ||
        !validAlignment(alignment) || floatingMargin > 256 ||
        (visibility != "always" && visibility != "autohide" && visibility != "dodge-windows" &&
         visibility != "overlay") ||
        (lengthMode == "percent" && (lengthValue < 1000 || lengthValue > 10000)) ||
        (lengthMode == "fixed" && (lengthValue < 64 || lengthValue > 16384)))
        return false;
    auto next = layout();
    auto* panel = findPanel(next, panelId);
    if (!panel || (panel->lengthMode == lengthMode && panel->lengthValue == lengthValue &&
                   panel->alignment == alignment && panel->floatingMargin == floatingMargin &&
                   panel->visibility == visibility))
        return false;
    panel->lengthMode = lengthMode;
    panel->lengthValue = lengthValue;
    panel->alignment = alignment;
    panel->floatingMargin = floatingMargin;
    panel->visibility = visibility;
    commit(std::move(next));
    return true;
}
bool PanelState::setThreeRegionLayout(const std::string& panelId, std::uint16_t leftEnd,
                                      std::uint16_t rightStart, const std::string& leftAlignment,
                                      const std::string& centerAlignment, const std::string& rightAlignment) {
    if (leftEnd < 500 || rightStart > 9500 || leftEnd >= rightStart || !validAlignment(leftAlignment, true) ||
        !validAlignment(centerAlignment, true) || !validAlignment(rightAlignment, true))
        return false;
    auto next = layout();
    auto* panel = findPanel(next, panelId);
    if (!panel)
        return false;
    std::vector<PanelRegion> regions = {{"left", "Left", 0, leftEnd, leftAlignment},
                                        {"center", "Center", leftEnd, rightStart, centerAlignment},
                                        {"right", "Right", rightStart, 10000, rightAlignment}};
    for (auto& region : regions)
        for (const auto& old : panel->regions)
            if (old.id == region.id)
                region.background = old.background;
    if (panel->regions == regions)
        return false;
    for (auto& element : panel->elements) {
        if (element.regionId != "left" && element.regionId != "center" && element.regionId != "right")
            element.regionId = defaultRegionForElement(element);
    }
    panel->regions = regions;
    commit(std::move(next));
    return true;
}
bool PanelState::clonePanel(const std::string& sourceId, const std::string& newId, const std::string& newName,
                            const std::string& display, bool linkComponents) {
    if (newId.empty() || !validName(newName) || !validName(display))
        return false;
    auto next = layout();
    auto* source = findPanel(next, sourceId);
    if (!source || findPanel(next, newId) || next.panels.size() >= 128)
        return false;
    if (linkComponents) {
        // Link each instance separately, including repeated widgets of the same type.
        // Reuse existing sets so cloning a linked panel extends them in one undo step.
        std::unordered_set<std::string> used;
        for (const auto& panel : next.panels)
            for (const auto& item : panel.elements)
                if (!item.syncId.empty())
                    used.insert(item.syncId);
        size_t serial = 0;
        for (auto& item : source->elements) {
            if (!item.syncId.empty())
                continue;
            do {
                item.syncId = "component-" + std::to_string(++serial);
            } while (!used.insert(item.syncId).second);
        }
    }
    if (linkComponents) {
        for (auto& group : next.groups)
            if (std::any_of(source->elements.begin(), source->elements.end(),
                            [&](const auto& item) { return has(group.linkIds, item.syncId); }))
                group.panelIds.push_back(newId);
    }
    Panel clone = *source;
    if (!linkComponents)
        for (auto& item : clone.elements)
            item.syncId.clear();
    // A dedicated clone replaces the source mirror on its destination.
    if (source->mirrorDisplays && display != source->display && !has(source->excludedDisplays, display))
        source->excludedDisplays.push_back(display);
    clone.mirrorDisplays = false;
    clone.excludedDisplays.clear();
    clone.id = newId;
    clone.name = newName;
    clone.display = display;
    next.panels.push_back(std::move(clone));
    commit(std::move(next));
    return true;
}
bool PanelState::setPanelDisplay(const std::string& panelId, const std::string& display) {
    if (!validName(display))
        return false;
    auto next = layout();
    auto* p = findPanel(next, panelId);
    if (!p || p->display == display)
        return false;
    p->display = display;
    commit(std::move(next));
    return true;
}
bool PanelState::renamePanel(const std::string& panelId, const std::string& name) {
    if (!validName(name))
        return false;
    auto next = layout();
    auto* panel = findPanel(next, panelId);
    if (!panel || panel->name == name)
        return false;
    panel->name = name;
    commit(std::move(next));
    return true;
}
bool PanelState::setPanelGeometry(const std::string& panelId, const std::string& edge, std::uint32_t height) {
    if ((edge != "top" && edge != "bottom" && edge != "left" && edge != "right") || height < 16 ||
        height > 256)
        return false;
    auto next = layout();
    auto* p = findPanel(next, panelId);
    if (!p || (p->edge == edge && p->height == height))
        return false;
    p->edge = edge;
    p->height = height;
    commit(std::move(next));
    return true;
}
bool PanelState::removePanel(const std::string& panelId) {
    auto next = layout();
    const auto old = next.panels.size();
    std::erase_if(next.panels, [&](const auto& p) { return p.id == panelId; });
    if (next.panels.size() == old)
        return false;
    for (auto& g : next.groups)
        std::erase(g.panelIds, panelId);
    std::erase_if(next.groups, [](const auto& g) { return g.panelIds.empty(); });
    commit(std::move(next));
    return true;
}
bool PanelState::renameGroup(const std::string& groupId, const std::string& name) {
    if (!validName(name))
        return false;
    auto next = layout();
    auto it =
        std::find_if(next.groups.begin(), next.groups.end(), [&](const auto& g) { return g.id == groupId; });
    if (it == next.groups.end() || it->name == name)
        return false;
    it->name = name;
    commit(std::move(next));
    return true;
}
bool PanelState::removeGroup(const std::string& groupId) {
    auto next = layout();
    for (const auto& group : next.groups)
        if (group.id == groupId)
            for (auto& panel : next.panels)
                for (auto& item : panel.elements)
                    if (has(group.linkIds, item.syncId))
                        item.syncId.clear();
    auto count = std::erase_if(next.groups, [&](const auto& g) { return g.id == groupId; });
    if (!count)
        return false;
    commit(std::move(next));
    return true;
}
namespace {
bool uniqueNonempty(const std::vector<std::string>& a) {
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i].empty())
            return false;
        for (std::size_t j = 0; j < i; ++j)
            if (a[i] == a[j])
                return false;
    }
    return true;
}
bool canAssign(const Layout& layout, const std::string& groupId, const std::vector<std::string>& ids,
               const std::vector<std::string>& props) {
    if (ids.empty() || !uniqueNonempty(ids) || !uniqueNonempty(props))
        return false;
    for (const auto& id : ids)
        if (!std::any_of(layout.panels.begin(), layout.panels.end(),
                         [&](const auto& p) { return p.id == id; }))
            return false;
    for (const auto& prop : props)
        if (prop != "launchers" && prop != "geometry" && prop != "behavior" && prop != "regions" &&
            prop != "elements" && prop != "style")
            return false;
    for (const auto& g : layout.groups) {
        if (g.id == groupId)
            continue;
        for (const auto& id : ids)
            if (has(g.panelIds, id))
                for (const auto& prop : props)
                    if (has(g.properties, prop))
                        return false;
    }
    return true;
}
} // namespace
bool PanelState::setGroupProperties(const std::string& groupId, std::vector<std::string> properties) {
    auto next = layout();
    auto it =
        std::find_if(next.groups.begin(), next.groups.end(), [&](const auto& g) { return g.id == groupId; });
    if (it == next.groups.end() || it->properties == properties ||
        !canAssign(next, groupId, it->panelIds, properties))
        return false;
    it->properties = std::move(properties);
    commit(std::move(next));
    return true;
}
bool PanelState::setGroupMembers(const std::string& groupId, std::vector<std::string> panelIds) {
    auto next = layout();
    auto it =
        std::find_if(next.groups.begin(), next.groups.end(), [&](const auto& g) { return g.id == groupId; });
    if (it == next.groups.end() || it->panelIds == panelIds ||
        !canAssign(next, groupId, panelIds, it->properties))
        return false;
    for (auto& panel : next.panels)
        if (!has(panelIds, panel.id))
            for (auto& item : panel.elements)
                if (has(it->linkIds, item.syncId))
                    item.syncId.clear();
    it->panelIds = std::move(panelIds);
    commit(std::move(next));
    return true;
}
namespace {
bool validElement(const PanelElement& e) {
    if (e.id.empty() || !validName(e.label))
        return false;
    if (e.type == "widget")
        return validName(e.plugin);
    return e.type == "launchers" || e.type == "spacer" || e.type == "separator" || e.type == "menu" ||
           e.type == "clock" || e.type == "tray";
}
} // namespace
bool PanelState::addElement(const std::string& panelId, PanelElement element) {
    if (!element.syncId.empty() || !validElement(element))
        return false;
    auto next = layout();
    auto* panel = findPanel(next, panelId);
    if (!panel)
        return false;
    if (element.regionId.empty())
        element.regionId = defaultRegionForElement(element);
    if (!hasRegion(*panel, element.regionId))
        return false;
    if (std::any_of(panel->elements.begin(), panel->elements.end(),
                    [&](const auto& e) { return e.id == element.id; }))
        return false;
    panel->elements.push_back(std::move(element));
    commit(std::move(next));
    return true;
}
bool PanelState::setElementRegion(const std::string& panelId, const std::string& elementId,
                                  const std::string& regionId) {
    auto next = layout();
    auto* panel = findPanel(next, panelId);
    if (!panel || !hasRegion(*panel, regionId))
        return false;
    auto it = std::find_if(panel->elements.begin(), panel->elements.end(),
                           [&](const auto& e) { return e.id == elementId; });
    if (it == panel->elements.end() || it->regionId == regionId)
        return false;
    it->regionId = regionId;
    commit(std::move(next));
    return true;
}
bool PanelState::removeElement(const std::string& panelId, const std::string& elementId) {
    auto next = layout();
    auto* panel = findPanel(next, panelId);
    if (!panel)
        return false;
    if (!std::erase_if(panel->elements, [&](const auto& e) { return e.id == elementId; }))
        return false;
    commit(std::move(next));
    return true;
}
bool PanelState::moveElement(const std::string& panelId, const std::string& elementId, int delta) {
    if (delta != 1 && delta != -1)
        return false;
    auto next = layout();
    auto* panel = findPanel(next, panelId);
    if (!panel)
        return false;
    auto it = std::find_if(panel->elements.begin(), panel->elements.end(),
                           [&](const auto& e) { return e.id == elementId; });
    if (it == panel->elements.end())
        return false;
    const auto i = std::distance(panel->elements.begin(), it);
    const auto n = i + delta;
    if (n < 0 || n >= static_cast<std::ptrdiff_t>(panel->elements.size()))
        return false;
    std::iter_swap(it, panel->elements.begin() + n);
    commit(std::move(next));
    return true;
}
bool PanelState::setLaunchers(const std::string& panelId, std::vector<std::string> launchers) {
    auto next = layout();
    auto* panel = findPanel(next, panelId);
    if (!panel || panel->launchers == launchers || launchers.size() > maxLaunchers)
        return false;
    // Apply only the membership delta so existing panel-specific pins survive.
    // All peers are part of the same undo step and atomic layout write.
    if (panel->syncTaskOrder) {
        std::unordered_set<std::string> before;
        for (const auto& pin : panel->launchers)
            before.insert(pinId(pin));
        std::unordered_map<std::string, size_t> rank;
        std::vector<std::string> added;
        for (size_t i = 0; i < launchers.size(); ++i) {
            const auto id = pinId(launchers[i]);
            if (rank.emplace(id, i).second && !before.contains(id))
                added.push_back(launchers[i]);
        }
        for (auto& peer : next.panels) {
            if (&peer == panel || !peer.syncTaskOrder)
                continue;
            std::erase_if(peer.launchers, [&](const auto& pin) {
                const auto id = pinId(pin);
                return !rank.contains(id) && before.contains(id);
            });
            for (const auto& pin : added) {
                const auto id = pinId(pin);
                if (std::ranges::none_of(peer.launchers, [&](const auto& old) { return pinId(old) == id; }))
                    peer.launchers.push_back(pin);
            }
            if (peer.launchers.size() > maxLaunchers)
                return false;
            std::vector<std::string> shared;
            for (const auto& pin : peer.launchers)
                if (rank.contains(pinId(pin)))
                    shared.push_back(pin);
            std::stable_sort(shared.begin(), shared.end(), [&](const auto& a, const auto& b) {
                return rank.at(pinId(a)) < rank.at(pinId(b));
            });
            auto it = shared.begin();
            for (auto& pin : peer.launchers)
                if (rank.contains(pinId(pin)))
                    pin = *it++;
        }
    }
    panel->launchers = std::move(launchers);
    commit(std::move(next));
    return true;
}
bool PanelState::addGroup(SyncGroup group) {
    if (layout().groups.size() >= 128 || group.id.empty() || !validName(group.name) ||
        !canAssign(layout(), group.id, group.panelIds, group.properties))
        return false;
    auto next = layout();
    for (const auto& old : next.groups)
        if (old.id == group.id)
            return false;
    next.groups.push_back(std::move(group));
    commit(std::move(next));
    return true;
}
bool PanelState::synchronizeGroup(const std::string& groupId, const std::string& sourcePanelId) {
    auto next = layout();
    auto it =
        std::find_if(next.groups.begin(), next.groups.end(), [&](const auto& g) { return g.id == groupId; });
    if (it == next.groups.end() || !has(it->panelIds, sourcePanelId))
        return false;
    auto* source = findPanel(next, sourcePanelId);
    if (!source)
        return false;
    bool changed = false;
    for (const auto& id : it->panelIds) {
        auto* target = findPanel(next, id);
        if (!target || target == source)
            continue;
        if (has(it->properties, "style") && target->style != source->style) {
            target->style = source->style;
            changed = true;
        }
        if (has(it->properties, "geometry") &&
            (target->edge != source->edge || target->height != source->height)) {
            target->edge = source->edge;
            target->height = source->height;
            changed = true;
        }
        if (has(it->properties, "behavior") &&
            (target->lengthMode != source->lengthMode || target->lengthValue != source->lengthValue ||
             target->alignment != source->alignment || target->floatingMargin != source->floatingMargin ||
             target->revealDelay != source->revealDelay || target->concealDelay != source->concealDelay ||
             target->visibility != source->visibility)) {
            target->lengthMode = source->lengthMode;
            target->lengthValue = source->lengthValue;
            target->alignment = source->alignment;
            target->floatingMargin = source->floatingMargin;
            target->visibility = source->visibility;
            target->revealDelay = source->revealDelay;
            target->concealDelay = source->concealDelay;
            changed = true;
        }
        if (has(it->properties, "regions") && target->regions != source->regions) {
            target->regions = source->regions;
            for (auto& element : target->elements)
                if (!hasRegion(*target, element.regionId))
                    element.regionId = defaultRegionForElement(element);
            changed = true;
        }
        if (has(it->properties, "elements")) {
            auto elements = source->elements;
            // A one-shot group copy must never enroll a destination in a link.
            for (auto& element : elements) {
                element.syncId.clear();
                for (const auto& old : target->elements)
                    if (old.id == element.id && old.type == element.type && old.plugin == element.plugin &&
                        old.presentation == element.presentation && old.options == element.options)
                        element.syncId = old.syncId;
            }
            for (auto& element : elements)
                if (!hasRegion(*target, element.regionId))
                    element.regionId = defaultRegionForElement(element);
            if (target->elements != elements) {
                target->elements = std::move(elements);
                changed = true;
            }
        }
        if (has(it->properties, "launchers") && target->launchers != source->launchers) {
            target->launchers = source->launchers;
            changed = true;
        }
    }
    return changed && replaceLayout(std::move(next));
}
void PanelState::clearHistory() {
    if (index_ > 0)
        history_.front() = std::move(history_[index_]);
    history_.resize(1);
    index_ = 0;
}
bool PanelState::undo() {
    if (index_ == 0)
        return false;
    --index_;
    return true;
}
bool PanelState::redo() {
    if (index_ + 1 >= history_.size())
        return false;
    ++index_;
    return true;
}
} // namespace akpt

namespace akpt {
bool PanelState::replaceLayout(Layout layout) {
    PanelState candidate;
    if (!candidate.loadLayout(std::move(layout)))
        return false;
    commit(candidate.layout());
    return true;
}

bool PanelState::loadLayout(Layout incoming) {
    if (incoming.panels.size() > 128 || incoming.groups.size() > 128)
        return false;
    std::vector<std::string> ids;
    std::unordered_map<std::string, const PanelElement*> links;
    for (auto& panel : incoming.panels) {
        std::unordered_set<std::string> seen;
        for (const auto& item : panel.elements) {
            if (item.syncId.empty())
                continue;
            if (item.syncId.size() > 64 || !validName(item.syncId) || !seen.insert(item.syncId).second)
                return false;
            const auto* first = links.emplace(item.syncId, &item).first->second;
            if (first->type != item.type || first->plugin != item.plugin ||
                first->presentation != item.presentation || first->options != item.options)
                return false;
        }
        if (!preparePanel(panel) || has(ids, panel.id))
            return false;
        ids.push_back(panel.id);
    }
    ids.clear();
    std::unordered_set<std::string> assigned;
    for (const auto& g : incoming.groups) {
        for (const auto& link : g.linkIds)
            if (link.empty() || link.size() > 64 || !assigned.insert(link).second)
                return false;
        if (g.id.empty() || !validName(g.name) || has(ids, g.id) || g.panelIds.size() > 128 ||
            g.properties.size() > 6 || !canAssign(incoming, g.id, g.panelIds, g.properties))
            return false;
        ids.push_back(g.id);
    }
    for (const auto& group : incoming.groups)
        for (const auto& panel : incoming.panels)
            if (!has(group.panelIds, panel.id))
                for (const auto& item : panel.elements)
                    if (has(group.linkIds, item.syncId))
                        return false;
    clearOrphanLinks(incoming);
    history_ = {std::move(incoming)};
    index_ = 0;
    return true;
}
} // namespace akpt
