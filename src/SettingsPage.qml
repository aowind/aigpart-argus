import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as Fmt

Item {
    id: root

    signal clearHistoryRequested()

    readonly property var settings: backend.settings

    function segmentedModel(items, key, setter) {
        return { items: items, key: key, setter: setter }
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            id: content
            width: Math.min(780, scroll.width - 40)
            x: Math.max(0, (scroll.width - width) / 2)
            y: 16
            spacing: 10

            SettingsSection {
                title: qsTr("Appearance")
                SettingRow {
                    label: qsTr("Process overview strip")
                    hint: qsTr("Auto hides the strip when the window is short.")
                    Repeater {
                        model: [[ "auto", qsTr("Auto") ], [ "always", qsTr("Always") ], [ "hidden", qsTr("Hidden") ]]
                        delegate: AppButton {
                            required property var modelData
                            text: modelData[1]
                            active: root.settings.overviewMode === modelData[0]
                            onClicked: backend.saveSetting("overviewMode", modelData[0])
                        }
                    }
                }
                SettingRow {
                    label: qsTr("Default process view")
                    Repeater {
                        model: [[ "applications", qsTr("Applications") ], [ "tree", qsTr("Process tree") ], [ "list", qsTr("List") ]]
                        delegate: AppButton {
                            required property var modelData
                            text: modelData[1]
                            active: root.settings.defaultView === modelData[0]
                            onClicked: backend.saveSetting("defaultView", modelData[0])
                        }
                    }
                }
                SettingRow {
                    label: qsTr("Details panel")
                    Repeater {
                        model: [[ 0, qsTr("Always") ], [ 1, qsTr("On selection") ], [ 2, qsTr("Hidden") ]]
                        delegate: AppButton {
                            required property var modelData
                            text: modelData[1]
                            active: root.settings.detailMode === modelData[0]
                            onClicked: backend.saveSetting("detailMode", modelData[0])
                        }
                    }
                }
            }

            SettingsSection {
                title: qsTr("Refresh")
                SettingRow {
                    label: qsTr("Refresh interval")
                    hint: qsTr("Sampling runs at this interval; history is still recorded every five seconds.")
                    Repeater {
                        model: [[ 500, qsTr("0.5 s") ], [ 1000, qsTr("1 s") ], [ 2000, qsTr("2 s") ], [ 5000, qsTr("5 s") ]]
                        delegate: AppButton {
                            required property var modelData
                            text: modelData[1]
                            active: root.settings.refreshMs === modelData[0]
                            onClicked: backend.saveSetting("refreshMs", modelData[0])
                        }
                    }
                }
                SettingRow {
                    label: qsTr("Network units")
                    Repeater {
                        model: [[ false, qsTr("Bytes") ], [ true, qsTr("Bits") ]]
                        delegate: AppButton {
                            required property var modelData
                            text: modelData[1]
                            active: root.settings.networkBits === modelData[0]
                            onClicked: backend.saveSetting("networkBits", modelData[0])
                        }
                    }
                }
            }

            SettingsSection {
                title: qsTr("Processes")
                SettingRow {
                    label: qsTr("Hide system processes")
                    hint: qsTr("Only the list is filtered; sampling, history, and rules keep the full data.")
                    ToggleSwitch {
                        checked: root.settings.hideSystem === true
                        onToggled: backend.saveSetting("hideSystem", checked)
                    }
                }
                SettingRow {
                    label: qsTr("Hide system connections")
                    ToggleSwitch {
                        checked: root.settings.hideSystemConnections === true
                        onToggled: backend.saveSetting("hideSystemConnections", checked)
                    }
                }
                SettingRow {
                    label: qsTr("Ask before ending a process")
                    ToggleSwitch {
                        checked: root.settings.confirmKill === true
                        onToggled: backend.saveSetting("confirmKill", checked)
                    }
                }
            }

            SettingsSection {
                title: qsTr("Data and history")
                SettingRow {
                    label: qsTr("Record history")
                    hint: qsTr("A frame every five seconds, kept for seven days in a local SQLite database.")
                    ToggleSwitch {
                        checked: root.settings.recordHistory === true
                        onToggled: backend.saveSetting("recordHistory", checked)
                    }
                }
                SettingRow {
                    label: qsTr("History size")
                    hint: qsTr("Stored under ~/.local/state/aigpart-argus/history")
                    Text {
                        text: Fmt.bytes(backend.historyBytes)
                        color: theme.palette.light_foreground
                        font.pixelSize: 11
                        font.family: "monospace"
                    }
                    AppButton {
                        text: qsTr("Clear…")
                        destructive: true
                        enabled: backend.historyBytes > 0
                        onClicked: root.clearHistoryRequested()
                    }
                }
            }

            SettingsSection {
                title: qsTr("Rules")
                Text {
                    Layout.fillWidth: true
                    visible: backend.rules.length === 0
                    text: qsTr("No rules. Right-click a process and choose “Add rule” to apply a priority or efficiency mode whenever it starts.")
                    color: theme.palette.light_foreground
                    font.pixelSize: 10
                    wrapMode: Text.WordWrap
                }
                Repeater {
                    model: backend.rules
                    delegate: RowLayout {
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        spacing: 8

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Text {
                                Layout.fillWidth: true
                                text: modelData.name || modelData.exe
                                color: theme.palette.foreground
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData.exe + " · " + Fmt.niceName(modelData.nice || 0)
                                      + (modelData.efficiency ? " · " + qsTr("Efficiency mode") : "")
                                color: theme.palette.light_foreground
                                font.pixelSize: 9
                                elide: Text.ElideMiddle
                            }
                        }

                        IconButton {
                            text: "✕"
                            tip: qsTr("Remove rule")
                            onClicked: backend.removeRule(index)
                        }
                    }
                }
            }

            SettingsSection {
                title: qsTr("Startup and shortcut")
                SettingRow {
                    label: qsTr("Start Aigpart Argus when you sign in")
                    hint: qsTr("Creates ~/.config/autostart/aigpart-argus.desktop")
                    ToggleSwitch {
                        checked: root.settings.startAtLogin === true
                        onToggled: backend.setStartAtLogin(checked)
                    }
                }
                SettingRow {
                    label: qsTr("Show or hide the window")
                    hint: qsTr("Add this to your Hyprland bindings yourself. Aigpart Argus never edits your desktop configuration. Wayland does not expose a tray in Omarchy, so this command is the tray replacement.")
                    RowLayout {
                        spacing: 6
                        Rectangle {
                            Layout.preferredWidth: 132
                            Layout.preferredHeight: 26
                            radius: Math.min(4, theme.radius)
                            color: Qt.rgba(1, 1, 1, 0.045)
                            Text {
                                anchors.centerIn: parent
                                text: "aigpart-argus --toggle"
                                color: theme.palette.foreground
                                font.pixelSize: 10
                                font.family: "monospace"
                            }
                        }
                        AppButton {
                            text: qsTr("Copy")
                            onClicked: backend.copyText("aigpart-argus --toggle")
                        }
                    }
                }
            }

            SettingsSection {
                title: qsTr("Language and theme")
                SettingRow {
                    label: qsTr("Language")
                    hint: qsTr("Follows Setup → Language in Omarchy and updates live.")
                    Text {
                        text: translator.language
                        color: theme.palette.foreground
                        font.pixelSize: 11
                        font.family: "monospace"
                    }
                }
                SettingRow {
                    label: qsTr("Accent and window corners")
                    hint: qsTr("Follow the current Omarchy theme and Hyprland rounding live.")
                    Rectangle {
                        Layout.preferredWidth: 22
                        Layout.preferredHeight: 22
                        radius: Math.min(4, theme.radius)
                        color: theme.accent
                        border.width: 1
                        border.color: Qt.rgba(1, 1, 1, 0.2)
                    }
                    Text {
                        text: theme.accent + " · " + qsTr("%n px rounding", "", theme.radius)
                        color: theme.palette.light_foreground
                        font.pixelSize: 10
                        font.family: "monospace"
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                Layout.topMargin: 4
                Layout.bottomMargin: 20
                text: qsTr("Settings are stored in ~/.config/aigpart-argus/aigpart-argus.conf. Aigpart Argus does not change Omarchy's own configuration.")
                color: theme.palette.light_foreground
                font.pixelSize: 9
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
        }
    }
}
