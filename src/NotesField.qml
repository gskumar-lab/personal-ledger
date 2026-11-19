import QtQuick
import QtQuick.Controls.Basic
import "Style.js" as Style

// Multi-line notes, with the same frame as Field.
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
        color: Qt.rgba(1, 1, 1, 0.04)
        radius: Math.min(4, theme.radius)
        border.width: 1
        border.color: control.activeFocus ? theme.accent
                                          : Qt.rgba(theme.foreground.r, theme.foreground.g,
                                                    theme.foreground.b, 0.18)
    }
}
