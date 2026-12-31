// SPDX-License-Identifier: MIT
.pragma library

var defaultHoverDelay = 500

// Plasma offers three columns on the top and bottom edges. Choose the
// closest anchor to the bell in display coordinates, independent of zoom.
function bannerPosition(x, y, width, height) {
    return (y < height / 2 ? "Top" : "Bottom") +
           (x < width / 4 ? "Left" : x > width * .75 ? "Right" : "Center")
}

// The center strip shares the panel midpoint even when the tray reserves
// more room than the launcher. Region boundaries still win on narrow screens.
function regionOffset(region, available, used, origin, panelLength) {
    const slack = Math.max(0, available - used)
    if (region.alignment === "end") return slack
    if (region.alignment !== "center") return 0
    if (region.id !== "center") return slack / 2
    return Math.max(0, Math.min(slack, (panelLength - used) / 2 - origin))
}

// Neighboring strips keep their placement. Borrow only their empty inner
// margins, leaving a gap on each side of a distributed surface.
function regionBounds(region, length, inset, gap, elements, regions, thickness) {
    const start = length * region.start / 10000 + inset
    const end = length * region.end / 10000 - inset
    const tasks = elements.find(e => e.regionId === region.id && e.type === "launchers")
    if (region.id !== "center" || !tasks)
        return {start, end}
    let before = 0, after = length
    // itemAt() alone does not notify when neighboring delegates finish loading.
    if (regions.revision) {
        for (let i = 0; i < regions.count; ++i) {
            const neighbor = regions.itemAt(i)
            if (!neighbor || neighbor.modelData.id === region.id || !neighbor.usedExtent) continue
            if (neighbor.modelData.end <= region.start)
                before = Math.max(before, neighbor.placedStart + neighbor.usedExtent)
            if (neighbor.modelData.start >= region.end)
                after = Math.min(after, neighbor.placedStart)
        }
    }
    const padding = gap + 2 * inset
    const first = Math.min(start, before + padding)
    const last = Math.max(end, after - padding)
    // Clamp the centered row one icon slot before the tray. Once it hits
    // that limit, new tasks grow toward the launcher until paging is needed.
    if (region.alignment !== "center" || after === length)
        return {start: first, end: last}
    const options = tasks.options || {}
    const extent = taskExtent(options, {}, thickness)
    const spacing = taskSpacing(options, thickness)
    const pitch = extent + spacing
    // The strip includes the outer half-gaps. Keep the last icon at the
    // same distance from the tray while letting its entire highlight paint.
    const outset = taskHighlightOutset(spacing)
    // On narrow panels protect one button and the navigation arrows first.
    const limit = Math.max(first + extent + 2 * outset + 24, after - Math.max(padding, pitch - outset))
    return {start: first, end: Math.min(last, limit)}
}

function taskSpan(options, vertical, extent, labelBudget) {
    const mode = options.displayMode || "icons"
    if (mode === "icons") return extent
    if (vertical) return mode === "names only" ? extent : extent + 18
    return Math.max(mode === "names only" ? 64 : extent + 52, Math.min(156, Math.floor(labelBudget)))
}

function taskRows(tasks, options, thickness, vertical, available) {
    const spacing = taskSpacing(options, thickness)
    const widths = tasks.map(task => taskSpan(options, vertical, taskExtent(options, task, thickness), 0))
    const natural = widths.reduce((sum, w) => sum + w, Math.max(0, widths.length - 1) * spacing)
    const starts = [0]
    const control = natural > available && tasks.length > 1 ? Math.min(24, Math.floor(available / 2)) : 0
    const room = Math.max(1, Math.floor(available - control))
    let used = 0
    if (control) {
        for (let i = 0; i < widths.length; ++i) {
            if (used && used + spacing + widths[i] > room) {
                starts.push(i)
                used = 0
            }
            used += (used ? spacing : 0) + widths[i]
        }
    }
    starts.push(tasks.length)
    return {starts, room, control, natural, widths}
}

