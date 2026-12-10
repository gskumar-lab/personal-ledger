import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

// Drafts the same reminder message the TUI sends, opens wa.me in the browser,
// and keeps the number editable in case the notes hold none.
Dialog {
    id: dialog

    property string accountId
    property string accountName
    property string accountInfo
    property string message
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
        accountInfo = account.info;
        message = ledger.whatsappMessage(account.id);
        phoneField.text = account.phone;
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
        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)
    }

    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }

    contentItem: ColumnLayout {
        width: dialog.availableWidth
        spacing: 14

        Text {
            text: qsTr("WhatsApp reminder")
            color: theme.foreground
            font.pixelSize: Style.fs(20)
            font.bold: true
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        Text {
            text: qsTr("Send to %1").arg(dialog.accountName)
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
                placeholderText: qsTr("919876543210")
                inputMethodHints: Qt.ImhDigitsOnly
                onAccepted: dialog.send()
            }
            Text {
                text: qsTr("Country code first, digits only.")
                color: theme.muted
                font.pixelSize: Style.fs(11)
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5
            Text {
                text: qsTr("MESSAGE")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Style.dp(116)
                radius: Math.min(4, theme.radius)
                color: Qt.rgba(1, 1, 1, 0.04)
                border.width: 1
                border.color: Qt.rgba(theme.foreground.r, theme.foreground.g,
                                      theme.foreground.b, 0.12)
                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 10
                    clip: true
                    Text {
                        width: phoneField.width - 20
                        text: dialog.message
                        color: theme.foreground
                        font.pixelSize: Style.fs(13)
                        wrapMode: Text.Wrap
                    }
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
                text: qsTr("Open WhatsApp")
                onClicked: dialog.send()
            }
        }
    }

    function send() {
        errorText = "";
        var error = ledger.openWhatsapp(accountId, phoneField.text);
        if (error.length > 0) {
            errorText = error;
            return;
        }
        close();
    }
}
