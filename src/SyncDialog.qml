import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

// The TUI's interactive git sync: commit, pull, resolve a data.json conflict
// by choosing a side, then push. Auto-sync runs the same steps silently after
// each change, and any conflict lands here for a decision.
Dialog {
    id: dialog

    width: Math.min(Style.dp(660), Overlay.overlay ? Overlay.overlay.width - 48 : 660)
    height: Overlay.overlay ? Math.min(implicitHeight, Overlay.overlay.height - 48) : implicitHeight
    padding: Style.dp(24)
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    closePolicy: Popup.CloseOnEscape

    function openDialog() {
        commitField.text = "";
        remoteEditor.editing = false;
        sync.refresh();
        remoteField.text = sync.remoteUrl;
        open();
    }

    function editRemote() {
        remoteField.text = sync.remoteUrl;
        remoteEditor.editing = true;
        remoteField.forceActiveFocus();
        remoteField.selectAll();
    }

    function cancelRemoteEdit() {
        remoteEditor.editing = false;
        remoteField.text = sync.remoteUrl;
    }

    function saveRemote() {
        const url = remoteField.text.trim();
        if (url === sync.remoteUrl) {
            remoteEditor.editing = false;
            return;
        }
        sync.addRemote(url);
        // addRemote refreshes the URL on success; keep the editor open on failure.
        if (sync.remoteUrl === url)
            remoteEditor.editing = false;
        else
            remoteField.forceActiveFocus();
    }

    background: Rectangle {
        color: theme.panel
        radius: Math.min(8, theme.radius)
        border.width: 1
        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)
    }

    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }

    contentItem: ScrollView {
        id: syncScroll
        implicitWidth: dialog.availableWidth
        implicitHeight: syncContent.implicitHeight
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            id: syncContent
            width: syncScroll.availableWidth
            spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text {
                text: qsTr("Git sync")
                color: theme.foreground
                font.pixelSize: Style.fs(20)
                font.bold: true
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Rectangle {
                width: 8
                height: 8
                radius: 4
                color: sync.syncing ? theme.yellow : sync.hasRemote ? theme.green : theme.muted
            }
            Text {
                text: sync.syncing ? qsTr("Syncing…")
                     : sync.statusText.length > 0 ? sync.statusText
                     : qsTr("Idle")
                color: theme.muted
                font.pixelSize: Style.fs(13)
                elide: Text.ElideRight
                Layout.maximumWidth: 260
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: autoSyncRow.implicitHeight + 20
            radius: Math.min(4, theme.radius)
            color: theme.darkerBackground
            border.width: 1
            border.color: Qt.rgba(theme.foreground.r, theme.foreground.g,
                                  theme.foreground.b, 0.10)

            RowLayout {
                id: autoSyncRow
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 8
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: qsTr("Sync automatically")
                        color: theme.foreground
                        font.pixelSize: Style.fs(14)
                        font.bold: true
                    }
                    Text {
                        text: qsTr("Commit and push after every change. Conflicts still open here.")
                        color: theme.muted
                        font.pixelSize: Style.fs(12)
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                }

                Switch {
                    id: autoSyncSwitch
                    objectName: "autoSyncSwitch"
                    checked: ledger.autoSync
                    onToggled: ledger.autoSync = checked
                }
            }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 16
            rowSpacing: 6

            Text {
                text: qsTr("FOLDER")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            Text {
                text: ledger.dataDirectory
                color: theme.foreground
                font.pixelSize: Style.fs(13)
                elide: Text.ElideMiddle
                Layout.fillWidth: true
            }

            Text {
                text: qsTr("BRANCH")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            Text {
                text: sync.branch
                color: theme.foreground
                font.pixelSize: Style.fs(13)
            }

            Text {
                text: qsTr("REMOTE")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text {
                    text: sync.hasRemote ? sync.remoteUrl : qsTr("Not configured")
                    color: sync.hasRemote ? theme.foreground : theme.yellow
                    font.pixelSize: Style.fs(13)
                    elide: Text.ElideMiddle
                    Layout.fillWidth: true
                }
                FlatButton {
                    objectName: "changeRemoteButton"
                    text: qsTr("Change")
                    visible: sync.hasRemote && !remoteEditor.editing
                    onClicked: dialog.editRemote()
                }
                FlatButton {
                    objectName: "removeRemoteButton"
                    text: qsTr("Remove")
                    danger: true
                    visible: sync.hasRemote
                    onClicked: {
                        dialog.cancelRemoteEdit();
                        sync.removeRemote();
                    }
                }
            }
        }

        RowLayout {
            id: remoteEditor
            Layout.fillWidth: true
            spacing: 8
            visible: !sync.hasRemote || editing
            property bool editing: false

            Field {
                id: remoteField
                objectName: "remoteField"
                Layout.fillWidth: true
                placeholderText: qsTr("https://github.com/you/ledger.git")
                onAccepted: dialog.saveRemote()
            }
            FlatButton {
                objectName: "saveRemoteButton"
                text: sync.hasRemote ? qsTr("Save") : qsTr("Set remote")
                onClicked: dialog.saveRemote()
            }
            FlatButton {
                objectName: "cancelRemoteButton"
                text: qsTr("Cancel")
                visible: sync.hasRemote
                onClicked: dialog.cancelRemoteEdit()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: sync.hasRemote
            Item { Layout.fillWidth: true }
            FlatButton {
                objectName: "useRemoteDataButton"
                text: qsTr("Use remote data")
                danger: true
                enabled: !sync.syncing && !sync.conflict
                onClicked: adoptConfirm.ask(
                    qsTr("Use remote data?"),
                    qsTr("Your local ledger and git history are replaced with the remote branch. "
                         + "A copy of the local data.json is kept in the data folder. "
                         + "This cannot be undone."),
                    qsTr("Use remote data"), true)
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5
            Text {
                text: qsTr("COMMIT MESSAGE")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            Field {
                id: commitField
                Layout.fillWidth: true
                placeholderText: qsTr("Leave empty for an automatic message")
                onAccepted: dialog.startSync()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            visible: sync.conflict
            implicitHeight: conflictLayout.implicitHeight + 24
            radius: Math.min(4, theme.radius)
            color: Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.10)
            border.width: 1
            border.color: Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.5)

            ColumnLayout {
                id: conflictLayout
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                Text {
                    text: qsTr("Merge conflict in data.json")
                    color: theme.red
                    font.pixelSize: Style.fs(14)
                    font.bold: true
                }
                Text {
                    text: qsTr("Choose the data to keep. The other side is replaced, so export a copy first if it matters.")
                    color: theme.foreground
                    font.pixelSize: Style.fs(13)
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                RowLayout {
                    spacing: 8
                    FlatButton {
                        text: qsTr("Keep local")
                        onClicked: sync.resolveConflict(0)
                    }
                    FlatButton {
                        text: qsTr("Keep remote")
                        onClicked: sync.resolveConflict(1)
                    }
                    FlatButton {
                        text: qsTr("Abort sync")
                        danger: true
                        onClicked: sync.resolveConflict(2)
                    }
                    Item { Layout.fillWidth: true }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5
            Text {
                text: qsTr("SYNC LOG")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Style.dp(150)
                radius: Math.min(4, theme.radius)
                color: theme.darkerBackground
                border.width: 1
                border.color: Qt.rgba(theme.foreground.r, theme.foreground.g,
                                      theme.foreground.b, 0.12)

                Flickable {
                    id: logFlick
                    anchors.fill: parent
                    anchors.margins: 10
                    clip: true
                    contentWidth: width
                    contentHeight: logText.implicitHeight
                    boundsBehavior: Flickable.StopAtBounds

                    Text {
                        id: logText
                        width: logFlick.width
                        text: sync.logText.length > 0 ? sync.logText : qsTr("Nothing to show yet.")
                        color: theme.muted
                        font.pixelSize: Style.fs(12)
                        font.family: "monospace"
                        wrapMode: Text.Wrap
                    }

                    onContentHeightChanged: {
                        if (contentHeight > height)
                            contentY = contentHeight - height;
                    }

                    ScrollBar.vertical: ScrollBar {}
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }
            FlatButton {
                text: qsTr("Close")
                onClicked: dialog.close()
            }
            AccentButton {
                text: sync.syncing ? qsTr("Syncing…") : qsTr("Sync now")
                enabled: !sync.syncing && !sync.conflict
                onClicked: dialog.startSync()
            }
        }
        }
    }

    function startSync() {
        sync.sync(commitField.text, sync.hasRemote ? "" : remoteField.text);
    }

    ConfirmDialog {
        id: adoptConfirm
        onConfirmed: sync.useRemoteData()
    }
}
