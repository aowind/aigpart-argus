import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as Fmt

Item {
    id: root

    signal killRequested(int pid, string name)

    property string stateFilter: "all"
    property string protocolFilter: "all"
    property string selectedKey: ""
    property var menuData: ({})

    readonly property var filtered: {
        const search = backend.search.toLowerCase()
        return backend.connections.filter(function(row) {
            if (backend.hideSystemConnections && row.system)
                return false
            if (root.stateFilter === "listening" && row.state !== "LISTEN")
                return false
            if (root.stateFilter === "connected" && row.state === "LISTEN")
                return false
            if (root.protocolFilter === "tcp" && row.protocol !== "TCP")
                return false
            if (root.protocolFilter === "udp" && row.protocol !== "UDP")
                return false
            if (search.length === 0)
                return true
            return (row.process || "").toLowerCase().indexOf(search) >= 0
                || String(row.localPort).indexOf(search) >= 0
                || String(row.peerPort).indexOf(search) >= 0
                || (row.localAddress || "").toLowerCase().indexOf(search) >= 0
                || (row.peerAddress || "").toLowerCase().indexOf(search) >= 0
                || String(row.pid).indexOf(search) >= 0
        })
    }

    Timer {
        interval: 2000
        running: backend.page === 4
        repeat: true
        onTriggered: backend.refreshConnections()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            AppButton { text: qsTr("All"); active: root.stateFilter === "all"; onClicked: root.stateFilter = "all" }
            AppButton { text: qsTr("Listening"); active: root.stateFilter === "listening"; onClicked: root.stateFilter = "listening" }
            AppButton { text: qsTr("Connected"); active: root.stateFilter === "connected"; onClicked: root.stateFilter = "connected" }

            Rectangle { width: 1; height: 18; color: Qt.rgba(1, 1, 1, 0.1) }

            AppButton { text: qsTr("All protocols"); active: root.protocolFilter === "all"; onClicked: root.protocolFilter = "all" }
            AppButton { text: "TCP"; active: root.protocolFilter === "tcp"; onClicked: root.protocolFilter = "tcp" }
            AppButton { text: "UDP"; active: root.protocolFilter === "udp"; onClicked: root.protocolFilter = "udp" }

            AppButton {
                text: qsTr("Hide system")
                active: backend.hideSystemConnections
                onClicked: backend.saveSetting("hideSystemConnections", !backend.hideSystemConnections)
            }

            Item { Layout.fillWidth: true }

            Text {
                text: qsTr("%n connection(s)", "", root.filtered.length)
                color: theme.palette.light_foreground
                font.pixelSize: 10
            }
            IconButton {
                text: "⟳"
                tip: qsTr("Refresh")
                onClicked: backend.refreshConnections()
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
                        Text { Layout.preferredWidth: 170; text: qsTr("Process"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Text { Layout.preferredWidth: 64; text: qsTr("PID"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Text { Layout.preferredWidth: 54; text: qsTr("Protocol"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Text { Layout.preferredWidth: 80; text: qsTr("Local port"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Text { Layout.fillWidth: true; text: qsTr("Local address"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Text { Layout.preferredWidth: 150; text: qsTr("Remote address"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Text { Layout.preferredWidth: 70; text: qsTr("Remote port"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Text { Layout.preferredWidth: 100; text: qsTr("State"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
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
                    currentIndex: 0

                    Keys.onPressed: function(event) {
                        if (event.key === Qt.Key_Up) {
                            list.currentIndex = Math.max(0, list.currentIndex - 1)
                            event.accepted = true
                        } else if (event.key === Qt.Key_Down) {
                            list.currentIndex = Math.min(list.count - 1, list.currentIndex + 1)
                            event.accepted = true
                        }
                    }

                    onCurrentIndexChanged: {
                        if (currentIndex >= 0 && currentIndex < root.filtered.length) {
                            const row = root.filtered[currentIndex]
                            root.selectedKey = row.protocol + "|" + row.localPort + "|" + row.peerAddress + "|" + row.peerPort + "|" + row.pid
                        }
                    }

                    delegate: Item {
                        required property var modelData
                        required property int index
                        width: list.width
                        height: 32

                        readonly property string rowKey: modelData.protocol + "|" + modelData.localPort + "|" + modelData.peerAddress + "|" + modelData.peerPort + "|" + modelData.pid
                        readonly property bool selected: root.selectedKey === rowKey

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
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 0
                            Text { Layout.preferredWidth: 170; text: modelData.process; color: theme.palette.foreground; font.pixelSize: 11; elide: Text.ElideRight }
                            Text { Layout.preferredWidth: 64; text: modelData.pid > 0 ? modelData.pid : "—"; color: theme.palette.light_foreground; font.pixelSize: 10; font.family: "monospace" }
                            Text { Layout.preferredWidth: 54; text: modelData.protocol; color: theme.palette.light_foreground; font.pixelSize: 10 }
                            Text { Layout.preferredWidth: 80; text: modelData.localPort >= 0 ? modelData.localPort : "—"; color: theme.palette.foreground; font.pixelSize: 11; font.family: "monospace" }
                            Text { Layout.fillWidth: true; text: modelData.localAddress; color: theme.palette.light_foreground; font.pixelSize: 10; elide: Text.ElideRight }
                            Text { Layout.preferredWidth: 150; text: modelData.peerAddress; color: theme.palette.light_foreground; font.pixelSize: 10; elide: Text.ElideRight }
                            Text { Layout.preferredWidth: 70; text: modelData.peerPort >= 0 ? modelData.peerPort : "—"; color: theme.palette.light_foreground; font.pixelSize: 10; font.family: "monospace" }
                            Text {
                                Layout.preferredWidth: 100
                                text: Fmt.socketState(modelData.state)
                                color: modelData.state === "LISTEN" ? "#67c7a1"
                                     : modelData.state === "ESTAB" ? theme.palette.foreground
                                     : theme.palette.light_foreground
                                font.pixelSize: 10
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            preventStealing: true
                            onClicked: function(mouse) {
                                list.forceActiveFocus()
                                list.currentIndex = index
                                root.selectedKey = rowKey
                                if (mouse.button === Qt.RightButton) {
                                    root.menuData = modelData
                                    connectionMenu.popup()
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
                    text: qsTr("No connection matches the filter.")
                    color: theme.palette.light_foreground
                    font.pixelSize: 12
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }

    Menu {
        id: connectionMenu
        MenuItem {
            text: qsTr("Disconnect this connection")
            enabled: root.menuData.protocol === "TCP"
            onTriggered: backend.disconnectSocket(root.menuData.protocol, root.menuData.localAddress,
                                                  root.menuData.localPort, root.menuData.peerAddress,
                                                  root.menuData.peerPort)
        }
        MenuItem {
            text: qsTr("End %1").arg(root.menuData.process || qsTr("process"))
            enabled: root.menuData.pid > 0
            onTriggered: root.killRequested(root.menuData.pid, root.menuData.process)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Copy local address")
            onTriggered: backend.copyText(root.menuData.localAddress + ":" + root.menuData.localPort)
        }
        MenuItem {
            text: qsTr("Copy remote address")
            onTriggered: backend.copyText(root.menuData.peerAddress + ":" + root.menuData.peerPort)
        }
    }
}
