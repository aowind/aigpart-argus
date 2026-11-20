import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    property string selectedPath: ""
    property var menuData: ({})

    readonly property var filtered: {
        const search = backend.search.toLowerCase()
        return backend.startupItems.filter(function(item) {
            if (search.length === 0)
                return true
            return (item.name || "").toLowerCase().indexOf(search) >= 0
                || (item.exec || "").toLowerCase().indexOf(search) >= 0
                || (item.comment || "").toLowerCase().indexOf(search) >= 0
        })
    }

    Timer {
        interval: 10000
        running: backend.page === 3
        repeat: true
        onTriggered: backend.refreshStartup()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: qsTr("Programs and scripts that start when you sign in")
                color: theme.palette.light_foreground
                font.pixelSize: 10
            }
            Item { Layout.fillWidth: true }
            Text {
                text: qsTr("%n startup item(s)", "", root.filtered.length)
                color: theme.palette.light_foreground
                font.pixelSize: 10
            }
            IconButton {
                text: "⟳"
                tip: qsTr("Refresh")
                onClicked: backend.refreshStartup()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: theme.palette.dark_background
            radius: Math.min(4, theme.radius)
            border.width: 1
            border.color: Qt.rgba(1, 1, 1, 0.06)

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                Item {
                    Layout.fillWidth: true
                    height: 30
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        spacing: 0
                        Text { Layout.preferredWidth: 240; text: qsTr("Name"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Text { Layout.fillWidth: true; text: qsTr("Command"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Text { Layout.preferredWidth: 110; text: qsTr("Status"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Text { Layout.preferredWidth: 90; text: qsTr("Location"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Item { Layout.preferredWidth: 48 }
                    }
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Qt.rgba(1, 1, 1, 0.07) }
                }

                ListView {
                    id: list
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: root.filtered
                    boundsBehavior: Flickable.StopAtBounds
                    focus: true

                    Keys.onPressed: function(event) {
                        if (event.key === Qt.Key_Up) {
                            list.currentIndex = Math.max(0, list.currentIndex - 1)
                            event.accepted = true
                        } else if (event.key === Qt.Key_Down) {
                            list.currentIndex = Math.min(list.count - 1, list.currentIndex + 1)
                            event.accepted = true
                        } else if (event.key === Qt.Key_Space) {
                            const item = root.filtered[list.currentIndex]
                            if (item)
                                backend.toggleStartup(item.path)
                            event.accepted = true
                        }
                    }

                    onCurrentIndexChanged: {
                        if (currentIndex >= 0 && currentIndex < root.filtered.length)
                            root.selectedPath = root.filtered[currentIndex].path
                    }

                    delegate: Item {
                        required property var modelData
                        required property int index
                        width: list.width
                        height: 38

                        readonly property bool selected: root.selectedPath === modelData.path

                        Rectangle {
                            anchors.fill: parent
                            color: selected ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                                 : rowHover.hovered ? Qt.rgba(1, 1, 1, 0.045) : "transparent"
                        }
                        Rectangle {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            width: 2
                            color: selected ? theme.accent : "transparent"
                        }
                        HoverHandler { id: rowHover }

                        RowLayout {
                            z: 1
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 0

                            RowLayout {
                                Layout.preferredWidth: 240
                                spacing: 6
                                Rectangle {
                                    width: 3
                                    height: 14
                                    radius: 1
                                    color: modelData.enabled ? theme.accent : theme.palette.muted
                                }
                                ColumnLayout {
                                    spacing: 0
                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.name
                                        color: theme.palette.foreground
                                        font.pixelSize: 11
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        visible: (modelData.comment || "").length > 0
                                        Layout.fillWidth: true
                                        text: modelData.comment
                                        color: theme.palette.light_foreground
                                        font.pixelSize: 9
                                        elide: Text.ElideRight
                                    }
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData.exec
                                color: theme.palette.light_foreground
                                font.pixelSize: 10
                                font.family: "monospace"
                                elide: Text.ElideMiddle
                            }
                            Text {
                                Layout.preferredWidth: 110
                                text: modelData.enabled ? qsTr("Enabled") : qsTr("Disabled")
                                color: modelData.enabled ? "#67c7a1" : theme.palette.light_foreground
                                font.pixelSize: 10
                            }
                            Text {
                                Layout.preferredWidth: 90
                                text: modelData.system ? qsTr("System") : qsTr("User")
                                color: theme.palette.light_foreground
                                font.pixelSize: 10
                            }
                            Item {
                                Layout.preferredWidth: 48
                                Layout.fillHeight: true
                                ToggleSwitch {
                                    anchors.centerIn: parent
                                    checked: modelData.enabled
                                    onToggled: backend.toggleStartup(modelData.path)
                                }
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            preventStealing: true
                            propagateComposedEvents: true
                            onClicked: function(mouse) {
                                list.forceActiveFocus()
                                list.currentIndex = index
                                root.selectedPath = modelData.path
                                if (mouse.button === Qt.RightButton) {
                                    root.menuData = modelData
                                    startupMenu.popup()
                                }
                            }
                        }
                    }

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                }

                Text {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: root.filtered.length === 0
                    text: qsTr("No startup item matches the filter.")
                    color: theme.palette.light_foreground
                    font.pixelSize: 12
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("System entries are changed by creating a per-user override in ~/.config/autostart. The original file is never modified.")
            color: theme.palette.light_foreground
            font.pixelSize: 9
            wrapMode: Text.WordWrap
        }
    }

    Menu {
        id: startupMenu
        MenuItem {
            text: root.menuData.enabled ? qsTr("Disable") : qsTr("Enable")
            onTriggered: backend.toggleStartup(root.menuData.path)
        }
        MenuItem {
            text: qsTr("Copy command")
            onTriggered: backend.copyText(root.menuData.exec || "")
        }
        MenuItem {
            text: qsTr("Copy file path")
            onTriggered: backend.copyText(root.menuData.origin || root.menuData.path || "")
        }
    }
}
