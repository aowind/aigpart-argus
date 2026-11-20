import QtQuick
import QtQuick.Layouts

RowLayout {
    id: root

    property string label: ""
    property string hint: ""
    default property alias controls: slot.data

    Layout.fillWidth: true
    spacing: 12

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 1
        Text {
            Layout.fillWidth: true
            text: root.label
            color: theme.palette.foreground
            font.pixelSize: 12
        }
        Text {
            Layout.fillWidth: true
            visible: root.hint.length > 0
            text: root.hint
            color: theme.palette.light_foreground
            font.pixelSize: 9
            wrapMode: Text.WordWrap
        }
    }

    RowLayout {
        id: slot
        Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
        spacing: 6
    }

}

