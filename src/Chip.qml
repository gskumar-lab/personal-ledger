import QtQuick
import "Style.js" as Style

// Small uppercase tag, tinted by whatever it marks.
Rectangle {
    id: chip

    property string label
    property color tint: theme.muted

    implicitWidth: textItem.implicitWidth + 14
    implicitHeight: Style.dp(20)
    radius: Math.min(4, theme.radius)
    color: Qt.rgba(tint.r, tint.g, tint.b, 0.16)
    border.width: 1
    border.color: Qt.rgba(tint.r, tint.g, tint.b, 0.45)

    Text {
        id: textItem
        anchors.centerIn: parent
        text: chip.label
        color: chip.tint
        font.pixelSize: Style.fs(11)
        font.bold: true
        font.letterSpacing: 0.6
    }
}