function avatarSource(url) {
    if (!url) return ""
    const encoded = encodeURIComponent(url)
    const bytes = new Uint8Array(encoded.length)
    for (let i = 0; i < encoded.length; ++i)
        bytes[i] = encoded.charCodeAt(i)
    return "image://akpt-avatar/" + Qt.btoa(bytes.buffer)
}

// Starting values for ordinary launcher controls. No preset mode survives the edit.
var menuStarters = [
    {name: "Classic list", legacyBackground: "#202936", hint: "Categories and detailed rows", tint: "#96b8ea",
     header: {size: 17, align: "left", bold: true},
     layout: {width: 408, height: 578, columns: 1, rowHeight: 54, descriptions: true,
              search: true, categories: true, favorites: false}},
    {name: "Pinned home", legacyBackground: "#242333", hint: "Favorites above a three-column grid", tint: "#b5a1ef",
     header: {size: 20, align: "left", bold: true},
     layout: {width: 516, height: 604, columns: 3, rowHeight: 82, descriptions: false,
              search: true, categories: false, favorites: true, favoriteWidth: 96}},
    {name: "App gallery", legacyBackground: "#172927", hint: "Five columns with large tiles", tint: "#8cd2bb",
     header: {size: 22, align: "center", bold: false},
     layout: {width: 740, height: 560, columns: 5, rowHeight: 100, descriptions: false,
              search: true, categories: false, favorites: false}},
    {name: "Quick search", legacyBackground: "#292523", hint: "Small keyboard-friendly launcher", tint: "#ecbf90",
     header: {size: 14, align: "left", bold: false},
     layout: {width: 382, height: 366, columns: 1, rowHeight: 38, descriptions: false,
              search: true, categories: false, favorites: false}},
    {name: "Classic duo", legacyBackground: "#18293c", profile: true, hint: "XP / 7 inspired · Programs, shortcuts and bottom search", tint: "#87c4ff",
     header: {size: 19, align: "left", bold: true},
     layout: {width: 550, height: 570, columns: 1, rowHeight: 46, descriptions: false,
              categories: true, favorites: true, favoritesLayout: "side", search: true, searchBottom: true}},
    {name: "Tile board", legacyBackground: "#19232c", profile: true, hint: "Windows 10 inspired · App list beside pinned tiles", tint: "#6ddbd7",
     header: {size: 18, align: "left", bold: true},
     layout: {width: 696, height: 560, columns: 1, rowHeight: 42, descriptions: false,
              categories: false, favorites: true, favoritesLayout: "tiles", favoriteWidth: 100, search: true}},
    {name: "Centered pins", legacyBackground: "#22263a", profile: true, hint: "Windows 11 inspired · Pinned grid with an All apps page", tint: "#beb0ff",
     header: {size: 18, align: "center", bold: true},
     layout: {width: 630, height: 508, columns: 5, rowHeight: 86, descriptions: false,
              categories: false, favorites: true, favoritesLayout: "home", search: true}}
]

// Older starters saved their gallery swatch as a menu override. Recognize
// only the complete starter geometry and swatch, leaving custom palettes alone.
function menuOptions(options) {
    if (!options?.background || !menuStarters.some(starter =>
        starter.legacyBackground === options.background && starter.layout.width === options.width &&
        starter.layout.height === options.height && starter.layout.columns === options.columns))
        return options || {}
    const inherited = Object.assign({}, options)
    delete inherited.background
    return inherited
}

