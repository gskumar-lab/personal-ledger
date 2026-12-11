import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

Dialog {
    id: dialog

    width: Math.min(Style.dp(540), Overlay.overlay ? Overlay.overlay.width - 48 : 540)
    height: Overlay.overlay ? Math.min(implicitHeight, Overlay.overlay.height - 48) : implicitHeight
    padding: Style.dp(24)
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    closePolicy: Popup.CloseOnEscape

    function openDialog() {
        customCurrencyField.text = settings.currency;
        open();
    }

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
            spacing: 16

        Text {
            text: qsTr("Settings")
            color: theme.foreground
            font.pixelSize: Style.fs(20)
            font.bold: true
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6
            Text {
                text: qsTr("CURRENCY SYMBOL")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: settings.currencyPresets
                    delegate: ChoiceButton {
                        text: modelData
                        active: settings.currency === modelData
                        leftPadding: 12
                        rightPadding: 12
                        onClicked: {
                            settings.currency = modelData;
                            customCurrencyField.text = modelData;
                        }
                    }
                }
                Field {
                    id: customCurrencyField
                    Layout.fillWidth: true
                    placeholderText: qsTr("Custom")
                    onAccepted: settings.currency = text
                    onEditingFinished: {
                        if (text.trim().length > 0)
                            settings.currency = text;
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6
            Text {
                text: qsTr("UPCOMING REMINDER WINDOW")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: [3, 7, 14, 30]
                    delegate: ChoiceButton {
                        Layout.fillWidth: true
                        text: qsTr("%1 days").arg(modelData)
                        active: settings.reminderDays === modelData
                        onClicked: settings.reminderDays = modelData
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6
            Text {
                text: qsTr("TEXT SIZE")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: settings.textSizes
                    delegate: ChoiceButton {
                        Layout.fillWidth: true
                        text: modelData + "%"
                        active: settings.textSize === modelData
                        onClicked: settings.textSize = modelData
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4
            Text {
                text: qsTr("DATA LOCATION")
                color: theme.muted
                font.pixelSize: Style.fs(11)
                font.bold: true
                font.letterSpacing: 0.8
            }
            Text {
                text: ledger.dataFile
                color: theme.foreground
                font.pixelSize: Style.fs(12)
                elide: Text.ElideMiddle
                Layout.fillWidth: true
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            AccentButton {
                text: qsTr("Done")
                onClicked: {
                    if (customCurrencyField.text.trim().length > 0)
                        settings.currency = customCurrencyField.text;
                    dialog.close();
                }
            }
        }
        }
    }
}
