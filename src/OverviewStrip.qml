import QtQuick
import QtQuick.Layouts
import "Format.js" as Fmt

Item {
    id: root

    property bool show: true
    implicitHeight: show ? 96 : 0
    visible: show

    readonly property var metrics: backend.metrics
    readonly property var series: backend.series
    readonly property var cpu: metrics.cpu || ({})
    readonly property var memory: metrics.memory || ({})
    readonly property var disks: metrics.disks || []
    readonly property var network: metrics.network || ({})
    readonly property var gpu: metrics.gpu || ({})
    readonly property bool bits: backend.settings.networkBits === true

    readonly property var busiestDisk: {
        var best = null
        for (var i = 0; i < disks.length; ++i) {
            if (!best || (disks[i].read + disks[i].write) > (best.read + best.write))
                best = disks[i]
        }
        return best
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        MetricCard {
            title: qsTr("CPU")
            value: Fmt.percent(cpu.usage || 0, 0)
            aux: {
                var parts = []
                if ((cpu.freqMhz || 0) > 0)
                    parts.push(Fmt.number(cpu.freqMhz / 1000, 2) + " GHz")
                if ((cpu.temp || -1) >= 0)
                    parts.push(Fmt.number(cpu.temp, 0) + " °C")
                return parts.join(" · ")
            }
            points: series.cpu || []
            lineColor: "#46cff4"
            maxValue: 100
            maxLabel: "100%"
            device: "cpu"
        }

        MetricCard {
            title: qsTr("Memory")
            value: Fmt.percent(memory.percent || 0, 0)
            aux: Fmt.bytes(memory.used || 0) + " / " + Fmt.bytes(memory.total || 0)
            points: series.mem || []
            lineColor: "#9b8cff"
            maxValue: memory.total || 0
            maxLabel: Fmt.bytesShort(memory.total || 0)
            device: "memory"
        }

        MetricCard {
            title: busiestDisk ? qsTr("Disk %1").arg(busiestDisk.name) : qsTr("Disk")
            value: busiestDisk ? Fmt.rate((busiestDisk.read || 0) + (busiestDisk.write || 0)) : "—"
            aux: busiestDisk ? (busiestDisk.model + " · " + Fmt.percent(busiestDisk.busy || 0, 0)) : qsTr("No disks found")
            points: Fmt.combine(series.diskRead || [], series.diskWrite || [])
            lineColor: "#f4b446"
            maxValue: 0
            maxLabel: ""
            device: busiestDisk ? "disk:" + busiestDisk.name : ""
            available: busiestDisk !== null
        }

        MetricCard {
            title: qsTr("Network")
            value: Fmt.rate((network.rx || 0) + (network.tx || 0), bits)
            aux: "↓ " + Fmt.rate(network.rx || 0, bits) + "   ↑ " + Fmt.rate(network.tx || 0, bits)
            points: Fmt.combine(series.netRx || [], series.netTx || [])
            lineColor: "#4fd18b"
            maxValue: 0
            maxLabel: ""
            device: (metrics.networks && metrics.networks.length > 0) ? "net:" + metrics.networks[0].name : ""
            available: metrics.networks && metrics.networks.length > 0
        }

        MetricCard {
            title: gpu.name || qsTr("GPU")
            value: Fmt.percent(gpu.usage || 0, 0)
            aux: {
                var parts = []
                if ((gpu.temp || -1) >= 0)
                    parts.push(Fmt.number(gpu.temp, 0) + " °C")
                if ((gpu.vramTotal || 0) > 0)
                    parts.push(Fmt.bytes(gpu.vramUsed) + " / " + Fmt.bytes(gpu.vramTotal))
                else if ((gpu.gttTotal || 0) > 0)
                    parts.push(Fmt.bytes(gpu.gttUsed) + " / " + Fmt.bytes(gpu.gttTotal))
                return parts.join(" · ")
            }
            points: series.gpu || []
            lineColor: "#ff7aa8"
            maxValue: 100
            maxLabel: "100%"
            device: "gpu"
            available: gpu.available === true
        }
    }
}
