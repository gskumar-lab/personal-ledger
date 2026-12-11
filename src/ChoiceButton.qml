import QtQuick
import QtQuick.Controls
import "Style.js" as Style

Button {
    id: control

    property bool active: false
    property color activeColor: theme.accent

    readonly property color activeTextColor: {
        var lum = 0.2126 * activeColor.r + 0.7152 * activeColor.g + 0.0722 * activeColor.b;
        return lum > 0.36 ? "#111111" : "#ffffff";
    }

    implicitHeight: Style.dp(34)
    leftPadding: 16
    rightPadding: 16
    font.pixelSize: Style.fs(14)
    font.bold: control.active

    contentItem: Text {
        text: control.text
        color: control.active ? control.activeTextColor : theme.foreground
        font: control.font
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Math.min(4, theme.radius)
        color: control.active ? control.activeColor
             : control.hovered ? Style.tint(0.07)
             : "transparent"
        border.width: control.active ? 0 : 1
        border.color: Style.borderTint(0.20)
    }
}
