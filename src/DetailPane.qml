import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

// The full record: balances, notes, and every payment, mirroring the TUI's
// preview pane. Editing is driven from the buttons (or the shortcuts), which
// ask the window to open the matching dialog.
Rectangle {
    id: pane

    property var account: ledger.selected

    signal payRequested(string id)
    signal editRequested(string id)
    signal deleteRequested(string id)
    signal removePaymentRequested(string id, int paymentIndex)
    signal remindRequested(string id)

    color: theme.darkerBackground

    Rectangle {
        width: 1
        height: parent.height
        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08)
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            x: 24
            y: 24
            width: scroll.availableWidth - 48
            spacing: 16

            Text {
                visible: !ledger.hasSelection
                text: qsTr("Select a record to see its balance, notes, and history.")
                color: theme.muted
                font.pixelSize: Style.fs(14)
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            Item {
                visible: ledger.hasSelection
                Layout.fillWidth: true
                implicitHeight: headerRow.implicitHeight

                RowLayout {
                    id: headerRow
                    width: parent.width
                    spacing: 10

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Text {
                            text: pane.account.name || ""
                            color: theme.foreground
                            font.pixelSize: Style.fs(22)
                            font.bold: true
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        RowLayout {
                            spacing: 6
                            Chip {
                                label: pane.account.paid ? qsTr("SETTLED") : qsTr("PENDING")
                                tint: pane.account.paid ? theme.green : theme.blue
                            }
                            Chip {
                                visible: !pane.account.paid && pane.account.daysUntil < 0
                                label: qsTr("OVERDUE")
                                tint: theme.red
                            }
                            Chip {
                                visible: !pane.account.paid && pane.account.daysUntil >= 0
                                         && pane.account.daysUntil <= 7
                                label: qsTr("DUE SOON")
                                tint: theme.yellow
                            }
                        }
                    }
                }
            }

            ColumnLayout {
                visible: ledger.hasSelection
                Layout.fillWidth: true
                spacing: 4

                Text {
                    text: qsTr("REMAINING")
                    color: theme.muted
                    font.pixelSize: Style.fs(11)
                    font.bold: true
                    font.letterSpacing: 0.8
                }
                Money {
                    amount: pane.account.remaining || 0
                    signed: true
                    font.pixelSize: Style.fs(34)
                    font.bold: true
                }
                Text {
                    text: qsTr("Positive: they owe you · Negative: you owe them")
                    color: theme.muted
                    font.pixelSize: Style.fs(11)
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }

            RowLayout {
                visible: ledger.hasSelection
                Layout.fillWidth: true
                spacing: 28

                ColumnLayout {
                    spacing: 3
                    Text {
                        text: qsTr("INITIAL")
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        font.bold: true
                        font.letterSpacing: 0.8
                    }
                    Money {
                        amount: pane.account.amount || 0
                        signed: true
                        font.pixelSize: Style.fs(17)
                    }
                }

                ColumnLayout {
                    spacing: 3
                    Text {
                        text: (pane.account.amount || 0) >= 0 ? qsTr("RECEIVED") : qsTr("PAID")
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        font.bold: true
                        font.letterSpacing: 0.8
                    }
                    Money {
                        amount: pane.account.amountPaid || 0
                        signed: true
                        font.pixelSize: Style.fs(17)
                    }
                }
            }

            DueLine {
                visible: ledger.hasSelection
                dueDate: pane.account.dueDate || ""
                days: pane.account.daysUntil === undefined ? 2147483647 : pane.account.daysUntil
                paid: pane.account.paid === true
                Layout.fillWidth: true
            }

            Rectangle {
                visible: ledger.hasSelection
                Layout.fillWidth: true
                implicitHeight: 1
                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.10)
            }

            ColumnLayout {
                visible: ledger.hasSelection
                Layout.fillWidth: true
                spacing: 6

                Text {
                    text: qsTr("NOTES")
                    color: theme.muted
                    font.pixelSize: Style.fs(11)
                    font.bold: true
                    font.letterSpacing: 0.8
                }
                Text {
                    text: pane.account.info && pane.account.info.length > 0
                          ? pane.account.info : qsTr("No notes.")
                    color: pane.account.info && pane.account.info.length > 0
                           ? theme.foreground : theme.muted
                    font.pixelSize: Style.fs(13)
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }

            Rectangle {
                visible: ledger.hasSelection
                Layout.fillWidth: true
                implicitHeight: 1
                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.10)
            }

            ColumnLayout {
                visible: ledger.hasSelection
                Layout.fillWidth: true
                spacing: 8

                AccentButton {
                    visible: ledger.hasSelection && pane.account.paid !== true
                    Layout.fillWidth: true
                    text: qsTr("Log a payment")
                    onClicked: pane.payRequested(pane.account.id)
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    FlatButton {
                        Layout.fillWidth: true
                        text: qsTr("Edit")
                        onClicked: pane.editRequested(pane.account.id)
                    }
                    FlatButton {
                        Layout.fillWidth: true
                        text: qsTr("Remind")
                        visible: pane.account.paid !== true && (pane.account.remaining || 0) > 0
                        onClicked: pane.remindRequested(pane.account.id)
                    }
                    FlatButton {
                        Layout.fillWidth: true
                        text: qsTr("Delete")
                        danger: true
                        onClicked: pane.deleteRequested(pane.account.id)
                    }
                }
            }

            Rectangle {
                visible: ledger.hasSelection
                Layout.fillWidth: true
                implicitHeight: 1
                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.10)
            }

            ColumnLayout {
                visible: ledger.hasSelection
                Layout.fillWidth: true
                Layout.bottomMargin: Style.dp(24)
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: qsTr("HISTORY")
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        font.bold: true
                        font.letterSpacing: 0.8
                        Layout.fillWidth: true
                    }
                    Text {
                        visible: (pane.account.payments || []).length > 0
                        text: {
                            var count = (pane.account.payments || []).length;
                            return count === 1 ? qsTr("1 payment") : qsTr("%1 payments").arg(count);
                        }
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                    }
                }

                Text {
                    visible: (pane.account.payments || []).length === 0
                    text: qsTr("No transactions yet.")
                    color: theme.muted
                    font.pixelSize: Style.fs(13)
                }

                Repeater {
                    model: pane.account.payments || []

                    delegate: ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Chip {
                                label: modelData.type === "accept" ? qsTr("RECEIVED") : qsTr("GIVEN")
                                tint: modelData.type === "accept" ? theme.green : theme.blue
                            }
                            Money {
                                amount: modelData.amount
                                font.pixelSize: Style.fs(14)
                                font.bold: true
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: modelData.date
                                color: theme.muted
                                font.pixelSize: Style.fs(13)
                            }
                            FlatButton {
                                visible: modelData.initial !== true
                                text: qsTr("Remove")
                                danger: true
                                implicitHeight: Style.dp(24)
                                leftPadding: 6
                                rightPadding: 6
                                font.pixelSize: Style.fs(12)
                                onClicked: pane.removePaymentRequested(pane.account.id, index)
                            }
                        }
                        Text {
                            text: modelData.desc || ""
                            color: theme.muted
                            font.pixelSize: Style.fs(12)
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            Item { Layout.fillHeight: true }
        }
    }
}
