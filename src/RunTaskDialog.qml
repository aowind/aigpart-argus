import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Popup {
    id: dialog

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(540, parent ? parent.width - 48 : 540)
    padding: 0
    modal: true
    focus: true
    closePolicy: Popup.NoAutoClose

    property bool elevated: false

    function openDialog() {
        command.text = ""
        elevated = false
        open()
        command.forceActiveFocus()
    }

    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.58) }

    background: Rectangle {
        color: theme.palette.dark_background
        radius: theme.radius
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.09)
    }

    contentItem: ColumnLayout {
        spacing: 12

        Text {
            Layout.margins: 22
            Layout.bottomMargin: 0
            text: qsTr("Run a new task")
            color: theme.palette.foreground
            font.pixelSize: 16
            font.weight: Font.DemiBold
        }

        TextField {
            id: command
            Layout.fillWidth: true
            Layout.leftMargin: 22
            Layout.rightMargin: 22
            placeholderText: qsTr("Program, file, or command")
            selectByMouse: true
            color: theme.palette.foreground
            placeholderTextColor: theme.palette.light_foreground
            font.pixelSize: 13
            Material.accent: theme.accent
            Material.roundedScale: Math.min(4, theme.radius)
            background: Rectangle {
                color: Qt.rgba(1, 1, 1, 0.045)
                radius: Math.min(4, theme.radius)
                border.width: command.activeFocus ? 1 : 0
                border.color: theme.accent
            }
            onAccepted: runButton.run()
            Keys.onEscapePressed: dialog.close()
        }

        RowLayout {
            Layout.leftMargin: 22
            Layout.rightMargin: 22
            spacing: 8

            CheckBox {
                id: elevatedBox
                text: qsTr("Run with administrator rights")
                checked: dialog.elevated
                onToggled: dialog.elevated = checked
                font.pixelSize: 12
                Material.accent: theme.accent
            }

            Item { Layout.fillWidth: true }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 22
            Layout.topMargin: 4
            spacing: 8

            Text {
                Layout.fillWidth: true
                text: qsTr("The command runs in your home folder.")
                color: theme.palette.light_foreground
                font.pixelSize: 10
            }

            AppButton {
                text: qsTr("Cancel")
                onClicked: dialog.close()
            }

            AppButton {
                id: runButton
                text: qsTr("Run")
                active: true
                function run() {
                    if (!command.text.trim().length)
                        return
                    backend.runCommand(command.text, dialog.elevated)
                    dialog.close()
                }
                onClicked: run()
            }
        }
    }

}
