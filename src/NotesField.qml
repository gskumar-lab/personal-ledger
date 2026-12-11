import QtQuick
import QtQuick.Controls.Basic
import "Style.js" as Style

TextArea {
    id: control

    color: theme.foreground
    placeholderTextColor: theme.muted
    selectionColor: theme.accent
    selectedTextColor: theme.accentForeground
    font.pixelSize: Style.fs(15)
    wrapMode: TextArea.Wrap
    padding: 10
    selectByMouse: true

    background: Rectangle {
        color: Style.tint(0.04)
        radius: Math.min(4, theme.radius)
        border.width: 1
        border.color: control.activeFocus ? theme.accent : Style.borderTint(0.18)
    }
}
