import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "Format.js" as Fmt

Popup {
    id: dialog

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(680, parent ? parent.width - 48 : 680)
    height: Math.min(560, parent ? parent.height - 60 : 560)
    padding: 0
    modal: true
    focus: true
    closePolicy: Popup.NoAutoClose

    signal killRequested(int pid, string name)

    function openDialog(path) {
        if (path)
            pathField.text = path
        open()
        if (pathField.text.length > 0)
            backend.findFileUsers(pathField.text)
    }

    Connections {
        target: backend
        function onFileUsersChanged() {
            if (backend.fileUsagePath.length > 0 && pathField.text !== backend.fileUsagePath)
                pathField.text = backend.fileUsagePath
        }
    }

    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.58) }

    background: Rectangle {
        color: theme.palette.dark_background
        radius: theme.radius
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.09)
    }

    contentItem: ColumnLayout {
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 20

            Text {
                Layout.fillWidth: true
                text: qsTr("Which process is using this file?")
                color: theme.palette.foreground
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }

            IconButton {
                text: "✕"
                tip: qsTr("Close")
                onClicked: dialog.close()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            spacing: 6

            TextField {
                id: pathField
                Layout.fillWidth: true
                placeholderText: qsTr("File or folder path")
                selectByMouse: true
                color: theme.palette.foreground
                placeholderTextColor: theme.palette.light_foreground
                font.pixelSize: 12
                Material.accent: theme.accent
                Material.roundedScale: Math.min(4, theme.radius)
                background: Rectangle {
                    color: Qt.rgba(1, 1, 1, 0.045)
                    radius: Math.min(4, theme.radius)
                }
                onAccepted: findButton.find()
                Keys.onEscapePressed: dialog.close()
            }

            AppButton { text: qsTr("File…"); onClicked: backend.choosePath(false) }
            AppButton { text: qsTr("Folder…"); onClicked: backend.choosePath(true) }
            AppButton {
                id: findButton
                text: qsTr("Find")
                active: true
                function find() {
                    if (pathField.text.trim().length > 0)
                        backend.findFileUsers(pathField.text.trim())
                }
                onClicked: find()
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            Layout.topMargin: 10
            text: backend.fileUsageStatus.length > 0 ? backend.fileUsageStatus : qsTr("Drop a file or folder here, or choose one above.")
            color: theme.palette.light_foreground
            font.pixelSize: 11
            wrapMode: Text.WordWrap
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            Layout.topMargin: 12
            height: 1
            color: Qt.rgba(1, 1, 1, 0.07)
        }

        ListView {
            id: users
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 12
            clip: true
            model: backend.fileUsers
            spacing: 2

            delegate: Rectangle {
                required property var modelData
                width: users.width
                height: 52
                radius: Math.min(4, theme.radius)
                color: rowHover.hovered ? Qt.rgba(1, 1, 1, 0.05) : "transparent"

                HoverHandler { id: rowHover }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 10

                    Rectangle {
                        Layout.preferredWidth: 30
                        Layout.preferredHeight: 30
                        radius: Math.min(4, theme.radius)
                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                        Text {
                            anchors.centerIn: parent
                            text: (modelData.name || "?").substring(0, 1).toUpperCase()
                            color: theme.accent
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text {
                            text: modelData.name
                            color: theme.palette.foreground
                            font.pixelSize: 12
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Text {
                            text: (modelData.exe || "—") + "   PID " + modelData.pid + "   " + modelData.user
                            color: theme.palette.light_foreground
                            font.pixelSize: 10
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    Text {
                        text: qsTr("%n handle(s)", "", modelData.handles)
                        color: theme.palette.light_foreground
                        font.pixelSize: 10
                    }

                    AppButton {
                        text: qsTr("End")
                        destructive: true
                        onClicked: dialog.killRequested(modelData.pid, modelData.name)
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            Layout.bottomMargin: 14
            visible: backend.fileUsers.length === 0 && backend.fileUsagePath.length > 0
            text: qsTr("Nothing found in the checked processes. Some processes may not be readable with standard permissions.")
            color: theme.palette.light_foreground
            font.pixelSize: 10
            wrapMode: Text.WordWrap
        }
    }

}
