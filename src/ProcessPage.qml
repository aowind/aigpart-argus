import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as Fmt

Item {
    id: root

    signal killRequested(string key, bool tree, bool force)
    signal searchRequested(string text)
    signal listFocusChanged(bool active)

    property real cpuWidth: 76
    property real memoryWidth: 92
    property real diskWidth: 80
    property real userWidth: 96
    property real pidWidth: 62

    readonly property bool detailsVisible: backend.detailMode !== 2
                                             && (backend.detailMode === 0 || backend.selectedKey.length > 0)

    function rowAt(index) {
        return processModel.row(index)
    }

    function selectIndex(index, openMenu, px, py) {
        if (index < 0 || index >= processModel.count)
            return
        table.currentIndex = index
        const row = rowAt(index)
        if (!row.key)
            return
        backend.selectKey(row.key)
        if (openMenu) {
            contextMenu.key = row.key
            contextMenu.exe = row.exe || ""
            contextMenu.pid = row.pid || 0
            contextMenu.canTree = row.hasChildren === true
            contextMenu.suspended = row.suspended === true
            contextMenu.efficient = row.efficiency === true
            contextMenu.x = Math.max(4, Math.min(px, root.width - contextMenu.width - 8))
            contextMenu.y = Math.max(4, Math.min(py, root.height - contextMenu.height - 8))
            contextMenu.open()
        }
    }

    onVisibleChanged: {
        if (visible) {
            Qt.callLater(function() {
                table.forceActiveFocus()
            })
        }
    }

    function selectedRow() {
        if (backend.selectedKey.length > 0) {
            for (let i = 0; i < processModel.count; ++i) {
                const row = rowAt(i)
                if (row.key === backend.selectedKey)
                    return row
            }
        }
        return table.currentIndex >= 0 ? rowAt(table.currentIndex) : ({})
    }

    function move(delta) {
        if (processModel.count === 0)
            return
        let index = table.currentIndex < 0 ? 0 : table.currentIndex + delta
        index = Math.max(0, Math.min(processModel.count - 1, index))
        selectIndex(index, false, 0, 0)
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10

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

                // Column headings.
                Item {
                    Layout.fillWidth: true
                    height: 31

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        spacing: 0

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("Name") + (backend.sortColumn === "name"
                                      ? (backend.sortDescending ? "  ▾" : "  ▴") : "")
                                color: backend.sortColumn === "name" ? theme.accent : theme.palette.light_foreground
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.sortBy("name")
                            }
                        }

                        Item {
                            Layout.preferredWidth: root.cpuWidth
                            Layout.fillHeight: true
                            Text {
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("CPU") + (backend.sortColumn === "cpu"
                                      ? (backend.sortDescending ? "  ▾" : "  ▴") : "")
                                color: backend.sortColumn === "cpu" ? theme.accent : theme.palette.light_foreground
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.sortBy("cpu")
                            }
                        }

                        Item {
                            Layout.preferredWidth: root.memoryWidth
                            Layout.fillHeight: true
                            Text {
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("Memory") + (backend.sortColumn === "memory"
                                      ? (backend.sortDescending ? "  ▾" : "  ▴") : "")
                                color: backend.sortColumn === "memory" ? theme.accent : theme.palette.light_foreground
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.sortBy("memory")
                            }
                        }

                        Item {
                            Layout.preferredWidth: root.diskWidth
                            Layout.fillHeight: true
                            visible: root.width > 760
                            Text {
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("Disk") + (backend.sortColumn === "disk"
                                      ? (backend.sortDescending ? "  ▾" : "  ▴") : "")
                                color: backend.sortColumn === "disk" ? theme.accent : theme.palette.light_foreground
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.sortBy("disk")
                            }
                        }

                        Item {
                            Layout.preferredWidth: root.userWidth
                            Layout.fillHeight: true
                            visible: false
                            Text {
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("User") + (backend.sortColumn === "user"
                                      ? (backend.sortDescending ? "  ▾" : "  ▴") : "")
                                color: backend.sortColumn === "user" ? theme.accent : theme.palette.light_foreground
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.sortBy("user")
                            }
                        }

                        Item {
                            Layout.preferredWidth: root.pidWidth
                            Layout.fillHeight: true
                            visible: false
                            Text {
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("PID") + (backend.sortColumn === "pid"
                                      ? (backend.sortDescending ? "  ▾" : "  ▴") : "")
                                color: backend.sortColumn === "pid" ? theme.accent : theme.palette.light_foreground
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.sortBy("pid")
                            }
                        }
                    }

                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: 1
                        color: Qt.rgba(1, 1, 1, 0.07)
                    }
                }

                ListView {
                    id: table
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: processModel
                    boundsBehavior: Flickable.StopAtBounds
                    focus: true
                    activeFocusOnTab: true
                    currentIndex: 0

                    HoverHandler {
                        onHoveredChanged: backend.sortPaused = hovered
                    }

                    Timer {
                        interval: 900
                        repeat: false
                        running: true
                        onTriggered: {
                            table.currentIndex = 0
                            table.positionViewAtBeginning()
                        }
                    }


                    onCountChanged: {
                        if (currentIndex >= count)
                            currentIndex = count - 1
                    }

                    onActiveFocusChanged: root.listFocusChanged(activeFocus)

                    Keys.onPressed: function(event) {
                        const row = root.selectedRow()
                        if (event.key === Qt.Key_Up) {
                            root.move(-1)
                            event.accepted = true
                        } else if (event.key === Qt.Key_Down) {
                            root.move(1)
                            event.accepted = true
                        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                            if (row.key)
                                backend.activateKey(row.key)
                            event.accepted = true
                        } else if (event.key === Qt.Key_Space) {
                            if (row.key && row.hasChildren)
                                backend.toggleRow(row.key)
                            event.accepted = true
                        } else if (event.key === Qt.Key_Left) {
                            if (row.key) {
                                if (row.expanded)
                                    backend.toggleRow(row.key)
                                else
                                    root.move(-1)
                            }
                            event.accepted = true
                        } else if (event.key === Qt.Key_Right) {
                            if (row.key && row.hasChildren && !row.expanded)
                                backend.toggleRow(row.key)
                            event.accepted = true
                        } else if (event.key === Qt.Key_Delete) {
                            if (row.key)
                                root.killRequested(row.key, false, (event.modifiers & Qt.ShiftModifier) !== 0)
                            event.accepted = true
                        } else if (event.key === Qt.Key_E && (event.modifiers & Qt.AltModifier)) {
                            if (row.key)
                                root.killRequested(row.key, false, false)
                            event.accepted = true
                        } else if (event.text.length === 1 && event.modifiers === Qt.NoModifier
                                   && event.text.charCodeAt(0) >= 32 && event.key !== Qt.Key_Space) {
                            root.searchRequested(event.text)
                            event.accepted = true
                        }
                    }

                    delegate: Item {
                        id: rowItem

                        required property int kind
                        required property string key
                        required property int pid
                        required property int ppid
                        required property string name
                        required property string sub
                        required property real cpu
                        required property real memory
                        required property real disk
                        required property string status
                        required property string user
                        required property int category
                        required property int count
                        required property int depth
                        required property bool hasChildren
                        required property bool expanded
                        required property bool efficiency
                        required property bool suspended
                        required property string exe
                        required property string cmdline
                        required property int threads
                        required property int nice
                        required property real startTime

                        width: table.width
                        height: rowItem.kind === 2 ? 28 : 31

                        readonly property bool selected: backend.selectedKey === rowItem.key
                        readonly property color categoryColor: Fmt.categoryColor(rowItem.category)

                        Rectangle {
                            anchors.fill: parent
                            color: rowItem.selected ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                                 : rowHover.hovered ? Qt.rgba(1, 1, 1, 0.045)
                                 : rowItem.kind === 2 ? Qt.rgba(1, 1, 1, 0.025)
                                 : "transparent"
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            width: 2
                            color: rowItem.selected ? theme.accent : "transparent"
                        }

                        HoverHandler { id: rowHover }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 0

                            Item {
                                Layout.fillWidth: true
                                Layout.fillHeight: true

                                Row {
                                    anchors.verticalCenter: parent.verticalCenter
                                    x: Math.min(rowItem.depth * 14, Math.max(0, parent.width - 160))
                                    spacing: 4

                                    Text {
                                        width: 12
                                        visible: rowItem.hasChildren
                                        text: rowItem.expanded ? "▾" : "▸"
                                        color: theme.palette.light_foreground
                                        font.pixelSize: 10
                                        anchors.verticalCenter: parent.verticalCenter
                                    }

                                    Rectangle {
                                        visible: rowItem.kind === 2
                                        width: 3
                                        height: 14
                                        radius: 1
                                        color: rowItem.categoryColor
                                        anchors.verticalCenter: parent.verticalCenter
                                    }

                                    Text {
                                        visible: rowItem.efficiency
                                        text: "⚡"
                                        color: theme.accent
                                        font.pixelSize: 10
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                    Text {
                                        visible: rowItem.suspended
                                        text: "⏸"
                                        color: theme.palette.yellow
                                        font.pixelSize: 10
                                        anchors.verticalCenter: parent.verticalCenter
                                    }

                                    Column {
                                        spacing: 0
                                        anchors.verticalCenter: parent.verticalCenter

                                        Row {
                                            spacing: 6
                                            Text {
                                                text: rowItem.name
                                                color: theme.palette.foreground
                                                font.pixelSize: rowItem.kind === 2 ? 10 : 12
                                                font.weight: rowItem.kind === 2 || rowItem.kind === 1
                                                             ? Font.DemiBold : Font.Normal
                                                elide: Text.ElideRight
                                                width: Math.min(implicitWidth, 380)
                                            }
                                            Rectangle {
                                                visible: rowItem.kind === 2 || (rowItem.kind === 1 && rowItem.count > 1)
                                                height: 15
                                                width: badgeText.implicitWidth + 10
                                                radius: 7
                                                color: Qt.rgba(rowItem.categoryColor.r, rowItem.categoryColor.g,
                                                               rowItem.categoryColor.b, 0.16)
                                                Text {
                                                    id: badgeText
                                                    anchors.centerIn: parent
                                                    text: rowItem.count
                                                    color: rowItem.categoryColor
                                                    font.pixelSize: 9
                                                    font.weight: Font.DemiBold
                                                }
                                            }
                                        }

                                        Text {
                                            visible: rowItem.sub.length > 0 && rowItem.kind !== 2
                                            text: rowItem.sub
                                            color: theme.palette.light_foreground
                                            font.pixelSize: 9
                                            elide: Text.ElideRight
                                            width: Math.min(implicitWidth, 380)
                                        }
                                    }
                                }
                            }

                            Text {
                                Layout.preferredWidth: root.cpuWidth
                                horizontalAlignment: Text.AlignRight
                                text: rowItem.kind === 2 ? Fmt.percent(rowItem.cpu, 1)
                                      : (rowItem.efficiency ? "—" : Fmt.percent(rowItem.cpu, 1))
                                color: rowItem.cpu >= 10 ? theme.accent
                                     : rowItem.kind === 2 ? theme.palette.light_foreground
                                     : theme.palette.foreground
                                font.pixelSize: 11
                                font.family: "monospace"
                                elide: Text.ElideRight
                            }

                            Text {
                                Layout.preferredWidth: root.memoryWidth
                                horizontalAlignment: Text.AlignRight
                                text: Fmt.bytes(rowItem.memory)
                                color: rowItem.kind === 2 ? theme.palette.light_foreground : theme.palette.foreground
                                font.pixelSize: 11
                                font.family: "monospace"
                            }

                            Text {
                                Layout.preferredWidth: root.diskWidth
                                visible: root.width > 760
                                horizontalAlignment: Text.AlignRight
                                text: rowItem.disk > 0 ? Fmt.rate(rowItem.disk) : "—"
                                color: theme.palette.light_foreground
                                font.pixelSize: 11
                                font.family: "monospace"
                            }

                            Text {
                                Layout.preferredWidth: root.userWidth
                                visible: false
                                horizontalAlignment: Text.AlignRight
                                text: rowItem.user
                                color: theme.palette.light_foreground
                                font.pixelSize: 10
                                elide: Text.ElideRight
                            }

                            Text {
                                Layout.preferredWidth: root.pidWidth
                                visible: false
                                horizontalAlignment: Text.AlignRight
                                text: rowItem.pid > 0 ? rowItem.pid : ""
                                color: theme.palette.light_foreground
                                font.pixelSize: 10
                                font.family: "monospace"
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            preventStealing: true
                            onClicked: function(mouse) {
                                table.forceActiveFocus()
                                const point = rowItem.mapToItem(root, mouse.x, mouse.y)
                                if (mouse.button === Qt.RightButton) {
                                    root.selectIndex(index, true, point.x, point.y)
                                } else {
                                    root.selectIndex(index, false, point.x, point.y)
                                    if (rowItem.kind === 2)
                                        backend.toggleRow(rowItem.key)
                                }
                            }
                            onDoubleClicked: function(mouse) {
                                if (rowItem.kind !== 2 && rowItem.hasChildren)
                                    backend.toggleRow(rowItem.key)
                            }
                        }
                    }

                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }
                }

                Text {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: processModel.count === 0
                    text: backend.search.length > 0 ? qsTr("No process matches “%1”.").arg(backend.search)
                                                    : qsTr("No processes to show.")
                    color: theme.palette.light_foreground
                    font.pixelSize: 12
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        ProcessDetails {
            Layout.preferredWidth: 330
            Layout.fillHeight: true
            visible: root.detailsVisible
            onKillRequested: function(key, tree) { root.killRequested(key, tree, false) }
        }
    }

    Menu {
        id: contextMenu
        property string key: ""
        property string exe: ""
        property int pid: 0
        property bool canTree: false
        property bool suspended: false
        property bool efficient: false

        MenuItem {
            text: qsTr("End task") + "    Alt+E"
            onTriggered: root.killRequested(contextMenu.key, false, false)
        }
        MenuItem {
            text: qsTr("End process tree")
            visible: contextMenu.canTree
            onTriggered: root.killRequested(contextMenu.key, true, false)
        }
        MenuItem {
            text: qsTr("End without asking")
            onTriggered: root.killRequested(contextMenu.key, false, true)
        }
        MenuSeparator {}
        Menu {
            title: qsTr("Set priority")
            MenuItem { text: qsTr("Realtime"); onTriggered: backend.setPriorityKey(contextMenu.key, -20) }
            MenuItem { text: qsTr("High"); onTriggered: backend.setPriorityKey(contextMenu.key, -10) }
            MenuItem { text: qsTr("Above normal"); onTriggered: backend.setPriorityKey(contextMenu.key, -5) }
            MenuItem { text: qsTr("Normal"); onTriggered: backend.setPriorityKey(contextMenu.key, 0) }
            MenuItem { text: qsTr("Below normal"); onTriggered: backend.setPriorityKey(contextMenu.key, 5) }
            MenuItem { text: qsTr("Low"); onTriggered: backend.setPriorityKey(contextMenu.key, 10) }
            MenuItem { text: qsTr("Idle"); onTriggered: backend.setPriorityKey(contextMenu.key, 19) }
        }
        MenuItem {
            text: contextMenu.efficient ? qsTr("Disable efficiency mode") : qsTr("Enable efficiency mode")
            onTriggered: backend.toggleEfficiencyKey(contextMenu.key)
        }
        MenuItem {
            text: contextMenu.suspended ? qsTr("Resume") : qsTr("Suspend")
            onTriggered: backend.toggleSuspendKey(contextMenu.key)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Add rule")
            onTriggered: backend.addRuleForKey(contextMenu.key)
        }
        MenuItem {
            text: qsTr("Open file location")
            onTriggered: backend.openLocationForKey(contextMenu.key)
        }
        MenuItem {
            text: qsTr("Copy PID")
            onTriggered: backend.copyText(String(contextMenu.pid))
        }
        MenuItem {
            text: qsTr("Copy path")
            onTriggered: backend.copyText(contextMenu.exe)
        }
    }
}
