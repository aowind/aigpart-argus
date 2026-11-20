import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    property bool opened: false
    signal closed()

    visible: opened
    z: 200

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.62)
        MouseArea {
            anchors.fill: parent
            onClicked: root.closed()
        }
    }

    Rectangle {
        id: panel
        anchors.centerIn: parent
        width: Math.min(720, root.width - 64)
        height: Math.min(620, root.height - 64)
        color: theme.palette.dark_background
        radius: theme.radius
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.1)

        MouseArea { anchors.fill: parent }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 22
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Keyboard shortcuts and data sources")
                    color: theme.palette.foreground
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                }
                IconButton {
                    text: "✕"
                    tip: qsTr("Close")
                    onClicked: root.closed()
                }
            }

            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                ColumnLayout {
                    width: panel.width - 64
                    spacing: 4

                    Text {
                        text: qsTr("Pages")
                        color: theme.accent
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        Layout.topMargin: 8
                    }
                    Repeater {
                        model: [
                            [qsTr("Ctrl+1 … Ctrl+6"), qsTr("Processes, Performance, Services, Startup, Connections, History")],
                            [qsTr("Ctrl+7"), qsTr("Settings")],
                            [qsTr("Ctrl+8"), qsTr("About")],
                            [qsTr("Ctrl+F or /"), qsTr("Search the current page")],
                            [qsTr("Ctrl+N"), qsTr("Run a new task")],
                            [qsTr("Ctrl+R"), qsTr("Refresh immediately")],
                            [qsTr("↑ / ↓"), qsTr("Select a row")],
                            [qsTr("← / →"), qsTr("Collapse or expand a group")],
                            [qsTr("Enter or Space"), qsTr("Open details or expand the selected row")],
                            [qsTr("Delete or Alt+E"), qsTr("End the selected process")],
                            [qsTr("Shift+Delete"), qsTr("End without asking")],
                            [qsTr("?"), qsTr("Show this help")],
                            [qsTr("Q or Ctrl+Q"), qsTr("Quit")],
                            [qsTr("Esc"), qsTr("Close a dialog or clear the search")]
                        ]
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 12
                            Rectangle {
                                Layout.preferredWidth: 170
                                Layout.preferredHeight: 22
                                radius: Math.min(4, theme.radius)
                                color: Qt.rgba(1, 1, 1, 0.04)
                                Text {
                                    anchors.left: parent.left
                                    anchors.leftMargin: 7
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: modelData[0]
                                    color: theme.palette.foreground
                                    font.pixelSize: 11
                                    font.family: "monospace"
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData[1]
                                color: theme.palette.light_foreground
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }
                        }
                    }

                    Text {
                        text: qsTr("Data sources")
                        color: theme.accent
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        Layout.topMargin: 12
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("CPU, memory, disk, network, and processes come from /proc and /sys. Services come from systemd, connections from ss, startup items from XDG autostart files, and file handles from a read-only walk of /proc/<pid>/fd. History is recorded every five seconds in a local SQLite database and kept for seven days.")
                        color: theme.palette.light_foreground
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                        lineHeight: 1.35
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Ending system processes, changing priority, suspending, or disconnecting sockets needs administrator rights. Aigpart Argus reports what it cannot do instead of hiding it.")
                        color: theme.palette.light_foreground
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                        lineHeight: 1.35
                    }
                }
            }
        }
    }

    Keys.onEscapePressed: root.closed()
}
