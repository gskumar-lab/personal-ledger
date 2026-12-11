import QtQuick
import QtQuick.Controls.Basic
import "Style.js" as Style

TextField {
    id: control

    implicitHeight: Style.dp(38)
    color: theme.foreground
    placeholderTextColor: theme.muted
    selectionColor: theme.accent
    selectedTextColor: theme.accentForeground
    font.pixelSize: Style.fs(15)
    leftPadding: 10
    rightPadding: 10
    selectByMouse: true

    background: Rectangle {
        color: Style.tint(0.04)
        radius: Math.min(4, theme.radius)
        border.width: 1
        border.color: control.activeFocus ? theme.accent : Style.borderTint(0.18)
    }
}
