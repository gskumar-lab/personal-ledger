import QtQuick
import QtQuick.Controls
import "Style.js" as Style

// Quiet button for secondary actions.
Button {
    id: control

    property bool danger: false
    property bool active: false

    flat: true
    implicitHeight: Style.dp(34)
    leftPadding: 14
    rightPadding: 14
    font.pixelSize: Style.fs(14)

    contentItem: Text {
        text: control.text
        color: !control.enabled ? theme.muted
             : control.danger ? theme.red
             : control.active ? theme.accent
             : theme.foreground
        font: control.font
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Math.min(4, theme.radius)
        color: control.pressed ? Qt.rgba(1, 1, 1, 0.10)
             : control.hovered ? Qt.rgba(1, 1, 1, 0.06)
             : "transparent"
        border.width: control.active ? 1 : 0
        border.color: theme.accent
    }
}
