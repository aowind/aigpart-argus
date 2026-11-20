import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as Fmt

Item {
    id: root

    property string range: "1h"
    property string metric: "cpu"
    property int selectedIndex: -1
    property real selectedTime: 0
    readonly property var history: backend.historyData
    readonly property var times: history.times || []
    readonly property var memTotal: history.memTotal || 0

    readonly property var mainValues: {
        if (metric === "cpu") return history.cpu || []
        if (metric === "memory") return history.mem || []
        if (metric === "disk") return history.diskRead || []
        if (metric === "network") return history.netRx || []
        return history.gpu || []
    }
    readonly property var secondValues: {
        if (metric === "disk") return history.diskWrite || []
        if (metric === "network") return history.netTx || []
        return []
    }
    readonly property color mainColor: metric === "cpu" ? "#46cff4"
                                   : metric === "memory" ? "#9b8cff"
                                   : metric === "disk" ? "#f4b446"
                                   : metric === "network" ? "#4fd18b" : "#ff7aa8"
    readonly property color secondColor: metric === "disk" ? Qt.rgba(0.96, 0.7, 0.28, 0.5) : "#2f8f63"
    readonly property real chartMax: metric === "cpu" || metric === "gpu" ? 100
                                     : metric === "memory" ? memTotal : 0

    function formatter(value) {
        if (metric === "cpu" || metric === "gpu")
            return Fmt.percent(value, 0)
        if (metric === "memory")
            return Fmt.bytes(value)
        return Fmt.rate(value)
    }

    function valueAt(values, index) {
        if (!values || values.length === 0)
            return 0
        if (index >= 0 && index < values.length)
            return values[index]
        return values[values.length - 1]
    }

    function reload() {
        backend.loadHistory(root.range)
    }

    Component.onCompleted: {
        range = backend.settings.historyRange || "1h"
        reload()
    }

    Timer {
        interval: 60000
        running: backend.page === 5
        repeat: true
        onTriggered: root.reload()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: [["1h", qsTr("1 hour")], ["6h", qsTr("6 hours")], ["1d", qsTr("1 day")], ["7d", qsTr("7 days")]]
                delegate: AppButton {
                    required property var modelData
                    text: modelData[1]
                    active: root.range === modelData[0]
                    onClicked: {
                        root.range = modelData[0]
                        root.selectedIndex = -1
                        root.selectedTime = 0
                        backend.clearHistorySelection()
                        backend.loadHistory(root.range)
                    }
                }
            }

            Rectangle { width: 1; height: 18; color: Qt.rgba(1, 1, 1, 0.1) }

            Repeater {
                model: [["cpu", qsTr("CPU")], ["memory", qsTr("Memory")], ["disk", qsTr("Disk")],
                        ["network", qsTr("Network")], ["gpu", qsTr("GPU")]]
                delegate: AppButton {
                    required property var modelData
                    text: modelData[1]
                    active: root.metric === modelData[0]
                    onClicked: {
                        root.metric = modelData[0]
                        root.selectedIndex = -1
                        root.selectedTime = 0
                        backend.clearHistorySelection()
                    }
                }
            }

            Item { Layout.fillWidth: true }

            AppButton {
                text: qsTr("Back to latest")
                onClicked: {
                    root.selectedIndex = -1
                    root.selectedTime = 0
                    backend.clearHistorySelection()
                    root.reload()
                }
            }
            IconButton {
                text: "⟳"
                tip: qsTr("Refresh")
                onClicked: root.reload()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                text: root.selectedTime > 0 ? Fmt.dateTime(root.selectedTime)
                                            : qsTr("Live history")
                color: theme.palette.light_foreground
                font.pixelSize: 10
            }
            RowLayout {
                    visible: root.metric === "disk" || root.metric === "network"
                    spacing: 10
                    RowLayout {
                        spacing: 4
                        Rectangle { width: 7; height: 7; radius: 1; color: root.mainColor }
                        Text {
                            text: root.metric === "disk" ? qsTr("Read") : qsTr("Receive")
                            color: theme.palette.light_foreground
                            font.pixelSize: 9
                        }
                    }
                    RowLayout {
                        spacing: 4
                        Rectangle { width: 7; height: 7; radius: 1; color: root.secondColor }
                        Text {
                            text: root.metric === "disk" ? qsTr("Write") : qsTr("Send")
                            color: theme.palette.light_foreground
                            font.pixelSize: 9
                        }
                    }
                }
            Text {
                Layout.fillWidth: true
                text: root.metric === "cpu" ? Fmt.percent(root.valueAt(root.mainValues, root.selectedIndex), 1)
                    : root.metric === "memory" ? Fmt.bytes(root.valueAt(root.mainValues, root.selectedIndex))
                    : Fmt.rate(root.valueAt(root.mainValues, root.selectedIndex))
                color: theme.palette.foreground
                font.pixelSize: 20
                font.weight: Font.DemiBold
                font.family: "monospace"
            }
            Text {
                text: qsTr("%n sample(s)", "", root.times.length)
                color: theme.palette.light_foreground
                font.pixelSize: 10
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 220
            color: theme.palette.dark_background
            radius: Math.min(4, theme.radius)
            border.width: 1
            border.color: Qt.rgba(1, 1, 1, 0.06)

            Chart {
                id: chart
                anchors.fill: parent
                anchors.margins: 10
                values: root.mainValues
                values2: root.secondValues
                times: root.times
                color1: root.mainColor
                color2: root.secondColor
                maxValue: root.chartMax
                selectedIndex: root.selectedIndex
                valueFormatter: root.formatter
                labelFormatter: function(milliseconds) {
                    return root.range === "1d" || root.range === "7d"
                        ? Fmt.shortDate(milliseconds)
                        : Fmt.clock(milliseconds)
                }
                emptyText: qsTr("No history yet. Aigpart Argus records a frame every five seconds while it runs.")

                onClickedAt: function(index) {
                    if (index < 0 || index >= root.times.length)
                        return
                    root.selectedIndex = index
                    root.selectedTime = root.times[index]
                    backend.selectHistoryTime(root.selectedTime)
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 176
            color: theme.palette.dark_background
            radius: Math.min(4, theme.radius)
            border.width: 1
            border.color: Qt.rgba(1, 1, 1, 0.06)

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 4

                Text {
                    Layout.fillWidth: true
                    text: root.selectedTime > 0
                          ? Fmt.dateTime(root.selectedTime) + "  " + qsTr("Busiest processes")
                          : qsTr("Click any moment on the chart to see the busiest processes")
                    color: root.selectedTime > 0 ? theme.palette.foreground : theme.palette.light_foreground
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: backend.historyTop
                    boundsBehavior: Flickable.StopAtBounds
                    delegate: RowLayout {
                        required property var modelData
                        width: ListView.view.width
                        height: 24
                        spacing: 10
                        Text {
                            Layout.fillWidth: true
                            text: modelData.name + "   PID " + modelData.pid
                            color: theme.palette.foreground
                            font.pixelSize: 10
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.preferredWidth: 80
                            horizontalAlignment: Text.AlignRight
                            text: Fmt.percent(modelData.cpu || 0, 1)
                            color: theme.palette.light_foreground
                            font.pixelSize: 10
                            font.family: "monospace"
                        }
                        Text {
                            Layout.preferredWidth: 90
                            horizontalAlignment: Text.AlignRight
                            text: Fmt.bytes(modelData.mem || 0)
                            color: theme.palette.light_foreground
                            font.pixelSize: 10
                            font.family: "monospace"
                        }
                    }
                }
            }
        }
    }
}
