import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import "Format.js" as Fmt

ApplicationWindow {
    id: win

    width: 1180
    height: 780
    minimumWidth: 960
    minimumHeight: 600
    visible: true
    title: qsTr("Aigpart Argus — Task Manager")
    color: theme.palette.darker_background

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: Math.min(4, theme.radius)

    property bool helpVisible: false
    property bool textEntry: false
    property bool processListActive: false
    property bool dropActive: false
    property string toastText: ""
    property bool toastError: false
    property var pendingAction: null

    readonly property var metrics: backend.metrics
    readonly property bool paused: backend.paused
    readonly property bool showOverview: backend.page === 0
                                        && (backend.settings.overviewMode === "always"
                                            || (backend.settings.overviewMode === "auto" && win.height >= 760))

    function showHelp() { helpVisible = true }
    function openRunDialog() { runDialog.openDialog() }
    function openFileDialog(path) { fileDialog.openDialog(path || "") }

    function openPage(page) {
        if (page !== backend.page)
            backend.search = ""
        backend.page = page
    }

    function toggleVisibility() {
        if (win.visible) {
            win.hide()
        } else {
            win.show()
            win.raise()
            win.requestActivate()
        }
    }

    function pageName(page) {
        switch (page) {
        case 0: return qsTr("Processes")
        case 1: return qsTr("Performance")
        case 2: return qsTr("Services")
        case 3: return qsTr("Startup")
        case 4: return qsTr("Connections")
        case 5: return qsTr("History")
        case 6: return qsTr("Settings")
        default: return qsTr("About")
        }
    }

    function searchPlaceholder() {
        switch (backend.page) {
        case 0: return qsTr("Search name, PID, path, or user")
        case 2: return qsTr("Search services")
        case 3: return qsTr("Search startup items")
        case 4: return qsTr("Search port, address, or process")
        default: return qsTr("Search")
        }
    }

    function searchVisible() {
        return backend.page === 0 || backend.page === 2 || backend.page === 3 || backend.page === 4
    }

    function showToast(text, error) {
        toastText = text
        toastError = error === true
        toast.opacity = 1
        toastTimer.restart()
    }

    function confirmAction(title, text, confirm, danger, action) {
        pendingAction = action
        confirmDialog.ask(title, text, confirm, danger)
    }

    function requestKill(key, tree, force) {
        if (!key || key.length === 0)
            return
        if (force || backend.settings.confirmKill === false) {
            backend.killKey(key, tree, force)
            return
        }
        const isApp = key.indexOf("app:") === 0
        const title = tree ? qsTr("End process tree?") : qsTr("End task?")
        const text = (isApp ? qsTr("End every process in this application?")
                            : tree ? qsTr("End this process and all of its children?")
                                   : qsTr("End this process?"))
                   + "\n" + qsTr("Unsaved data may be lost.")
        confirmAction(title, text, qsTr("End task"), true, function() {
            backend.killKey(key, tree, false)
        })
    }

    function requestService(unit, action) {
        if (!unit || unit.length === 0)
            return
        if (action === "start" || action === "enable") {
            backend.serviceAction(unit, action)
            return
        }
        const verb = action === "stop" ? qsTr("Stop") : action === "restart" ? qsTr("Restart")
                   : action === "disable" ? qsTr("Disable") : action
        confirmAction(qsTr("%1 service?").arg(verb),
                      qsTr("%1 %2 now?").arg(verb).arg(unit),
                      verb, action !== "restart", function() {
            backend.serviceAction(unit, action)
        })
    }

    Shortcut { sequence: "Ctrl+1"; context: Qt.ApplicationShortcut; onActivated: win.openPage(0) }
    Shortcut { sequence: "Ctrl+2"; context: Qt.ApplicationShortcut; onActivated: win.openPage(1) }
    Shortcut { sequence: "Ctrl+3"; context: Qt.ApplicationShortcut; onActivated: win.openPage(2) }
    Shortcut { sequence: "Ctrl+4"; context: Qt.ApplicationShortcut; onActivated: win.openPage(3) }
    Shortcut { sequence: "Ctrl+5"; context: Qt.ApplicationShortcut; onActivated: win.openPage(4) }
    Shortcut { sequence: "Ctrl+6"; context: Qt.ApplicationShortcut; onActivated: win.openPage(5) }
    Shortcut { sequence: "Ctrl+7"; context: Qt.ApplicationShortcut; onActivated: win.openPage(6) }
    Shortcut { sequence: "Ctrl+8"; context: Qt.ApplicationShortcut; onActivated: win.openPage(7) }
    Shortcut {
        sequence: "Ctrl+F"
        context: Qt.ApplicationShortcut
        onActivated: {
            if (win.searchVisible()) {
                searchField.forceActiveFocus()
                searchField.selectAll()
            }
        }
    }
    Shortcut {
        sequence: "/"
        context: Qt.ApplicationShortcut
        enabled: !win.textEntry && win.searchVisible()
        onActivated: searchField.forceActiveFocus()
    }
    Shortcut {
        sequence: "Ctrl+N"
        context: Qt.ApplicationShortcut
        onActivated: runDialog.openDialog()
    }
    Shortcut {
        sequence: "Ctrl+R"
        context: Qt.ApplicationShortcut
        onActivated: backend.refreshNow()
    }
    Shortcut {
        sequence: "Ctrl+Q"
        context: Qt.ApplicationShortcut
        onActivated: Qt.quit()
    }
    Shortcut {
        sequence: "?"
        context: Qt.ApplicationShortcut
        enabled: !win.textEntry
        onActivated: win.helpVisible = !win.helpVisible
    }
    Shortcut {
        sequence: "Q"
        context: Qt.ApplicationShortcut
        enabled: !win.textEntry && !win.processListActive && !win.helpVisible && !confirmDialog.visible
                 && !runDialog.visible && !fileDialog.visible
        onActivated: Qt.quit()
    }
    Shortcut {
        sequence: "Escape"
        context: Qt.ApplicationShortcut
        onActivated: {
            if (win.helpVisible) {
                win.helpVisible = false
            } else if (confirmDialog.visible) {
                confirmDialog.close()
            } else if (runDialog.visible) {
                runDialog.close()
            } else if (fileDialog.visible) {
                fileDialog.close()
            } else if (searchField.activeFocus) {
                backend.search = ""
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Title bar: identity, page tabs, search, window controls.
        Rectangle {
            Layout.fillWidth: true
            height: 48
            color: theme.palette.dark_background

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 6
                spacing: 0

                RowLayout {
                    spacing: 7
                    Canvas {
                        width: 22
                        height: 22
                        Layout.alignment: Qt.AlignVCenter
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.clearRect(0, 0, width, height)
                            ctx.strokeStyle = theme.accent
                            ctx.lineWidth = 1.6
                            ctx.beginPath()
                            ctx.ellipse(2, 6, width - 4, height - 12, 0, 0, Math.PI * 2)
                            ctx.stroke()
                            ctx.beginPath()
                            ctx.arc(width / 2, height / 2, 3.2, 0, Math.PI * 2)
                            ctx.fillStyle = theme.accent
                            ctx.fill()
                        }
                        Connections {
                            target: theme
                            function onChanged() { parent.requestPaint() }
                        }
                    }
                    Text {
                        Layout.alignment: Qt.AlignVCenter
                        text: "Aigpart"
                        color: theme.palette.foreground
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                    }
                }

                Item { width: 10 }

                Repeater {
                    model: [
                        { label: qsTr("Processes"), page: 0 },
                        { label: qsTr("Performance"), page: 1 },
                        { label: qsTr("Services"), page: 2 },
                        { label: qsTr("Startup"), page: 3 },
                        { label: qsTr("Connections"), page: 4 },
                        { label: qsTr("History"), page: 5 }
                    ]
                    delegate: Item {
                        required property var modelData
                        Layout.alignment: Qt.AlignVCenter
                        height: 47
                        width: tabText.implicitWidth + 22

                        Text {
                            id: tabText
                            anchors.centerIn: parent
                            anchors.verticalCenterOffset: -1
                            text: modelData.label
                            color: backend.page === modelData.page ? theme.palette.foreground
                                                                   : theme.palette.light_foreground
                            font.pixelSize: 11
                        }
                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 2
                            color: backend.page === modelData.page ? theme.accent : "transparent"
                        }
                        Rectangle {
                            anchors.fill: parent
                            color: tabHover.hovered ? Qt.rgba(1, 1, 1, 0.035) : "transparent"
                            z: -1
                        }
                        HoverHandler { id: tabHover }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: win.openPage(modelData.page)
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                Item {
                    Layout.alignment: Qt.AlignVCenter
                    Layout.preferredWidth: Math.min(400, Math.max(160, win.width * 0.24))
                    height: 28
                    visible: win.searchVisible()

                    Rectangle {
                        anchors.fill: parent
                        radius: Math.min(4, theme.radius)
                        color: Qt.rgba(1, 1, 1, 0.045)
                        border.width: searchField.activeFocus ? 1 : 0
                        border.color: theme.accent

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 9
                            anchors.verticalCenter: parent.verticalCenter
                            visible: searchField.text.length === 0 && !searchField.activeFocus
                            text: "⌕"
                            color: theme.palette.light_foreground
                            font.pixelSize: 13
                        }

                        TextField {
                            id: searchField
                            anchors.fill: parent
                            anchors.leftMargin: 24
                            anchors.rightMargin: searchHint.visible ? 44 : 6
                            leftPadding: 0
                            rightPadding: 0
                            verticalAlignment: TextInput.AlignVCenter
                            placeholderText: win.searchPlaceholder()
                            placeholderTextColor: theme.palette.light_foreground
                            color: theme.palette.foreground
                            selectByMouse: true
                            font.pixelSize: 11
                            text: backend.search
                            background: null
                            onTextEdited: backend.search = text
                            onActiveFocusChanged: win.textEntry = activeFocus
                            Keys.onEscapePressed: {
                                backend.search = ""
                                win.contentItem.forceActiveFocus()
                            }
                        }

                        Text {
                            id: searchHint
                            anchors.right: parent.right
                            anchors.rightMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: searchField.text.length === 0 && !searchField.activeFocus
                            text: "Ctrl+F"
                            color: theme.palette.light_foreground
                            font.pixelSize: 9
                            font.family: "monospace"
                            opacity: 0.7
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                IconButton {
                    text: "⚙"
                    tip: qsTr("Settings")
                    active: backend.page === 6
                    Layout.alignment: Qt.AlignVCenter
                    onClicked: win.openPage(6)
                }
                IconButton {
                    text: "ⓘ"
                    tip: qsTr("About")
                    active: backend.page === 7
                    Layout.alignment: Qt.AlignVCenter
                    onClicked: win.openPage(7)
                }

                Rectangle { width: 1; height: 20; color: Qt.rgba(1, 1, 1, 0.09) }

                IconButton {
                    text: "‒"
                    tip: qsTr("Minimize")
                    Layout.alignment: Qt.AlignVCenter
                    onClicked: win.showMinimized()
                }
                IconButton {
                    text: "□"
                    tip: qsTr("Maximize")
                    Layout.alignment: Qt.AlignVCenter
                    onClicked: win.visibility === Window.Maximized ? win.showNormal() : win.showMaximized()
                }
                IconButton {
                    text: "✕"
                    tip: qsTr("Close")
                    destructive: true
                    Layout.alignment: Qt.AlignVCenter
                    onClicked: win.close()
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: Qt.rgba(1, 1, 1, 0.06)
            }
        }

        OverviewStrip {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            show: win.showOverview
        }

        // Page bar.
        Rectangle {
            Layout.fillWidth: true
            height: 38
            color: theme.palette.dark_background

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 10
                spacing: 6

                RowLayout {
                    visible: backend.page === 0
                    spacing: 4
                    AppButton {
                        text: qsTr("Applications")
                        active: backend.viewMode === "applications"
                        onClicked: backend.viewMode = "applications"
                    }
                    AppButton {
                        text: qsTr("Process tree")
                        active: backend.viewMode === "tree"
                        onClicked: backend.viewMode = "tree"
                    }
                    AppButton {
                        text: qsTr("List")
                        active: backend.viewMode === "list"
                        onClicked: backend.viewMode = "list"
                    }
                    Rectangle { width: 1; height: 18; color: Qt.rgba(1, 1, 1, 0.09) }
                    IconButton {
                        text: "⊘"
                        active: backend.hideSystemProcesses
                        tip: backend.hideSystemProcesses ? qsTr("Show system processes") : qsTr("Hide system processes")
                        onClicked: backend.hideSystemProcesses = !backend.hideSystemProcesses
                    }
                    IconButton {
                        text: backend.detailMode === 1 ? "▷" : "▤"
                        active: backend.detailMode !== 2
                        tip: backend.detailMode === 0 ? qsTr("Details panel: always shown")
                             : backend.detailMode === 1 ? qsTr("Details panel: shown on selection")
                             : qsTr("Details panel: hidden")
                        onClicked: backend.detailMode = (backend.detailMode + 1) % 3
                    }
                }

                Text {
                    visible: backend.page !== 0
                    text: win.pageName(backend.page)
                    color: theme.palette.foreground
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                }

                Item { Layout.fillWidth: true }

                Text {
                    visible: backend.page === 0
                    text: backend.processHidden > 0
                          ? qsTr("%1 processes (%2 hidden)").arg(backend.processTotal).arg(backend.processHidden)
                          : qsTr("%1 processes").arg(backend.processTotal)
                    color: theme.palette.light_foreground
                    font.pixelSize: 10
                }

                Text {
                    visible: backend.sortPaused
                    text: qsTr("Sorting paused")
                    color: theme.accent
                    font.pixelSize: 10
                }

                IconButton {
                    text: "⋯"
                    tip: qsTr("More")
                    onClicked: moreMenu.popup()
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: Qt.rgba(1, 1, 1, 0.06)
            }
        }

        StackLayout {
            id: pages
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: backend.page

            ProcessPage {
                Layout.fillWidth: true
                Layout.fillHeight: true
                onKillRequested: function(key, tree, force) { win.requestKill(key, tree, force) }
                onSearchRequested: function(text) {
                    searchField.forceActiveFocus()
                    backend.search = text
                }
                onListFocusChanged: function(active) { win.processListActive = active }
            }

            PerformancePage {
                Layout.fillWidth: true
                Layout.fillHeight: true
            }

            ServicesPage {
                Layout.fillWidth: true
                Layout.fillHeight: true
                onActionRequested: function(unit, action) { win.requestService(unit, action) }
            }

            StartupPage {
                Layout.fillWidth: true
                Layout.fillHeight: true
            }

            ConnectionsPage {
                Layout.fillWidth: true
                Layout.fillHeight: true
                onKillRequested: function(pid, name) { win.requestKill("proc:" + pid, false, false) }
            }

            HistoryPage {
                Layout.fillWidth: true
                Layout.fillHeight: true
            }

            SettingsPage {
                Layout.fillWidth: true
                Layout.fillHeight: true
                onClearHistoryRequested: win.confirmAction(qsTr("Clear history?"),
                    qsTr("Delete every recorded frame and the process snapshots stored with it?"),
                    qsTr("Clear history"), true, function() { backend.clearHistory() })
            }

            AboutPage {
                Layout.fillWidth: true
                Layout.fillHeight: true
            }
        }

        // Status bar.
        Rectangle {
            id: statusBar
            Layout.fillWidth: true
            height: 26
            color: theme.palette.dark_background

            Rectangle {
                anchors.top: parent.top
                width: parent.width
                height: 1
                color: Qt.rgba(1, 1, 1, 0.06)
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 6
                spacing: 12

                Text {
                    text: "Aigpart Argus " + backend.version
                    color: theme.palette.light_foreground
                    font.pixelSize: 9
                    font.family: "monospace"
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: win.openPage(7)
                    }
                }
                Text {
                    text: qsTr("Threads") + " " + Fmt.number(metrics.threads || 0, 0)
                    color: theme.palette.light_foreground
                    font.pixelSize: 9
                }
                Text {
                    text: qsTr("Handles") + " " + Fmt.number(metrics.handles || 0, 0)
                    color: theme.palette.light_foreground
                    font.pixelSize: 9
                }
                Text {
                    text: qsTr("Uptime") + " " + Fmt.duration(metrics.uptime || 0)
                    color: theme.palette.light_foreground
                    font.pixelSize: 9
                }
                Text {
                    visible: backend.sortPaused
                    text: qsTr("Sorting paused")
                    color: theme.accent
                    font.pixelSize: 9
                }

                Item { Layout.fillWidth: true }

                Text {
                    text: backend.paused ? qsTr("Refresh paused") : qsTr("Every %1 s").arg(Fmt.number((backend.settings.refreshMs || 1000) / 1000, 1))
                    color: theme.palette.light_foreground
                    font.pixelSize: 9
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: refreshMenu.popup()
                    }
                }
                IconButton {
                    text: backend.paused ? "▶" : "⏸"
                    tip: backend.paused ? qsTr("Resume refresh") : qsTr("Pause refresh")
                    implicitWidth: 22
                    implicitHeight: 22
                    onClicked: backend.paused = !backend.paused
                }
                Text {
                    text: backend.permissionLabel
                    color: backend.isRoot ? theme.accent : theme.palette.light_foreground
                    font.pixelSize: 9
                    ToolTip.visible: permissionHover.hovered
                    ToolTip.text: backend.isRoot ? qsTr("Aigpart Argus is running as root.")
                                                  : qsTr("Standard permissions. Some system processes need administrator rights.")
                    ToolTip.delay: 500
                    HoverHandler { id: permissionHover }
                }
            }
        }
    }

    // Toast.
    Rectangle {
        id: toast
        z: 250
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 44
        width: Math.min(560, toastLabel.implicitWidth + 28)
        height: toastLabel.implicitHeight + 20
        radius: Math.min(4, theme.radius)
        color: theme.palette.lighter_background
        border.width: 1
        border.color: win.toastError ? theme.palette.red : theme.accent
        opacity: 0
        visible: opacity > 0

        Behavior on opacity { NumberAnimation { duration: 160 } }

        Text {
            id: toastLabel
            anchors.centerIn: parent
            width: Math.min(520, implicitWidth)
            text: win.toastText
            color: theme.palette.foreground
            font.pixelSize: 11
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
        }
    }

    Timer {
        id: toastTimer
        interval: 3200
        onTriggered: toast.opacity = 0
    }

    Connections {
        target: backend
        function onToast(text, error) { win.showToast(text, error) }
        function onPageChanged() {
            if (backend.page !== 0)
                win.processListActive = false
        }
    }

    // Drop a file or folder to find which processes hold it.
    DropArea {
        anchors.fill: parent
        z: 240
        keys: ["text/uri-list"]
        onEntered: win.dropActive = true
        onExited: win.dropActive = false
        onDropped: function(drop) {
            win.dropActive = false
            if (!drop.hasUrls || drop.urls.length === 0)
                return
            let url = String(drop.urls[0])
            if (url.indexOf("file://") !== 0)
                return
            const path = decodeURIComponent(url.substring(7))
            fileDialog.openDialog(path)
        }
    }

    Rectangle {
        anchors.fill: parent
        z: 235
        visible: win.dropActive
        color: Qt.rgba(0, 0, 0, 0.55)
        border.width: 2
        border.color: theme.accent

        Column {
            anchors.centerIn: parent
            spacing: 6
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "⤓"
                color: theme.accent
                font.pixelSize: 40
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Drop a file or folder to find the processes using it")
                color: theme.palette.foreground
                font.pixelSize: 14
            }
        }
    }

    HelpOverlay {
        anchors.fill: parent
        opened: win.helpVisible
        focus: win.helpVisible
        onClosed: win.helpVisible = false
    }

    ConfirmDialog {
        id: confirmDialog
        onConfirmed: {
            const action = win.pendingAction
            win.pendingAction = null
            if (action)
                action()
        }
    }

    RunTaskDialog {
        id: runDialog
    }

    FileUsageDialog {
        id: fileDialog
        onKillRequested: function(pid, name) { win.requestKill("proc:" + pid, false, false) }
    }

    Menu {
        id: moreMenu
        MenuItem { text: qsTr("Run new task") + "    Ctrl+N"; onTriggered: runDialog.openDialog() }
        MenuItem { text: qsTr("Find processes using a file…"); onTriggered: fileDialog.openDialog("") }
        MenuSeparator {}
        MenuItem { text: qsTr("Keyboard shortcuts") + "    ?"; onTriggered: win.helpVisible = true }
        MenuItem { text: qsTr("Refresh now") + "    Ctrl+R"; onTriggered: backend.refreshNow() }
        MenuSeparator {}
        MenuItem { text: qsTr("Settings"); onTriggered: win.openPage(6) }
        MenuItem { text: qsTr("About"); onTriggered: win.openPage(7) }
        MenuSeparator {}
        MenuItem { text: qsTr("Quit") + "    Ctrl+Q"; onTriggered: Qt.quit() }
    }

    Menu {
        id: refreshMenu
        MenuItem { text: qsTr("Every 0.5 s"); onTriggered: backend.saveSetting("refreshMs", 500) }
        MenuItem { text: qsTr("Every 1 s"); onTriggered: backend.saveSetting("refreshMs", 1000) }
        MenuItem { text: qsTr("Every 2 s"); onTriggered: backend.saveSetting("refreshMs", 2000) }
        MenuItem { text: qsTr("Every 5 s"); onTriggered: backend.saveSetting("refreshMs", 5000) }
        MenuSeparator {}
        MenuItem { text: backend.paused ? qsTr("Resume refresh") : qsTr("Pause refresh"); onTriggered: backend.paused = !backend.paused }
    }
}
