import QtQuick
import QtQuick.Controls

Menu {
    id: popup
    width: 252
    height: Math.min(view.contentHeight + 2 * padding, win.height - 2 * margins)
    padding: ui.s3
    verticalPadding: ui.s3
    margins: ui.s2
    overlap: ui.s1
    popupType: Popup.Item
    cascade: true
    focus: true
    closePolicy: Popup.CloseOnPressOutside | Popup.CloseOnReleaseOutside
    dim: false
    enter: Transition {}
    exit: Transition {}
    delegate: CmdMenuItem {}
    background: CmdSurface {}
    contentItem: ListView {
        id: view
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        model: popup.contentModel
        clip: true
        currentIndex: popup.currentIndex
        spacing: ui.s1
        boundsBehavior: Flickable.StopAtBounds
        highlightMoveDuration: 0
        interactive: contentHeight > height
        keyNavigationEnabled: false
        ScrollIndicator.vertical: ScrollIndicator {}
        Keys.onEscapePressed: popup.dismiss()
    }
}
