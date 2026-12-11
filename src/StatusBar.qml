import QtQuick
import QtQuick.Layouts
import "Style.js" as Style

Rectangle {
    id: statusBar

    function noticeColor() {
        if (ledger.noticeKind === "error")
            return theme.red;
        if (ledger.noticeKind === "success")
            return theme.green;
        return theme.muted;
    }

    Layout.fillWidth: true
    implicitHeight: Style.dp(36)
    color: theme.darkerBackground

    Rectangle {
        anchors.top: parent.top
        width: parent.width
        height: 1
        color: Style.borderTint(0.08)
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 24
        anchors.rightMargin: 24
        spacing: 10

        Text {
            text: ledger.notice
            color: statusBar.noticeColor()
            font.pixelSize: Style.fs(12)
            elide: Text.ElideRight
            Layout.fillWidth: true
            Layout.minimumWidth: 80
        }

        FlatButton {
            visible: ledger.canUndo && ledger.notice.length > 0
            text: qsTr("Undo")
            implicitHeight: Style.dp(24)
            leftPadding: 8
            rightPadding: 8
            font.pixelSize: Style.fs(11)
            onClicked: ledger.undo()
        }

        Text {
            text: qsTr("Space entry · R remove · A add · E edit · D delete · M reminders · G sync · , settings · ? shortcuts")
            color: theme.muted
            font.pixelSize: Style.fs(11)
            elide: Text.ElideRight
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.maximumWidth: 660
            horizontalAlignment: Text.AlignRight
        }
    }
}
