import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

Button {
    id: root

    property bool active: false
    property bool destructive: false
    property bool subtle: false

    flat: true
    padding: 8
    leftPadding: 10
    rightPadding: 10
    font.pixelSize: 12
    hoverEnabled: true

    Material.roundedScale: Math.min(4, theme.radius)

    HoverHandler {
        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    background: Rectangle {
        radius: Math.min(4, theme.radius)
        color: {
            if (root.down)
                return Qt.rgba(1, 1, 1, 0.08)
            if (root.active)
                return Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
            if (root.hovered)
                return Qt.rgba(1, 1, 1, 0.055)
            if (root.subtle)
                return "transparent"
            return Qt.rgba(1, 1, 1, 0.035)
        }
        border.width: root.active ? 1 : 0
        border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.55)
    }

    contentItem: Text {
        text: root.text
        color: root.destructive ? theme.palette.red
             : root.active ? theme.accent
             : root.enabled ? theme.palette.foreground : theme.palette.light_foreground
        font: root.font
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
