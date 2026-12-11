import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Rectangle {
    id: header

    property string viewMode: "contacts"
    property bool remindersActive: false

    signal viewModeSelected(string mode)
    signal remindersRequested()
    signal exportRequested()
    signal syncRequested()
    signal settingsRequested()
    signal addRequested()

    Layout.fillWidth: true
    implicitHeight: Style.dp(76)
    color: theme.background

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Style.borderTint(0.08)
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 24
        anchors.rightMargin: 24
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 12

            Rectangle {
                width: 12
                height: 12
                radius: Math.min(3, theme.radius)
                color: theme.accent
                Layout.alignment: Qt.AlignVCenter
            }

            ColumnLayout {
                Layout.minimumWidth: 0
                spacing: 2
                Text {
                    text: qsTr("LEDGER")
                    color: theme.foreground
                    font.pixelSize: Style.fs(18)
                    font.bold: true
                    font.letterSpacing: 3
                }
                Text {
                    text: ledger.dataFile
                    color: theme.muted
                    font.pixelSize: Style.fs(10)
                    elide: Text.ElideMiddle
                    Layout.maximumWidth: 210
                }
            }

            // View switcher: Contacts (50-50) vs Daybook (Activity timeline)
            Rectangle {
                Layout.leftMargin: 6
                implicitWidth: switcherRow.implicitWidth + 6
                implicitHeight: Style.dp(32)
                radius: Math.min(5, theme.radius)
                color: Style.tint(0.04)
                border.width: 1
                border.color: Style.borderTint(0.12)

                RowLayout {
                    id: switcherRow
                    anchors.centerIn: parent
                    spacing: 2

                    Repeater {
                        model: [
                            { key: "contacts", label: qsTr("Contacts") },
                            { key: "daybook", label: qsTr("Daybook") }
                        ]

                        delegate: Rectangle {
                            readonly property bool active: header.viewMode === modelData.key
                            implicitWidth: switchLabel.implicitWidth + 18
                            implicitHeight: Style.dp(26)
                            radius: Math.min(4, theme.radius)
                            color: active ? theme.accent
                                 : switchArea.containsMouse ? Style.tint(0.06) : "transparent"

                            Text {
                                id: switchLabel
                                anchors.centerIn: parent
                                text: modelData.label
                                color: active ? theme.accentForeground : theme.muted
                                font.pixelSize: Style.fs(12)
                                font.bold: active
                            }

                            MouseArea {
                                id: switchArea
                                anchors.fill: parent
                                hoverEnabled: true
                                onClicked: header.viewModeSelected(modelData.key)
                            }
                        }
                    }
                }
            }
        }

        RowLayout {
            spacing: 14

            ColumnLayout {
                spacing: 1
                Text {
                    text: qsTr("TO RECEIVE")
                    color: theme.muted
                    font.pixelSize: Style.fs(10)
                    font.bold: true
                    font.letterSpacing: 0.8
                }
                Money {
                    amount: ledger.toReceive
                    color: theme.green
                    font.pixelSize: Style.fs(16)
                    font.bold: true
                }
            }

            Rectangle {
                width: 1
                height: 26
                color: Style.borderTint(0.12)
            }

            ColumnLayout {
                spacing: 1
                Text {
                    text: qsTr("TO GIVE")
                    color: theme.muted
                    font.pixelSize: Style.fs(10)
                    font.bold: true
                    font.letterSpacing: 0.8
                }
                Money {
                    amount: ledger.toPay
                    color: theme.red
                    font.pixelSize: Style.fs(16)
                    font.bold: true
                }
            }

            Rectangle {
                visible: header.width >= 1080
                width: 1
                height: 26
                color: Style.borderTint(0.12)
            }

            ColumnLayout {
                visible: header.width >= 1080
                spacing: 1
                Text {
                    text: qsTr("NET")
                    color: theme.muted
                    font.pixelSize: Style.fs(10)
                    font.bold: true
                    font.letterSpacing: 0.8
                }
                Money {
                    amount: ledger.netBalance
                    signed: true
                    font.pixelSize: Style.fs(16)
                    font.bold: true
                }
            }
        }

        FlatButton {
            objectName: "remindersButton"
            text: (ledger.overdueCount + ledger.dueSoonCount) > 0
                  ? qsTr("Reminders (%1)").arg(ledger.overdueCount + ledger.dueSoonCount)
                  : qsTr("Reminders")
            active: header.remindersActive
            leftPadding: 10
            rightPadding: 10
            onClicked: header.remindersRequested()

            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: qsTr("Overdue and upcoming due dates (M)")
        }

        FlatButton {
            objectName: "exportButton"
            text: qsTr("Export")
            leftPadding: 10
            rightPadding: 10
            onClicked: header.exportRequested()

            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: qsTr("Export ledger (X)")
        }

        Rectangle {
            objectName: "syncButton"
            implicitWidth: syncRow.implicitWidth + 18
            implicitHeight: Style.dp(30)
            radius: Math.min(4, theme.radius)
            color: syncArea.containsMouse ? Style.tint(0.06) : "transparent"
            border.width: 1
            border.color: Style.borderTint(0.14)

            RowLayout {
                id: syncRow
                anchors.centerIn: parent
                spacing: 6
                Rectangle {
                    width: 7
                    height: 7
                    radius: 3.5
                    color: sync.syncing ? theme.yellow
                         : sync.syncError ? theme.red
                         : !sync.hasRemote ? theme.muted
                         : !ledger.autoSync ? theme.yellow : theme.green
                }
                Text {
                    text: sync.syncing ? qsTr("Syncing…")
                         : sync.syncError ? qsTr("Sync issue")
                         : !sync.hasRemote ? qsTr("No remote")
                         : !ledger.autoSync ? qsTr("Auto sync off")
                         : qsTr("Cloud sync")
                    color: sync.syncError ? theme.red : theme.muted
                    font.pixelSize: Style.fs(12)
                }
            }

            MouseArea {
                id: syncArea
                anchors.fill: parent
                hoverEnabled: true
                onClicked: header.syncRequested()
            }
        }

        FlatButton {
            objectName: "settingsButton"
            text: qsTr("Settings")
            leftPadding: 10
            rightPadding: 10
            onClicked: header.settingsRequested()

            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: qsTr("Currency, reminders, and text size (,)")
        }

        AccentButton {
            text: qsTr("Add")
            onClicked: header.addRequested()
        }
    }
}
