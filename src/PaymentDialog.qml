import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "format.js" as Fmt
import "Style.js" as Style

// Logs money received or given. The preview shows the balance the account
// will have, and the backend settles the account when it reaches zero.
Dialog {
    id: dialog

    property string accountId
    property string accountName
    property real total: 0
    property real amountPaid: 0
    property string payType: "accept"
    property string errorText

    signal submitted(string id, string type, string amount, string date, string description)

    width: Math.min(Style.dp(540), Overlay.overlay ? Overlay.overlay.width - 48 : 540)
    padding: Style.dp(24)
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    closePolicy: Popup.CloseOnEscape

    function openFor(account) {
        var remaining = (account.remaining !== undefined)
                        ? account.remaining
                        : (account.amount - account.amountPaid);
        accountId = account.id;
        accountName = account.name;
        total = account.amount;
        amountPaid = account.amountPaid;
        payType = remaining < 0 ? "give" : "accept";
        amountField.text = "";
        dateField.text = Qt.formatDate(new Date(), "yyyy-MM-dd");
        descField.text = "";
        errorText = "";
        open();
    }

    function typedAmount() {
        var cleaned = amountField.text.replace(/[^0-9.\-]/g, "");
        var value = Number(cleaned);
        return isFinite(value) ? value : 0;
    }

    function projectedBalance() {
        var paid = payType === "accept" ? amountPaid + typedAmount() : amountPaid - typedAmount();
        return total - paid;
    }

    // The popup grabs focus itself when it opens; wait a beat so the amount
    // field wins and the first keystroke lands there.
    onOpened: Qt.callLater(function() { amountField.forceActiveFocus() })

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

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Text {
                text: qsTr("Log a payment")
                color: theme.foreground
                font.pixelSize: Style.fs(20)
                font.bold: true
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Money {
                amount: dialog.total - dialog.amountPaid
                signed: true
                font.pixelSize: Style.fs(16)
            }
        }

        Text {
            text: {
                var bal = dialog.total - dialog.amountPaid;
                var formatted = bal < 0
                    ? "−" + Fmt.money(Math.abs(bal), ledger.currency)
                    : Fmt.money(bal, ledger.currency);
                return qsTr("%1 · balance now %2").arg(dialog.accountName).arg(formatted);
            }
            color: theme.muted
            font.pixelSize: Style.fs(13)
            elide: Text.ElideRight
            Layout.fillWidth: true
        }

        RowLayout {
            spacing: 8
            ChoiceButton {
                text: qsTr("Money received")
                active: dialog.payType === "accept"
                onClicked: dialog.payType = "accept"
            }
            ChoiceButton {
                text: qsTr("Money given")
                active: dialog.payType === "give"
                onClicked: dialog.payType = "give"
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
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 5
                Text {
                    text: qsTr("DATE")
                    color: theme.muted
                    font.pixelSize: Style.fs(11)
                    font.bold: true
                    font.letterSpacing: 0.8
                }
                Field {
                    id: dateField
                    Layout.fillWidth: true
                    placeholderText: qsTr("YYYY-MM-DD")
                    onAccepted: dialog.trySubmit()
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5
            Text {
                text: qsTr("DESCRIPTION")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            Field {
                id: descField
                Layout.fillWidth: true
                placeholderText: qsTr("UPI, cash, bank transfer")
                onAccepted: dialog.trySubmit()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: Style.dp(38)
            radius: Math.min(4, theme.radius)
            color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05)
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                Text {
                    text: qsTr("BALANCE AFTER")
                    color: theme.muted
                    font.pixelSize: Style.fs(11)
                    font.bold: true
                    font.letterSpacing: 0.8
                }
                Item { Layout.fillWidth: true }
                Money {
                    amount: dialog.projectedBalance()
                    signed: true
                    font.pixelSize: Style.fs(16)
                    font.bold: true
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
                text: dialog.payType === "accept" ? qsTr("Log received") : qsTr("Log given")
                onClicked: dialog.trySubmit()
            }
        }
    }

    function trySubmit() {
        errorText = "";
        submitted(accountId, payType, amountField.text, dateField.text, descField.text);
    }
}
