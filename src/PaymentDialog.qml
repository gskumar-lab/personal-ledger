import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "format.js" as Fmt
import "Style.js" as Style

// Records a Khata transaction: either "gave" (You Gave) or "got" (You Got).
Dialog {
    id: dialog

    property string mode: "add"
    property string accountId
    property string entryId
    property string accountName
    property real currentBalance: 0
    property real previousDelta: 0
    property string payType: "got"
    property string errorText

    signal submitted(string mode, string id, string entryId, string type,
                     string amount, string date, string description)

    width: Math.min(Style.dp(560), Overlay.overlay ? Overlay.overlay.width - 48 : 560)
    height: Overlay.overlay ? Math.min(implicitHeight, Overlay.overlay.height - 48) : implicitHeight
    padding: Style.dp(24)
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    closePolicy: Popup.CloseOnEscape

    function entrySignedDelta(type, amount) {
        return type === "gave" ? amount : -amount;
    }

    function openFor(account, preferredType) {
        var remaining = Number(account.remaining || 0);
        mode = "add";
        accountId = account.id;
        entryId = "";
        accountName = account.name;
        currentBalance = remaining;
        previousDelta = 0;
        if (preferredType === "gave" || preferredType === "got")
            payType = preferredType;
        else
            payType = remaining > 0 ? "got" : "gave";
        amountField.text = "";
        dateField.text = Qt.formatDate(new Date(), "yyyy-MM-dd");
        descField.text = "";
        errorText = "";
        open();
    }

    function openEdit(account, entry) {
        var remaining = Number(account.remaining || 0);
        mode = "edit";
        accountId = account.id;
        entryId = entry.id;
        accountName = account.name;
        currentBalance = remaining;
        previousDelta = entrySignedDelta(entry.type, Number(entry.amount || 0));
        payType = entry.type === "gave" ? "gave" : "got";
        amountField.text = Fmt.plain(entry.amount || 0);
        dateField.text = entry.date || Qt.formatDate(new Date(), "yyyy-MM-dd");
        descField.text = entry.desc || "";
        errorText = "";
        open();
    }

    function rawTypedNumber() {
        var cleaned = amountField.text.replace(/[^0-9.\-]/g, "");
        if (cleaned.length === 0)
            return NaN;
        return Number(cleaned);
    }

    function typedAmount() {
        var value = rawTypedNumber();
        return isFinite(value) && value > 0 ? value : 0;
    }

    function baseBalance() {
        return currentBalance - previousDelta;
    }

    function projectedBalance() {
        return baseBalance() + entrySignedDelta(payType, typedAmount());
    }

    function settlesToZero() {
        return typedAmount() > 0 && Math.abs(projectedBalance()) < 0.005;
    }

    function flipsDirection() {
        var base = baseBalance();
        var after = projectedBalance();
        if (Math.abs(base) < 0.005 || Math.abs(after) < 0.005)
            return false;
        return (base > 0 && after < 0) || (base < 0 && after > 0);
    }

    onOpened: Qt.callLater(function() {
        amountField.forceActiveFocus();
        amountField.selectAll();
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
            spacing: 14

            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Text {
                    text: dialog.mode === "edit" ? qsTr("Edit entry")
                        : dialog.payType === "gave" ? qsTr("You Gave") : qsTr("You Got")
                    color: theme.foreground
                    font.pixelSize: Style.fs(20)
                    font.bold: true
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                Money {
                    amount: dialog.currentBalance
                    signed: true
                    font.pixelSize: Style.fs(16)
                }
            }

            Text {
                text: {
                    var bal = dialog.currentBalance;
                    if (Math.abs(bal) < 0.005)
                        return qsTr("%1 is settled (%2).").arg(dialog.accountName, Fmt.money(0, ledger.currency));
                    var formatted = Fmt.money(Math.abs(bal), ledger.currency);
                    return bal > 0
                        ? qsTr("%1 currently owes you %2").arg(dialog.accountName).arg(formatted)
                        : qsTr("You currently owe %1 %2").arg(dialog.accountName).arg(formatted);
                }
                color: Math.abs(dialog.currentBalance) < 0.005 ? theme.muted
                     : dialog.currentBalance > 0 ? theme.green : theme.red
                font.pixelSize: Style.fs(13)
                font.bold: true
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    ChoiceButton {
                        Layout.fillWidth: true
                        text: qsTr("− You Gave")
                        active: dialog.payType === "gave"
                        activeColor: theme.red
                        onClicked: dialog.payType = "gave"
                    }
                    ChoiceButton {
                        Layout.fillWidth: true
                        text: qsTr("+ You Got")
                        active: dialog.payType === "got"
                        activeColor: theme.green
                        onClicked: dialog.payType = "got"
                    }
                }

                Text {
                    text: dialog.payType === "gave"
                          ? qsTr("Money went out from you (lent more, or paid %1 back).").arg(dialog.accountName)
                          : qsTr("Money came in to you (%1 paid you, or you borrowed).").arg(dialog.accountName)
                    color: theme.muted
                    font.pixelSize: Style.fs(12)
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 5
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: qsTr("AMOUNT (%1)").arg(ledger.currency)
                            color: theme.muted
                            font.pixelSize: Style.fs(11)
                            font.bold: true
                            font.letterSpacing: 0.8
                            Layout.fillWidth: true
                        }
                        FlatButton {
                            visible: dialog.mode === "add" && Math.abs(dialog.currentBalance) >= 0.01
                            text: qsTr("Settle full balance")
                            implicitHeight: Style.dp(22)
                            leftPadding: 8
                            rightPadding: 8
                            font.pixelSize: Style.fs(11)
                            onClicked: {
                                dialog.payType = dialog.currentBalance > 0 ? "got" : "gave";
                                amountField.text = Fmt.plain(Math.abs(dialog.currentBalance));
                            }
                        }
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
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: qsTr("DATE")
                            color: theme.muted
                            font.pixelSize: Style.fs(11)
                            font.bold: true
                            font.letterSpacing: 0.8
                            Layout.fillWidth: true
                        }
                        FlatButton {
                            text: qsTr("Today")
                            implicitHeight: Style.dp(22)
                            leftPadding: 8
                            rightPadding: 8
                            font.pixelSize: Style.fs(11)
                            onClicked: dateField.text = Qt.formatDate(new Date(), "yyyy-MM-dd")
                        }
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
                    placeholderText: qsTr("UPI, cash, bank transfer, lunch split")
                    onAccepted: dialog.trySubmit()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: previewRow.implicitHeight + 16
                radius: Math.min(4, theme.radius)
                color: Style.borderTint(0.05)

                RowLayout {
                    id: previewRow
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 8
                    Text {
                        text: {
                            var after = dialog.projectedBalance();
                            if (Math.abs(after) < 0.005)
                                return qsTr("AFTER THIS · Account settled");
                            return after > 0 ? qsTr("AFTER THIS · They will owe you")
                                             : qsTr("AFTER THIS · You will owe them");
                        }
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        font.bold: true
                        font.letterSpacing: 0.6
                    }
                    Chip {
                        visible: dialog.settlesToZero()
                        label: qsTr("SETTLES")
                        tint: theme.green
                    }
                    Chip {
                        visible: dialog.flipsDirection()
                        label: qsTr("FLIPS WHO OWES")
                        tint: theme.yellow
                    }
                    Item { Layout.fillWidth: true }
                    Money {
                        amount: Math.abs(dialog.projectedBalance())
                        color: Math.abs(dialog.projectedBalance()) < 0.005 ? theme.green
                             : dialog.projectedBalance() > 0 ? theme.green : theme.red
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
                    text: dialog.mode === "edit" ? qsTr("Save changes")
                        : dialog.payType === "gave" ? qsTr("Save You Gave")
                                                    : qsTr("Save You Got")
                    onClicked: dialog.trySubmit()
                }
            }
        }
    }

    function trySubmit() {
        errorText = "";
        var raw = rawTypedNumber();
        if (isFinite(raw) && raw < 0) {
            errorText = qsTr("Enter a positive amount — choose You Gave or You Got above.");
            return;
        }
        submitted(mode, accountId, entryId, payType, amountField.text, dateField.text, descField.text);
    }
}
