import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "format.js" as Fmt
import "Style.js" as Style

Dialog {
    id: dialog

    property string mode: "add"
    property string accountId
    property string direction: "receive"
    property bool canEditAmount: true
    property string errorText

    signal submitted(string name, string amount, string dueDate, string info, string phone, string tagsText)

    width: Math.min(Style.dp(580), Overlay.overlay ? Overlay.overlay.width - 48 : 580)
    height: Overlay.overlay ? Math.min(implicitHeight, Overlay.overlay.height - 48) : implicitHeight
    padding: Style.dp(24)
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    closePolicy: Popup.CloseOnEscape

    function dateOffset(days) {
        var d = new Date();
        d.setDate(d.getDate() + days);
        return Qt.formatDate(d, "yyyy-MM-dd");
    }

    function openAdd() {
        mode = "add";
        accountId = "";
        direction = "receive";
        canEditAmount = true;
        nameField.text = "";
        amountField.text = "";
        dueField.text = "";
        phoneField.text = "";
        tagsField.text = "";
        notesField.text = "";
        errorText = "";
        open();
    }

    function openEdit(account) {
        mode = "edit";
        accountId = account.id;
        var entries = account.entries || [];
        canEditAmount = entries.length === 1;
        direction = (entries.length > 0 && entries[0].type === "got") ? "give" : "receive";
        nameField.text = account.name || "";
        amountField.text = canEditAmount ? Fmt.plain(entries[0].amount || 0) : "";
        dueField.text = account.dueDate || "";
        phoneField.text = account.rawPhone || account.phone || "";
        tagsField.text = account.tagsText || "";
        notesField.text = account.info || "";
        errorText = "";
        open();
    }

    onOpened: Qt.callLater(function() {
        nameField.forceActiveFocus();
        nameField.selectAll();
    })

    background: Rectangle {
        color: theme.panel
        radius: Math.min(8, theme.radius)
        border.width: 1
        border.color: Style.borderTint(0.12)
    }

    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }

    contentItem: ScrollView {
        id: scroll
        implicitWidth: dialog.availableWidth
        implicitHeight: formLayout.implicitHeight
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            id: formLayout
            width: scroll.availableWidth
            spacing: 12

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
                visible: dialog.canEditAmount
                spacing: 8
                ChoiceButton {
                    Layout.fillWidth: true
                    text: qsTr("You Gave (They owe you)")
                    active: dialog.direction === "receive"
                    activeColor: theme.red
                    onClicked: dialog.direction = "receive"
                }
                ChoiceButton {
                    Layout.fillWidth: true
                    text: qsTr("You Got (You owe them)")
                    active: dialog.direction === "give"
                    activeColor: theme.green
                    onClicked: dialog.direction = "give"
                }
            }

            Text {
                visible: dialog.mode === "edit" && !dialog.canEditAmount
                text: qsTr("This account has multiple entries. Edit individual transactions in History.")
                color: theme.muted
                font.pixelSize: Style.fs(12)
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                ColumnLayout {
                    visible: dialog.canEditAmount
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
                              ? qsTr("Money left you — they need to pay you back.")
                              : qsTr("Money came to you — you need to pay them back.")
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
                        text: qsTr("DUE DATE (OPTIONAL)")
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
                    RowLayout {
                        spacing: 4
                        FlatButton {
                            text: qsTr("Today")
                            implicitHeight: Style.dp(24)
                            leftPadding: 8
                            rightPadding: 8
                            font.pixelSize: Style.fs(11)
                            onClicked: dueField.text = dialog.dateOffset(0)
                        }
                        FlatButton {
                            text: qsTr("+7d")
                            implicitHeight: Style.dp(24)
                            leftPadding: 8
                            rightPadding: 8
                            font.pixelSize: Style.fs(11)
                            onClicked: dueField.text = dialog.dateOffset(7)
                        }
                        FlatButton {
                            text: qsTr("+30d")
                            implicitHeight: Style.dp(24)
                            leftPadding: 8
                            rightPadding: 8
                            font.pixelSize: Style.fs(11)
                            onClicked: dueField.text = dialog.dateOffset(30)
                        }
                        FlatButton {
                            visible: dueField.text.length > 0
                            text: qsTr("Clear")
                            implicitHeight: Style.dp(24)
                            leftPadding: 8
                            rightPadding: 8
                            font.pixelSize: Style.fs(11)
                            onClicked: dueField.text = ""
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 5
                    Text {
                        text: qsTr("PHONE (OPTIONAL)")
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        font.bold: true
                        font.letterSpacing: 0.8
                    }
                    Field {
                        id: phoneField
                        Layout.fillWidth: true
                        placeholderText: qsTr("e.g. 919876543210")
                        inputMethodHints: Qt.ImhDialableCharactersOnly
                        onAccepted: dialog.trySubmit()
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 5
                    Text {
                        text: qsTr("TAGS (OPTIONAL)")
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        font.bold: true
                        font.letterSpacing: 0.8
                    }
                    Field {
                        id: tagsField
                        Layout.fillWidth: true
                        placeholderText: qsTr("rent, family, work")
                        onAccepted: dialog.trySubmit()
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
                    Layout.preferredHeight: Style.dp(88)
                    placeholderText: qsTr("What it was for, anything to remember")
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
    }

    function signedAmountText() {
        if (!dialog.canEditAmount)
            return "";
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
        submitted(nameField.text, signedAmountText(), dueField.text, notesField.text,
                  phoneField.text, tagsField.text);
    }
}