function applicationItem(options) {
    if (options.entry) return options.entry
    const grid = (options.columns || 1)>1
    const bg=Qt.color(options.background || "#22262e")
    const light=bg.r*.299+bg.g*.587+bg.b*.114>.58
    const name = {color:light?"#20262d":"#f4f6f8",type:"text",provider:"item",field:"name",fontSize:14,alignment:grid?"center":"start",widthMode:"fill"}
    const icon = {type:"icon",provider:"item",size:grid?30:24}
    if(grid)return {type:"column",spacing:5,children:[icon,name]}
    const lines=[name]
    if(options.descriptions!==false)
        lines.push({type:"text",provider:"item",field:"genericName",fontSize:12,alignment:"start",widthMode:"fill",color:light?"#495460":"#c4cad1",hideUnavailable:true})
    return {type:"row",spacing:12,children:[icon,{type:"column",alignment:"start",widthMode:"fill",spacing:1,children:lines}]}
}
function rowHeight(options) {
    return options.rowHeight || ((options.columns || 1)>1?82:52)
}
function startButton() {
    return {type: "icon", icon: "akpt-apps", size: 24, padding: 3}
}
// Keep painted feedback independent of icon size and pointer targets.
const highlightInset = 2
const endInset = 4
function highlightSpan(thickness) { return Math.max(1, thickness - 2 * highlightInset) }
function desktopExtent(thickness) { return Math.min(54, Math.round(thickness * 1.2)) }
function desktopDiameter(thickness) { return Math.min(24, Math.round(thickness * .55)) }
function traySpacing(options) { return options.iconSpacing ?? 11 }
function traySize(options, thickness) {
    return Math.min(options.iconSize || Math.max(12, Math.min(18, Math.round(thickness * .53))),Math.max(12,thickness-4))
}
function statusHoverColor(options, hovered, pressed, focused) {
    if (pressed)
        return "#50ffffff";
    if (focused || (hovered && (options.hoverEffect ?? "highlight") === "highlight"))
        return Qt.alpha("white", (options.hoverOpacity ?? 12) / 100);
    return "transparent";
}

function statusRadius(options) {
    return (options.hoverEffect ?? "highlight") === "highlight" ? (options.itemRadius ?? 5) : 5;
}

function statusBrightness(options, hovered) {
    return hovered && options.hoverEffect === "brighten" ? (options.hoverOpacity ?? 32) / 100 : 0;
}

function activeUnderline(options) {
    return options.activeUnderlineColor ?? "#3daee9"
}

// Existing layouts may specify one effect for both states.
function taskHover(options, running) {
    return (running ? options.openHover : options.closedHover) ?? options.hoverEffect ?? (running ? "tab" : "glow")
}

function taskHoverIntensity(options) {
    return options.hoverOpacity ?? (taskHover(options, true) === "brighten" && taskHover(options, false) === "brighten" ? 32 : 16)
}

function taskExtent(options, entry, thickness) {
    const id=entry.desktopId || entry.appId || entry.id
    const px=options.iconSizes?.[id] || options.iconSize
    return px ? Math.min(px+8,Math.max(22,thickness-4)) : Math.max(22, Math.min(40,thickness-4))
}
// The original Studio template wrote a 24 px placeholder into style-only
// edits. Resolve it at render time without modifying saved presentations.
function taskArtwork(node, options, extent) {
    if (node?.type !== "icon" || node.provider !== "item")
        return node
    if (node.size && node.size !== 24 && !options.iconSize && !options.iconSizes)
        return node
    return Object.assign({}, node, {size: extent - 8})
}
function taskHighlightOutset(spacing) {
    return Math.max(0, Math.min(5, Math.floor(spacing / 2) - 1))
}
function taskSpacing(options,thickness) {
    return options.iconSpacing ?? Math.max(3, Math.min(12, Math.round(thickness * .30)))
}
// Match each retained card to one task group. A sender name is useful for
// clients without a desktop entry, but two apps may share a display name.
function notificationCounts(tasks, notices, launcherCounts = {}) {
    const ids = new Map();
    const names = new Map();
    const counts = {};
    function normalized(value) {
        return (value || "").trim().toLowerCase().replace(/^applications:/, "").replace(/\.desktop$/, "");
    }
    function record(map, name, key) {
        if (name)
            map.set(name, map.has(name) && map.get(name) !== key ? "" : key);
    }
    for (const task of tasks) {
        record(ids, normalized(task.desktopId), task.taskKey);
        record(ids, normalized(task.appId), task.taskKey);
        record(names, normalized(task.name), task.taskKey);
    }
    for (const notice of notices) {
        const id = normalized(notice.desktopId);
        const sender = normalized(notice.app);
        const key = ids.get(id) ?? ids.get(sender) ?? names.get(sender);
        if (key)
            counts[key] = (counts[key] || 0) + 1;
    }
    // Prefer the app's own count, including an explicit clear. The same
    // message can appear both in its unread count and in desktop history.
    for (const id of Object.keys(launcherCounts)) {
        const key = ids.get(normalized(id));
        if (key)
            counts[key] = launcherCounts[id];
    }
    return counts;
}

