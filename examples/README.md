# Try a different taskbar

[Panel Studio guide](../docs/GUIDE.md) · [Widgets and actions](../docs/WIDGETS.md) · [Install](../README.md#install-for-your-account)

Choose **Layout** for the whole setup or **Theme** for its appearance. Save the linked JSON file using GitHub’s **Download raw file** button. All eight layouts use built-in components. No external widgets, artwork or providers are required. Their sample pins use desktop entries for Dolphin, Firefox, Kate, Konsole, Gwenview, KCalc and Elisa. Replace any missing apps with your own. Icons follow your system theme.

## Use a layout

1. Choose **Save Preset** in Studio to keep your current setup. A layout replaces the whole draft, including panels, positions, pins and links.
2. Copy the downloaded layout to `${XDG_CONFIG_HOME:-$HOME/.config}/akpt/presets/` under an unused name ending in `.json`. Create the folder if needed. For example, from the folder containing the download, run

   ```sh
   presets="${XDG_CONFIG_HOME:-$HOME/.config}/akpt/presets"
   mkdir -p "$presets"
   cp -i islands.json "$presets/Islands.json"
   ```

3. Reopen Studio, select **Desktop → Presets**, restore the preset and review each display and edge. Choose **Apply and Start** or **Apply Changes** when ready. Restore your saved preset to go back.

To share your layout, use **Save Preset** and copy the resulting JSON from the same folder. Check paths, commands, display names and any external dependencies before publishing.

## Use a theme

Select a panel and open **Style → Taskbar and popup theme**. Save your current theme, then import the downloaded theme and load it. Apply when ready. **Export** writes a theme to a new file. A theme can change region colors, panel surfaces, motion, task labels, highlights, preview styling and icon spacing. It matches regions by ID and components by type and order. Pins, actions and display assignments stay in place. Referenced local artwork needs to travel separately.

Here’s Everyday with the Labels theme. Longer buttons leave room for fewer apps per row. The arrows switch rows.

![Same Everyday pins with labels and paging](../docs/images/alternate.png)

## Everyday

[Layout](layouts/everyday.json) · [Theme](themes/everyday.json)

A bottom panel with centered apps, a glass background and a two-line clock. Adjust **Tasks → Layout → Icon spacing** to fit more pins. The Studio preview uses sample running windows.

![Everyday panel with a focused task and running indicators](../docs/images/everyday.png)

## Floating dock

[Layout](layouts/dock.json) · [Theme](themes/dock.json)

A 540 px strip with a 12 px margin. In **Tasks → Style**, adjust magnification and neighbor influence. These two panel captures show the same pins at rest and with the pointer over the middle.

![Resting dock](../docs/images/dock-rest.png)

![Center icon enlarged with neighboring icons pushed aside](../docs/images/dock-hover.png)

## Islands

[Layout](layouts/islands.json) · [Theme](themes/islands.json)

One logical panel with separate backgrounds for the launcher, tasks and tray. Select a region to change its tint or turn off **Distributed** to join the surfaces.

![Three separate regions](../docs/images/islands.png)

## Labels

[Layout](layouts/labels.json) · [Theme](themes/labels.json)

A traditional task list with a bordered surface and the [Classic duo menu](../docs/images/classic-duo.png). Try **Tasks → Layout → Task display** to hide the icons and keep the names.

![Icon and name buttons](../docs/images/labels.png)

## Minimal

[Layout](layouts/minimal.json) · [Theme](themes/minimal.json)

A launcher, three pins and a clock. Add the tray from the library if you want desktop controls back.

![Minimal taskbar without a tray](../docs/images/minimal.png)

## Vertical

[Layout](layouts/vertical.json) · [Theme](themes/vertical.json)

A side panel that keeps the bottom of the screen clear. Change **Edge** to switch sides. Use the column arrows when tasks overflow.

![Launcher, tasks and desktop controls along the side](../docs/images/vertical.png)

## Two desks

[Layout](layouts/shared.json) · [Main theme](themes/shared.json) · [Companion theme](themes/companion.json)

Replace Virtual-0 and Virtual-1 with your own displays before applying. The main bar uses Everyday’s colors. The upper companion bar has separate surfaces. The clocks share **Desk clocks** and the panels share pins and tray order. Uncheck one clock to edit its format independently.

![Companion bar with separate backgrounds](../docs/images/companion.png)

![Two virtual outputs with Clock selected and linked](../docs/images/sync.png)

## System monitor

[Layout](layouts/monitor.json) · [Theme](themes/monitor.json)

The upper bar puts CPU and memory readings beside the launcher. The built-in Linux provider reads system statistics from `/proc`. Select the text widget to change its format or color.

![Top panel with CPU and RAM readings](../docs/images/monitor.png)
