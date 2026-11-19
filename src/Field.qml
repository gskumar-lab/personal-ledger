import QtQuick
import QtQuick.Controls.Basic
import "Style.js" as Style

// A text field with the app's own frame. The Basic style keeps the hint
// inside the field instead of floating it, which keeps dense forms readable.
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
        color: Qt.rgba(1, 1, 1, 0.04)
        radius: Math.min(4, theme.radius)
        border.width: 1
        border.color: control.activeFocus ? theme.accent
                                          : Qt.rgba(theme.foreground.r, theme.foreground.g,
                                                    theme.foreground.b, 0.18)
    }
}
