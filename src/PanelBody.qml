import QtQuick
import QtQuick.Controls

FocusScope {
    id: body
    default property alias rows: form.data
    property list<string> observe
    readonly property int inset: ui.s6 - ui.s3

    Component.onCompleted: {
        for (const name of observe)
            player.observe(name)
    }

    // Keep the keyboard's current control in view in short windows.
    Connections {
        target: win
        function onActiveFocusItemChanged() {
            const item = win.activeFocusItem
            if (!item || item === body || !body.activeFocus || !item.visible)
                return
            const y = item.mapToItem(form, 0, 0).y
            if (y < view.contentY)
                view.contentY = Math.max(0, y - ui.s3)
            else if (y + item.height > view.contentY + view.height)
                view.contentY = Math.max(0, Math.min(view.contentHeight, y + item.height + ui.s3) - view.height)
        }
    }

    Flickable {
        id: view
        anchors.fill: parent
        contentWidth: width
        contentHeight: form.height + 2 * ui.s3
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollIndicator.vertical: PanelIndicator {}

        Column {
            id: form
            x: ui.s3
            y: ui.s3
            width: view.width - 2 * ui.s3
            spacing: ui.s1
        }
    }
}
