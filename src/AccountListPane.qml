import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Item {
    id: root

    property alias listView: list
    property bool showDetailsShortcut: false

    signal primaryActivated()
    signal openDetailsRequested()

    ListView {
        id: list
        anchors.fill: parent
        anchors.topMargin: 8
        anchors.bottomMargin: 8
        clip: true
        model: ledger.accounts
        spacing: 2
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {}

        Keys.onDownPressed: ledger.selectRelative(1)
        Keys.onUpPressed: ledger.selectRelative(-1)
        Keys.onReturnPressed: root.primaryActivated()
        Keys.onEnterPressed: root.primaryActivated()

        delegate: Item {
            width: list.width
            height: Style.dp(72)

            HoverHandler { id: rowHover }

            Rectangle {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                anchors.topMargin: 2
                anchors.bottomMargin: 2
                radius: Math.min(6, theme.radius)
                color: model.id === ledger.selectedId
                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.13)
                       : rowHover.hovered ? Style.tint(0.04) : "transparent"

                Rectangle {
                    visible: model.id === ledger.selectedId
                    width: 3
                    height: parent.height - 18
                    radius: 2
                    anchors.left: parent.left
                    anchors.leftMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    color: model.paid ? theme.muted
                         : model.overdue ? theme.red
                         : model.dueSoon ? theme.yellow : theme.blue
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 16
                    spacing: 14

                    Rectangle {
                        width: 8
                        height: 8
                        radius: 4
                        Layout.alignment: Qt.AlignVCenter
                        color: model.paid ? theme.muted
                             : model.overdue ? theme.red
                             : model.dueSoon ? theme.yellow : theme.blue
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Text {
                                text: model.name
                                color: theme.foreground
                                font.pixelSize: Style.fs(15)
                                font.bold: true
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            Text {
                                visible: (model.tagsText || "").length > 0
                                text: model.tagsText
                                color: theme.muted
                                font.pixelSize: Style.fs(11)
                                elide: Text.ElideRight
                                Layout.maximumWidth: 140
                            }
                        }

                        DueLine {
                            dueDate: model.dueDate
                            days: model.daysUntil
                            paid: model.paid
                            Layout.fillWidth: true
                        }
                    }

                    ColumnLayout {
                        spacing: 3

                        Money {
                            amount: model.remaining
                            signed: true
                            font.pixelSize: Style.fs(16)
                            font.bold: true
                            Layout.alignment: Qt.AlignRight
                        }

                        Text {
                            text: model.paid ? qsTr("Settled") : qsTr("Pending")
                            color: theme.muted
                            font.pixelSize: Style.fs(11)
                            Layout.alignment: Qt.AlignRight
                        }
                    }

                    FlatButton {
                        visible: root.showDetailsShortcut && model.id === ledger.selectedId
                        text: qsTr("Details")
                        implicitHeight: Style.dp(26)
                        leftPadding: 10
                        rightPadding: 10
                        font.pixelSize: Style.fs(12)
                        onClicked: root.openDetailsRequested()
                    }
                }
            }

            MouseArea {
                anchors.fill: parent
                z: -1
                acceptedButtons: Qt.LeftButton
                onClicked: {
                    ledger.select(model.id);
                    list.forceActiveFocus();
                }
                onDoubleClicked: {
                    ledger.select(model.id);
                    if (root.showDetailsShortcut)
                        root.openDetailsRequested();
                    else
                        root.primaryActivated();
                }
            }
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(420, parent.width - 80)
        spacing: 8
        visible: ledger.accounts.count === 0

        Text {
            text: ledger.search.length > 0 ? qsTr("Nothing matches “%1”").arg(ledger.search)
                : ledger.tagFilter.length > 0 ? qsTr("No records tagged #%1").arg(ledger.tagFilter)
                                              : qsTr("No records here yet")
            color: theme.foreground
            font.pixelSize: Style.fs(17)
            font.bold: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        Text {
            text: (ledger.search.length > 0 || ledger.tagFilter.length > 0)
                  ? qsTr("Press Esc to clear filters and search.")
                  : ledger.filterMode === "paid"
                    ? qsTr("Accounts settle here when their balance reaches zero.")
                    : ledger.filterMode === "overdue"
                      ? qsTr("No overdue accounts.")
                      : qsTr("Press A or use the Add button to create one.")
            color: theme.muted
            font.pixelSize: Style.fs(13)
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
    }
}
