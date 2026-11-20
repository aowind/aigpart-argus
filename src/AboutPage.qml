import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as Fmt

Item {
    id: root

    readonly property var hw: backend.hardware
    readonly property var cpuSeries: backend.series.cpu || []

    function diagnostics() {
        return "Aigpart Argus " + backend.version + "\n"
             + "Host: " + (hw.hostname || "") + "\n"
             + "System: " + (hw.os || "") + " · " + (hw.kernel || "") + "\n"
             + "CPU: " + (hw.cpuModel || "") + " · " + (hw.cpuCores || 0) + " cores\n"
             + "Memory: " + Fmt.bytes(hw.memoryTotal || 0) + "\n"
             + "GPU: " + (hw.gpu || "not detected") + "\n"
             + "Qt: " + (hw.qt || "") + "\n"
             + "Permissions: " + backend.permissionLabel + "\n"
             + "Language: " + translator.language
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: Math.min(720, scroll.width - 48)
            x: Math.max(0, (scroll.width - width) / 2)
            y: 24
            spacing: 12

            Canvas {
                id: dots
                Layout.alignment: Qt.AlignHCenter
                width: 210
                height: 118
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    const values = root.cpuSeries
                    const columns = 10
                    const rows = 10
                    const cell = 9
                    const gap = 3
                    const originX = (width - columns * cell - (columns - 1) * gap) / 2
                    const originY = 6
                    for (let column = 0; column < columns; ++column) {
                        const seriesIndex = values.length - columns + column
                        const usage = seriesIndex >= 0 ? values[seriesIndex] : 0
                        const lit = Math.round(Math.max(0, Math.min(100, usage)) / 10)
                        for (let row = 0; row < rows; ++row) {
                            const on = rows - 1 - row < lit
                            ctx.beginPath()
                            ctx.arc(originX + column * (cell + gap) + cell / 2,
                                    originY + row * (cell + gap) + cell / 2,
                                    cell / 2 - 0.5, 0, Math.PI * 2)
                            ctx.fillStyle = on
                                ? (usage >= 80 ? "#f4b446" : theme.accent)
                                : Qt.rgba(1, 1, 1, 0.055)
                            ctx.fill()
                        }
                    }
                }
                Connections {
                    target: backend
                    function onSeriesChanged() { dots.requestPaint() }
                }
                Connections {
                    target: theme
                    function onChanged() { dots.requestPaint() }
                }
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "Aigpart Argus"
                color: theme.palette.foreground
                font.pixelSize: 26
                font.weight: Font.DemiBold
            }
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("Version %1").arg(backend.version)
                color: theme.palette.light_foreground
                font.pixelSize: 10
                font.family: "monospace"
            }
            Text {
                Layout.alignment: Qt.AlignHCenter
                Layout.maximumWidth: 560
                text: qsTr("Aigpart Argus is a native task manager for Omarchy, following the interface and features of Argus for Windows: processes in three views, live performance, services, startup items, connections, and seven days of history.")
                color: theme.palette.light_foreground
                font.pixelSize: 11
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                lineHeight: 1.35
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: sourceColumn.implicitHeight + 24
                color: theme.palette.dark_background
                radius: Math.min(4, theme.radius)
                border.width: 1
                border.color: Qt.rgba(1, 1, 1, 0.06)

                ColumnLayout {
                    id: sourceColumn
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 12
                    spacing: 6

                    Text {
                        text: qsTr("This computer")
                        color: theme.accent
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                    }
                    Repeater {
                        model: [
                            [qsTr("Host"), (hw.hostname || "") + " · " + (hw.os || "")],
                            [qsTr("Kernel"), hw.kernel || ""],
                            [qsTr("Processor"), (hw.cpuModel || "") + " · " + (hw.cpuCores || 0) + " " + qsTr("cores")],
                            [qsTr("Memory"), Fmt.bytes(hw.memoryTotal || 0)],
                            [qsTr("Graphics"), hw.gpu || qsTr("Not detected")],
                            [qsTr("Qt"), hw.qt || ""],
                            [qsTr("Permissions"), backend.permissionLabel]
                        ]
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 12
                            Text {
                                Layout.preferredWidth: 110
                                text: modelData[0]
                                color: theme.palette.light_foreground
                                font.pixelSize: 10
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData[1]
                                color: theme.palette.foreground
                                font.pixelSize: 10
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: shortcuts.implicitHeight + 24
                color: theme.palette.dark_background
                radius: Math.min(4, theme.radius)
                border.width: 1
                border.color: Qt.rgba(1, 1, 1, 0.06)

                ColumnLayout {
                    id: shortcuts
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 12
                    spacing: 4
                    Text {
                        text: qsTr("Keyboard")
                        color: theme.accent
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                    }
                    Repeater {
                        model: [
                            ["Ctrl+1 … 6", qsTr("Switch pages")],
                            ["Ctrl+7 / Ctrl+8", qsTr("Settings and About")],
                            ["Ctrl+F", qsTr("Search")],
                            ["Ctrl+N", qsTr("Run a new task")],
                            ["Enter / Space", qsTr("Details or expand")],
                            ["Delete / Alt+E", qsTr("End process")],
                            ["?", qsTr("All shortcuts")],
                            ["Q / Ctrl+Q", qsTr("Quit")]
                        ]
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 12
                            Text {
                                Layout.preferredWidth: 130
                                text: modelData[0]
                                color: theme.palette.foreground
                                font.pixelSize: 10
                                font.family: "monospace"
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData[1]
                                color: theme.palette.light_foreground
                                font.pixelSize: 10
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: credits.implicitHeight + 24
                color: theme.palette.dark_background
                radius: Math.min(4, theme.radius)
                border.width: 1
                border.color: Qt.rgba(1, 1, 1, 0.06)

                ColumnLayout {
                    id: credits
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 12
                    spacing: 5
                    Text {
                        text: qsTr("Design and data")
                        color: theme.accent
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("The interface follows Ray-lea/Argus, a modern Windows task manager. This is an independent Linux implementation for Omarchy. Process, CPU, memory, disk, and network data come from /proc and /sys; services from systemd; connections from ss; startup items from XDG autostart files; file handles from a read-only walk of /proc.")
                        color: theme.palette.light_foreground
                        font.pixelSize: 10
                        wrapMode: Text.WordWrap
                        lineHeight: 1.35
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("License: MIT. Argus for Windows is AGPL-3.0-or-later; no code from it is used here.")
                        color: theme.palette.light_foreground
                        font.pixelSize: 10
                        wrapMode: Text.WordWrap
                    }
                }
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.bottomMargin: 24
                spacing: 8
                AppButton {
                    text: qsTr("Copy diagnostics")
                    onClicked: backend.copyText(root.diagnostics())
                }
                AppButton {
                    text: qsTr("Argus for Windows")
                    onClicked: Qt.openUrlExternally("https://github.com/Ray-lea/Argus")
                }
                AppButton {
                    text: qsTr("Omarchy")
                    onClicked: Qt.openUrlExternally("https://omarchy.org")
                }
            }
        }
    }
}
