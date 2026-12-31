# SPDX-License-Identifier: MIT
"""Small registration recorder for the isolated virtual compositor test."""
import os
from pathlib import Path
import dbus
import dbus.service
import dbus.mainloop.glib
from gi.repository import GLib

directory = Path(os.environ["XDG_RUNTIME_DIR"])
if not directory.name.startswith("akpt-kwin-") or directory != Path.home():
    raise SystemExit("Requires the temporary virtual KWin environment")


class Registry(dbus.service.Object):
    @dbus.service.method("org.freedesktop.host.portal.Registry", in_signature="sa{sv}",
                         out_signature="", sender_keyword="sender")
    def Register(self, identity, options, sender=None):
        with (directory / "registrations").open("a") as log:
            print(sender, identity, file=log)


class Notifications(dbus.service.Object):
    @dbus.service.method("org.kde.NotificationManager", in_signature="", out_signature="", sender_keyword="sender")
    def RegisterWatcher(self, sender=None):
        for i, (app, title, body) in enumerate([
            ("Files", "Copy complete", "12 documents copied to Archive.\nProjects\nReceipts\nPhotos\nReports"),
            ("System", "Service stopped", "A sample service closed unexpectedly."),
            ("Calendar", "Design review", "Starts in 15 minutes.\nRoom 4\nAgenda\nDesign walkthrough\nQuestions and feedback")], 1):
            bus.call_async(sender, "/NotificationWatcher", "org.kde.NotificationWatcher", "Notify",
                           "ususssasa{sv}i", (i, app, 0, "", title, body, [], {"desktop-entry": "org.kde.dolphin"} if i == 1 else {"urgency": dbus.Byte(2)} if i == 2 else {}, 5000), None, None)
            bus.call_async(sender, "/NotificationWatcher", "org.kde.NotificationWatcher",
                           "NotificationClosed", "uu", (i, 1), None, None)


class BackgroundMonitor(dbus.service.Object):
    @dbus.service.method("org.freedesktop.DBus.Properties", in_signature="ss", out_signature="v")
    def Get(self, interface, name):
        assert interface == "org.freedesktop.background.Monitor" and name == "BackgroundApps"
        return dbus.Array([{"app_id": "org.akpt.Backdrop", "instance": "12345"}], signature="a{sv}")


class Activatable(dbus.service.Object):
    @dbus.service.method("org.freedesktop.Application", in_signature="a{sv}", out_signature="")
    def Activate(self, data):
        pass


class Backdrop(Activatable):

    @dbus.service.method("org.gtk.Actions", in_signature="s", out_signature="(bgav)")
    def Describe(self, action):
        assert action == "quit"
        return (True, dbus.Signature(""), dbus.Array([], signature="v"))

    @dbus.service.method("org.gtk.Actions", in_signature="sava{sv}", out_signature="")
    def Activate(self, action, parameters, data):
        assert action == "quit" and not parameters
        (directory / "graceful-quit").touch()


dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
monitor_name = dbus.service.BusName("org.freedesktop.background.Monitor", bus, do_not_queue=True)
monitor = BackgroundMonitor(bus, "/org/freedesktop/background/monitor")
app_name = dbus.service.BusName("org.akpt.Backdrop", bus, do_not_queue=True)
backdrop = Backdrop(bus, "/org/akpt/Backdrop")
name = dbus.service.BusName("org.freedesktop.portal.Desktop", bus, do_not_queue=True)
registry = Registry(bus, "/org/freedesktop/portal/desktop")
service = dbus.service.BusName("org.freedesktop.Notifications", bus, do_not_queue=True)
notifications = Notifications(bus, "/org/freedesktop/Notifications")
(directory / "portal-ready").touch()
GLib.MainLoop().run()
