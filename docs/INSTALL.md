# Installation and recovery

[Quick installation](../README.md#install-for-your-account) · [Visual guide](GUIDE.md) · [Remove AKPT](#remove-the-installation)

## Local installation and removal

Run `./install.sh` and `./uninstall.sh` as your regular user. Both scripts
refuse to run as root. Installing missing system packages through your
distribution’s package manager may require administrator privileges.

The x86-64 archive installs the binaries from its `usr/` folder. The source
installer checks `build/user-install/`, `build/`, `build/release/` and `build/dev/` in
that order. It prints the build it selects and uses CMake to stage the files.
Builds from another checkout, incomplete builds and builds older than source
edits are skipped. If none qualify, it builds a Release configuration in
`build/user-install` with tests disabled.

Before compiling on Fedora, Nobara, Debian, Ubuntu, Arch and CachyOS, the
installer checks the local package database. If any packages are missing,
it shows the command and asks whether to run it. Enter **y** to continue.
Only the package manager runs under `sudo`. The installer rechecks the
packages before starting CMake. CMake still verifies library versions.

Pressing Enter declines and stops the build. Without an interactive terminal,
the installer prints the missing packages and exits so automation can
install them separately. Prebuilt archives and completed builds skip this
check. Other distributions get manual guidance.

- `./install.sh --skip-dependency-check` uses your existing development
  environment, useful for custom Qt or LayerShellQt installations.
- `./install.sh --from-source` requests that Release build explicitly.
- `./install.sh --build-dir PATH` selects a trusted completed build and
  bypasses the freshness checks. Use relative `bin` and `share` destinations.
- `./install.sh --build-deps` reads the distribution ID and family from
  `os-release`. It covers Fedora, Nobara, Debian, Ubuntu, Arch, CachyOS and
  NixOS. Other systems get the general requirements. Package availability
  and Qt versions depend on your distribution release.

If the 1.0.1 archive reports `Qt_6.11_PRIVATE_API` on Fedora 45 with Qt
6.12, [verify and extract the latest release](RELEASE-NOTES.md#try-it-out) into a
new folder. Run `./install.sh` there to replace the old binaries.

For a custom LayerShellQt installation, set `LayerShellQt_DIR` to the
directory containing `LayerShellQtConfig.cmake`.

Executables go in `~/.local/bin`. Desktop entries in the XDG applications
directory use absolute paths, so you can leave `PATH` unchanged.
The optional login entry is `autostart/org.akpt.StartPanels.desktop`
under the XDG config directory. It runs `akpt-manager --start-saved`, which
skips already running panels and does nothing before the first Apply.
**Stop Panel** keeps the panel closed until you start it again, apply a layout
or sign in with startup enabled. Remove it from the layout and apply to leave
it out of future logins. AKPT leaves your Plasma panel in place.

### Crash recovery

You can close Panel Studio and keep using your taskbars. If one crashes,
`akpt-service` restarts just that panel after two seconds. After five failures
within 30 seconds, retries stop. Open Panel Studio to adjust the layout and
choose **Retry start**. During the delay, **Cancel restart** keeps that
panel closed even if the supervisor restarts. **Stop Panel** lasts for
this session. **Apply and Start** or a new sign-in with login startup
enabled brings back every saved panel.

One supervisor looks after all your taskbars. The optional XDG login entry
starts your saved panels when you sign in. You can also start them from
Studio. Either way, the installed copy asks systemd to start `akpt.service`
on demand. If the supervisor crashes, systemd restarts it after two seconds.
The supervisor brings back only the panels that were running.

Run `systemctl --user status akpt.service` to check it. Seeing `inactive`
is normal after you close the last panel. You don’t need to enable the
service yourself.

Unpacked builds and sessions without a systemd user manager run the same
supervisor directly. They recover panel crashes. If the supervisor itself
crashes in that case, open Studio and start the panels again.

### Upgrade with a backup

Run `./install.sh` again to update. Once the new files are ready, the installer
pauses the installed supervisor and restarts only the taskbars that were running.
Panels you stopped stay closed. Live updates use `busctl` on the desktop session bus.
Studio stays open so you can finish your edits. Reopen it to use the new version.

For an optional backup, save your edits first.
Use a **new directory** outside the AKPT data folders. Keep it private, since
shortcuts, provider registrations and widget settings can contain personal data.

```sh
./install.sh --backup "$HOME/Backups/akpt-before-upgrade"
```

Upgrades keep the previous startup choice unless explicitly changed.
If an update is interrupted, close the installed apps, fix any disk space
or permission error and rerun the same command with the same home and XDG
directories. The installer rolls back unfinished file changes before retrying.
Keep the `pending-update` folder in `~/.local/lib/akpt/` until recovery finishes.
If a file changed after the interruption, recovery stops and identifies it.
A failed backup stops installation. The backup covers the user data listed
below. Keep a separate copy of the earlier release for rollback.

| Backup path | Original location with default XDG settings |
| --- | --- |
| `config/akpt/` | `~/.config/akpt/` including layouts, presets, themes, widget assets and provider registrations |
| `config/AKPT/Tray.conf` | `~/.config/AKPT/Tray.conf` |
| `data/akpt/` | `~/.local/share/akpt/` including local shortcuts |
| `data/applications/` | AKPT-created desktop shortcuts in `~/.local/share/applications/` |

To roll back, stop AKPT and reinstall the earlier release. Move the current
AKPT data aside. Copy the backed-up entries to their corresponding locations
above, merging only the listed shortcuts into the applications directory.
Use `XDG_CONFIG_HOME` and `XDG_DATA_HOME` when set. Linked files, external
artwork and independently installed provider executables stay external.

### Remove the installation

Close Studio before uninstalling. The uninstaller stops the installed
supervisor and removes its unit and login entry. Run **one** command.

```sh
# Keep user data
./uninstall.sh

# Back up first, then delete AKPT settings, widgets, registrations and custom shortcuts
./uninstall.sh --backup "$HOME/Backups/akpt-before-removal" --purge
```

**`--purge` permanently deletes the data listed above**, including AKPT
shortcuts added to the desktop launcher. The backup flag is optional.
The installer tracks file hashes in `~/.local/lib/akpt/user-install.json`.
It refuses to replace unowned or modified files. The uninstaller preserves
modified installation files and reports them. Use the original package
manager or CMake install manifest for installations made outside these scripts.
