import QtQuick
import QtQuick.Controls
import "Style.js" as Style

// Two-state choice button, used for "money received" versus "money given".
Button {
    id: control

    property bool active: false

    implicitHeight: Style.dp(34)
    leftPadding: 16
    rightPadding: 16
    font.pixelSize: Style.fs(14)
    font.bold: control.active

    contentItem: Text {
        text: control.text
        color: control.active ? theme.accentForeground : theme.foreground
        font: control.font
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        radius: Math.min(4, theme.radius)
        color: control.active ? theme.accent
             : control.hovered ? Qt.rgba(1, 1, 1, 0.07)
             : "transparent"
        border.width: control.active ? 0 : 1
        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.2)
    }
}
