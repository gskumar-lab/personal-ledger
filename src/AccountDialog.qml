import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "format.js" as Fmt
import "Style.js" as Style

// Add or edit a record. The backend validates, and its error comes back into
// this dialog so the typed values are never lost.
Dialog {
    id: dialog

    property string mode: "add"
    property string accountId
    property string direction: "receive"
    property string errorText

    signal submitted(string name, string amount, string dueDate, string info)

    width: Math.min(Style.dp(568), Overlay.overlay ? Overlay.overlay.width - 48 : 568)
    height: Overlay.overlay ? Math.min(implicitHeight, Overlay.overlay.height - 48) : implicitHeight
    padding: Style.dp(24)
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    closePolicy: Popup.CloseOnEscape

    function openAdd() {
        mode = "add";
        accountId = "";
        direction = "receive";
        nameField.text = "";
        amountField.text = "";
        dueField.text = Qt.formatDate(new Date(), "yyyy-MM-dd");
        notesField.text = "";
        errorText = "";
        open();
    }

    function openEdit(account) {
        mode = "edit";
        accountId = account.id;
        direction = (account.amount || 0) < 0 ? "give" : "receive";
        nameField.text = account.name;
        amountField.text = Fmt.plain(Math.abs(account.amount || 0));
        dueField.text = account.dueDate;
        notesField.text = account.info;
        errorText = "";
        open();
    }

    // The popup grabs focus itself when it opens, so the field has to ask for
    // it once that has settled or typing would go to the popup.
    onOpened: Qt.callLater(function() {
        nameField.forceActiveFocus();
        nameField.selectAll();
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
            text: dialog.mode === "edit" ? qsTr("Edit account") : qsTr("New account")
            color: theme.foreground
            font.pixelSize: Style.fs(20)
            font.bold: true
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5
            Text {
                text: qsTr("NAME")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            Field {
                id: nameField
                Layout.fillWidth: true
                placeholderText: qsTr("Person or account name")
                onAccepted: dialog.trySubmit()
            }
        }

        RowLayout {
            spacing: 8
            ChoiceButton {
                text: qsTr("To receive")
                active: dialog.direction === "receive"
                onClicked: dialog.direction = "receive"
            }
            ChoiceButton {
                text: qsTr("To give")
                active: dialog.direction === "give"
                onClicked: dialog.direction = "give"
            }
            Item { Layout.fillWidth: true }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 14

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 5
                Text {
                    text: qsTr("AMOUNT (%1)").arg(ledger.currency)
                    color: theme.muted
                    font.pixelSize: Style.fs(11)
                    font.bold: true
                    font.letterSpacing: 0.8
                }
                Field {
                    id: amountField
                    Layout.fillWidth: true
                    placeholderText: qsTr("500")
                    inputMethodHints: Qt.ImhFormattedNumbersOnly
                    onAccepted: dialog.trySubmit()
                }
                Text {
                    text: dialog.direction === "receive"
                          ? qsTr("They owe you this amount.")
                          : qsTr("You owe them this amount.")
                    color: theme.muted
                    font.pixelSize: Style.fs(11)
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 5
                Text {
                    text: qsTr("DUE DATE")
                    color: theme.muted
                    font.pixelSize: Style.fs(11)
                    font.bold: true
                    font.letterSpacing: 0.8
                }
                Field {
                    id: dueField
                    Layout.fillWidth: true
                    placeholderText: qsTr("YYYY-MM-DD")
                    onAccepted: dialog.trySubmit()
                }
                Text {
                    text: qsTr("Optional; reminders use this date.")
                    color: theme.muted
                    font.pixelSize: Style.fs(11)
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5
            Text {
                text: qsTr("NOTES")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            NotesField {
                id: notesField
                Layout.fillWidth: true
                Layout.preferredHeight: Style.dp(104)
                placeholderText: qsTr("Phone number, what it was for, anything to remember")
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
                text: dialog.mode === "edit" ? qsTr("Save changes") : qsTr("Add account")
                onClicked: dialog.trySubmit()
            }
        }
    }

    function signedAmountText() {
        var trimmed = amountField.text.trim();
        if (trimmed.length === 0)
            return "";
        if (trimmed.charAt(0) === "-" || trimmed.charAt(0) === "+")
            trimmed = trimmed.slice(1).trim();
        if (trimmed.length === 0)
            return amountField.text;
        return dialog.direction === "give" ? "-" + trimmed : trimmed;
    }

    function trySubmit() {
        errorText = "";
        submitted(nameField.text, signedAmountText(), dueField.text, notesField.text);
    }
}
