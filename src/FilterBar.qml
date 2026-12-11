import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Rectangle {
    id: bar

    property alias searchField: search

    signal sortRequested()
    signal focusListRequested()
    signal textSizeChanged(int percent)

    function sortLabel() {
        if (ledger.sortMode === "remaining")
            return qsTr("Remaining");
        if (ledger.sortMode === "name")
            return qsTr("Name");
        if (ledger.sortMode === "newest")
            return qsTr("Newest");
        return qsTr("Due date");
    }

    function openSortMenu() {
        sortPopup.open();
    }

    function textSizeLabel(percent) {
        if (percent <= 85)
            return qsTr("Small");
        if (percent <= 100)
            return qsTr("Default");
        if (percent <= 115)
            return qsTr("Large");
        if (percent <= 130)
            return qsTr("Larger");
        return qsTr("Largest");
    }

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight
    color: theme.background

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Style.borderTint(0.08)
    }

    ColumnLayout {
        id: column
        width: parent.width
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 24
            Layout.rightMargin: 24
            implicitHeight: Style.dp(54)
            spacing: 4

            Repeater {
                model: [
                    { key: "receive", label: qsTr("To receive"), count: ledger.receiveCount },
                    { key: "give", label: qsTr("To give"), count: ledger.giveCount },
                    { key: "paid", label: qsTr("Settled"), count: ledger.paidCount },
                    { key: "all", label: qsTr("All"), count: ledger.pendingCount + ledger.paidCount },
                    { key: "overdue", label: qsTr("Overdue"), count: ledger.overdueCount }
                ]

                delegate: Item {
                    visible: modelData.key !== "overdue" || modelData.count > 0 || ledger.filterMode === "overdue"
                    implicitWidth: visible ? tabText.implicitWidth + 24 : 0
                    implicitHeight: Style.dp(54)

                    Text {
                        id: tabText
                        anchors.centerIn: parent
                        text: modelData.label + "  " + modelData.count
                        color: ledger.filterMode === modelData.key ? theme.foreground
                             : modelData.key === "overdue" ? theme.red
                                                           : theme.muted
                        font.pixelSize: Style.fs(14)
                        font.bold: ledger.filterMode === modelData.key
                    }

                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: 2
                        color: modelData.key === "overdue" ? theme.red : theme.accent
                        visible: ledger.filterMode === modelData.key
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            ledger.filterMode = modelData.key;
                            bar.focusListRequested();
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true }

            Field {
                id: search
                Layout.fillWidth: true
                Layout.minimumWidth: 90
                Layout.maximumWidth: 230
                implicitHeight: Style.dp(32)
                placeholderText: qsTr("Search  /")
                onTextEdited: ledger.search = text
                Keys.onDownPressed: {
                    ledger.selectRelative(1);
                    bar.focusListRequested();
                }
                Keys.onUpPressed: {
                    ledger.selectRelative(-1);
                    bar.focusListRequested();
                }
            }

            FlatButton {
                id: sortButton
                text: qsTr("Sort: %1").arg(bar.sortLabel())
                active: sortPopup.visible
                onClicked: sortPopup.open()

                Popup {
                    id: sortPopup
                    parent: sortButton
                    x: sortButton.width - width
                    y: sortButton.height + 6
                    width: 210
                    padding: 6

                    background: Rectangle {
                        color: theme.panel
                        radius: Math.min(6, theme.radius)
                        border.width: 1
                        border.color: Style.borderTint(0.16)
                    }

                    contentItem: ColumnLayout {
                        spacing: 2
                        Repeater {
                            model: [
                                { key: "due", label: qsTr("Due date") },
                                { key: "remaining", label: qsTr("Remaining") },
                                { key: "name", label: qsTr("Name (A–Z)") },
                                { key: "newest", label: qsTr("Newest") }
                            ]
                            delegate: FlatButton {
                                Layout.fillWidth: true
                                text: modelData.label
                                active: ledger.sortMode === modelData.key
                                onClicked: {
                                    ledger.sortMode = modelData.key;
                                    sortPopup.close();
                                    bar.focusListRequested();
                                }
                            }
                        }
                    }
                }
            }

            FlatButton {
                id: textSizeButton
                objectName: "textSizeButton"
                text: qsTr("Aa")
                active: textSizePopup.visible
                onClicked: textSizePopup.open()

                ToolTip.visible: hovered
                ToolTip.delay: 500
                ToolTip.text: qsTr("Text size")

                Popup {
                    id: textSizePopup
                    parent: textSizeButton
                    x: textSizeButton.width - width
                    y: textSizeButton.height + 6
                    width: Style.dp(236)
                    padding: 6

                    background: Rectangle {
                        color: theme.panel
                        radius: Math.min(6, theme.radius)
                        border.width: 1
                        border.color: Style.borderTint(0.16)
                    }

                    contentItem: ColumnLayout {
                        spacing: 2

                        Text {
                            text: qsTr("TEXT SIZE") + " · " + settings.textSize + "%"
                            color: theme.muted
                            font.pixelSize: Style.fs(11)
                            font.bold: true
                            font.letterSpacing: 0.8
                            Layout.leftMargin: 8
                            Layout.topMargin: 4
                            Layout.bottomMargin: 4
                        }

                        Repeater {
                            model: settings.textSizes
                            delegate: FlatButton {
                                Layout.fillWidth: true
                                text: bar.textSizeLabel(modelData)
                                active: settings.textSize === modelData
                                onClicked: {
                                    settings.textSize = modelData;
                                    bar.textSizeChanged(modelData);
                                    textSizePopup.close();
                                    bar.focusListRequested();
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.topMargin: 4
                            implicitHeight: 1
                            color: Style.borderTint(0.12)
                        }

                        Text {
                            text: qsTr("Ctrl + / Ctrl − to change · Ctrl 0 to reset")
                            color: theme.muted
                            font.pixelSize: Style.fs(11)
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                            Layout.leftMargin: 8
                            Layout.rightMargin: 8
                            Layout.topMargin: 4
                            Layout.bottomMargin: 2
                        }
                    }
                }
            }
        }

        // Tag filter bar when tags exist
        Flow {
            visible: ledger.availableTags.length > 0
            Layout.fillWidth: true
            Layout.leftMargin: 24
            Layout.rightMargin: 24
            Layout.bottomMargin: 8
            spacing: 6

            Text {
                text: qsTr("TAGS:")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.6
                height: Style.dp(22)
                verticalAlignment: Text.AlignVCenter
            }

            Rectangle {
                implicitWidth: allTagText.implicitWidth + 14
                implicitHeight: Style.dp(22)
                radius: Math.min(4, theme.radius)
                color: ledger.tagFilter === "" ? theme.accent : Style.tint(0.05)
                border.width: ledger.tagFilter === "" ? 0 : 1
                border.color: Style.borderTint(0.14)

                Text {
                    id: allTagText
                    anchors.centerIn: parent
                    text: qsTr("All tags")
                    color: ledger.tagFilter === "" ? theme.accentForeground : theme.muted
                    font.pixelSize: Style.fs(11)
                    font.bold: ledger.tagFilter === ""
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        ledger.tagFilter = "";
                        bar.focusListRequested();
                    }
                }
            }

            Repeater {
                model: ledger.availableTags
                delegate: Rectangle {
                    readonly property bool selected: ledger.tagFilter.toLowerCase() === modelData.toLowerCase()
                    implicitWidth: tText.implicitWidth + 14
                    implicitHeight: Style.dp(22)
                    radius: Math.min(4, theme.radius)
                    color: selected ? theme.accent : Style.tint(0.05)
                    border.width: selected ? 0 : 1
                    border.color: Style.borderTint(0.14)

                    Text {
                        id: tText
                        anchors.centerIn: parent
                        text: "#" + modelData
                        color: selected ? theme.accentForeground : theme.foreground
                        font.pixelSize: Style.fs(11)
                        font.bold: selected
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            ledger.tagFilter = selected ? "" : modelData;
                            bar.focusListRequested();
                        }
                    }
                }
            }
        }
    }
}
