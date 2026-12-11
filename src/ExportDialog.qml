import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Dialog {
    id: dialog

    property string format: "csv"
    property string accountId: ""
    property string accountName: ""
    property string errorText
    property bool customPath: false

    width: Math.min(Style.dp(580), Overlay.overlay ? Overlay.overlay.width - 48 : 580)
    height: Overlay.overlay ? Math.min(implicitHeight, Overlay.overlay.height - 48) : implicitHeight
    padding: Style.dp(24)
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    closePolicy: Popup.CloseOnEscape

    function setFormat(nextFormat) {
        if (dialog.format === nextFormat)
            return;
        dialog.format = nextFormat;
        dialog.errorText = "";
        if (!dialog.customPath) {
            pathField.text = ledger.defaultExportPath(nextFormat, dialog.accountId);
        } else {
            var current = pathField.text.trim();
            if (current.length > 0) {
                var ext = (nextFormat === "pdf" || nextFormat === "account_pdf") ? ".pdf" : ".csv";
                pathField.text = current.replace(/\.(csv|pdf)$/i, "") + ext;
            }
        }
    }

    function openDialog() {
        dialog.accountId = "";
        dialog.accountName = "";
        dialog.format = "csv";
        dialog.customPath = false;
        pathField.text = ledger.defaultExportPath(dialog.format);
        errorText = "";
        open();
    }

    function openForAccount(account) {
        dialog.accountId = account.id;
        dialog.accountName = account.name;
        dialog.format = "account_pdf";
        dialog.customPath = false;
        pathField.text = ledger.defaultExportPath("account_pdf", account.id);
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
            dialog.customPath = true;
            pathField.text = path;
        }
    }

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
            text: dialog.format === "account_pdf"
                  ? qsTr("Export statement for %1").arg(dialog.accountName)
                  : qsTr("Export ledger")
            color: theme.foreground
            font.pixelSize: Style.fs(20)
            font.bold: true
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        Text {
            text: dialog.format === "account_pdf"
                ? qsTr("Passbook PDF statement with Total You Gave, Total You Got, and running balance.")
                : dialog.format === "pdf"
                    ? qsTr("Printable statement with totals, balances, and passbook history.")
                    : dialog.format === "payments"
                        ? qsTr("One row per transaction entry across all accounts, including running balance.")
                        : qsTr("One row per account, with Total You Gave, Total You Got, and Remaining.")
            color: theme.muted
            font.pixelSize: Style.fs(13)
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        ColumnLayout {
            visible: dialog.accountId.length === 0
            Layout.fillWidth: true
            spacing: 5
            Text {
                text: qsTr("FORMAT")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ChoiceButton {
                    Layout.fillWidth: true
                    text: qsTr("Summary CSV")
                    active: dialog.format === "csv"
                    onClicked: dialog.setFormat("csv")
                }
                ChoiceButton {
                    Layout.fillWidth: true
                    text: qsTr("Entries CSV")
                    active: dialog.format === "payments"
                    onClicked: dialog.setFormat("payments")
                }
                ChoiceButton {
                    Layout.fillWidth: true
                    text: qsTr("PDF Statement")
                    active: dialog.format === "pdf"
                    onClicked: dialog.setFormat("pdf")
                }
            }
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
                    placeholderText: (dialog.format === "pdf" || dialog.format === "account_pdf")
                        ? qsTr("/home/you/Documents/statement.pdf")
                        : dialog.format === "payments"
                            ? qsTr("/home/you/Documents/entries.csv")
                            : qsTr("/home/you/Documents/ledger.csv")
                    onTextEdited: dialog.customPath = true
                    onAccepted: dialog.save()
                }
                FlatButton {
                    text: qsTr("Browse…")
                    onClicked: ledger.chooseExportPath(dialog.format, dialog.accountId)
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
        var error = dialog.format === "account_pdf" ? ledger.exportAccountPdf(dialog.accountId, pathField.text)
                  : dialog.format === "pdf" ? ledger.exportPdf(pathField.text)
                  : dialog.format === "payments" ? ledger.exportPaymentsCsv(pathField.text)
                                                 : ledger.exportCsv(pathField.text);
        if (error.length > 0) {
            errorText = error;
            return;
        }
        ledger.setNotice(qsTr("Exported to %1").arg(pathField.text), "success");
        close();
    }
}
