import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as Fmt

Item {
    id: root

    signal actionRequested(string unit, string action)

    property string statusFilter: "all"
    property string selectedUnit: ""
    property var menuData: ({})

    readonly property var filtered: {
        const search = backend.search.toLowerCase()
        return backend.services.filter(function(service) {
            if (root.statusFilter === "running" && !service.running)
                return false
            if (root.statusFilter === "stopped" && service.running)
                return false
            if (search.length === 0)
                return true
            return service.unit.toLowerCase().indexOf(search) >= 0
                || (service.description || "").toLowerCase().indexOf(search) >= 0
                || (service.unitFile || "").toLowerCase().indexOf(search) >= 0
        })
    }

    readonly property var selected: {
        for (let i = 0; i < backend.services.length; ++i)
            if (backend.services[i].unit === root.selectedUnit)
                return backend.services[i]
        return null
    }

    function unitName(unit) {
        return unit && unit.endsWith(".service") ? unit.slice(0, -8) : (unit || "")
    }

    function stateColor(active) {
        if (active === "active")
            return "#67c7a1"
        if (active === "failed")
            return "#D35F5F"
        if (active === "activating" || active === "deactivating")
            return "#e0a45c"
        return theme.palette.light_foreground
    }

    function runAction(action) {
        if (!root.selectedUnit.length)
            return
        root.actionRequested(root.selectedUnit, action)
    }

    Timer {
        interval: 10000
        running: backend.page === 2
        repeat: true
        onTriggered: backend.refreshServices()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            AppButton { text: qsTr("All"); active: root.statusFilter === "all"; onClicked: root.statusFilter = "all" }
            AppButton { text: qsTr("Running"); active: root.statusFilter === "running"; onClicked: root.statusFilter = "running" }
            AppButton { text: qsTr("Stopped"); active: root.statusFilter === "stopped"; onClicked: root.statusFilter = "stopped" }

            Item { Layout.fillWidth: true }

            Text {
                text: qsTr("%n service(s)", "", root.filtered.length)
                color: theme.palette.light_foreground
                font.pixelSize: 10
            }

            AppButton {
                text: qsTr("Start")
                enabled: root.selected && !root.selected.running
                onClicked: root.runAction("start")
            }
            AppButton {
                text: qsTr("Stop")
                enabled: root.selected && root.selected.running
                onClicked: root.runAction("stop")
            }
            AppButton {
                text: qsTr("Restart")
                enabled: root.selected && root.selected.running
                onClicked: root.runAction("restart")
            }
            AppButton {
                text: root.selected && root.selected.unitFile === "enabled" ? qsTr("Disable") : qsTr("Enable")
                enabled: root.selected !== null
                onClicked: root.runAction(root.selected && root.selected.unitFile === "enabled" ? "disable" : "enable")
            }
            IconButton {
                text: "⟳"
                tip: qsTr("Refresh")
                onClicked: backend.refreshServices()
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
                        Text { Layout.preferredWidth: 260; text: qsTr("Name"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Text { Layout.preferredWidth: 100; text: qsTr("Status"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Text { Layout.preferredWidth: 110; text: qsTr("Startup"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
                        Text { Layout.fillWidth: true; text: qsTr("Description"); color: theme.palette.light_foreground; font.pixelSize: 10; font.weight: Font.DemiBold }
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
                        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                            if (root.selected)
                                root.runAction(root.selected.running ? "stop" : "start")
                            event.accepted = true
                        }
                    }

                    onCurrentIndexChanged: {
                        if (currentIndex >= 0 && currentIndex < root.filtered.length)
                            root.selectedUnit = root.filtered[currentIndex].unit
                    }

                    delegate: Item {
                        required property var modelData
                        required property int index
                        width: list.width
                        height: 34

                        readonly property bool selected: root.selectedUnit === modelData.unit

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
                            Text {
                                Layout.preferredWidth: 260
                                text: root.unitName(modelData.unit)
                                color: theme.palette.foreground
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                            RowLayout {
                                Layout.preferredWidth: 100
                                spacing: 5
                                Rectangle {
                                    width: 6; height: 6; radius: 3
                                    color: root.stateColor(modelData.active)
                                }
                                Text {
                                    text: Fmt.serviceState(modelData.active)
                                    color: root.stateColor(modelData.active)
                                    font.pixelSize: 10
                                }
                            }
                            Text {
                                Layout.preferredWidth: 110
                                text: Fmt.unitFileState(modelData.unitFile)
                                color: theme.palette.light_foreground
                                font.pixelSize: 10
                                elide: Text.ElideRight
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData.description
                                color: theme.palette.light_foreground
                                font.pixelSize: 10
                                elide: Text.ElideRight
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            preventStealing: true
                            onClicked: function(mouse) {
                                list.forceActiveFocus()
                                list.currentIndex = index
                                root.selectedUnit = modelData.unit
                                if (mouse.button === Qt.RightButton) {
                                    root.menuData = modelData
                                    serviceMenu.popup()
                                }
                            }
                            onDoubleClicked: root.runAction(modelData.running ? "stop" : "start")
                        }
                    }

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                }

                Text {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: root.filtered.length === 0
                    text: backend.services.length === 0 ? qsTr("Loading services…") : qsTr("No service matches the filter.")
                    color: theme.palette.light_foreground
                    font.pixelSize: 12
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }

    Menu {
        id: serviceMenu
        MenuItem { text: qsTr("Start"); enabled: root.menuData.running !== true; onTriggered: root.actionRequested(root.menuData.unit, "start") }
        MenuItem { text: qsTr("Stop"); enabled: root.menuData.running === true; onTriggered: root.actionRequested(root.menuData.unit, "stop") }
        MenuItem { text: qsTr("Restart"); enabled: root.menuData.running === true; onTriggered: root.actionRequested(root.menuData.unit, "restart") }
        MenuSeparator {}
        MenuItem {
            text: root.menuData.unitFile === "enabled" ? qsTr("Disable at boot") : qsTr("Enable at boot")
            onTriggered: root.actionRequested(root.menuData.unit, root.menuData.unitFile === "enabled" ? "disable" : "enable")
        }
        MenuItem { text: qsTr("Copy unit name"); onTriggered: backend.copyText(root.menuData.unit) }
    }
}
