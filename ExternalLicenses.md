# External licenses and credits

Another KDE Plasma Taskbar is released under the [MIT license](LICENSE).
The packages below come from your distribution. AKPT uses shared libraries
and loads desktop plugins at runtime. The only protocol code generated at
build time comes from the xdg-activation XML when available.

## Libraries and plugins

| Project | What AKPT uses | License information |
| --- | --- | --- |
| [Qt 6](https://www.qt.io/development/open-source-lgpl-obligations) | Core, GUI, OpenGL, QML, Quick, Quick Controls, Dialogs, Layouts, D-Bus, Network and Wayland integration | LGPL v3 option for the modules used. Qt also offers other licensing terms. |
| [LayerShellQt](https://invent.kde.org/plasma/layer-shell-qt) | Panel surfaces and screen space reservation | LGPL v3 or later. The package also contains BSD-3-Clause, CC0 and MIT material. |
| [Wayland](https://gitlab.freedesktop.org/wayland/wayland) | Client library and protocol scanner | MIT. See the notices below. |
| [KPipeWire](https://invent.kde.org/plasma/kpipewire) | Optional live window thumbnails | The [source item](https://github.com/KDE/kpipewire/blob/v6.8.3/src/pipewiresourceitem.cpp) offers LGPL v2.1, LGPL v3 or the KDE accepted LGPL terms. |
| [PipeWire](https://gitlab.freedesktop.org/pipewire/pipewire) | Streams used by the thumbnail renderer | MIT for the core. Individual plugins have their own terms. |

The Fedora build also uses the system OpenGL and GLX dispatch libraries
(libglvnd), glibc, libgcc and libstdc++. These remain on the host.
See the [GCC Runtime Library Exception](https://www.gnu.org/licenses/gcc-exception-3.1.html)
and the distribution's runtime package notices for the applicable terms.

The desktop supplies its icon theme, fonts, image decoders and application
icons. Screenshots in the README show those assets in use. Their respective
owners retain the rights to them.

AKPT communicates with KWin, desktop portals, Flatpak, Klipper, NetworkManager,
BlueZ, UPower and other installed services through their public interfaces.
The AKPT launcher shortcut is an independently written KWin script.

Notification sounds use the system’s optional `canberra-gtk-play` from
libcanberra (LGPL 2.1 or later) or `pw-play` from PipeWire. The desktop
supplies the sound theme. The archive includes no audio helpers or sounds.

## Redistribution

Keep this file and LICENSE with the binaries. Users can replace the shared
libraries with compatible builds. For library source and build options, see
the source packages for the installed distribution. Anyone redistributing
libraries or plugins should include the corresponding notices, license texts
and source materials required by those packages. See the
[GNU LGPL v3](https://www.gnu.org/licenses/lgpl-3.0.html) and
[GNU LGPL v2.1](https://www.gnu.org/licenses/old-licenses/lgpl-2.1.html).

## xdg-activation-v1

The build uses wayland-scanner to generate client bindings for startup feedback.

```text
Copyright © 2020 Aleix Pol Gonzalez <aleixpol@kde.org>
Copyright © 2020 Carlos Garnacho <carlosg@gnome.org>

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice (including the next
paragraph) shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
DEALINGS IN THE SOFTWARE.

```

## Wayland client library

```text
Copyright © 2008-2012 Kristian Høgsberg
Copyright © 2010-2012 Intel Corporation
Copyright © 2011 Benjamin Franzke
Copyright © 2012 Collabora, Ltd.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice (including the next
paragraph) shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
DEALINGS IN THE SOFTWARE.
```
