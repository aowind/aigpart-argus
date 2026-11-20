import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    property string title: ""
    default property alias content: body.data

    Layout.fillWidth: true
    implicitHeight: layout.implicitHeight + 24
    color: theme.palette.dark_background
    radius: Math.min(4, theme.radius)
    border.width: 1
    border.color: Qt.rgba(1, 1, 1, 0.06)

    ColumnLayout {
        id: layout
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        spacing: 8

        Text {
            text: root.title
            color: theme.accent
            font.pixelSize: 11
            font.weight: Font.DemiBold
            Layout.bottomMargin: 2
        }

        ColumnLayout {
            id: body
            Layout.fillWidth: true
            spacing: 6
        }
    }
}
