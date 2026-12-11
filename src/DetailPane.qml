import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "format.js" as Fmt
import "Style.js" as Style

Rectangle {
    id: pane

    property var account: ledger.selected
    property bool showCloseButton: false

    signal closeRequested()
    signal gaveRequested(string id)
    signal gotRequested(string id)
    signal editRequested(string id)
    signal deleteRequested(string id)
    signal statementRequested(string id)
    signal editEntryRequested(string id, var entry)
    signal removeEntryRequested(string id, var entry)
    signal remindRequested(string id)
    signal tagClicked(string tag)

    color: theme.darkerBackground

    Rectangle {
        width: 1
        height: parent.height
        color: Style.borderTint(0.08)
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            x: 24
            y: 18
            width: scroll.availableWidth - 48
            spacing: 12

            Text {
                visible: !ledger.hasSelection
                text: qsTr("Select a record to see its balance, notes, and passbook.")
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
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: pane.account.name || ""
                                color: theme.foreground
                                font.pixelSize: Style.fs(22)
                                font.bold: true
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                            }
                            FlatButton {
                                visible: pane.showCloseButton
                                text: qsTr("Close")
                                onClicked: pane.closeRequested()
                            }
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 6
                            Chip {
                                label: pane.account.paid ? qsTr("SETTLED") : qsTr("PENDING")
                                tint: pane.account.paid ? theme.green : theme.blue
                            }
                            Chip {
                                visible: !pane.account.paid && pane.account.overdue === true
                                label: qsTr("OVERDUE")
                                tint: theme.red
                            }
                            Chip {
                                visible: !pane.account.paid && pane.account.dueSoon === true
                                label: qsTr("DUE SOON")
                                tint: theme.yellow
                            }
                            Repeater {
                                model: pane.account.tags || []
                                delegate: Rectangle {
                                    implicitWidth: tagText.implicitWidth + 14
                                    implicitHeight: Style.dp(20)
                                    radius: Math.min(4, theme.radius)
                                    color: tagMouse.containsMouse ? Style.tint(0.10) : Style.tint(0.05)
                                    border.width: 1
                                    border.color: Style.borderTint(0.18)

                                    Text {
                                        id: tagText
                                        anchors.centerIn: parent
                                        text: "#" + modelData
                                        color: theme.muted
                                        font.pixelSize: Style.fs(11)
                                    }

                                    MouseArea {
                                        id: tagMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        onClicked: pane.tagClicked(modelData)
                                    }
                                }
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
                    text: {
                        var rem = pane.account.remaining || 0;
                        if (Math.abs(rem) < 0.005)
                            return qsTr("Settled — nothing owed either way");
                        return rem > 0 ? qsTr("They owe you this amount")
                                       : qsTr("You owe them this amount");
                    }
                    color: {
                        var rem = pane.account.remaining || 0;
                        if (Math.abs(rem) < 0.005)
                            return theme.muted;
                        return rem > 0 ? theme.green : theme.red;
                    }
                    font.pixelSize: Style.fs(12)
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
                        text: qsTr("TOTAL YOU GAVE")
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        font.bold: true
                        font.letterSpacing: 0.8
                    }
                    Money {
                        amount: pane.account.totalGave || 0
                        color: theme.red
                        font.pixelSize: Style.fs(17)
                        font.bold: true
                    }
                }

                ColumnLayout {
                    spacing: 3
                    Text {
                        text: qsTr("TOTAL YOU GOT")
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        font.bold: true
                        font.letterSpacing: 0.8
                    }
                    Money {
                        amount: pane.account.totalGot || 0
                        color: theme.green
                        font.pixelSize: Style.fs(17)
                        font.bold: true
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

            Text {
                visible: ledger.hasSelection && (pane.account.phone || "").length > 0
                text: qsTr("Phone: %1").arg(pane.account.phone || "")
                color: theme.muted
                font.pixelSize: Style.fs(13)
                Layout.fillWidth: true
            }

            Rectangle {
                visible: ledger.hasSelection
                Layout.fillWidth: true
                implicitHeight: 1
                color: Style.borderTint(0.10)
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
                color: Style.borderTint(0.10)
            }

            ColumnLayout {
                visible: ledger.hasSelection
                Layout.fillWidth: true
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    ChoiceButton {
                        Layout.fillWidth: true
                        text: qsTr("− You Gave")
                        active: true
                        activeColor: theme.red
                        onClicked: pane.gaveRequested(pane.account.id)
                    }
                    ChoiceButton {
                        Layout.fillWidth: true
                        text: qsTr("+ You Got")
                        active: true
                        activeColor: theme.green
                        onClicked: pane.gotRequested(pane.account.id)
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    FlatButton {
                        Layout.fillWidth: true
                        text: qsTr("Edit")
                        leftPadding: 8
                        rightPadding: 8
                        onClicked: pane.editRequested(pane.account.id)
                    }
                    FlatButton {
                        Layout.fillWidth: true
                        text: qsTr("Remind")
                        visible: pane.account.paid !== true && (pane.account.remaining || 0) > 0
                        leftPadding: 8
                        rightPadding: 8
                        onClicked: pane.remindRequested(pane.account.id)
                    }
                    FlatButton {
                        Layout.fillWidth: true
                        text: qsTr("Statement")
                        leftPadding: 8
                        rightPadding: 8
                        onClicked: pane.statementRequested(pane.account.id)
                    }
                    FlatButton {
                        Layout.fillWidth: true
                        text: qsTr("Delete")
                        danger: true
                        leftPadding: 8
                        rightPadding: 8
                        onClicked: pane.deleteRequested(pane.account.id)
                    }
                }
            }

            Rectangle {
                visible: ledger.hasSelection
                Layout.fillWidth: true
                implicitHeight: 1
                color: Style.borderTint(0.10)
            }

            ColumnLayout {
                visible: ledger.hasSelection
                Layout.fillWidth: true
                Layout.bottomMargin: Style.dp(24)
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: qsTr("PASSBOOK")
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        font.bold: true
                        font.letterSpacing: 0.8
                        Layout.fillWidth: true
                    }
                    Text {
                        visible: (pane.account.entries || []).length > 0
                        text: {
                            var count = (pane.account.entries || []).length;
                            return count === 1 ? qsTr("1 entry") : qsTr("%1 entries").arg(count);
                        }
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                    }
                }

                Text {
                    visible: (pane.account.entries || []).length === 0
                    text: qsTr("No transactions yet.")
                    color: theme.muted
                    font.pixelSize: Style.fs(13)
                }

                Repeater {
                    model: pane.account.entries || []

                    delegate: Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: entryCol.implicitHeight + 14
                        radius: Math.min(4, theme.radius)
                        color: Style.tint(0.03)
                        border.width: 1
                        border.color: Style.borderTint(0.08)

                        ColumnLayout {
                            id: entryCol
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 4

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Chip {
                                    label: modelData.type === "gave" ? qsTr("YOU GAVE") : qsTr("YOU GOT")
                                    tint: modelData.type === "gave" ? theme.red : theme.green
                                }
                                Money {
                                    amount: modelData.amount
                                    color: modelData.type === "gave" ? theme.red : theme.green
                                    font.pixelSize: Style.fs(14)
                                    font.bold: true
                                }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: modelData.date
                                    color: theme.muted
                                    font.pixelSize: Style.fs(12)
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Text {
                                    text: {
                                        var bal = modelData.runningBalance || 0;
                                        if (Math.abs(bal) < 0.005)
                                            return qsTr("Bal: %1 (Settled)").arg(Fmt.money(0, ledger.currency));
                                        var sign = bal > 0 ? "+" : "−";
                                        return qsTr("Bal: %1%2").arg(sign, Fmt.money(Math.abs(bal), ledger.currency));
                                    }
                                    color: {
                                        var bal = modelData.runningBalance || 0;
                                        if (Math.abs(bal) < 0.005)
                                            return theme.muted;
                                        return bal > 0 ? theme.green : theme.red;
                                    }
                                    font.pixelSize: Style.fs(11)
                                    font.bold: true
                                    Layout.fillWidth: true
                                }
                                FlatButton {
                                    text: qsTr("Edit")
                                    implicitHeight: Style.dp(22)
                                    leftPadding: 6
                                    rightPadding: 6
                                    font.pixelSize: Style.fs(11)
                                    onClicked: pane.editEntryRequested(pane.account.id, modelData)
                                }
                                FlatButton {
                                    visible: (pane.account.entries || []).length > 1
                                    text: qsTr("Remove")
                                    danger: true
                                    implicitHeight: Style.dp(22)
                                    leftPadding: 6
                                    rightPadding: 6
                                    font.pixelSize: Style.fs(11)
                                    onClicked: pane.removeEntryRequested(pane.account.id, modelData)
                                }
                            }

                            Text {
                                visible: (modelData.desc || "").length > 0
                                text: modelData.desc || ""
                                color: theme.muted
                                font.pixelSize: Style.fs(12)
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                            }
                        }
                    }
                }
            }

            Item { Layout.fillHeight: true }
        }
    }
}
