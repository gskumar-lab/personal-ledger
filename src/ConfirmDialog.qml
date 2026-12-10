import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Style.js" as Style

// Shared confirmation step for deleting and removing, so a click or a key
// never destroys a record on its own.
Dialog {
    id: dialog

    property string heading
    property string message
    property string confirmLabel: qsTr("Confirm")
    property bool danger: false

    signal confirmed()

    width: Math.min(Style.dp(460), Overlay.overlay ? Overlay.overlay.width - 48 : 460)
    height: Overlay.overlay ? Math.min(implicitHeight, Overlay.overlay.height - 48) : implicitHeight
    padding: Style.dp(24)
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    closePolicy: Popup.CloseOnEscape

    function ask(newHeading, newMessage, newLabel, isDanger) {
        heading = newHeading;
        message = newMessage;
        confirmLabel = newLabel;
        danger = isDanger;
        open();
    }

    // Cancel is focused by default so a stray Return never confirms.
    onOpened: Qt.callLater(function() { cancelButton.forceActiveFocus() })

    background: Rectangle {
        color: theme.panel
        radius: Math.min(8, theme.radius)
        border.width: 1
        border.color: dialog.danger ? Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.5)
                                    : Qt.rgba(theme.foreground.r, theme.foreground.g,
                                              theme.foreground.b, 0.12)
    }

    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }

    contentItem: ColumnLayout {
        width: dialog.availableWidth
        spacing: 16

        Text {
            text: dialog.heading
            color: dialog.danger ? theme.red : theme.foreground
            font.pixelSize: Style.fs(19)
            font.bold: true
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        Text {
            text: dialog.message
            color: theme.foreground
            opacity: 0.85
            font.pixelSize: Style.fs(14)
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }
            FlatButton {
                id: cancelButton
                text: qsTr("Cancel")
                onClicked: dialog.close()
            }
            AccentButton {
                text: dialog.confirmLabel
                // A destructive confirmation is red, not the accent.
                danger: dialog.danger
                onClicked: {
                    dialog.close();
                    dialog.confirmed();
                }
            }
        }
    }
}
