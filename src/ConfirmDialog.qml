import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Popup {
    id: dialog

    property string titleText: ""
    property string bodyText: ""
    property string confirmText: qsTr("Confirm")
    property bool destructive: false
    signal confirmed()

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(460, parent ? parent.width - 48 : 460)
    padding: 0
    modal: true
    focus: true
    closePolicy: Popup.NoAutoClose

    function ask(title, text, confirm, danger) {
        titleText = title
        bodyText = text
        confirmText = confirm
        destructive = danger === true
        open()
    }

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.58)
    }

    background: Rectangle {
        color: theme.palette.dark_background
        radius: theme.radius
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.09)
    }

    contentItem: ColumnLayout {
        spacing: 0
        anchors.margins: 22

        Text {
            Layout.fillWidth: true
            Layout.topMargin: 22
            Layout.leftMargin: 22
            Layout.rightMargin: 22
            text: dialog.titleText
            color: theme.palette.foreground
            font.pixelSize: 16
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
        }

        Text {
            Layout.fillWidth: true
            Layout.topMargin: 10
            Layout.leftMargin: 22
            Layout.rightMargin: 22
            text: dialog.bodyText
            color: theme.palette.light_foreground
            font.pixelSize: 12
            lineHeight: 1.35
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 22
            Layout.topMargin: 22
            spacing: 8

            Item { Layout.fillWidth: true }

            AppButton {
                text: qsTr("Cancel")
                onClicked: dialog.close()
            }

            AppButton {
                text: dialog.confirmText
                active: true
                destructive: dialog.destructive
                onClicked: {
                    dialog.close()
                    dialog.confirmed()
                }
            }
        }
    }

}
