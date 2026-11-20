import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as Fmt

Rectangle {
    id: root

    signal killRequested(string key, bool tree)

    readonly property var d: backend.details
    readonly property bool none: d.kind === "none" || d.kind === undefined
    readonly property bool isApp: d.kindName === "app"
    readonly property string key: backend.selectedKey
    readonly property var hw: backend.hardware

    color: theme.palette.dark_background
    border.width: 1
    border.color: Qt.rgba(1, 1, 1, 0.06)

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 14
            Layout.bottomMargin: 10
            spacing: 8

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text {
                    Layout.fillWidth: true
                    text: root.none ? qsTr("This computer") : (root.d.name || "")
                    color: theme.palette.foreground
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    text: {
                        if (root.none)
                            return qsTr("Click a process to see its details")
                        if (root.isApp)
                            return (root.d.exe || "") + "   " + qsTr("%n process(es)", "", root.d.count || 0)
                        return (root.d.exe || root.d.sub || "") + (root.d.pid > 0 ? "   PID " + root.d.pid : "")
                    }
                    color: theme.palette.light_foreground
                    font.pixelSize: 10
                    elide: Text.ElideMiddle
                }
            }

            IconButton {
                visible: !root.none
                text: "✕"
                tip: qsTr("Clear selection")
                onClicked: backend.clearSelection()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Qt.rgba(1, 1, 1, 0.06)
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            ColumnLayout {
                width: root.width - 28
                x: 14
                spacing: 10

                // Empty state: hardware summary.
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    visible: root.none

                    Text {
                        Layout.topMargin: 8
                        text: qsTr("Hardware")
                        color: theme.accent
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                    }

                    Repeater {
                        model: [
                            [qsTr("Processor"), root.hw.cpuModel || "—"],
                            [qsTr("Cores"), String(root.hw.cpuCores || 0)],
                            [qsTr("Memory"), Fmt.bytes(root.hw.memoryTotal || 0)],
                            [qsTr("Storage"), Fmt.bytes(root.hw.rootTotal || 0) + " (" + Fmt.bytes((root.hw.rootTotal || 0) - (root.hw.rootUsed || 0)) + " " + qsTr("free") + ")"],
                            [qsTr("Graphics"), root.hw.gpu || qsTr("Not detected")],
                            [qsTr("Host"), root.hw.hostname || "—"],
                            [qsTr("System"), (root.hw.os || "") + " · " + (root.hw.kernel || "")]
                        ]
                        delegate: ColumnLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 0
                            Text {
                                text: modelData[0]
                                color: theme.palette.light_foreground
                                font.pixelSize: 10
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData[1]
                                color: theme.palette.foreground
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }
                        }
                    }

                    Text {
                        Layout.topMargin: 4
                        text: qsTr("Disks")
                        color: theme.accent
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                    }
                    Repeater {
                        model: root.hw.disks || []
                        delegate: Text {
                            required property var modelData
                            Layout.fillWidth: true
                            text: modelData.name + "   " + modelData.model + "   " + Fmt.bytes(modelData.size || 0)
                            color: theme.palette.foreground
                            font.pixelSize: 10
                            elide: Text.ElideRight
                        }
                    }
                    Text {
                        Layout.topMargin: 4
                        text: qsTr("Network")
                        color: theme.accent
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                    }
                    Repeater {
                        model: root.hw.networks || []
                        delegate: Text {
                            required property var modelData
                            Layout.fillWidth: true
                            text: modelData.name + "   " + ((modelData.addresses || []).join("  ") || "—")
                            color: theme.palette.foreground
                            font.pixelSize: 10
                            elide: Text.ElideRight
                        }
                    }
                }

                // Selected process or application.
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    visible: !root.none

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        spacing: 8

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 54
                            radius: Math.min(4, theme.radius)
                            color: Qt.rgba(1, 1, 1, 0.03)
                            Text {
                                x: 8; y: 5
                                text: qsTr("CPU") + "  " + Fmt.percent(root.d.cpu || 0, 1)
                                color: theme.palette.foreground
                                font.pixelSize: 10
                            }
                            Sparkline {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 36
                                points: root.d.cpuSeries || []
                                lineColor: "#46cff4"
                                maxValue: 100
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 54
                            radius: Math.min(4, theme.radius)
                            color: Qt.rgba(1, 1, 1, 0.03)
                            Text {
                                x: 8; y: 5
                                text: qsTr("Memory") + "  " + Fmt.bytes(root.d.memory || 0)
                                color: theme.palette.foreground
                                font.pixelSize: 10
                            }
                            Sparkline {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 36
                                points: root.d.memSeries || []
                                lineColor: "#9b8cff"
                                maxValue: Fmt.maxOf(root.d.memSeries || [])
                            }
                        }
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 12
                        rowSpacing: 5

                        Repeater {
                            model: {
                                var rows = []
                                if (root.isApp) {
                                    rows.push([qsTr("Processes"), String(root.d.count || 0)])
                                    rows.push([qsTr("User"), root.d.user || "—"])
                                    rows.push([qsTr("Threads"), String(root.d.threads || 0)])
                                    rows.push([qsTr("Disk"), Fmt.rate(root.d.disk || 0)])
                                    rows.push([qsTr("Started"), Fmt.dateTime(root.d.startTime || 0)])
                                    rows.push([qsTr("Efficiency"), root.d.efficiency ? qsTr("On") : qsTr("Off")])
                                } else {
                                    rows.push([qsTr("PID"), String(root.d.pid || 0)])
                                    rows.push([qsTr("Parent"), String(root.d.ppid || 0) + (root.d.ppidName ? " · " + root.d.ppidName : "")])
                                    rows.push([qsTr("User"), root.d.user || "—"])
                                    rows.push([qsTr("Status"), Fmt.stateName((root.d.status || "").charAt(0))])
                                    rows.push([qsTr("Threads"), String(root.d.threads || 0)])
                                    rows.push([qsTr("Priority"), Fmt.niceName(root.d.nice || 0)])
                                    rows.push([qsTr("Disk"), Fmt.rate(root.d.disk || 0)])
                                    rows.push([qsTr("Started"), Fmt.dateTime(root.d.startTime || 0)])
                                    rows.push([qsTr("Efficiency"), root.d.efficiency ? qsTr("On") : qsTr("Off")])
                                    rows.push([qsTr("Suspended"), root.d.suspended ? qsTr("Yes") : qsTr("No")])
                                }
                                return rows
                            }
                            delegate: ColumnLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 0
                                Text {
                                    text: modelData[0]
                                    color: theme.palette.light_foreground
                                    font.pixelSize: 9
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData[1]
                                    color: theme.palette.foreground
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: !root.isApp && (root.d.cmdline || "").length > 0
                        text: root.d.cmdline || ""
                        color: theme.palette.light_foreground
                        font.pixelSize: 10
                        wrapMode: Text.WrapAnywhere
                    }

                    // Application members.
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: root.isApp
                        spacing: 2
                        Text {
                            text: qsTr("Processes")
                            color: theme.accent
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            Layout.topMargin: 2
                        }
                        Repeater {
                            model: root.d.members || []
                            delegate: Rectangle {
                                required property var modelData
                                Layout.fillWidth: true
                                height: 30
                                radius: Math.min(4, theme.radius)
                                color: memberHover.hovered ? Qt.rgba(1, 1, 1, 0.05) : "transparent"

                                HoverHandler { id: memberHover }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 6
                                    anchors.rightMargin: 6
                                    spacing: 8
                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.name + "   PID " + modelData.pid
                                        color: theme.palette.foreground
                                        font.pixelSize: 10
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        text: Fmt.percent(modelData.cpu || 0, 1)
                                        color: theme.palette.light_foreground
                                        font.pixelSize: 10
                                        font.family: "monospace"
                                    }
                                    Text {
                                        text: Fmt.bytes(modelData.memory || 0)
                                        color: theme.palette.light_foreground
                                        font.pixelSize: 10
                                        font.family: "monospace"
                                    }
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: backend.selectKey("proc:" + modelData.pid)
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: Qt.rgba(1, 1, 1, 0.06)
                        Layout.topMargin: 2
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 6
                        rowSpacing: 6

                        AppButton {
                            Layout.fillWidth: true
                            text: qsTr("End task")
                            destructive: true
                            onClicked: root.killRequested(root.key, false)
                        }
                        AppButton {
                            Layout.fillWidth: true
                            text: qsTr("End tree")
                            destructive: true
                            onClicked: root.killRequested(root.key, true)
                        }
                        AppButton {
                            Layout.fillWidth: true
                            text: root.d.suspended ? qsTr("Resume") : qsTr("Suspend")
                            onClicked: backend.toggleSuspendKey(root.key)
                        }
                        AppButton {
                            Layout.fillWidth: true
                            text: qsTr("Efficiency")
                            active: root.d.efficiency === true
                            onClicked: backend.toggleEfficiencyKey(root.key)
                        }
                        AppButton {
                            Layout.fillWidth: true
                            text: qsTr("Priority…")
                            onClicked: priorityMenu.popup()
                        }
                        AppButton {
                            Layout.fillWidth: true
                            text: qsTr("Add rule")
                            onClicked: backend.addRuleForKey(root.key)
                        }
                        AppButton {
                            Layout.fillWidth: true
                            text: qsTr("File location")
                            onClicked: backend.openLocationForKey(root.key)
                        }
                        AppButton {
                            Layout.fillWidth: true
                            text: qsTr("Copy path")
                            onClicked: backend.copyText(root.d.exe || "")
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        Layout.bottomMargin: 14
                        visible: !root.isApp
                        text: qsTr("Suspending a process stops all of its threads. Windows may stop responding and network connections can time out.")
                        color: theme.palette.light_foreground
                        font.pixelSize: 9
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }

    Menu {
        id: priorityMenu
        MenuItem { text: qsTr("Realtime"); onTriggered: backend.setPriorityKey(root.key, -20) }
        MenuItem { text: qsTr("High"); onTriggered: backend.setPriorityKey(root.key, -10) }
        MenuItem { text: qsTr("Above normal"); onTriggered: backend.setPriorityKey(root.key, -5) }
        MenuItem { text: qsTr("Normal"); onTriggered: backend.setPriorityKey(root.key, 0) }
        MenuItem { text: qsTr("Below normal"); onTriggered: backend.setPriorityKey(root.key, 5) }
        MenuItem { text: qsTr("Low"); onTriggered: backend.setPriorityKey(root.key, 10) }
        MenuItem { text: qsTr("Idle"); onTriggered: backend.setPriorityKey(root.key, 19) }
    }
}
