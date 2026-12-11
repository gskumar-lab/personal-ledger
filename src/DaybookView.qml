import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "format.js" as Fmt
import "Style.js" as Style

// Chronological cross-contact activity timeline ("Daybook").
Item {
    id: root

    property string typeFilter: "all"
    property string rangeFilter: "all"
    property string tagFilter: ""
    property alias searchField: searchBox
    property alias listView: daybookList

    readonly property var daybookData: {
        // Re-evaluate whenever ledger data or currency changes.
        var _rev = ledger.accounts.revision;
        var _cur = ledger.currency;
        return ledger.daybook(typeFilter, rangeFilter, tagFilter, searchBox.text);
    }

    Connections {
        target: ledger
        function onTotalsChanged() {
            if (root.tagFilter.length === 0)
                return;
            var tags = ledger.availableTags || [];
            var needle = root.tagFilter.toLowerCase();
            for (var i = 0; i < tags.length; ++i) {
                if (tags[i].toLowerCase() === needle)
                    return;
            }
            root.tagFilter = "";
        }
    }

    signal openContactRequested(string accountId)
    signal editEntryRequested(string accountId, var entry)

    function clearFilters() {
        typeFilter = "all";
        rangeFilter = "all";
        tagFilter = "";
        searchBox.text = "";
        daybookList.forceActiveFocus();
    }

    function openSelectedEntry() {
        var idx = daybookList.currentIndex;
        var entries = daybookData.entries || [];
        if (idx < 0 || idx >= entries.length)
            return;
        var row = entries[idx];
        root.editEntryRequested(row.accountId, row.entry);
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Filter & range bar
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: filterCol.implicitHeight
            color: theme.background

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: Style.borderTint(0.08)
            }

            ColumnLayout {
                id: filterCol
                width: parent.width
                spacing: 0

                Flow {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    Layout.topMargin: 6
                    Layout.bottomMargin: 8
                    spacing: 10

                    RowLayout {
                        spacing: 4
                        height: Style.dp(36)

                        Repeater {
                            model: [
                                { key: "all", label: qsTr("All activity") },
                                { key: "gave", label: qsTr("You Gave") },
                                { key: "got", label: qsTr("You Got") }
                            ]

                            delegate: Item {
                                implicitWidth: typeText.implicitWidth + 22
                                implicitHeight: Style.dp(36)

                                Text {
                                    id: typeText
                                    anchors.centerIn: parent
                                    text: modelData.label
                                    color: root.typeFilter === modelData.key ? theme.foreground
                                         : modelData.key === "gave" ? theme.red
                                         : modelData.key === "got" ? theme.green
                                                                   : theme.muted
                                    font.pixelSize: Style.fs(14)
                                    font.bold: root.typeFilter === modelData.key
                                }

                                Rectangle {
                                    anchors.bottom: parent.bottom
                                    width: parent.width
                                    height: 2
                                    color: modelData.key === "gave" ? theme.red
                                         : modelData.key === "got" ? theme.green
                                                                   : theme.accent
                                    visible: root.typeFilter === modelData.key
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        root.typeFilter = modelData.key;
                                        daybookList.forceActiveFocus();
                                    }
                                }
                            }
                        }
                    }

                    RowLayout {
                        spacing: 4
                        height: Style.dp(36)

                        Repeater {
                            model: [
                                { key: "all", label: qsTr("All time") },
                                { key: "today", label: qsTr("Today") },
                                { key: "7d", label: qsTr("7d") },
                                { key: "30d", label: qsTr("30d") },
                                { key: "month", label: qsTr("This month") }
                            ]

                            delegate: Rectangle {
                                readonly property bool active: root.rangeFilter === modelData.key
                                implicitWidth: rangeLabel.implicitWidth + 16
                                implicitHeight: Style.dp(26)
                                radius: Math.min(4, theme.radius)
                                color: active ? theme.accent : Style.tint(0.04)
                                border.width: active ? 0 : 1
                                border.color: Style.borderTint(0.14)

                                Text {
                                    id: rangeLabel
                                    anchors.centerIn: parent
                                    text: modelData.label
                                    color: active ? theme.accentForeground : theme.muted
                                    font.pixelSize: Style.fs(12)
                                    font.bold: active
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        root.rangeFilter = modelData.key;
                                        daybookList.forceActiveFocus();
                                    }
                                }
                            }
                        }
                    }

                    Field {
                        id: searchBox
                        width: Math.min(230, Math.max(140, root.width * 0.22))
                        height: Style.dp(32)
                        placeholderText: qsTr("Search daybook  /")
                        Keys.onDownPressed: daybookList.forceActiveFocus()
                    }
                }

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
                        color: root.tagFilter === "" ? theme.accent : Style.tint(0.05)
                        border.width: root.tagFilter === "" ? 0 : 1
                        border.color: Style.borderTint(0.14)

                        Text {
                            id: allTagText
                            anchors.centerIn: parent
                            text: qsTr("All tags")
                            color: root.tagFilter === "" ? theme.accentForeground : theme.muted
                            font.pixelSize: Style.fs(11)
                            font.bold: root.tagFilter === ""
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                root.tagFilter = "";
                                daybookList.forceActiveFocus();
                            }
                        }
                    }

                    Repeater {
                        model: ledger.availableTags
                        delegate: Rectangle {
                            readonly property bool selected: root.tagFilter.toLowerCase() === modelData.toLowerCase()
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
                                    root.tagFilter = selected ? "" : modelData;
                                    daybookList.forceActiveFocus();
                                }
                            }
                        }
                    }
                }
            }
        }

        // Period summary bar
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: Style.dp(46)
            color: theme.darkerBackground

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
                spacing: 24

                Text {
                    text: {
                        var count = root.daybookData.count || 0;
                        return count === 1 ? qsTr("1 entry") : qsTr("%1 entries").arg(count);
                    }
                    color: theme.muted
                    font.pixelSize: Style.fs(12)
                    font.bold: true
                }

                Item { Layout.fillWidth: true }

                RowLayout {
                    spacing: 8
                    Text {
                        text: qsTr("YOU GAVE:")
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        font.bold: true
                        font.letterSpacing: 0.6
                    }
                    Money {
                        amount: root.daybookData.totalGave || 0
                        color: theme.red
                        font.pixelSize: Style.fs(14)
                        font.bold: true
                    }
                }

                RowLayout {
                    spacing: 8
                    Text {
                        text: qsTr("YOU GOT:")
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        font.bold: true
                        font.letterSpacing: 0.6
                    }
                    Money {
                        amount: root.daybookData.totalGot || 0
                        color: theme.green
                        font.pixelSize: Style.fs(14)
                        font.bold: true
                    }
                }

                RowLayout {
                    spacing: 8
                    Text {
                        text: qsTr("NET:")
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        font.bold: true
                        font.letterSpacing: 0.6
                    }
                    Money {
                        amount: root.daybookData.net || 0
                        signed: true
                        font.pixelSize: Style.fs(14)
                        font.bold: true
                    }
                }
            }
        }

        // Chronological entries list
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: daybookList
                anchors.fill: parent
                anchors.topMargin: 8
                anchors.bottomMargin: 8
                clip: true
                spacing: 4
                boundsBehavior: Flickable.StopAtBounds
                model: root.daybookData.entries || []
                currentIndex: 0
                onCountChanged: {
                    if (count === 0)
                        currentIndex = -1;
                    else if (currentIndex < 0 || currentIndex >= count)
                        currentIndex = 0;
                }

                ScrollBar.vertical: ScrollBar {}

                Keys.onDownPressed: {
                    if (count > 0)
                        currentIndex = Math.min(count - 1, currentIndex + 1);
                }
                Keys.onUpPressed: {
                    if (count > 0)
                        currentIndex = Math.max(0, currentIndex - 1);
                }
                Keys.onReturnPressed: root.openSelectedEntry()
                Keys.onEnterPressed: root.openSelectedEntry()
                Keys.onSpacePressed: root.openSelectedEntry()

                delegate: Item {
                    width: daybookList.width
                    height: Style.dp(68)

                    HoverHandler { id: rowHover }
                    readonly property bool isCurrent: index === daybookList.currentIndex

                    Rectangle {
                        anchors.fill: parent
                        anchors.leftMargin: 20
                        anchors.rightMargin: 20
                        anchors.topMargin: 2
                        anchors.bottomMargin: 2
                        radius: Math.min(6, theme.radius)
                        color: isCurrent
                               ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.12)
                               : rowHover.hovered ? Style.tint(0.04) : Style.tint(0.02)
                        border.width: 1
                        border.color: isCurrent ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                                : Style.borderTint(0.06)

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 14
                            anchors.rightMargin: 14
                            spacing: 14

                            Rectangle {
                                width: 4
                                height: parent.height - 18
                                radius: 2
                                color: modelData.type === "gave" ? theme.red : theme.green
                            }

                            ColumnLayout {
                                Layout.preferredWidth: Style.dp(106)
                                spacing: 2
                                Text {
                                    text: modelData.dateLabel
                                    color: theme.foreground
                                    font.pixelSize: Style.fs(13)
                                    font.bold: true
                                }
                                Text {
                                    visible: modelData.dateLabel !== modelData.date
                                    text: modelData.date
                                    color: theme.muted
                                    font.pixelSize: Style.fs(11)
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    Text {
                                        text: modelData.accountName
                                        color: theme.foreground
                                        font.pixelSize: Style.fs(15)
                                        font.bold: true
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        visible: (modelData.tagsText || "").length > 0
                                        text: modelData.tagsText
                                        color: theme.muted
                                        font.pixelSize: Style.fs(11)
                                        elide: Text.ElideRight
                                    }
                                }
                                Text {
                                    text: (modelData.desc || "").length > 0 ? modelData.desc : qsTr("No description")
                                    color: theme.muted
                                    font.pixelSize: Style.fs(12)
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }

                            Chip {
                                label: modelData.type === "gave" ? qsTr("YOU GAVE") : qsTr("YOU GOT")
                                tint: modelData.type === "gave" ? theme.red : theme.green
                            }

                            ColumnLayout {
                                Layout.preferredWidth: Style.dp(120)
                                spacing: 2
                                Money {
                                    amount: modelData.amount
                                    color: modelData.type === "gave" ? theme.red : theme.green
                                    font.pixelSize: Style.fs(15)
                                    font.bold: true
                                    Layout.alignment: Qt.AlignRight
                                }
                                Text {
                                    text: {
                                        var bal = modelData.runningBalance || 0;
                                        if (Math.abs(bal) < 0.005)
                                            return qsTr("Bal: %1").arg(Fmt.money(0, ledger.currency));
                                        var sign = bal > 0 ? "+" : "−";
                                        return qsTr("Bal: %1%2").arg(sign, Fmt.money(Math.abs(bal), ledger.currency));
                                    }
                                    color: theme.muted
                                    font.pixelSize: Style.fs(11)
                                    Layout.alignment: Qt.AlignRight
                                }
                            }

                            FlatButton {
                                visible: root.width >= 680
                                text: qsTr("Edit")
                                implicitHeight: Style.dp(26)
                                leftPadding: 10
                                rightPadding: 10
                                font.pixelSize: Style.fs(12)
                                onClicked: root.editEntryRequested(modelData.accountId, modelData.entry)
                            }

                            FlatButton {
                                visible: root.width >= 680
                                text: qsTr("Open")
                                implicitHeight: Style.dp(26)
                                leftPadding: 10
                                rightPadding: 10
                                font.pixelSize: Style.fs(12)
                                onClicked: root.openContactRequested(modelData.accountId)
                            }
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        z: -1
                        onClicked: {
                            daybookList.currentIndex = index;
                            daybookList.forceActiveFocus();
                        }
                        onDoubleClicked: {
                            daybookList.currentIndex = index;
                            root.editEntryRequested(modelData.accountId, modelData.entry);
                        }
                    }
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(420, parent.width - 80)
                spacing: 8
                visible: (root.daybookData.count || 0) === 0

                Text {
                    text: qsTr("No entries match")
                    color: theme.foreground
                    font.pixelSize: Style.fs(17)
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                    Layout.fillWidth: true
                }
                Text {
                    text: (searchBox.text.length > 0 || root.typeFilter !== "all"
                           || root.rangeFilter !== "all" || root.tagFilter.length > 0)
                          ? qsTr("Press Esc to clear filters and search.")
                          : qsTr("Add an account or record a transaction to see it here.")
                    color: theme.muted
                    font.pixelSize: Style.fs(13)
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }
        }
    }
}
