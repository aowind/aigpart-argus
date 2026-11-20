import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

Button {
    id: root

    property string tip: ""
    property bool active: false
    property bool destructive: false

    flat: true
    padding: 0
    implicitWidth: 28
    implicitHeight: 28
    font.pixelSize: 15
    hoverEnabled: true

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    ToolTip.visible: hovered && tip.length > 0
    ToolTip.text: tip
    ToolTip.delay: 600

    background: Rectangle {
        radius: Math.min(4, theme.radius)
        color: root.down ? Qt.rgba(1, 1, 1, 0.09)
             : root.active ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
             : root.hovered ? Qt.rgba(1, 1, 1, 0.06) : "transparent"
    }

    contentItem: Text {
        text: root.text
        color: root.destructive ? theme.palette.red
             : root.active ? theme.accent
             : root.enabled ? theme.palette.foreground : theme.palette.light_foreground
        font: root.font
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
