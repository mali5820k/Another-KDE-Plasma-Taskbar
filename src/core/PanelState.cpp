#include "core/PanelState.hpp"
#include <algorithm>
#include <utility>

namespace akpt {
namespace {
Panel* findPanel(Layout& layout, const std::string& id) {
    auto it = std::find_if(layout.panels.begin(),layout.panels.end(),[&](const auto& p){return p.id==id;});
    return it==layout.panels.end()?nullptr:&*it;
}
bool has(const std::vector<std::string>& strings, const std::string& value) {
    return std::find(strings.begin(),strings.end(),value)!=strings.end();
}
bool validName(const std::string& name) {
    return !name.empty() && name.find_first_not_of(" \t\r\n")!=std::string::npos;
}
bool validColor(const std::string& color) {
    return (color.size()==7 || color.size()==9) && color[0]=='#' &&
        color.find_first_not_of("0123456789abcdefABCDEF",1)==std::string::npos;
}
bool validAlignment(const std::string& alignment, bool allowStretch=false) {
    return alignment=="start" || alignment=="center" || alignment=="end" ||
           (allowStretch && alignment=="stretch");
}
bool validRegions(const std::vector<PanelRegion>& regions) {
    if (regions.empty()) return false;
    std::uint16_t previousEnd=0;
    std::vector<std::string> ids;
    for (const auto& region:regions) {
        if (region.id.empty() || !validName(region.name) || region.start>=region.end ||
            region.end>10000 || region.start<previousEnd ||
            !validAlignment(region.alignment,true) || has(ids,region.id)) return false;
        ids.push_back(region.id);
        previousEnd=region.end;
    }
    return true;
}
bool hasRegion(const Panel& panel, const std::string& id) {
    return std::any_of(panel.regions.begin(),panel.regions.end(),[&](const auto& r){return r.id==id;});
}
bool validElement(const PanelElement& element);
}
std::vector<PanelRegion> defaultRegions() {
    return {{"left","Left",0,2000,"start"},
            {"center","Center",2000,8000,"center"},
            {"right","Right",8000,10000,"end"}};
}
std::string defaultRegionForElement(const PanelElement& element) {
    if (element.type=="tray" || element.type=="clock") return "right";
    if (element.type=="launchers") return "center";
    return "left";
}
PanelState::PanelState(): history_{Layout{}} {}
void PanelState::commit(Layout next) {
    history_.erase(history_.begin()+static_cast<std::ptrdiff_t>(index_+1),history_.end());
    history_.push_back(std::move(next)); ++index_;
    if (history_.size()>101) { history_.erase(history_.begin()); --index_; }
}
const Layout& PanelState::layout() const noexcept {return history_[index_];}
std::size_t PanelState::revision() const noexcept {return index_;}
bool PanelState::redoAvailable() const noexcept {return index_+1<history_.size();}
namespace {
bool preparePanel(Panel& panel) {
    if (panel.elements.size()>256 || panel.regions.size()>128 || panel.launchers.size()>512 ||
        panel.lengthValue>16384 || !validName(panel.display)) return false;
    if(panel.id.empty()||!validName(panel.name)||panel.height<16||panel.height>256||(panel.edge!="top"&&panel.edge!="bottom"&&panel.edge!="left"&&panel.edge!="right")) return false;
    if (!validColor(panel.style.background) || (!panel.style.accent.empty() && !validColor(panel.style.accent))
        || panel.style.radius < -1 || panel.style.radius>128) return false;
    if (panel.regions.empty()) panel.regions=defaultRegions();
    if (!validRegions(panel.regions) || !validAlignment(panel.alignment) ||
        (panel.lengthMode!="fill" && panel.lengthMode!="percent" && panel.lengthMode!="fixed" && panel.lengthMode!="fit") ||
        (panel.lengthMode=="percent" && (panel.lengthValue<1000 || panel.lengthValue>10000)) ||
        (panel.lengthMode=="fixed" && (panel.lengthValue<64 || panel.lengthValue>16384)) ||
        panel.floatingMargin>256 ||
        (panel.visibility!="always" && panel.visibility!="autohide" && panel.visibility!="dodge-windows")) return false;
    for (auto& element:panel.elements) {
        if (element.regionId.empty()) element.regionId=defaultRegionForElement(element);
        if (!validElement(element) || !hasRegion(panel,element.regionId)) return false;
    }
    for (std::size_t i=0;i<panel.elements.size();++i)
        for (std::size_t j=0;j<i;++j)
            if (panel.elements[i].id==panel.elements[j].id) return false;
    return true;
}
}
bool PanelState::addPanel(Panel panel) {
    if (layout().panels.size()>=128 || !preparePanel(panel)) return false;
    auto next=layout(); if(findPanel(next,panel.id))return false;
    next.panels.push_back(std::move(panel));commit(std::move(next));return true;
}
bool PanelState::setPanelBehavior(const std::string& panelId, const std::string& lengthMode,
                                  std::uint32_t lengthValue, const std::string& alignment,
                                  std::uint32_t floatingMargin, const std::string& visibility) {
    if ((lengthMode!="fill" && lengthMode!="percent" && lengthMode!="fixed" && lengthMode!="fit") ||
        !validAlignment(alignment) || floatingMargin>256 ||
        (visibility!="always" && visibility!="autohide" && visibility!="dodge-windows") ||
        (lengthMode=="percent" && (lengthValue<1000 || lengthValue>10000)) ||
        (lengthMode=="fixed" && (lengthValue<64 || lengthValue>16384))) return false;
    auto next=layout(); auto* panel=findPanel(next,panelId);
    if (!panel || (panel->lengthMode==lengthMode && panel->lengthValue==lengthValue &&
        panel->alignment==alignment && panel->floatingMargin==floatingMargin &&
        panel->visibility==visibility)) return false;
    panel->lengthMode=lengthMode; panel->lengthValue=lengthValue; panel->alignment=alignment;
    panel->floatingMargin=floatingMargin; panel->visibility=visibility;
    commit(std::move(next)); return true;
}
bool PanelState::setThreeRegionLayout(const std::string& panelId, std::uint16_t leftEnd,
                                      std::uint16_t rightStart, const std::string& leftAlignment,
                                      const std::string& centerAlignment, const std::string& rightAlignment) {
    if (leftEnd<500 || rightStart>9500 || leftEnd>=rightStart ||
        !validAlignment(leftAlignment,true) || !validAlignment(centerAlignment,true) ||
        !validAlignment(rightAlignment,true)) return false;
    auto next=layout(); auto* panel=findPanel(next,panelId); if(!panel)return false;
    const std::vector<PanelRegion> regions={{"left","Left",0,leftEnd,leftAlignment},
        {"center","Center",leftEnd,rightStart,centerAlignment},
        {"right","Right",rightStart,10000,rightAlignment}};
    if (panel->regions==regions) return false;
    for (auto& element:panel->elements) {
        if (element.regionId!="left" && element.regionId!="center" && element.regionId!="right")
            element.regionId=defaultRegionForElement(element);
    }
    panel->regions=regions; commit(std::move(next)); return true;
}
bool PanelState::clonePanel(const std::string& sourceId, const std::string& newId, const std::string& newName, const std::string& display) {
    if (newId.empty() || !validName(newName) || !validName(display)) return false;
    auto next=layout();
    auto* source=findPanel(next,sourceId);
    if (!source || findPanel(next,newId)) return false;
    Panel clone=*source;
    clone.id=newId; clone.name=newName; clone.display=display;
    next.panels.push_back(std::move(clone));
    // Clones are independent until explicitly enrolled in a sync group.
    commit(std::move(next));
    return true;
}
bool PanelState::setPanelDisplay(const std::string& panelId, const std::string& display) {
    if (!validName(display)) return false;
    auto next=layout();auto* p=findPanel(next,panelId);
    if (!p || p->display==display) return false;
    p->display=display;commit(std::move(next));return true;
}
bool PanelState::renamePanel(const std::string& panelId,const std::string& name) {
    if(!validName(name))return false;
    auto next=layout();auto* panel=findPanel(next,panelId);
    if(!panel||panel->name==name)return false;
    panel->name=name;commit(std::move(next));return true;
}
bool PanelState::setPanelGeometry(const std::string& panelId, const std::string& edge, std::uint32_t height) {
    if ((edge!="top" && edge!="bottom" && edge!="left" && edge!="right") || height<16 || height>256) return false;
    auto next=layout(); auto* p=findPanel(next,panelId);
    if (!p || (p->edge==edge && p->height==height)) return false;
    p->edge=edge; p->height=height; commit(std::move(next)); return true;
}
bool PanelState::removePanel(const std::string& panelId) {
    auto next=layout(); const auto old=next.panels.size();
    std::erase_if(next.panels,[&](const auto& p){return p.id==panelId;});
    if(next.panels.size()==old)return false;
    for(auto& g:next.groups) std::erase(g.panelIds,panelId);
    std::erase_if(next.groups,[](const auto& g){return g.panelIds.empty();});
    commit(std::move(next));return true;
}
bool PanelState::renameGroup(const std::string& groupId,const std::string& name) {
    if(!validName(name))return false;
    auto next=layout();auto it=std::find_if(next.groups.begin(),next.groups.end(),[&](const auto& g){return g.id==groupId;});
    if(it==next.groups.end()||it->name==name)return false;
    it->name=name;commit(std::move(next));return true;
}
bool PanelState::removeGroup(const std::string& groupId) {
    auto next=layout();auto count=std::erase_if(next.groups,[&](const auto& g){return g.id==groupId;});
    if(!count)return false;
    commit(std::move(next));
    return true;
}
namespace {
bool uniqueNonempty(const std::vector<std::string>& a) {
    for(std::size_t i=0;i<a.size();++i) {
        if(a[i].empty())return false;
        for(std::size_t j=0;j<i;++j)if(a[i]==a[j])return false;
    }
    return true;
}
bool canAssign(const Layout& layout, const std::string& groupId, const std::vector<std::string>& ids,const std::vector<std::string>& props) {
    if(ids.empty()||!uniqueNonempty(ids)||!uniqueNonempty(props))return false;
    for(const auto& id:ids)if(!std::any_of(layout.panels.begin(),layout.panels.end(),[&](const auto& p){return p.id==id;}))return false;
    for(const auto& prop:props)
        if(prop!="launchers"&&prop!="geometry"&&prop!="behavior"&&prop!="regions"&&prop!="elements"&&prop!="style")return false;
    for(const auto& g:layout.groups) {
        if(g.id==groupId)continue;
        for(const auto& id:ids) if(has(g.panelIds,id))for(const auto& prop:props)
            if(has(g.properties,prop))return false;
    }
    return true;
}
}
bool PanelState::setGroupProperties(const std::string& groupId,std::vector<std::string> properties) {
    auto next=layout();auto it=std::find_if(next.groups.begin(),next.groups.end(),[&](const auto& g){return g.id==groupId;});
    if(it==next.groups.end()||it->properties==properties||!canAssign(next,groupId,it->panelIds,properties))return false;
    it->properties=std::move(properties);commit(std::move(next));return true;
}
bool PanelState::setGroupMembers(const std::string& groupId,std::vector<std::string> panelIds) {
    auto next=layout();auto it=std::find_if(next.groups.begin(),next.groups.end(),[&](const auto& g){return g.id==groupId;});
    if(it==next.groups.end()||it->panelIds==panelIds||!canAssign(next,groupId,panelIds,it->properties))return false;
    it->panelIds=std::move(panelIds);commit(std::move(next));return true;
}
namespace {
bool validElement(const PanelElement& e) {
    if(e.id.empty() || !validName(e.label)) return false;
    if(e.type=="widget") return validName(e.plugin);
    return e.type=="launchers" || e.type=="spacer" || e.type=="separator" ||
           e.type=="menu" || e.type=="clock" || e.type=="tray";
}
}
bool PanelState::addElement(const std::string& panelId, PanelElement element) {
    if(!validElement(element))return false;
    auto next=layout();auto* panel=findPanel(next,panelId);
    if(!panel)return false;
    if(element.regionId.empty())element.regionId=defaultRegionForElement(element);
    if(!hasRegion(*panel,element.regionId))return false;
    if(std::any_of(panel->elements.begin(),panel->elements.end(),[&](const auto& e){return e.id==element.id;}))return false;
    panel->elements.push_back(std::move(element));commit(std::move(next));return true;
}
bool PanelState::setElementRegion(const std::string& panelId,const std::string& elementId,const std::string& regionId) {
    auto next=layout(); auto* panel=findPanel(next,panelId);
    if(!panel || !hasRegion(*panel,regionId))return false;
    auto it=std::find_if(panel->elements.begin(),panel->elements.end(),[&](const auto& e){return e.id==elementId;});
    if(it==panel->elements.end() || it->regionId==regionId)return false;
    it->regionId=regionId; commit(std::move(next)); return true;
}
bool PanelState::removeElement(const std::string& panelId,const std::string& elementId) {
    auto next=layout();auto* panel=findPanel(next,panelId);
    if(!panel)return false;
    if(!std::erase_if(panel->elements,[&](const auto& e){return e.id==elementId;}))return false;
    commit(std::move(next));return true;
}
bool PanelState::moveElement(const std::string& panelId,const std::string& elementId,int delta) {
    if(delta!=1 && delta!=-1)return false;
    auto next=layout();auto* panel=findPanel(next,panelId);if(!panel)return false;
    auto it=std::find_if(panel->elements.begin(),panel->elements.end(),[&](const auto& e){return e.id==elementId;});
    if(it==panel->elements.end())return false;
    const auto i=std::distance(panel->elements.begin(),it);
    const auto n=i+delta;
    if(n<0 || n>=static_cast<std::ptrdiff_t>(panel->elements.size()))return false;
    std::iter_swap(it,panel->elements.begin()+n);commit(std::move(next));return true;
}
bool PanelState::setLaunchers(const std::string& panelId,std::vector<std::string> launchers) {
    auto next=layout();auto* panel=findPanel(next,panelId);
    if(!panel||panel->launchers==launchers)return false;
    panel->launchers=std::move(launchers);commit(std::move(next));return true;
}
bool PanelState::addGroup(SyncGroup group) {
    if (layout().groups.size()>=128 || group.id.empty() || !validName(group.name) ||
        !canAssign(layout(),group.id,group.panelIds,group.properties)) return false;
    auto next=layout();
    for(const auto& old:next.groups)if(old.id==group.id)return false;
    next.groups.push_back(std::move(group));commit(std::move(next));return true;
}
bool PanelState::synchronizeGroup(const std::string& groupId,const std::string& sourcePanelId) {
    auto next=layout();
    auto it=std::find_if(next.groups.begin(),next.groups.end(),[&](const auto& g){return g.id==groupId;});
    if(it==next.groups.end()||!has(it->panelIds,sourcePanelId))return false;
    auto* source=findPanel(next,sourcePanelId);
    if(!source)return false;
    bool changed=false;
    for(const auto& id:it->panelIds) {
        auto* target=findPanel(next,id);
        if(!target||target==source)continue;
        if (has(it->properties,"style") && target->style!=source->style) {
            target->style=source->style;
            changed=true;
        }
        if(has(it->properties,"geometry")&&(target->edge!=source->edge||target->height!=source->height)) {
            target->edge=source->edge;target->height=source->height;changed=true;
        }
        if(has(it->properties,"behavior")&&(target->lengthMode!=source->lengthMode||target->lengthValue!=source->lengthValue||
            target->alignment!=source->alignment||target->floatingMargin!=source->floatingMargin||target->visibility!=source->visibility)) {
            target->lengthMode=source->lengthMode;target->lengthValue=source->lengthValue;target->alignment=source->alignment;
            target->floatingMargin=source->floatingMargin;target->visibility=source->visibility;changed=true;
        }
        if(has(it->properties,"regions")&&target->regions!=source->regions) {
            target->regions=source->regions;
            for(auto& element:target->elements)if(!hasRegion(*target,element.regionId))element.regionId=defaultRegionForElement(element);
            changed=true;
        }
        if(has(it->properties,"elements")) {
            auto elements=source->elements;
            for(auto& element:elements)if(!hasRegion(*target,element.regionId))element.regionId=defaultRegionForElement(element);
            if(target->elements!=elements) {target->elements=std::move(elements);changed=true;}
        }
        if(has(it->properties,"launchers")&&target->launchers!=source->launchers) {target->launchers=source->launchers;changed=true;}
    }
    return changed && replaceLayout(std::move(next));
}
bool PanelState::undo(){if(index_==0)return false;--index_;return true;}
bool PanelState::redo(){if(index_+1>=history_.size())return false;++index_;return true;}
}

namespace akpt {
bool PanelState::replaceLayout(Layout layout) {
    PanelState candidate;
    if (!candidate.loadLayout(std::move(layout))) return false;
    commit(candidate.layout());
    return true;
}

bool PanelState::loadLayout(Layout incoming) {
    if (incoming.panels.size()>128 || incoming.groups.size()>128) return false;
    std::vector<std::string> ids;
    for (auto& panel:incoming.panels) {
        if (!preparePanel(panel) || has(ids,panel.id)) return false;
        ids.push_back(panel.id);
    }
    ids.clear();
    for (const auto& g:incoming.groups) {
        if (g.id.empty() || !validName(g.name) || has(ids,g.id) || g.panelIds.size()>128 ||
            g.properties.size()>6 || !canAssign(incoming,g.id,g.panelIds,g.properties)) return false;
        ids.push_back(g.id);
    }
    history_ = {std::move(incoming)};
    index_ = 0;
    return true;
}
}
