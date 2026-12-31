// SPDX-License-Identifier: MIT
import QtQuick
import QtTest
import "../qml"
import "../qml/Presentation.js" as Presentation

Rectangle {
    width: 440
    height: 526
    color: popup.colors.background
    QtObject {
        id: fixture
        signal passwordRequested(string path, string name, string security)
        property var state: ({})
        property var target: null
        property int bytes: 0
        function wifiCounters(path) {
            bytes += 1024
            return [bytes, bytes]
        }
        function joinPersonal(path, name, security, password) {
            target = [path, name, security, password.length]
        }
    }
    StatusView {
        id: popup
        anchors.fill: parent
        colors: Presentation.popupColors({background:"#191d20"}, {}, Qt.color("#81c9ac"))
        section: "network"
        title: "Wi-Fi & Bluetooth"
        backend: fixture
        battery: ({})
        accent: colors.primary
    }
    PlasmaBannerSettings {
        id: banners
        trayPosition: () => Presentation.bannerPosition(940, 730, 1024, 768)
        width: 310
        visible: false
        settings: QtObject {
            property var positions: ["CloseToWidget", "TopLeft", "TopCenter", "TopRight", "BottomLeft", "BottomCenter", "BottomRight"]
            property string position: "TopLeft"
            property string error: ""
            property bool busy: false
            function refresh() {}
            function apply(value) { position = value }
        }
    }
    TestCase {
        name: "StatusView"
        when: windowShown
        function test_bannerChoice() {
            banners.visible = true
            const section = findChild(banners, "incomingBanners")
            section.click()
            const apply = findChild(banners, "applyPlasmaBanners")
            verify(!apply.enabled)
            findChild(banners, "matchTrayPosition").click()
            compare(banners.selection, "BottomRight")
            compare(banners.settings.position, "TopLeft")
            let index = 1
            for (const y of [10, 790])
                for (const x of [100, 500, 900])
                    compare(Presentation.bannerPosition(x, y, 1000, 800), banners.settings.positions[index++])
            for (const anchor of banners.settings.positions.slice(1)) {
                const button = findChild(banners, "banner" + anchor)
                tryVerify(() => button.visible && button.width > 0)
                button.click()
                compare(banners.selection, anchor)
                compare(banners.settings.position, "TopLeft")
            }
            verify(apply.enabled)
            apply.click()
            compare(banners.settings.position, "BottomRight")
            verify(!apply.enabled)
            banners.visible = false
        }
        function test_networkActions() {
            popup.section = "network"
            fixture.state = {wifi:true, accessPoints:[
                {name:"Home", path:"/home", strength:98, active:true, security:"WPA2", locked:true},
                {name:"Guest", path:"/guest", strength:56, active:false, security:"", locked:false}]}
            tryVerify(() => !!findChild(popup, "disconnectWifi") && !!findChild(popup, "connectWifi"))
            wait(30)
            const connect = findChild(popup, "connectWifi")
            const disconnect = findChild(popup, "disconnectWifi")
            const home = findChild(popup, "wifiCard-0")
            const guest = findChild(popup, "wifiCard-1")
            verify(Qt.colorEqual(home.color, popup.colors.secondary))
            const lock = findChild(home, "wifiLock")
            const signalIcon = findChild(home, "wifiSignal")
            verify(lock.visible && signalIcon.visible && lock.x > signalIcon.x + signalIcon.width)
            verify(!findChild(guest, "wifiLock").visible)
            compare(signalIcon.waves, 4)
            compare(findChild(guest, "wifiSignal").waves, 3)
            compare(connect.width, disconnect.width)
            verify(connect.width > 0 && connect.background.color.a > .9)
            verify(!Qt.colorEqual(connect.background.color, popup.colors.background))
            tryVerify(() => !!popup.speeds["/home"], 2200)
        }
        function test_scanWhileTyping() {
            popup.section = "network"
            const ap = {name:"Test:Network", strength:86, path:"/test", security:"WPA2", locked:true}
            const other = {name:"Guest", strength:72, path:"/other", security:"", locked:false}
            const state = {wifi:true, wifiAvailable:true, bluetoothAvailable:true, accessPoints:[ap]}
            fixture.state = state
            fixture.passwordRequested(ap.path, ap.name, ap.security)
            const field = findChild(popup, "wifiPassword")
            tryVerify(() => field.activeFocus)
            keyClick(Qt.Key_A)
            compare(field.displayText, "●")
            fixture.state = Object.assign({}, state, {accessPoints:[other, ap]})
            wait(40)
            verify(field.activeFocus && field.visible)
            keyClick(Qt.Key_B)
            compare(field.displayText, "●●")
            fixture.state = Object.assign({}, state, {accessPoints:[other]})
            popup.submitPassword()
            compare(fixture.target, null)
            verify(field.activeFocus && field.length === 2)
            fixture.state = state
            keyClick(Qt.Key_Return)
            compare(fixture.target, [ap.path, ap.name, ap.security, 2])
            compare(field.length, 0)
        }
        function test_audio() {
            popup.section = "sound"
            const device = {name:"headset", kind:"sinks", volume:60, title:"Headphones", index:2}
            fixture.state = {sinks:[device], defaultSink:"headset"}
            tryVerify(() => !!findChild(popup, "audioDefault-2"))
            const button = findChild(popup, "audioDefault-2")
            compare(button.checked, true)
            fixture.state = {sinks:[device], defaultSink:"speakers"}
            tryVerify(() => !findChild(popup, "audioDefault-2").checked)
        }
    }
}
