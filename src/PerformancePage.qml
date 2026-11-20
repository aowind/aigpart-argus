import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as Fmt

Item {
    id: root

    readonly property var m: backend.metrics
    readonly property var s: backend.series
    readonly property var cpu: m.cpu || ({})
    readonly property var memory: m.memory || ({})
    readonly property var gpu: m.gpu || ({})
    readonly property var disks: m.disks || []
    readonly property var nets: m.networks || []
    readonly property bool bits: backend.settings.networkBits === true
    property bool coreView: false

    readonly property var selectedDisk: {
        const key = backend.performanceDevice
        for (let i = 0; i < disks.length; ++i)
            if ("disk:" + disks[i].name === key)
                return disks[i]
        return null
    }
    readonly property var selectedNet: {
        const key = backend.performanceDevice
        for (let i = 0; i < nets.length; ++i)
            if ("net:" + nets[i].name === key)
                return nets[i]
        return null
    }

    readonly property var devices: {
        const list = [
            { id: "cpu", title: qsTr("CPU"), value: Fmt.percent(cpu.usage || 0, 0),
              sub: (cpu.cores || 0) + " " + qsTr("cores"), color: "#46cff4" },
            { id: "memory", title: qsTr("Memory"), value: Fmt.percent(memory.percent || 0, 0),
              sub: Fmt.bytes(memory.used || 0) + " / " + Fmt.bytes(memory.total || 0), color: "#9b8cff" }
        ]
        for (let i = 0; i < disks.length; ++i)
            list.push({ id: "disk:" + disks[i].name, title: qsTr("Disk %1").arg(disks[i].name),
                        value: Fmt.rate((disks[i].read || 0) + (disks[i].write || 0)),
                        sub: disks[i].model || "", color: "#f4b446" })
        for (let i = 0; i < nets.length; ++i)
            list.push({ id: "net:" + nets[i].name, title: nets[i].name,
                        value: Fmt.rate((nets[i].rx || 0) + (nets[i].tx || 0), bits),
                        sub: (nets[i].addresses || []).join(" · "), color: "#4fd18b" })
        if (gpu.available)
            list.push({ id: "gpu", title: gpu.name || qsTr("GPU"), value: Fmt.percent(gpu.usage || 0, 0),
                        sub: (gpu.temp || -1) >= 0 ? Fmt.number(gpu.temp, 0) + " °C" : "", color: "#ff7aa8" })
        return list
    }

    readonly property string title: {
        if (backend.performanceDevice === "cpu") return qsTr("CPU")
        if (backend.performanceDevice === "memory") return qsTr("Memory")
        if (backend.performanceDevice === "gpu") return gpu.name || qsTr("GPU")
        if (selectedDisk) return qsTr("Disk %1").arg(selectedDisk.name)
        if (selectedNet) return selectedNet.name
        return qsTr("CPU")
    }

    readonly property string subtitle: {
        if (backend.performanceDevice === "cpu")
            return (cpu.model || "") + " · " + (cpu.cores || 0) + " " + qsTr("cores")
        if (backend.performanceDevice === "memory")
            return Fmt.bytes(memory.total || 0) + " " + qsTr("installed")
        if (backend.performanceDevice === "gpu")
            return (gpu.available ? qsTr("Graphics processor") : qsTr("Not detected"))
        if (selectedDisk)
            return (selectedDisk.model || "") + " · " + Fmt.bytes(selectedDisk.size || 0)
        if (selectedNet)
            return (selectedNet.addresses || []).join(" · ")
        return ""
    }

    readonly property string bigValue: {
        if (backend.performanceDevice === "cpu") return Fmt.percent(cpu.usage || 0, 0)
        if (backend.performanceDevice === "memory") return Fmt.percent(memory.percent || 0, 0)
        if (backend.performanceDevice === "gpu") return Fmt.percent(gpu.usage || 0, 0)
        if (selectedDisk) return Fmt.rate((selectedDisk.read || 0) + (selectedDisk.write || 0))
        if (selectedNet) return Fmt.rate((selectedNet.rx || 0) + (selectedNet.tx || 0), bits)
        return "—"
    }

    readonly property var statRows: {
        const rows = []
        if (backend.performanceDevice === "cpu") {
            rows.push([qsTr("Utilization"), Fmt.percent(cpu.usage || 0, 1)])
            rows.push([qsTr("Speed"), Fmt.number((cpu.freqMhz || 0) / 1000, 2) + " GHz"])
            rows.push([qsTr("Temperature"), (cpu.temp || -1) >= 0 ? Fmt.number(cpu.temp, 0) + " °C" : "—"])
            rows.push([qsTr("Power"), (cpu.power || -1) >= 0 ? Fmt.number(cpu.power, 1) + " W" : "—"])
            rows.push([qsTr("Logical processors"), String(cpu.cores || 0)])
            rows.push([qsTr("Processes"), String(m.processTotal || 0)])
            rows.push([qsTr("Threads"), String(m.threads || 0)])
            rows.push([qsTr("File handles"), Fmt.number(m.handles || 0, 0)])
            rows.push([qsTr("Uptime"), Fmt.duration(m.uptime || 0)])
            const load = m.load || []
            rows.push([qsTr("Load average"), (load[0] || 0).toFixed(2) + "  " + (load[1] || 0).toFixed(2)
                        + "  " + (load[2] || 0).toFixed(2)])
        } else if (backend.performanceDevice === "memory") {
            rows.push([qsTr("In use"), Fmt.bytes(memory.used || 0)])
            rows.push([qsTr("Available"), Fmt.bytes(memory.available || 0)])
            rows.push([qsTr("Cached"), Fmt.bytes(memory.cached || 0)])
            rows.push([qsTr("Free"), Fmt.bytes(memory.free || 0)])
            rows.push([qsTr("Swap used"), Fmt.bytes(memory.swapUsed || 0)])
            rows.push([qsTr("Swap total"), Fmt.bytes(memory.swapTotal || 0)])
            rows.push([qsTr("Total"), Fmt.bytes(memory.total || 0)])
        } else if (backend.performanceDevice === "gpu") {
            rows.push([qsTr("Utilization"), Fmt.percent(gpu.usage || 0, 1)])
            rows.push([qsTr("Temperature"), (gpu.temp || -1) >= 0 ? Fmt.number(gpu.temp, 0) + " °C" : "—"])
            rows.push([qsTr("VRAM"), Fmt.bytes(gpu.vramUsed || 0) + " / " + Fmt.bytes(gpu.vramTotal || 0)])
            rows.push([qsTr("GTT"), Fmt.bytes(gpu.gttUsed || 0) + " / " + Fmt.bytes(gpu.gttTotal || 0)])
        } else if (selectedDisk) {
            rows.push([qsTr("Model"), selectedDisk.model || "—"])
            rows.push([qsTr("Capacity"), Fmt.bytes(selectedDisk.size || 0)])
            rows.push([qsTr("Reading"), Fmt.rate(selectedDisk.read || 0)])
            rows.push([qsTr("Writing"), Fmt.rate(selectedDisk.write || 0)])
            rows.push([qsTr("Active time"), Fmt.percent(selectedDisk.busy || 0, 0)])
            if ((selectedDisk.rootTotal || 0) > 0) {
                rows.push([qsTr("System volume"), Fmt.bytes(selectedDisk.rootUsed || 0) + " / "
                           + Fmt.bytes(selectedDisk.rootTotal || 0)])
                rows.push([qsTr("Free"), Fmt.bytes((selectedDisk.rootTotal || 0) - (selectedDisk.rootUsed || 0))])
            }
        } else if (selectedNet) {
            rows.push([qsTr("Addresses"), (selectedNet.addresses || []).join("  ") || "—"])
            rows.push([qsTr("Link speed"), (selectedNet.speed || 0) > 0
                       ? Fmt.number(selectedNet.speed, 0) + " Mb/s" : "—"])
            rows.push([qsTr("Receiving"), Fmt.rate(selectedNet.rx || 0) + "  (" + Fmt.rate(selectedNet.rx || 0, true) + ")"])
            rows.push([qsTr("Sending"), Fmt.rate(selectedNet.tx || 0) + "  (" + Fmt.rate(selectedNet.tx || 0, true) + ")"])
            rows.push([qsTr("State"), selectedNet.up ? qsTr("Connected") : qsTr("Disconnected")])
        }
        return rows
    }

    onDevicesChanged: {
        if (!devices.some(function(device) { return device.id === backend.performanceDevice }))
            backend.performanceDevice = "cpu"
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10

        Rectangle {
            Layout.preferredWidth: 220
            Layout.fillHeight: true
            color: theme.palette.dark_background
            radius: Math.min(4, theme.radius)
            border.width: 1
            border.color: Qt.rgba(1, 1, 1, 0.06)

            ListView {
                anchors.fill: parent
                anchors.margins: 5
                clip: true
                spacing: 1
                model: root.devices
                boundsBehavior: Flickable.StopAtBounds

                delegate: Rectangle {
                    required property var modelData
                    width: ListView.view.width
                    height: 52
                    radius: Math.min(4, theme.radius)
                    color: backend.performanceDevice === modelData.id
                           ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.13)
                           : deviceHover.hovered ? Qt.rgba(1, 1, 1, 0.04) : "transparent"

                    HoverHandler { id: deviceHover }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 2
                        color: backend.performanceDevice === modelData.id ? modelData.color : "transparent"
                    }

                    Column {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 10
                        anchors.rightMargin: 8
                        spacing: 1
                        Row {
                            width: parent.width
                            Text {
                                width: parent.width - valueText.width
                                text: modelData.title
                                color: theme.palette.foreground
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                            Text {
                                id: valueText
                                text: modelData.value
                                color: theme.palette.light_foreground
                                font.pixelSize: 10
                                font.family: "monospace"
                            }
                        }
                        Text {
                            width: parent.width
                            text: modelData.sub
                            color: theme.palette.light_foreground
                            font.pixelSize: 9
                            elide: Text.ElideRight
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: backend.performanceDevice = modelData.id
                    }
                }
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
                anchors.margins: 16
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text {
                            text: root.title
                            color: theme.palette.foreground
                            font.pixelSize: 20
                            font.weight: Font.DemiBold
                        }
                        Text {
                            Layout.fillWidth: true
                            text: root.subtitle
                            color: theme.palette.light_foreground
                            font.pixelSize: 10
                            elide: Text.ElideRight
                        }
                    }

                    Text {
                        text: root.bigValue
                        color: theme.palette.foreground
                        font.pixelSize: 30
                        font.weight: Font.DemiBold
                        font.family: "monospace"
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: backend.performanceDevice === "cpu"
                    spacing: 6
                    AppButton {
                        text: qsTr("Overall")
                        active: !root.coreView
                        onClicked: root.coreView = false
                    }
                    AppButton {
                        text: qsTr("Cores")
                        active: root.coreView
                        onClicked: root.coreView = true
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: Fmt.number(cpu.freqMhz || 0, 0) + " MHz"
                        color: theme.palette.light_foreground
                        font.pixelSize: 10
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 150

                    Chart {
                        anchors.fill: parent
                        visible: !(backend.performanceDevice === "cpu" && root.coreView)
                        values: {
                            if (backend.performanceDevice === "cpu") return root.s.cpu || []
                            if (backend.performanceDevice === "memory") return root.s.mem || []
                            if (backend.performanceDevice === "gpu") return root.s.gpu || []
                            if (root.selectedDisk) return root.s.diskRead || []
                            if (root.selectedNet) return root.s.netRx || []
                            return []
                        }
                        values2: {
                            if (root.selectedDisk) return root.s.diskWrite || []
                            if (root.selectedNet) return root.s.netTx || []
                            return []
                        }
                        color1: backend.performanceDevice === "cpu" ? "#46cff4"
                              : backend.performanceDevice === "memory" ? "#9b8cff"
                              : backend.performanceDevice === "gpu" ? "#ff7aa8"
                              : root.selectedDisk ? "#f4b446" : "#4fd18b"
                        color2: root.selectedDisk ? Qt.rgba(0.96, 0.7, 0.28, 0.55) : "#2f8f63"
                        maxValue: backend.performanceDevice === "cpu" || backend.performanceDevice === "gpu"
                                  ? 100
                                  : backend.performanceDevice === "memory" ? (root.memory.total || 0) : 0
                        valueFormatter: function(value) {
                            if (backend.performanceDevice === "cpu" || backend.performanceDevice === "gpu")
                                return Fmt.percent(value, 0)
                            if (backend.performanceDevice === "memory")
                                return Fmt.bytes(value)
                            return Fmt.rate(value)
                        }
                    }

                    GridLayout {
                        anchors.fill: parent
                        visible: backend.performanceDevice === "cpu" && root.coreView
                        columns: (root.cpu.cores || 4) > 8 ? 4 : 2
                        rowSpacing: 6
                        columnSpacing: 6

                        Repeater {
                            model: root.cpu.perCore || []
                            delegate: Rectangle {
                                required property int index
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.minimumHeight: 70
                                radius: Math.min(4, theme.radius)
                                color: Qt.rgba(1, 1, 1, 0.028)
                                border.width: 1
                                border.color: Qt.rgba(1, 1, 1, 0.045)
                                clip: true

                                Text {
                                    x: 8; y: 5
                                    text: qsTr("CPU %1").arg(index) + "   " + Fmt.percent(modelData, 0)
                                    color: theme.palette.foreground
                                    font.pixelSize: 10
                                }
                                Text {
                                    x: 8; y: 19
                                    text: Fmt.number((root.cpu.perCoreFreq || [])[index] || 0, 0) + " MHz"
                                    color: theme.palette.light_foreground
                                    font.pixelSize: 9
                                }
                                Sparkline {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    height: parent.height * 0.58
                                    points: (root.s.perCore || [])[index] || []
                                    lineColor: "#46cff4"
                                    maxValue: 100
                                }
                            }
                        }
                    }
                }

                // Memory composition.
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: backend.performanceDevice === "memory"
                    spacing: 4

                    Row {
                        Layout.fillWidth: true
                        height: 12
                        spacing: 1
                        Repeater {
                            model: [
                                { value: root.memory.used || 0, color: "#9b8cff" },
                                { value: root.memory.cached || 0, color: "#f4b446" },
                                { value: Math.max(0, (root.memory.total || 0) - (root.memory.used || 0) - (root.memory.cached || 0)), color: Qt.rgba(1, 1, 1, 0.14) }
                            ]
                            delegate: Rectangle {
                                required property var modelData
                                width: (root.memory.total || 1) > 0 ? parent.width * modelData.value / root.memory.total : 0
                                height: parent.height
                                radius: 1
                                color: modelData.color
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 14
                        Repeater {
                            model: [
                                [qsTr("In use"), "#9b8cff", Fmt.bytes(root.memory.used || 0)],
                                [qsTr("Cached"), "#f4b446", Fmt.bytes(root.memory.cached || 0)],
                                [qsTr("Free"), "#8a8a8d", Fmt.bytes(root.memory.free || 0)]
                            ]
                            delegate: RowLayout {
                                required property var modelData
                                spacing: 4
                                Rectangle { width: 7; height: 7; radius: 1; color: modelData[1] }
                                Text {
                                    text: modelData[0] + "  " + modelData[2]
                                    color: theme.palette.light_foreground
                                    font.pixelSize: 9
                                }
                            }
                        }
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: root.width > 900 ? 4 : 3
                    columnSpacing: 6
                    rowSpacing: 6

                    Repeater {
                        model: root.statRows
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredHeight: 48
                            radius: Math.min(4, theme.radius)
                            color: Qt.rgba(1, 1, 1, 0.028)
                            border.width: 1
                            border.color: Qt.rgba(1, 1, 1, 0.045)

                            Column {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                spacing: 1
                                Text {
                                    text: modelData[0]
                                    color: theme.palette.light_foreground
                                    font.pixelSize: 9
                                }
                                Text {
                                    width: parent.width
                                    text: modelData[1]
                                    color: theme.palette.foreground
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
