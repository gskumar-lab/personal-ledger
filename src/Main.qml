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
    readonly property bool narrowLayout: width < 680

    width: Math.min(1160, maxInitialWidth)
    height: Math.min(780, maxInitialHeight)
    minimumWidth: Math.min(640, maxInitialWidth)
    minimumHeight: Math.min(540, maxInitialHeight)
    visible: true
    title: qsTr("Ledger")
    color: theme.background

    Material.theme: theme.isDark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.primary: theme.accent
    Material.foreground: theme.foreground
    Material.background: theme.panel

    property string viewMode: "contacts"
    property bool helpVisible: false
    property bool narrowDetailOpen: false
    property string pendingAction
    property string pendingId
    property string pendingEntryId

    readonly property bool dialogOpen: accountDialog.visible || paymentDialog.visible
                                       || confirmDialog.visible || exportDialog.visible
                                       || whatsappDialog.visible || syncDialog.visible
                                       || remindersDialog.visible || settingsDialog.visible
                                       || helpVisible
    readonly property bool typing: filterBar.searchField.activeFocus
                                   || daybookView.searchField.activeFocus || dialogOpen

    function textSizeLabel(percent) {
        return filterBar.textSizeLabel(percent);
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
        paySelected();
    }

    function askDelete(account) {
        pendingAction = "delete";
        pendingId = account.id;
        confirmDialog.ask(qsTr("Delete “%1”?").arg(account.name),
                          qsTr("The record and its transaction history will be removed. You can undo with Ctrl+Z."),
                          qsTr("Delete"), true);
    }

    function askRemoveEntry(account, entry) {
        var entries = account.entries || [];
        if (entries.length <= 1) {
            ledger.setNotice(qsTr("The last remaining entry cannot be removed. Edit it or delete the account instead."), "error");
            return;
        }
        pendingAction = "removeEntry";
        pendingId = account.id;
        pendingEntryId = entry.id;
        confirmDialog.ask(qsTr("Remove this entry?"),
                          qsTr("Remove the %1 entry of %2 dated %3? The balance is recalculated.")
                              .arg(entry.type, Fmt.money(entry.amount, ledger.currency), entry.date),
                          qsTr("Remove"), true);
    }

    function deleteSelected() {
        if (ledger.hasSelection)
            askDelete(ledger.selected);
    }

    function removeLatestEntry() {
        if (!ledger.hasSelection)
            return;
        var entries = ledger.selected.entries || [];
        if (entries.length <= 1) {
            ledger.setNotice(qsTr("The last remaining entry cannot be removed. Edit it or delete the account instead."), "error");
            return;
        }
        askRemoveEntry(ledger.selected, entries[entries.length - 1]);
    }

    function remindSelected() {
        if (!ledger.hasSelection)
            return;
        if (ledger.selected.paid) {
            ledger.setNotice(qsTr("This account is settled; there is nothing to remind about."), "error");
            return;
        }
        if ((ledger.selected.remaining || 0) <= 0) {
            ledger.setNotice(qsTr("Reminders are only for money owed to you."), "error");
            return;
        }
        whatsappDialog.openFor(ledger.selected);
    }

    function restoreFocus() {
        if (dialogOpen)
            return;
        if (viewMode === "daybook")
            daybookView.listView.forceActiveFocus();
        else
            listPane.listView.forceActiveFocus();
    }

    function setViewMode(mode) {
        if (mode === viewMode)
            return;
        viewMode = mode;
        narrowDetailOpen = false;
        Qt.callLater(restoreFocus);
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
        sequence: "V"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: win.setViewMode(win.viewMode === "contacts" ? "daybook" : "contacts")
    }
    Shortcut {
        sequence: "Ctrl+1"
        context: Qt.ApplicationShortcut
        enabled: !win.dialogOpen
        onActivated: win.setViewMode("contacts")
    }
    Shortcut {
        sequence: "Ctrl+2"
        context: Qt.ApplicationShortcut
        enabled: !win.dialogOpen
        onActivated: win.setViewMode("daybook")
    }
    Shortcut {
        sequence: "Space"
        context: Qt.ApplicationShortcut
        enabled: !win.typing && win.viewMode === "contacts"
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
        enabled: !win.typing && win.viewMode === "contacts"
        onActivated: win.editSelected()
    }
    Shortcut {
        sequence: "D"
        context: Qt.ApplicationShortcut
        enabled: !win.typing && win.viewMode === "contacts"
        onActivated: win.deleteSelected()
    }
    Shortcut {
        sequence: "R"
        context: Qt.ApplicationShortcut
        enabled: !win.typing && win.viewMode === "contacts"
        onActivated: win.removeLatestEntry()
    }
    Shortcut {
        sequence: "W"
        context: Qt.ApplicationShortcut
        enabled: !win.typing && win.viewMode === "contacts"
        onActivated: win.remindSelected()
    }
    Shortcut {
        sequence: "M"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: remindersDialog.open()
    }
    Shortcut {
        sequence: "S"
        context: Qt.ApplicationShortcut
        enabled: !win.typing && win.viewMode === "contacts"
        onActivated: filterBar.openSortMenu()
    }
    Shortcut {
        sequence: "G"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: syncDialog.openDialog()
    }
    Shortcut {
        sequence: "X"
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: exportDialog.openDialog()
    }
    Shortcut {
        sequence: ","
        context: Qt.ApplicationShortcut
        enabled: !win.typing
        onActivated: settingsDialog.openDialog()
    }
    Shortcut {
        sequence: "/"
        context: Qt.ApplicationShortcut
        enabled: !win.dialogOpen
        onActivated: {
            if (win.viewMode === "daybook") {
                daybookView.searchField.forceActiveFocus();
                daybookView.searchField.selectAll();
            } else {
                filterBar.searchField.forceActiveFocus();
                filterBar.searchField.selectAll();
            }
        }
    }
    Shortcut {
        sequence: "1"
        context: Qt.ApplicationShortcut
        enabled: !win.typing && win.viewMode === "contacts"
        onActivated: ledger.filterMode = "receive"
    }
    Shortcut {
        sequence: "2"
        context: Qt.ApplicationShortcut
        enabled: !win.typing && win.viewMode === "contacts"
        onActivated: ledger.filterMode = "give"
    }
    Shortcut {
        sequence: "3"
        context: Qt.ApplicationShortcut
        enabled: !win.typing && win.viewMode === "contacts"
        onActivated: ledger.filterMode = "paid"
    }
    Shortcut {
        sequence: "4"
        context: Qt.ApplicationShortcut
        enabled: !win.typing && win.viewMode === "contacts"
        onActivated: ledger.filterMode = "all"
    }
    Shortcut {
        sequence: "5"
        context: Qt.ApplicationShortcut
        enabled: !win.typing && win.viewMode === "contacts"
        onActivated: ledger.filterMode = "overdue"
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
            if (win.narrowDetailOpen) {
                win.narrowDetailOpen = false;
                listPane.listView.forceActiveFocus();
                return;
            }
            if (win.viewMode === "daybook") {
                daybookView.clearFilters();
                return;
            }
            filterBar.searchField.text = "";
            ledger.search = "";
            ledger.tagFilter = "";
            listPane.listView.forceActiveFocus();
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

            HeaderBar {
                viewMode: win.viewMode
                remindersActive: remindersDialog.visible
                onViewModeSelected: function(mode) { win.setViewMode(mode); }
                onRemindersRequested: remindersDialog.open()
                onExportRequested: exportDialog.openDialog()
                onSyncRequested: syncDialog.openDialog()
                onSettingsRequested: settingsDialog.openDialog()
                onAddRequested: win.addAccount()
            }

            FilterBar {
                id: filterBar
                visible: win.viewMode === "contacts"
                onFocusListRequested: listPane.listView.forceActiveFocus()
                onTextSizeChanged: win.announceTextSize()
            }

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

            // Contacts 50-50 split view
            RowLayout {
                visible: win.viewMode === "contacts"
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                AccountListPane {
                    id: listPane
                    objectName: "listPane"
                    visible: !win.narrowLayout || !win.narrowDetailOpen
                    showDetailsShortcut: win.narrowLayout
                    Layout.fillWidth: true
                    Layout.preferredWidth: win.narrowLayout ? win.width : 1
                    Layout.fillHeight: true
                    onPrimaryActivated: win.primaryAction()
                    onOpenDetailsRequested: win.narrowDetailOpen = true
                }

                DetailPane {
                    objectName: "detailPane"
                    showCloseButton: win.narrowLayout
                    visible: !win.narrowLayout || win.narrowDetailOpen
                    Layout.fillWidth: true
                    Layout.preferredWidth: win.narrowLayout ? win.width : 1
                    Layout.fillHeight: true

                    onCloseRequested: {
                        win.narrowDetailOpen = false;
                        listPane.listView.forceActiveFocus();
                    }
                    onGaveRequested: function(id) {
                        var account = ledger.account(id);
                        if (account.id)
                            paymentDialog.openFor(account, "gave");
                    }
                    onGotRequested: function(id) {
                        var account = ledger.account(id);
                        if (account.id)
                            paymentDialog.openFor(account, "got");
                    }
                    onStatementRequested: function(id) {
                        var account = ledger.account(id);
                        if (account.id)
                            exportDialog.openForAccount(account);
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
                    onEditEntryRequested: function(id, entry) {
                        var account = ledger.account(id);
                        if (account.id)
                            paymentDialog.openEdit(account, entry);
                    }
                    onRemoveEntryRequested: function(id, entry) {
                        var account = ledger.account(id);
                        if (account.id)
                            win.askRemoveEntry(account, entry);
                    }
                    onRemindRequested: function(id) {
                        var account = ledger.account(id);
                        if (account.id)
                            whatsappDialog.openFor(account);
                    }
                    onTagClicked: function(tag) {
                        ledger.tagFilter = ledger.tagFilter.toLowerCase() === tag.toLowerCase() ? "" : tag;
                    }
                }
            }

            // Daybook chronological view
            DaybookView {
                id: daybookView
                objectName: "daybookView"
                visible: win.viewMode === "daybook"
                Layout.fillWidth: true
                Layout.fillHeight: true

                onOpenContactRequested: function(accountId) {
                    ledger.select(accountId);
                    win.setViewMode("contacts");
                }
                onEditEntryRequested: function(accountId, entry) {
                    var account = ledger.account(accountId);
                    if (account.id)
                        paymentDialog.openEdit(account, entry);
                }
            }

            StatusBar {}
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
                listPane.listView.positionViewAtIndex(row, ListView.Contain);
            if (!ledger.hasSelection)
                win.narrowDetailOpen = false;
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
        onSubmitted: function(name, amount, dueDate, info, phone, tagsText) {
            var error = accountDialog.mode === "edit"
                        ? ledger.updateAccount(accountDialog.accountId, name, amount,
                                               dueDate, info, phone, tagsText)
                        : ledger.addAccount(name, amount, dueDate, info, phone, tagsText);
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
        onSubmitted: function(mode, id, entryId, type, amount, date, description) {
            var error = mode === "edit"
                        ? ledger.updateEntry(id, entryId, type, amount, date, description)
                        : ledger.logEntry(id, type, amount, date, description);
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
            } else if (win.pendingAction === "removeEntry") {
                error = ledger.removeEntry(win.pendingId, win.pendingEntryId);
            }
            if (error.length > 0)
                ledger.setNotice(error, "error");
            win.pendingAction = "";
            win.pendingId = "";
            win.pendingEntryId = "";
        }
    }

    ExportDialog {
        id: exportDialog
        objectName: "exportDialog"
        onClosed: win.restoreFocus()
    }

    WhatsAppDialog {
        id: whatsappDialog
        objectName: "whatsappDialog"
        onClosed: win.restoreFocus()
    }

    SyncDialog {
        id: syncDialog
        objectName: "syncDialog"
        onClosed: win.restoreFocus()
    }

    SettingsDialog {
        id: settingsDialog
        objectName: "settingsDialog"
        onClosed: win.restoreFocus()
    }

    RemindersDialog {
        id: remindersDialog
        objectName: "remindersDialog"
        onClosed: win.restoreFocus()
        onRemindRequested: function(id) {
            remindersDialog.close();
            var account = ledger.account(id);
            if (account.id)
                whatsappDialog.openFor(account);
        }
        onPayRequested: function(id) {
            remindersDialog.close();
            var account = ledger.account(id);
            if (account.id) {
                ledger.select(id);
                paymentDialog.openFor(account);
            }
        }
        onRecordRequested: function(id) {
            remindersDialog.close();
            ledger.select(id);
            listPane.listView.forceActiveFocus();
        }
    }

    Component.onCompleted: listPane.listView.forceActiveFocus()
}
