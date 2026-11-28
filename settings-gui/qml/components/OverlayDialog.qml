// SPDX-FileCopyrightText: 2026 Nguyen Hoang Ky <nhktmdzhg@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Window
import "../DCommon/Widgets" as DW

DW.DDialog {
    id: root

    embedded: false
    opened: false
    z: 1000
    x: 0
    y: 0
    width: parent ? parent.width : 0
    height: parent ? parent.height : 0

    // Focus goes back to the control that opened the dialog when it closes.
    property Item openerFocusItem: null

    function open() {
        attachToOverlay()
        opened = true
    }

    function close() {
        opened = false
    }

    // A page is created by a Loader, so Overlay.overlay is still null during
    // Component.onCompleted; the overlay is only reachable once the Loader has
    // parented the page into the window.
    function attachToOverlay() {
        const overlay = Overlay.overlay
        if (overlay && parent !== overlay)
            parent = overlay
    }

    Component.onCompleted: Qt.callLater(attachToOverlay)

    onOpenedChanged: {
        if (opened) {
            openerFocusItem = Window.window ? Window.window.activeFocusItem : null
            attachToOverlay()
            Qt.callLater(function() {
                root.forceActiveFocus(Qt.PopupFocusReason)
                root.focusFirstContent()
            })
            return
        }
        const target = openerFocusItem
        openerFocusItem = null
        if (target && target.visible) {
            Qt.callLater(function() {
                target.forceActiveFocus(Qt.OtherFocusReason)
            })
        }
    }

    onRejected: close()
}
