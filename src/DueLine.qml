import QtQuick
import QtQuick.Layouts
import "Style.js" as Style

// The due date and its distance from today, colored by urgency. It is used in
// the list row and again in the detail pane so both always agree.
RowLayout {
    id: dueLine

    property string dueDate
    property int days: 2147483647
    property bool paid: false

    spacing: 8

    Text {
        text: {
            var language = translator.language;
            if (!dueLine.dueDate)
                return qsTr("No due date");
            if (dueLine.paid || dueLine.days === 2147483647)
                return qsTr("Due %1").arg(dueLine.dueDate);
            if (dueLine.days < 0)
                return qsTr("Due %1 · %n day(s) overdue", "", -dueLine.days).arg(dueLine.dueDate);
            if (dueLine.days === 0)
                return qsTr("Due %1 · today").arg(dueLine.dueDate);
            return qsTr("Due %1 · %n day(s) left", "", dueLine.days).arg(dueLine.dueDate);
        }
        color: !dueLine.paid && dueLine.days < 0 ? theme.red
             : !dueLine.paid && dueLine.days <= 7 ? theme.yellow
             : theme.muted
        font.pixelSize: Style.fs(13)
        elide: Text.ElideRight
        Layout.fillWidth: true
    }
}
