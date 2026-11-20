import QtQuick

Item {
    id: root

    property bool checked: false
    signal toggled(bool checked)

    implicitWidth: 36
    implicitHeight: 20
    opacity: root.enabled ? 1 : 0.45

    Rectangle {
        id: track
        anchors.fill: parent
        radius: height / 2
        color: root.checked ? theme.accent : Qt.rgba(1, 1, 1, 0.16)
        border.width: root.checked ? 0 : 1
        border.color: Qt.rgba(1, 1, 1, 0.2)
        Behavior on color { ColorAnimation { duration: 100 } }
    }

    Rectangle {
        id: knob
        width: 14
        height: 14
        radius: 7
        y: 3
        x: root.checked ? root.width - width - 3 : 3
        color: root.checked ? theme.accentForeground : theme.palette.foreground
        Behavior on x { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: root.toggled(!root.checked)
    }
}
