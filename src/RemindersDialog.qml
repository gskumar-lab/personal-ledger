import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Dialog {
    id: dialog

    signal remindRequested(string id)
    signal payRequested(string id)
    signal recordRequested(string id)

    width: Math.min(Style.dp(680), Overlay.overlay ? Overlay.overlay.width - 48 : 680)
    height: Overlay.overlay ? Math.min(implicitHeight, Overlay.overlay.height - 48) : implicitHeight
    padding: Style.dp(24)
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    closePolicy: Popup.CloseOnEscape

    background: Rectangle {
        color: theme.panel
        radius: Math.min(8, theme.radius)
        border.width: 1
        border.color: Style.borderTint(0.12)
    }

    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }

    contentItem: ColumnLayout {
        width: dialog.availableWidth
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text {
                text: qsTr("Reminders")
                color: theme.foreground
                font.pixelSize: Style.fs(20)
                font.bold: true
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Chip {
                visible: ledger.reminders.length > 0
                label: ledger.reminders.length + " " + qsTr("DUE")
                tint: ledger.overdueCount > 0 ? theme.red : theme.yellow
            }
        }

        Text {
            text: ledger.reminderDays === 1
                  ? qsTr("Overdue accounts first, then everything due within 1 day.")
                  : qsTr("Overdue accounts first, then everything due within %1 days.").arg(ledger.reminderDays)
            color: theme.muted
            font.pixelSize: Style.fs(13)
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        ListView {
            id: reminderList
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(Style.dp(360),
                                             Overlay.overlay
                                             ? Math.max(140, Overlay.overlay.height - Style.dp(220))
                                             : 360)
            model: ledger.reminders
            clip: true
            spacing: 4
            visible: count > 0

            delegate: Rectangle {
                width: reminderList.width
                height: Style.dp(66)
                radius: Math.min(4, theme.radius)
                color: rowHover.hovered ? Style.tint(0.05) : "transparent"

                HoverHandler { id: rowHover }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 8
                    spacing: 10

                    Rectangle {
                        width: 3
                        height: parent.height - 18
                        radius: 2
                        color: modelData.overdue ? theme.red : theme.yellow
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3
                        Text {
                            text: modelData.name
                            color: theme.foreground
                            font.pixelSize: Style.fs(15)
                            font.bold: true
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        DueLine {
                            dueDate: modelData.dueDate
                            days: modelData.daysUntil
                            paid: false
                            Layout.fillWidth: true
                        }
                    }

                    Money {
                        amount: modelData.remaining
                        signed: true
                        font.pixelSize: Style.fs(15)
                        font.bold: true
                    }

                    FlatButton {
                        text: qsTr("Log")
                        onClicked: dialog.payRequested(modelData.id)
                    }
                    FlatButton {
                        text: qsTr("Remind")
                        visible: (modelData.remaining || 0) > 0
                        onClicked: dialog.remindRequested(modelData.id)
                    }
                    FlatButton {
                        text: qsTr("Open")
                        onClicked: dialog.recordRequested(modelData.id)
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 150
            visible: ledger.reminders.length === 0
            spacing: 6
            Item { Layout.fillHeight: true }
            Text {
                text: qsTr("Nothing is overdue or due in the next %1 days.").arg(ledger.reminderDays)
                color: theme.muted
                font.pixelSize: Style.fs(14)
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
            }
            Text {
                text: qsTr("Add a due date to an account and it shows up here.")
                color: theme.muted
                font.pixelSize: Style.fs(13)
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
            }
            Item { Layout.fillHeight: true }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            FlatButton {
                text: qsTr("Close")
                onClicked: dialog.close()
            }
        }
    }
}
