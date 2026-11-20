import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    property string title: ""
    property string value: "—"
    property string aux: ""
    property var points: []
    property color lineColor: theme.accent
    property real maxValue: 0
    property string maxLabel: ""
    property string device: ""
    property bool available: true

    visible: available
    Layout.fillWidth: true
    Layout.fillHeight: true
    radius: Math.min(4, theme.radius)
    color: hover.hovered ? Qt.rgba(1, 1, 1, 0.045) : Qt.rgba(1, 1, 1, 0.025)
    border.width: 1
    border.color: Qt.rgba(1, 1, 1, 0.06)
    clip: true

    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }

    Sparkline {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: parent.height * 0.72
        points: root.points
        lineColor: root.lineColor
        areaColor: Qt.rgba(root.lineColor.r, root.lineColor.g, root.lineColor.b, 0.13)
        maxValue: root.maxValue
        opacity: 0.9
    }

    Column {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 10
        spacing: 1

        Text {
            text: root.title
            color: theme.palette.light_foreground
            font.pixelSize: 10
            elide: Text.ElideRight
            width: parent.width
        }
        Text {
            text: root.value
            color: theme.palette.foreground
            font.pixelSize: 22
            font.weight: Font.DemiBold
            font.family: "monospace"
            elide: Text.ElideRight
            width: parent.width
        }
        Text {
            text: root.aux
            color: theme.palette.light_foreground
            font.pixelSize: 10
            elide: Text.ElideRight
            width: parent.width
        }
    }

    Text {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 9
        text: root.maxLabel
        color: theme.palette.light_foreground
        font.pixelSize: 9
        opacity: 0.8
    }

    MouseArea {
        anchors.fill: parent
        onClicked: {
            if (root.device.length === 0)
                return
            backend.performanceDevice = root.device
            backend.page = 1
        }
    }
}
