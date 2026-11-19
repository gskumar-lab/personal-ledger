import QtQuick
import QtQuick.Controls
import "Style.js" as Style

// The one filled button in a dialog or pane.
Button {
    id: control

    property bool danger: false

    implicitHeight: Style.dp(36)
    leftPadding: 18
    rightPadding: 18
    font.pixelSize: Style.fs(14)
    font.bold: true

    contentItem: Text {
        text: control.text
        color: theme.accentForeground
        font: control.font
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Math.min(4, theme.radius)
        color: control.danger ? theme.red : theme.accent
        opacity: control.enabled ? (control.pressed ? 0.78 : control.hovered ? 0.9 : 1) : 0.4
    }
}
