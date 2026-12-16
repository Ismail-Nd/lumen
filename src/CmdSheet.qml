import QtQuick
import QtQuick.Controls

Popup {
    parent: Overlay.overlay
    width: Math.min(ui.palette, win.width - ui.s8)
    x: Math.round((win.width - width) / 2)
    y: Math.round((win.height - height) / 2)
    modal: true
    focus: true
    padding: 1
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    enter: Transition {}
    exit: Transition {}
    Overlay.modal: Rectangle {
        color: ui.scrim
        Behavior on opacity { NumberAnimation { duration: 100 } }
    }
    background: CmdSurface { sheet: true }
    onAboutToShow: {
        win.chromeHolds++
        win.poke()
    }
    onClosed: {
        win.chromeHolds--
        win.poke()
    }
}
