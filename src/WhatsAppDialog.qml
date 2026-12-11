import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Dialog {
    id: dialog

    property string accountId
    property string accountName
    property string accountInfo
    property string errorText

    width: Math.min(Style.dp(560), Overlay.overlay ? Overlay.overlay.width - 48 : 560)
    height: Overlay.overlay ? Math.min(implicitHeight, Overlay.overlay.height - 48) : implicitHeight
    padding: Style.dp(24)
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    closePolicy: Popup.CloseOnEscape

    function openFor(account) {
        accountId = account.id;
        accountName = account.name;
        accountInfo = account.info || "";
        messageField.text = ledger.whatsappMessage(account.id);
        phoneField.text = account.phone || "";
        errorText = "";
        open();
    }

    onOpened: Qt.callLater(function() {
        phoneField.forceActiveFocus();
        phoneField.selectAll();
    })

    background: Rectangle {
        color: theme.panel
        radius: Math.min(8, theme.radius)
        border.width: 1
        border.color: Style.borderTint(0.12)
    }

    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }

    contentItem: ColumnLayout {
        width: dialog.availableWidth
        spacing: 14

        Text {
            text: qsTr("Send reminder")
            color: theme.foreground
            font.pixelSize: Style.fs(20)
            font.bold: true
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        Text {
            text: qsTr("To %1").arg(dialog.accountName)
            color: theme.muted
            font.pixelSize: Style.fs(13)
            elide: Text.ElideRight
            Layout.fillWidth: true
        }

        Text {
            visible: dialog.accountInfo.length > 0
            text: dialog.accountInfo
            color: theme.muted
            font.pixelSize: Style.fs(13)
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
            Layout.fillWidth: true
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5
            Text {
                text: qsTr("PHONE NUMBER")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            Field {
                id: phoneField
                Layout.fillWidth: true
                placeholderText: qsTr("Country code + digits, e.g. 919876543210")
                inputMethodHints: Qt.ImhDigitsOnly
                onAccepted: dialog.send()
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5
            Text {
                text: qsTr("MESSAGE (EDITABLE)")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            NotesField {
                id: messageField
                Layout.fillWidth: true
                Layout.preferredHeight: Style.dp(116)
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
            FlatButton {
                text: qsTr("Copy message")
                onClicked: {
                    var prevStart = messageField.selectionStart;
                    var prevEnd = messageField.selectionEnd;
                    messageField.selectAll();
                    messageField.copy();
                    messageField.select(prevStart, prevEnd);
                    ledger.setNotice(qsTr("Reminder message copied to clipboard."), "success");
                }
            }
            Item { Layout.fillWidth: true }
            FlatButton {
                text: qsTr("Cancel")
                onClicked: dialog.close()
            }
            AccentButton {
                text: qsTr("Open WhatsApp")
                onClicked: dialog.send()
            }
        }
    }

    function send() {
        errorText = "";
        var error = ledger.openWhatsapp(accountId, phoneField.text, messageField.text);
        if (error.length > 0) {
            errorText = error;
            return;
        }
        close();
    }
}
