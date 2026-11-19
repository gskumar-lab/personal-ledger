import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

// Export asks the portal for a location, but keeps a plain path field so the
// CSV can still be written when no portal is running.
Dialog {
    id: dialog

    property string errorText

    width: Math.min(Style.dp(560), Overlay.overlay.width - 48)
    padding: Style.dp(24)
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    closePolicy: Popup.CloseOnEscape

    signal nothing()

    function openDialog() {
        pathField.text = ledger.defaultExportPath();
        errorText = "";
        open();
    }

    onOpened: Qt.callLater(function() {
        pathField.forceActiveFocus();
        pathField.selectAll();
    })

    Connections {
        target: ledger
        function onExportPathChosen(path) {
            pathField.text = path;
        }
    }

    background: Rectangle {
        color: theme.panel
        radius: Math.min(8, theme.radius)
        border.width: 1
        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)
    }

    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }

    contentItem: ColumnLayout {
        width: dialog.availableWidth
        spacing: 14

        Text {
            text: qsTr("Export to CSV")
            color: theme.foreground
            font.pixelSize: Style.fs(20)
            font.bold: true
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        Text {
            text: qsTr("One row per record, with its payments summarized in the totals.")
            color: theme.muted
            font.pixelSize: Style.fs(13)
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5
            Text {
                text: qsTr("FILE")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Field {
                    id: pathField
                    Layout.fillWidth: true
                    placeholderText: qsTr("/home/you/ledger.csv")
                    onAccepted: dialog.save()
                }
                FlatButton {
                    text: qsTr("Browse…")
                    onClicked: ledger.chooseExportPath()
                }
            }
        }

        Text {
            visible: dialog.errorText.length > 0
            text: dialog.errorText
            color: theme.red
            font.pixelSize: Style.fs(13)
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }
            FlatButton {
                text: qsTr("Cancel")
                onClicked: dialog.close()
            }
            AccentButton {
                text: qsTr("Export")
                onClicked: dialog.save()
            }
        }
    }

    function save() {
        errorText = "";
        var error = ledger.exportCsv(pathField.text);
        if (error.length > 0) {
            errorText = error;
            return;
        }
        ledger.setNotice(qsTr("Exported to %1").arg(pathField.text), "success");
        close();
    }
}
