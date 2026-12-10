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
            if (!dueLine.dueDate)
                return qsTr("No due date");
            if (dueLine.paid || dueLine.days === 2147483647)
                return qsTr("Due %1").arg(dueLine.dueDate);
            if (dueLine.days < 0) {
                var overdueDays = -dueLine.days;
                return overdueDays === 1
                    ? qsTr("Due %1 · 1 day overdue").arg(dueLine.dueDate)
                    : qsTr("Due %1 · %2 days overdue").arg(dueLine.dueDate).arg(overdueDays);
            }
            if (dueLine.days === 0)
                return qsTr("Due %1 · today").arg(dueLine.dueDate);
            return dueLine.days === 1
                ? qsTr("Due %1 · 1 day left").arg(dueLine.dueDate)
                : qsTr("Due %1 · %2 days left").arg(dueLine.dueDate).arg(dueLine.days);
        }
        color: !dueLine.paid && dueLine.days < 0 ? theme.red
             : !dueLine.paid && dueLine.days <= 7 ? theme.yellow
             : theme.muted
        font.pixelSize: Style.fs(13)
        elide: Text.ElideRight
        Layout.fillWidth: true
    }
}
