import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Every shortcut in one place. Keys are never translated; their labels are.
Rectangle {
    id: overlay

    visible: false
    color: Qt.rgba(0, 0, 0, 0.72)

    property var shortcuts: [
        ["?", qsTr("Show this help")],
        ["Space", qsTr("Log a payment")],
        ["A", qsTr("Add an account")],
        ["E", qsTr("Edit the selected account")],
        ["D", qsTr("Delete the selected account")],
        ["R", qsTr("Revert the latest payment")],
        ["W", qsTr("WhatsApp reminder")],
        ["M", qsTr("Reminders")],
        ["S", qsTr("Sort order")],
        ["/", qsTr("Search")],
        ["1 2 3", qsTr("Pending, settled, all")],
        ["G", qsTr("Git sync")],
        ["X", qsTr("Export CSV")],
        ["Ctrl+Z", qsTr("Undo")],
        ["Ctrl+Shift+Z", qsTr("Redo")],
        ["F5", qsTr("Reload the data file")],
        ["Q", qsTr("Quit")],
        ["Esc", qsTr("Close or clear")],
        ["↑ ↓", qsTr("Move through the list")]
    ]

    MouseArea {
        anchors.fill: parent
        onClicked: overlay.visible = false
    }

    Rectangle {
        id: panel
        width: Math.min(900, overlay.width - 80)
        anchors.centerIn: parent
        implicitHeight: layout.implicitHeight + 48
        color: theme.panel
        radius: Math.min(8, theme.radius)
        border.width: 1
        border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.4)

        MouseArea { anchors.fill: parent }

        ColumnLayout {
            id: layout
            anchors.fill: parent
            anchors.margins: 24
            spacing: 18

            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: qsTr("Keyboard shortcuts")
                    color: theme.foreground
                    font.pixelSize: 22
                    font.bold: true
                    Layout.fillWidth: true
                }
                Text {
                    text: qsTr("Press ? or Esc to close")
                    color: theme.muted
                    font.pixelSize: 12
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 3
                columnSpacing: 30
                rowSpacing: 11

                Repeater {
                    model: overlay.shortcuts
                    delegate: RowLayout {
                        spacing: 10
                        Rectangle {
                            implicitWidth: Math.max(52, keyText.implicitWidth + 16)
                            implicitHeight: 24
                            radius: Math.min(4, theme.radius)
                            color: Qt.rgba(theme.foreground.r, theme.foreground.g,
                                           theme.foreground.b, 0.07)
                            border.width: 1
                            border.color: Qt.rgba(theme.foreground.r, theme.foreground.g,
                                                  theme.foreground.b, 0.16)
                            Text {
                                id: keyText
                                anchors.centerIn: parent
                                text: modelData[0]
                                color: theme.accent
                                font.pixelSize: 11
                                font.bold: true
                                font.family: "monospace"
                            }
                        }
                        Text {
                            text: modelData[1]
                            color: theme.foreground
                            font.pixelSize: 12
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)
            }

            Text {
                text: qsTr("The ledger lives in %1 · every change is saved immediately and synced when a remote is set.")
                          .arg(ledger.dataFile)
                color: theme.muted
                font.pixelSize: 11
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
        }
    }
}
