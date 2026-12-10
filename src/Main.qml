import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "format.js" as Fmt
import "Style.js" as Style

ApplicationWindow {
    id: win

    readonly property int availableWidth: Screen.desktopAvailableWidth > 0
                                          ? Screen.desktopAvailableWidth : 1280
    readonly property int availableHeight: Screen.desktopAvailableHeight > 0
                                           ? Screen.desktopAvailableHeight : 800
    readonly property int maxInitialWidth: Math.max(480, availableWidth - 48)
    readonly property int maxInitialHeight: Math.max(400, availableHeight - 48)

    width: Math.min(1160, maxInitialWidth)
    height: Math.min(780, maxInitialHeight)
    minimumWidth: Math.min(920, maxInitialWidth)
    minimumHeight: Math.min(560, maxInitialHeight)
    visible: true
    title: qsTr("Ledger")
    color: theme.background

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.primary: theme.accent
    Material.foreground: theme.foreground
    Material.background: theme.panel

    property bool helpVisible: false
    property string pendingAction
    property string pendingId
    property int pendingPaymentIndex: -1

    readonly property bool dialogOpen: accountDialog.visible || paymentDialog.visible
                                       || confirmDialog.visible || exportDialog.visible
                                       || whatsappDialog.visible || syncDialog.visible
                                       || remindersDialog.visible || helpVisible
    readonly property bool typing: search.activeFocus || dialogOpen

    function sortLabel() {
        if (ledger.sortMode === "remaining")
            return qsTr("Remaining");
        if (ledger.sortMode === "name")
            return qsTr("Name");
        if (ledger.sortMode === "newest")
            return qsTr("Newest");
        return qsTr("Due date");
    }

    function noticeColor() {
        if (ledger.noticeKind === "error")
            return theme.red;
        if (ledger.noticeKind === "success")
            return theme.green;
        return theme.muted;
    }

    // Text size is a preference, not a zoom: the whole layout scales with it
    // and the choice is remembered across launches.
    function textSizeLabel(percent) {
        if (percent <= 85)
            return qsTr("Small");
        if (percent <= 100)
            return qsTr("Default");
        if (percent <= 115)
            return qsTr("Large");
        if (percent <= 130)
            return qsTr("Larger");
        return qsTr("Largest");
    }

    function announceTextSize() {
        ledger.setNotice(qsTr("Text size: %1 (%2%)").arg(textSizeLabel(settings.textSize))
                                                      .arg(settings.textSize));
    }

    function zoomText(delta) {
        if (delta > 0)
            settings.increaseTextSize();
        else
            settings.decreaseTextSize();
        announceTextSize();
    }

    function resetTextSize() {
        settings.resetTextSize();
        announceTextSize();
    }

    function addAccount() {
        accountDialog.openAdd();
    }

    function editSelected() {
        if (!ledger.hasSelection)
            return;
        accountDialog.openEdit(ledger.selected);
    }

    function paySelected() {
        if (!ledger.hasSelection)
            return;
        paymentDialog.openFor(ledger.selected);
    }

    function primaryAction() {
        if (!ledger.hasSelection) {
            addAccount();
            return;
        }
        if (ledger.selected.paid)
            ledger.setNotice(qsTr("This account is settled. Remove a payment from its history to reopen it."),
                             "info");
        else
            paySelected();
    }

    function askDelete(account) {
        pendingAction = "delete";
        pendingId = account.id;
        confirmDialog.ask(qsTr("Delete “%1”?").arg(account.name),
                          qsTr("The record and its payment history are removed for good. This cannot be undone."),
                          qsTr("Delete"), true);
    }

    function askRemovePayment(account, paymentIndex) {
        var payments = account.payments || [];
        if (paymentIndex < 0 || paymentIndex >= payments.length)
            return;
        var payment = payments[paymentIndex];
        if (payment.initial === true) {
            ledger.setNotice(qsTr("The initial payment cannot be removed. Edit or delete the account instead."), "error");
            return;
        }
        pendingAction = "removePayment";
        pendingId = account.id;
        pendingPaymentIndex = paymentIndex;
        confirmDialog.ask(qsTr("Remove this payment?"),
                          qsTr("Remove the payment of %1 dated %2? The balance and status are recalculated.")
                              .arg(Fmt.money(payment.amount, ledger.currency), payment.date),
                          qsTr("Remove"), true);
    }

    function deleteSelected() {
        if (ledger.hasSelection)
            askDelete(ledger.selected);
    }

    // The history list is scrollable, so the keyboard shortcut acts on the
    // newest payment and the row buttons cover the rest.
    function removeLatestPayment() {
        if (!ledger.hasSelection)
            return;
        var payments = ledger.selected.payments || [];
        if (payments.length === 0) {
            ledger.setNotice(qsTr("This record has no payments to remove."), "error");
            return;
        }
        if (payments[payments.length - 1].initial === true) {
            ledger.setNotice(qsTr("The initial payment cannot be removed. Edit or delete the account instead."), "error");
            return;
        }
        askRemovePayment(ledger.selected, payments.length - 1);
    }

    function remindSelected() {
        if (!ledger.hasSelection)
            return;
        if (ledger.selected.paid) {
            ledger.setNotice(qsTr("This account is settled; there is nothing to remind about."),
                             "error");
            return;
        }
        if ((ledger.selected.remaining || 0) <= 0) {
            ledger.setNotice(qsTr("Reminders are only for money owed to you."),
                             "error");
            return;
        }
        whatsappDialog.openFor(ledger.selected);
    }

    function openSync() {
        syncDialog.openDialog();
    }

    // A closed dialog returns the keyboard to the list, so arrows and Space
    // keep working without reaching for the mouse.
    function restoreFocus() {
        if (!dialogOpen)
            list.forceActiveFocus();
    }

    function showReminders() {
        remindersDialog.open();
    }

    function showExport() {
        exportDialog.openDialog();
    }

    // ---- shortcuts -------------------------------------------------------

    Shortcut {
        sequence: "?"
        context: Qt.ApplicationShortcut
        enabled: win.helpVisible || !win.dialogOpen
        onActivated: win.helpVisible = !win.helpVisible
    }
    Shortcut {
        sequence: "Q"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: Qt.quit()
    }
    Shortcut {
        sequence: "Space"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: win.primaryAction()
    }
    Shortcut {
        sequence: "A"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: win.addAccount()
    }
    Shortcut {
        sequence: "E"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: win.editSelected()
    }
    Shortcut {
        sequence: "D"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: win.deleteSelected()
    }
    Shortcut {
        sequence: "R"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: win.removeLatestPayment()
    }
    Shortcut {
        sequence: "W"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: win.remindSelected()
    }
    Shortcut {
        sequence: "M"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: win.showReminders()
    }
    Shortcut {
        sequence: "S"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: sortPopup.open()
    }
    Shortcut {
        sequence: "G"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: win.openSync()
    }
    Shortcut {
        sequence: "X"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: win.showExport()
    }
    Shortcut {
        sequence: "/"
        context: Qt.ApplicationShortcut
        enabled: !win.dialogOpen
        onActivated: {
            search.forceActiveFocus();
            search.selectAll();
        }
    }
    Shortcut {
        sequence: "1"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: ledger.filterMode = "receive"
    }
    Shortcut {
        sequence: "2"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: ledger.filterMode = "give"
    }
    Shortcut {
        sequence: "3"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: ledger.filterMode = "paid"
    }
    Shortcut {
        sequence: "4"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: ledger.filterMode = "all"
    }
    Shortcut {
        sequences: [StandardKey.Undo]
        context: Qt.ApplicationShortcut
        enabled: !win.typing && ledger.canUndo
        onActivated: ledger.undo()
    }
    Shortcut {
        sequences: [StandardKey.Redo, "Ctrl+Shift+Z"]
        context: Qt.ApplicationShortcut
        enabled: !win.typing && ledger.canRedo
        onActivated: ledger.redo()
    }
    Shortcut {
        sequence: "F5"
        context: Qt.ApplicationShortcut
        enabled: !win.dialogOpen
        onActivated: ledger.reload()
    }
    Shortcut {
        sequences: [StandardKey.ZoomIn, "Ctrl+="]
        context: Qt.ApplicationShortcut
        onActivated: win.zoomText(1)
    }
    Shortcut {
        sequences: [StandardKey.ZoomOut]
        context: Qt.ApplicationShortcut
        onActivated: win.zoomText(-1)
    }
    Shortcut {
        sequence: "Ctrl+0"
        context: Qt.ApplicationShortcut
        onActivated: win.resetTextSize()
    }
    Shortcut {
        sequence: "Escape"
        context: Qt.ApplicationShortcut
        enabled: win.helpVisible || !win.dialogOpen
        onActivated: {
            if (win.helpVisible) {
                win.helpVisible = false;
                return;
            }
            search.text = "";
            ledger.search = "";
            list.forceActiveFocus();
        }
    }

    // ---- layout ----------------------------------------------------------

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // Header
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: Style.dp(80)
                color: theme.background

                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 1
                    color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08)
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 24
                    anchors.rightMargin: 24
                    spacing: 14

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 12

                        Rectangle {
                            width: 12
                            height: 12
                            radius: Math.min(3, theme.radius)
                            color: theme.accent
                            Layout.alignment: Qt.AlignVCenter
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            spacing: 2
                            Text {
                                text: qsTr("LEDGER")
                                color: theme.foreground
                                font.pixelSize: Style.fs(19)
                                font.bold: true
                                font.letterSpacing: 3
                            }
                            Text {
                                text: ledger.dataFile
                                color: theme.muted
                                font.pixelSize: Style.fs(11)
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                Layout.maximumWidth: 320
                            }
                        }
                    }

                    RowLayout {
                        spacing: 18

                        ColumnLayout {
                            spacing: 1
                            Text {
                                text: qsTr("TO RECEIVE")
                                color: theme.muted
                                font.pixelSize: Style.fs(11)
                                font.bold: true
                                font.letterSpacing: 0.8
                            }
                            Money {
                                amount: ledger.toReceive
                                color: theme.green
                                font.pixelSize: Style.fs(18)
                                font.bold: true
                            }
                        }

                        Rectangle {
                            width: 1
                            height: 28
                            color: Qt.rgba(theme.foreground.r, theme.foreground.g,
                                           theme.foreground.b, 0.12)
                        }

                        ColumnLayout {
                            spacing: 1
                            Text {
                                text: qsTr("TO GIVE")
                                color: theme.muted
                                font.pixelSize: Style.fs(11)
                                font.bold: true
                                font.letterSpacing: 0.8
                            }
                            Money {
                                amount: ledger.toPay
                                color: theme.red
                                font.pixelSize: Style.fs(18)
                                font.bold: true
                            }
                        }
                    }

                    FlatButton {
                        objectName: "remindersButton"
                        text: (ledger.overdueCount + ledger.dueSoonCount) > 0
                              ? qsTr("Reminders (%1)").arg(ledger.overdueCount + ledger.dueSoonCount)
                              : qsTr("Reminders")
                        active: remindersDialog.visible
                        onClicked: win.showReminders()

                        ToolTip.visible: hovered
                        ToolTip.delay: 500
                        ToolTip.text: qsTr("Overdue and upcoming due dates (M)")
                    }

                    FlatButton {
                        objectName: "exportButton"
                        text: qsTr("Export")
                        onClicked: win.showExport()

                        ToolTip.visible: hovered
                        ToolTip.delay: 500
                        ToolTip.text: qsTr("Export ledger (X)")
                    }

                    Rectangle {
                        objectName: "syncButton"
                        implicitWidth: syncRow.implicitWidth + 22
                        implicitHeight: Style.dp(30)
                        radius: Math.min(4, theme.radius)
                        color: syncArea.containsMouse ? Qt.rgba(1, 1, 1, 0.06) : "transparent"
                        border.width: 1
                        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g,
                                              theme.foreground.b, 0.14)

                        RowLayout {
                            id: syncRow
                            anchors.centerIn: parent
                            spacing: 6
                            Rectangle {
                                width: 7
                                height: 7
                                radius: 3.5
                                color: sync.syncing ? theme.yellow
                                     : !sync.hasRemote ? theme.muted
                                     : !ledger.autoSync ? theme.yellow : theme.green
                            }
                            Text {
                                text: sync.syncing ? qsTr("Syncing…")
                                     : !sync.hasRemote ? qsTr("No remote")
                                     : !ledger.autoSync ? qsTr("Auto sync off")
                                     : qsTr("Cloud sync")
                                color: theme.muted
                                font.pixelSize: Style.fs(12)
                            }
                        }

                        MouseArea {
                            id: syncArea
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: win.openSync()
                        }
                    }

                    AccentButton {
                        text: qsTr("Add")
                        onClicked: win.addAccount()
                    }
                }
            }

            // Filters, search, sort
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: Style.dp(54)
                color: theme.background

                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 1
                    color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08)
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 24
                    anchors.rightMargin: 24
                    spacing: 4

                    Repeater {
                        model: [
                            { key: "receive", label: qsTr("To receive"), count: ledger.receiveCount },
                            { key: "give", label: qsTr("To give"), count: ledger.giveCount },
                            { key: "paid", label: qsTr("Settled"), count: ledger.paidCount },
                            { key: "all", label: qsTr("All"),
                              count: ledger.pendingCount + ledger.paidCount }
                        ]

                        delegate: Item {
                            implicitWidth: tabText.implicitWidth + 26
                            implicitHeight: Style.dp(54)

                            Text {
                                id: tabText
                                anchors.centerIn: parent
                                text: modelData.label + "  " + modelData.count
                                color: ledger.filterMode === modelData.key ? theme.foreground
                                                                           : theme.muted
                                font.pixelSize: Style.fs(14)
                                font.bold: ledger.filterMode === modelData.key
                            }

                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                height: 2
                                color: theme.accent
                                visible: ledger.filterMode === modelData.key
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    ledger.filterMode = modelData.key;
                                    list.forceActiveFocus();
                                }
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    Field {
                        id: search
                        Layout.fillWidth: true
                        Layout.minimumWidth: 90
                        Layout.maximumWidth: 230
                        implicitHeight: Style.dp(32)
                        placeholderText: qsTr("Search  /")
                        onTextEdited: ledger.search = text
                        Keys.onDownPressed: {
                            ledger.selectRelative(1);
                            list.forceActiveFocus();
                        }
                        Keys.onUpPressed: {
                            ledger.selectRelative(-1);
                            list.forceActiveFocus();
                        }
                    }

                    FlatButton {
                        id: sortButton
                        text: qsTr("Sort: %1").arg(win.sortLabel())
                        active: sortPopup.visible
                        onClicked: sortPopup.open()

                        Popup {
                            id: sortPopup
                            parent: sortButton
                            x: sortButton.width - width
                            y: sortButton.height + 6
                            width: 210
                            padding: 6

                            background: Rectangle {
                                color: theme.panel
                                radius: Math.min(6, theme.radius)
                                border.width: 1
                                border.color: Qt.rgba(theme.foreground.r, theme.foreground.g,
                                                      theme.foreground.b, 0.16)
                            }

                            contentItem: ColumnLayout {
                                spacing: 2
                                Repeater {
                                    model: [
                                        { key: "due", label: qsTr("Due date") },
                                        { key: "remaining", label: qsTr("Remaining") },
                                        { key: "name", label: qsTr("Name (A–Z)") },
                                        { key: "newest", label: qsTr("Newest") }
                                    ]
                                    delegate: FlatButton {
                                        Layout.fillWidth: true
                                        text: modelData.label
                                        active: ledger.sortMode === modelData.key
                                        onClicked: {
                                            ledger.sortMode = modelData.key;
                                            sortPopup.close();
                                            list.forceActiveFocus();
                                        }
                                    }
                                }
                            }
                        }
                    }

                    FlatButton {
                        id: textSizeButton
                        objectName: "textSizeButton"
                        text: qsTr("Aa")
                        active: textSizePopup.visible
                        onClicked: textSizePopup.open()

                        ToolTip.visible: hovered
                        ToolTip.delay: 500
                        ToolTip.text: qsTr("Text size")

                        Popup {
                            id: textSizePopup
                            parent: textSizeButton
                            x: textSizeButton.width - width
                            y: textSizeButton.height + 6
                            width: Style.dp(236)
                            padding: 6

                            background: Rectangle {
                                color: theme.panel
                                radius: Math.min(6, theme.radius)
                                border.width: 1
                                border.color: Qt.rgba(theme.foreground.r, theme.foreground.g,
                                                      theme.foreground.b, 0.16)
                            }

                            contentItem: ColumnLayout {
                                spacing: 2

                                Text {
                                    text: qsTr("TEXT SIZE") + " · " + settings.textSize + "%"
                                    color: theme.muted
                                    font.pixelSize: Style.fs(11)
                                    font.bold: true
                                    font.letterSpacing: 0.8
                                    Layout.leftMargin: 8
                                    Layout.topMargin: 4
                                    Layout.bottomMargin: 4
                                }

                                Repeater {
                                    model: settings.textSizes
                                    delegate: FlatButton {
                                        Layout.fillWidth: true
                                        text: win.textSizeLabel(modelData)
                                        active: settings.textSize === modelData
                                        onClicked: {
                                            settings.textSize = modelData;
                                            win.announceTextSize();
                                            textSizePopup.close();
                                            list.forceActiveFocus();
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.topMargin: 4
                                    implicitHeight: 1
                                    color: Qt.rgba(theme.foreground.r, theme.foreground.g,
                                                   theme.foreground.b, 0.12)
                                }

                                Text {
                                    text: qsTr("Ctrl + / Ctrl − to change · Ctrl 0 to reset")
                                    color: theme.muted
                                    font.pixelSize: Style.fs(11)
                                    wrapMode: Text.Wrap
                                    Layout.fillWidth: true
                                    Layout.leftMargin: 8
                                    Layout.rightMargin: 8
                                    Layout.topMargin: 4
                                    Layout.bottomMargin: 2
                                }
                            }
                        }
                    }
                }
            }

            // A broken data file must be visible, never guessed around.
            Rectangle {
                visible: ledger.dataError
                Layout.fillWidth: true
                implicitHeight: visible ? Style.dp(42) : 0
                color: Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.12)

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 24
                    anchors.rightMargin: 24
                    spacing: 10
                    Text {
                        text: ledger.notice
                        color: theme.red
                        font.pixelSize: Style.fs(13)
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    FlatButton {
                        text: qsTr("Reload")
                        onClicked: ledger.reload()
                    }
                }
            }

            // List and detail
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ListView {
                        id: list
                        anchors.fill: parent
                        anchors.topMargin: 8
                        anchors.bottomMargin: 8
                        clip: true
                        model: ledger.accounts
                        spacing: 2
                        boundsBehavior: Flickable.StopAtBounds

                        ScrollBar.vertical: ScrollBar {}

                        Keys.onDownPressed: ledger.selectRelative(1)
                        Keys.onUpPressed: ledger.selectRelative(-1)
                        Keys.onReturnPressed: win.primaryAction()
                        Keys.onEnterPressed: win.primaryAction()

                        delegate: Item {
                            id: row
                            width: list.width
                            height: Style.dp(70)

                            HoverHandler { id: rowHover }

                            Rectangle {
                                anchors.fill: parent
                                anchors.leftMargin: 14
                                anchors.rightMargin: 14
                                anchors.topMargin: 2
                                anchors.bottomMargin: 2
                                radius: Math.min(6, theme.radius)
                                color: model.id === ledger.selectedId
                                       ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.13)
                                       : rowHover.hovered ? Qt.rgba(1, 1, 1, 0.04)
                                                          : "transparent"

                                Rectangle {
                                    visible: model.id === ledger.selectedId
                                    width: 3
                                    height: parent.height - 18
                                    radius: 2
                                    anchors.left: parent.left
                                    anchors.leftMargin: 8
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: model.paid ? theme.muted
                                         : model.overdue ? theme.red
                                         : model.dueSoon ? theme.yellow : theme.blue
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 20
                                    anchors.rightMargin: 16
                                    spacing: 14

                                    Rectangle {
                                        width: 8
                                        height: 8
                                        radius: 4
                                        Layout.alignment: Qt.AlignVCenter
                                        color: model.paid ? theme.muted
                                             : model.overdue ? theme.red
                                             : model.dueSoon ? theme.yellow : theme.blue
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 3

                                        Text {
                                            text: model.name
                                            color: theme.foreground
                                            font.pixelSize: Style.fs(15)
                                            font.bold: true
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }

                                        DueLine {
                                            dueDate: model.dueDate
                                            days: model.daysUntil
                                            paid: model.paid
                                            Layout.fillWidth: true
                                        }
                                    }

                                    ColumnLayout {
                                        spacing: 3

                                        Money {
                                            amount: model.remaining
                                            signed: true
                                            font.pixelSize: Style.fs(16)
                                            font.bold: true
                                            Layout.alignment: Qt.AlignRight
                                        }

                                        Text {
                                            text: model.paid ? qsTr("Settled") : qsTr("Pending")
                                            color: theme.muted
                                            font.pixelSize: Style.fs(11)
                                            Layout.alignment: Qt.AlignRight
                                        }
                                    }
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    ledger.select(model.id);
                                    list.forceActiveFocus();
                                }
                                onDoubleClicked: {
                                    ledger.select(model.id);
                                    win.primaryAction();
                                }
                            }
                        }
                    }

                    ColumnLayout {
                        anchors.centerIn: parent
                        width: Math.min(420, parent.width - 80)
                        spacing: 8
                        visible: ledger.accounts.count === 0

                        Text {
                            text: ledger.search.length > 0 ? qsTr("Nothing matches “%1”")
                                                           : qsTr("No records here yet")
                            color: theme.foreground
                            font.pixelSize: Style.fs(17)
                            font.bold: true
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Text {
                            text: ledger.search.length > 0
                                  ? qsTr("Press Esc to clear the search.")
                                  : ledger.filterMode === "paid"
                                    ? qsTr("Accounts settle here when their balance reaches zero.")
                                    : qsTr("Press A or use the Add button to create one.")
                            color: theme.muted
                            font.pixelSize: Style.fs(13)
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                    }
                }

                DetailPane {
                    objectName: "detailPane"
                    Layout.preferredWidth: Math.min(Style.dp(420), Math.max(300, Math.round(win.width * 0.42)))
                    Layout.fillHeight: true
                    visible: win.width >= 700

                    onPayRequested: function(id) {
                        var account = ledger.account(id);
                        if (account.id)
                            paymentDialog.openFor(account);
                    }
                    onEditRequested: function(id) {
                        var account = ledger.account(id);
                        if (account.id)
                            accountDialog.openEdit(account);
                    }
                    onDeleteRequested: function(id) {
                        var account = ledger.account(id);
                        if (account.id)
                            win.askDelete(account);
                    }
                    onRemovePaymentRequested: function(id, paymentIndex) {
                        var account = ledger.account(id);
                        if (account.id)
                            win.askRemovePayment(account, paymentIndex);
                    }
                    onRemindRequested: function(id) {
                        var account = ledger.account(id);
                        if (account.id)
                            whatsappDialog.openFor(account);
                    }
                }
            }

            // Status bar
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: Style.dp(36)
                color: theme.darkerBackground

                Rectangle {
                    anchors.top: parent.top
                    width: parent.width
                    height: 1
                    color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08)
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 24
                    anchors.rightMargin: 24
                    spacing: 12

                    Text {
                        text: ledger.notice
                        color: win.noticeColor()
                        font.pixelSize: Style.fs(12)
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                        Layout.minimumWidth: 80
                    }
                    Text {
                        text: qsTr("Space log · R remove · A add · E edit · D delete · M reminders · G sync · ? shortcuts")
                        color: theme.muted
                        font.pixelSize: Style.fs(11)
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.maximumWidth: 620
                        horizontalAlignment: Text.AlignRight
                    }
                }
            }
        }
    }

    HelpOverlay {
        anchors.fill: parent
        visible: win.helpVisible
    }

    Connections {
        target: ledger
        function onSelectionChanged() {
            var row = ledger.accounts.rowOf(ledger.selectedId);
            if (row >= 0)
                list.positionViewAtIndex(row, ListView.Contain);
        }
    }

    Connections {
        target: sync
        function onConflictDetected() {
            if (!syncDialog.visible)
                syncDialog.openDialog();
        }
    }

    // ---- dialogs ---------------------------------------------------------

    AccountDialog {
        id: accountDialog
        objectName: "accountDialog"
        onClosed: win.restoreFocus()
        onSubmitted: function(name, amount, dueDate, info) {
            var error = accountDialog.mode === "edit"
                        ? ledger.updateAccount(accountDialog.accountId, name, amount, dueDate, info)
                        : ledger.addAccount(name, amount, dueDate, info);
            if (error.length > 0)
                accountDialog.errorText = error;
            else
                accountDialog.close();
        }
    }

    PaymentDialog {
        id: paymentDialog
        objectName: "paymentDialog"
        onClosed: win.restoreFocus()
        onSubmitted: function(id, type, amount, date, description) {
            var error = ledger.logPayment(id, type, amount, date, description);
            if (error.length > 0)
                paymentDialog.errorText = error;
            else
                paymentDialog.close();
        }
    }

    ConfirmDialog {
        id: confirmDialog
        onClosed: win.restoreFocus()
        onConfirmed: {
            var error = "";
            if (win.pendingAction === "delete") {
                error = ledger.deleteAccount(win.pendingId);
            } else if (win.pendingAction === "removePayment") {
                error = ledger.removePayment(win.pendingId, win.pendingPaymentIndex);
                if (error.length === 0 && ledger.filterMode === "paid") {
                    var reopened = ledger.account(win.pendingId);
                    ledger.filterMode = (reopened.remaining || 0) > 0 ? "receive" : "give";
                    ledger.select(win.pendingId);
                }
            }
            if (error.length > 0)
                ledger.setNotice(error, "error");
            win.pendingAction = "";
            win.pendingId = "";
            win.pendingPaymentIndex = -1;
        }
    }

    ExportDialog {
        id: exportDialog
        onClosed: win.restoreFocus()
    }

    WhatsAppDialog {
        id: whatsappDialog
        onClosed: win.restoreFocus()
    }

    SyncDialog {
        id: syncDialog
        onClosed: win.restoreFocus()
    }

    RemindersDialog {
        id: remindersDialog
        onClosed: win.restoreFocus()
        onRemindRequested: function(id) {
            remindersDialog.close();
            var account = ledger.account(id);
            if (account.id)
                whatsappDialog.openFor(account);
        }
        onRecordRequested: function(id) {
            remindersDialog.close();
            ledger.select(id);
            list.forceActiveFocus();
        }
    }

    Component.onCompleted: list.forceActiveFocus()
}