function systemItems(options, battery) {
    return [
        {key:"notifications",title:"Notifications",iconName:"notifications"},
        {key:"clipboard",title:"Clipboard history",iconName:"klipper-symbolic"},
        {key:"sound",title:"Audio Volume",iconName:"audio-volume-high"},
        {key:"network",title:"Wi-Fi & Bluetooth",iconName:"network-wireless-connected-100"},
        {key:"bluetooth",title:"Bluetooth",iconName:"network-bluetooth-symbolic"},
        {key:"brightness",title:"Display brightness",iconName:"brightness-high"},
        {key:"power",title:battery?.percent!==undefined?"Battery "+battery.percent+"%":"Power management",iconName:battery?.percent!==undefined?"battery-"+String(Math.round(battery.percent/10)*10).padStart(3,"0"):"flash"}
    ].filter(entry=>options[entry.key]!==false).map(entry=>Object.assign({system:true},entry))
}

// Integrate the extra widths once along the original, stationary task slots.
// Subtract the expansion at the pointer so the focused icon stays under it.
// Clamp each end to the actual free space before the next component or edge.
function dockOffsets(items, before, after) {
    const centers = []
    let sum = 0, anchor = 0
    for (let i=0; i<items.count; ++i) {
        const item=items.itemAt(i)
        if (!item) return []
        const growth=(item.zoom-1)*(item.extent-8)
        const start=item.vertical?item.y:item.x
        centers.push(sum+growth/2)
        sum+=growth
        anchor+=growth*Math.min(1,Math.max(0,(item.cursor-start)/item.extent))
    }
    const low=-Math.max(0,before), high=Math.max(0,after)
    return centers.map(c=>Math.max(low,Math.min(high,c-anchor)))
}

const sessionIcons = {lock:"system-lock-screen", logout:"system-log-out", switchUser:"system-switch-user",
                      sleep:"system-suspend", hibernate:"system-suspend-hibernate",
                      restart:"system-reboot", shutdown:"system-shutdown"}
const sessionLabels = {lock:"Lock", logout:"Log out", switchUser:"Switch User", sleep:"Sleep", hibernate:"Hibernate", restart:"Restart", shutdown:"Shut down"}

// Popup surfaces inherit the panel hue. Keep text readable on transparent panels.
function popupColors(style, options, accent) {
    const base = Qt.color(options?.background || style?.background || "#ed1a1d24")
    const background = Qt.alpha(base, Math.max(.9, base.a))
    const ink = c => c.r * .299 + c.g * .587 + c.b * .114 > .58 ? "#181a1e" : "#f3f5f7"
    const shade = strength => Qt.tint(Qt.alpha(base, 1), Qt.alpha(ink(base), strength))
    const secondary = Qt.color(options?.secondary || style?.secondary || shade(.065).toString())
    const tertiary = Qt.color(options?.tertiary || style?.tertiary || shade(.13).toString())
    const primary = Qt.color(options?.primary || style?.accent || accent.toString())
    return {background, primary, secondary, tertiary, text: ink(base), muted: Qt.alpha(ink(base), .74),
            cardText: ink(secondary), buttonText: ink(tertiary), selectedText: ink(primary),
            border: shade(.17)}
}
