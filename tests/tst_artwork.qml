// SPDX-License-Identifier: MIT
import QtQuick
import QtTest
import "../qml"

Rectangle {
    id: scene
    width: 220
    height: 100
    color: "black"
    Item {
        id: bar
        width: 200
        height: 40
        PanelArtwork {
            id: art
            style: ({accent: "#ffffff", artwork: {}})
        }
        MouseArea {
            id: control
            anchors.fill: parent
            property int clicks: 0
            onClicked: clicks++
        }
    }
    Item {
        y: 50
        width: 220
        height: 44
        Item {
            id: strip
            x: 10
            Item { property var modelData: ({type: "menu"}); width: 38; height: 38 }
            Item { property var modelData: ({type: "separator", options: {hidden: true}}); x: 42; width: 2; height: 2 }
            Item { id: tasks; property var modelData: ({type: "launchers"}); x: 54; width: 80; height: 40 }
            Item { property var modelData: ({type: "spacer"}); x: 138; width: 14; height: 14 }
        }
        RegionSurface {
            id: surface
            strip: parent.stripRow
            panelStyle: ({distributed: true, background: "black", borderWidth: 0, borderColor: "transparent"})
            region: ({end: 5000, background: "transparent"})
            vertical: false
            desktop: false
            start: 8
            available: 190
        }
        readonly property Item stripRow: strip
    }
    TestCase {
        name: "PanelArtwork"
        when: windowShown
        function solid(color) {
            return "data:image/svg+xml," + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="8" height="8"><rect width="8" height="8" fill="' + color + '"/></svg>')
        }
        function test_fitDistributedRegion() {
            compare(surface.x, 14)
            compare(surface.width, 142)
            tasks.visible = false
            compare(surface.width, 46)
            surface.vertical = true
            compare(surface.height, 46)
            surface.vertical = false
            tasks.visible = true
        }
        function test_glass() {
            const saved = surface.panelStyle
            surface.panelStyle = Object.assign({}, saved, {glass: true, background: "#204060"})
            waitForRendering(surface)
            verify(surface.visible)
            verify(!!surface.gradient)
            const shot = grabImage(scene)
            verify(shot.red(45, 53) > shot.red(45, 86), "The top should be lighter than the base")
            verify(shot.blue(45, 70) > shot.red(45, 70))
            surface.panelStyle = saved
            compare(surface.gradient, null)
        }
        function test_pointer() {
            mouseMove(scene, 10, 80)
            art.style = {accent: "#ffffff", artwork: {image: solid("red"), hover: solid("blue"), pressed: solid("lime")}}
            tryVerify(() => grabImage(bar).red(30, 20) > 240)
            mouseMove(bar, 30, 20)
            tryVerify(() => grabImage(bar).blue(30, 20) > 240)
            mousePress(bar, 30, 20)
            tryVerify(() => grabImage(bar).green(30, 20) > 240)
            mouseRelease(bar, 30, 20)
            compare(control.clicks, 1)
            art.style = {accent: "#ffffff", artwork: {follow: true}}
            mouseMove(bar, 150, 20)
            tryVerify(() => grabImage(bar).red(150, 20) > 40)
            compare(grabImage(bar).red(10, 20), 0)
        }
        function test_playback() {
            // A four-pixel, two-frame GIF with red and blue frames.
            art.style = {artwork: {frame: "data:image/gif;base64,R0lGODlhBAAEAPAAAP8AAAAAACH/C05FVFNDQVBFMi4wAwEAAAAh+QQAFAAAACwAAAAABAAEAAACBISPCQUAIfkEABQAAAAsAAAAAAQABACAAAD/AAAAAgSEjwkFADs=#test.gif"}}
            tryVerify(() => grabImage(bar).red(30, 20) > 240)
            tryVerify(() => grabImage(bar).blue(30, 20) > 240)
        }
    }
}
