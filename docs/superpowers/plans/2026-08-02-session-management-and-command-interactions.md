# Session Management And Command Interactions Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make saved SSH profiles durable and fully manageable from the combined Sessions panel, expose working tab close controls, record commands reliably, and execute categorized custom commands from every requested activation path.

**Architecture:** Keep `CommandManager` as the persistent source of saved profiles, custom commands, and history. Add a stable profile ID to `SessionInfo`, make `SessionManager` resolve open terminals by that ID, and make `TerminalListPanel` emit semantic profile/terminal actions instead of interpreting visual row numbers. Record history at the local terminal input/dispatch boundary and store real command indexes on custom-command tree items.

**Tech Stack:** C++17, Qt 6 Core/Gui/Widgets/Network, existing `QJsonDocument` persistence, `QTabWidget`, `QListWidget`, `QTreeWidget`, `QMenu`, `QTimer`, CMake, and the existing Debug build tree.

---

## File Map

### Files to modify

- `src/core/CommandManager.h` and `src/core/CommandManager.cpp` — add stable session IDs and ID-based save/update/clone/delete/lookup behavior while preserving the existing JSON files.
- `src/terminal/TerminalWidget.h` and `src/terminal/TerminalWidget.cpp` — track locally typed input, record commands once, and remove unreliable remote-prompt parsing.
- `src/SessionManager.h` and `src/SessionManager.cpp` — find open terminals by profile ID and update terminal metadata without relying on tab/list indexes.
- `src/ui/NewConnectionDialog.h` and `src/ui/NewConnectionDialog.cpp` — retain a saved profile ID, save by ID instead of always appending, and store combo-box IDs rather than row positions.
- `src/ui/TerminalListPanel.h` and `src/ui/TerminalListPanel.cpp` — render saved and open sessions together and expose context-menu actions for new/connect/clone/edit/delete/close.
- `src/ui/CommandPanel.h` and `src/ui/CommandPanel.cpp` — store the actual command index on child items and support single-click, double-click, and Run activation without double execution.
- `src/MainWindow.h` and `src/MainWindow.cpp` — wire semantic panel requests to dialogs, persistence, and `SessionManager` operations.
- `resources/style.qss` — stop suppressing the `QTabWidget` close-button image so the existing close signal displays a visible `x`.
- `CMakeLists.txt` — only if automated Qt tests are added; otherwise leave the production source list unchanged.

### Optional test files

- `tests/CommandManagerTest.cpp` — verify session IDs, legacy loading, update, clone, and delete behavior using Qt Test and test-mode application data.
- `tests/CommandPanelTest.cpp` — verify a categorized child item stores a valid command index and a single activation emits one command. Double-click behavior should be covered if the test environment supports stable event timing.

No generated files under `build/`, `buld/`, `CMakeFiles/`, or `*_autogen/` may be modified.

## Task 1: Add stable session identity and persistence APIs

**Files:**
- Modify: `src/core/CommandManager.h`
- Modify: `src/core/CommandManager.cpp`
- Test: `tests/CommandManagerTest.cpp` (create if the test target is enabled)

- [ ] **Step 1: Add the profile ID field and ID-based API declarations**

In `src/core/CommandManager.h`, add `#include <QUuid>` only if the header needs it; preferably keep UUID generation in the `.cpp`. Add `id` as the first field in `SessionInfo` and replace name/index-oriented session methods with these declarations:

```cpp
struct SessionInfo {
    QString id;
    QString name;
    QString host;
    int port = 22;
    QString username;
    QString password;
    QString keyFile;
    bool useKeyAuth = false;
    QString startupCommands;
    int fontSize = 12;
    QString fontFamily;
};

SessionInfo saveSession(SessionInfo session);
bool removeSession(const QString &id);
bool updateSession(const QString &id, SessionInfo session);
SessionInfo getSessionById(const QString &id) const;
SessionInfo cloneSession(const QString &id);
```

Keep `getSessions()`, `addCustomCommand()`, history APIs, and all existing non-session APIs unchanged. `saveSession()` returns the normalized record so dialogs can retain a generated ID.

- [ ] **Step 2: Implement save, update, remove, lookup, and clone by ID**

In `CommandManager.cpp`, include `<QUuid>`. Generate IDs with:

```cpp
QString makeSessionId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}
```

Implement the methods with these exact rules:

- `saveSession(SessionInfo session)` assigns an ID when `session.id` is empty; replaces an existing record with the same ID or appends a new record; calls `saveSessions()` and emits `sessionsChanged()` exactly once; returns the stored record.
- `updateSession(id, session)` returns `false` for an empty/missing ID; otherwise forces `session.id = id`, replaces the record, persists, emits once, and returns `true`.
- `removeSession(id)` returns `false` for an empty/missing ID; otherwise removes the record, persists, emits once, and returns `true`.
- `getSessionById(id)` returns a default `SessionInfo` when no record matches.
- `cloneSession(id)` returns a default `SessionInfo` when the source is missing; otherwise copies all fields, generates a new ID, chooses `<source name> Copy` or `<username>@<host> Copy`, appends ` 2`, ` 3`, etc. until the display name is unique, persists, emits once, and returns the new record.

Do not use display names as keys and do not log passwords or key paths.

- [ ] **Step 3: Persist and load the ID with backward compatibility**

In `saveSessions()`, add:

```cpp
obj["id"] = s.id;
```

In `loadSessions()`, read `obj["id"]`. If it is empty, assign a generated ID before appending the record. Continue reading all existing fields with their current defaults. Do not reject older files that have no `id` key. The next normal save (including application close) upgrades the file.

- [ ] **Step 4: Update all current callers to the new API**

Replace the existing `CommandManager::addSession`, name-based `removeSession`, and name-based `updateSession` calls after Tasks 3 and 4 are wired. Before continuing, search the repository for `addSession(`, `removeSession(`, `updateSession(`, and `getSession(` so no production caller still passes a name or visual index.

- [ ] **Step 5: Add focused persistence tests before changing UI code**

If adding tests, create `tests/CommandManagerTest.cpp` with these cases:

```cpp
void CommandManagerTest::saveAssignsIdAndRoundTrips()
{
    SessionInfo input;
    input.name = "Build test";
    input.host = "example.test";
    input.username = "tester";

    SessionInfo saved = CommandManager::instance()->saveSession(input);
    QVERIFY(!saved.id.isEmpty());
    QCOMPARE(CommandManager::instance()->getSessionById(saved.id).host,
             QString("example.test"));
}

void CommandManagerTest::cloneGetsNewIdAndUniqueName()
{
    SessionInfo source;
    source.name = "Clone source";
    source.host = "example.test";
    source.username = "tester";
    source = CommandManager::instance()->saveSession(source);

    SessionInfo clone = CommandManager::instance()->cloneSession(source.id);
    QVERIFY(!clone.id.isEmpty());
    QVERIFY(clone.id != source.id);
    QVERIFY(clone.name != source.name);
    QCOMPARE(clone.host, source.host);
}
```

Use `QStandardPaths::setTestModeEnabled(true)`, set a test application/organization name before first `CommandManager::instance()` access, and remove the test `sessions.json`, `history.json`, `custom_commands.json`, and `settings.json` in `initTestCase()` so the test never touches normal user data. Remove created records in `cleanup()` by their IDs.

- [ ] **Step 6: Run the persistence test and confirm the expected failure/pass transition**

When the test target exists, run:

```sh
cmake --build build/Desktop_Qt_6_11_1_Debug --target SshHelperTests
ctest --test-dir build/Desktop_Qt_6_11_1_Debug -R '^CommandManagerTest$' --output-on-failure
```

Expected after the implementation: the target builds and the test passes. If tests are not added because the local Qt installation lacks `Qt6::Test`, record that limitation and use the production build plus the manual checks in Task 10.

## Task 2: Make open terminals addressable by stable profile ID

**Files:**
- Modify: `src/SessionManager.h`
- Modify: `src/SessionManager.cpp`

- [ ] **Step 1: Declare ID-based terminal lookup and metadata update**

Add these methods to `SessionManager`:

```cpp
TerminalWidget *findTerminalBySessionId(const QString &sessionId) const;
bool updateSessionInfo(const QString &sessionId, const SessionInfo &info);
void activateTerminal(TerminalWidget *terminal);
```

`findTerminalBySessionId()` must return `nullptr` for an empty ID. `updateSessionInfo()` must update every open terminal whose `sessionInfo().id` matches and return whether at least one terminal changed. `activateTerminal()` must use `m_tabWidget->setCurrentWidget(terminal)` only when the terminal belongs to the tab widget.

- [ ] **Step 2: Implement lookup and update without row indexes**

Implement `findTerminalBySessionId()` by iterating `m_tabWidget->count()`, casting each widget to `TerminalWidget`, and comparing `terminal->sessionInfo().id`. Implement `updateSessionInfo()` with the same iteration and call `terminal->setSessionInfo(info)` for matches. Emit `sessionListChanged()` after at least one update so the panel refreshes its label/status.

- [ ] **Step 3: Preserve temporary terminal behavior**

Do not generate a profile ID inside `SessionManager::createSession()`. A connection created without being saved must keep an empty ID and remain a temporary active terminal in the combined list. A connection created from a saved profile must receive that profile's non-empty ID through `SessionInfo`.

- [ ] **Step 4: Keep tab-close signaling centralized**

Leave `closeSession(int)`, `closeSession(TerminalWidget *)`, `onTabCloseRequested(int)`, and their existing disconnect/deleteLater behavior in place. All future panel/menu close actions must call one of these methods rather than removing tabs directly.

## Task 3: Make the connection dialog save and load profiles by ID

**Files:**
- Modify: `src/ui/NewConnectionDialog.h`
- Modify: `src/ui/NewConnectionDialog.cpp`

- [ ] **Step 1: Store the current saved profile ID in the dialog**

Add a member:

```cpp
QString m_sessionId;
```

`sessionInfo()` must copy `m_sessionId` into `SessionInfo::id`. `setSessionInfo()` must set `m_sessionId = info.id` before populating the visible fields. Constructing a new dialog leaves `m_sessionId` empty.

- [ ] **Step 2: Store profile IDs in the saved-session combo box**

When populating `m_savedSessions`, use:

```cpp
m_savedSessions->addItem(s.name.isEmpty()
    ? QString("%1@%2").arg(s.username, s.host)
    : s.name,
    s.id);
```

On `currentIndexChanged`, read `itemData(idx).toString()`, call `CommandManager::instance()->getSessionById(id)`, and pass the result to `setSessionInfo()` only when the ID is non-empty and the returned session also has that ID. Never use `idx - 1` as a session lookup.

- [ ] **Step 3: Make Save Session update rather than duplicate**

Replace the Save Session lambda with validation followed by:

```cpp
SessionInfo saved = CommandManager::instance()->saveSession(sessionInfo());
QMessageBox::information(this, "Saved", "Session saved successfully");
```

This makes the first save assign an ID and makes subsequent saves from the same dialog update that profile. Keep the dialog open after Save Session so the user can save and then press Connect.

- [ ] **Step 4: Preserve all session fields through dialog round trips**

Ensure `sessionInfo()` and `setSessionInfo()` include `id`, `name`, `host`, `port`, `username`, `password`, `keyFile`, `useKeyAuth`, `startupCommands`, `fontSize`, and `fontFamily`. The current dialog does not expose every field, so preserve the existing `SessionInfo` values for fields without widgets when editing an existing profile: store the original `SessionInfo` in a member, update only visible fields, and copy the unchanged startup/font fields back in `sessionInfo()`.

## Task 4: Build the combined Sessions list and context menu

**Files:**
- Modify: `src/ui/TerminalListPanel.h`
- Modify: `src/ui/TerminalListPanel.cpp`

- [ ] **Step 1: Define semantic panel signals and item data roles**

Replace index-dependent action signals with:

```cpp
signals:
    void sessionSelected(TerminalWidget *terminal);
    void newSessionRequested();
    void connectSessionRequested(const QString &sessionId);
    void cloneSessionRequested(const QString &sessionId);
    void editSessionRequested(const QString &sessionId);
    void removeSessionRequested(const QString &sessionId);
    void duplicateSessionRequested(TerminalWidget *terminal);
    void closeSessionRequested(TerminalWidget *terminal);
```

Add private helpers:

```cpp
void onContextMenuRequested(const QPoint &pos);
QListWidgetItem *itemAtOrNull(const QPoint &pos) const;
TerminalWidget *terminalForItem(QListWidgetItem *item) const;
QString sessionIdForItem(QListWidgetItem *item) const;
void connectItemActions();
```

Use `Qt::UserRole` for the session ID, `Qt::UserRole + 1` for the terminal pointer stored as `void *`, and `Qt::UserRole + 2` for a boolean indicating that the row represents a saved profile.

- [ ] **Step 2: Refresh from saved profiles first, then append temporary terminals**

In `updateList()`:

1. Clear the list.
2. Read `CommandManager::instance()->getSessions()` and `m_sessionManager->allTerminals()`.
3. For each saved profile, find an open terminal by `sessionId`; create one row with the saved ID and optional terminal pointer; display a connected/disconnected marker when a terminal exists and a plain saved name otherwise.
4. For each open terminal whose `sessionInfo().id` is empty or does not match a saved profile, append a temporary row with the terminal pointer and an empty session ID.
5. Store tooltips containing host, port, username, and state, but never password/key values.
6. Update `m_titleLabel` to `Sessions (%1)` using the displayed row count.

Do not call `m_sessionManager->reconnectSession(m_list->row(item))`; a row is not a tab index.

- [ ] **Step 3: Implement click and double-click behavior**

For `onItemClicked`, emit `sessionSelected(terminal)` only when the item has an associated open terminal. For `onItemDoubleClicked`, emit `sessionSelected(terminal)` for an open row; otherwise emit `connectSessionRequested(sessionId)` for a saved-but-closed row.

Disable or no-op the action for an invalid item, an empty session ID, or a missing profile. Keep the New button emitting `newSessionRequested()`.

- [ ] **Step 4: Add the context menu for empty space and rows**

Set `Qt::CustomContextMenu` on `m_list` and connect `customContextMenuRequested` to `onContextMenuRequested`. Build the menu as follows:

```cpp
if (!item) {
    menu.addAction("New Session", this, &TerminalListPanel::onNewSession);
    menu.exec(m_list->viewport()->mapToGlobal(pos));
    return;
}

if (!sessionId.isEmpty()) {
    menu.addAction(terminal ? "Activate" : "Connect", [this, sessionId]() {
        emit connectSessionRequested(sessionId);
    });
    menu.addAction("Clone", [this, sessionId]() {
        emit cloneSessionRequested(sessionId);
    });
    menu.addAction("Edit", [this, sessionId]() {
        emit editSessionRequested(sessionId);
    });
    menu.addAction("Delete", [this, sessionId]() {
        emit removeSessionRequested(sessionId);
    });
}

if (terminal) {
    if (!menu.isEmpty()) menu.addSeparator();
    menu.addAction("Duplicate", [this, terminal]() {
        emit duplicateSessionRequested(terminal);
    });
    menu.addAction("Close Tab", [this, terminal]() {
        emit closeSessionRequested(terminal);
    });
}
```

Use `m_list->itemAt(pos)` and map the menu to `m_list->viewport()->mapToGlobal(pos)`. Empty-space New must work even when no row is selected.

- [ ] **Step 5: Fix the bottom buttons to use IDs/pointers**

The Clone button must emit the selected row's saved ID when it is a saved row, or `duplicateSessionRequested(terminal)` for a temporary row. The reconnect button must emit `connectSessionRequested(sessionId)` for saved rows and call `terminal->disconnectFromHost(); terminal->connectToHost();` only for a selected temporary terminal. It must never pass `m_list->row(item)` to `SessionManager`.

## Task 5: Wire profile CRUD and panel actions in MainWindow

**Files:**
- Modify: `src/MainWindow.h`
- Modify: `src/MainWindow.cpp`

- [ ] **Step 1: Declare handlers for semantic panel requests**

Add these private slots:

```cpp
void onConnectSavedSession(const QString &sessionId);
void onCloneSavedSession(const QString &sessionId);
void onEditSavedSession(const QString &sessionId);
void onRemoveSavedSession(const QString &sessionId);
void onCloseListedSession(TerminalWidget *terminal);
```

- [ ] **Step 2: Connect all new signals in `setupConnections()`**

Add typed connections from `TerminalListPanel`:

```cpp
connect(m_terminalListPanel, &TerminalListPanel::connectSessionRequested,
        this, &MainWindow::onConnectSavedSession);
connect(m_terminalListPanel, &TerminalListPanel::cloneSessionRequested,
        this, &MainWindow::onCloneSavedSession);
connect(m_terminalListPanel, &TerminalListPanel::editSessionRequested,
        this, &MainWindow::onEditSavedSession);
connect(m_terminalListPanel, &TerminalListPanel::removeSessionRequested,
        this, &MainWindow::onRemoveSavedSession);
connect(m_terminalListPanel, &TerminalListPanel::closeSessionRequested,
        this, &MainWindow::onCloseListedSession);
```

Keep the existing New and temporary Duplicate connections.

- [ ] **Step 3: Connect or activate a saved profile by ID**

Implement `onConnectSavedSession()`:

```cpp
void MainWindow::onConnectSavedSession(const QString &sessionId)
{
    SessionInfo info = CommandManager::instance()->getSessionById(sessionId);
    if (info.id.isEmpty()) {
        m_statusLabel->setText("Saved session not found");
        return;
    }

    if (auto *terminal = m_sessionManager->findTerminalBySessionId(sessionId)) {
        m_sessionManager->activateTerminal(terminal);
        return;
    }

    m_sessionManager->createSession(info);
}
```

This ensures a profile is opened only once through the Sessions panel and existing terminals are activated instead of duplicated.

- [ ] **Step 4: Clone and open a saved profile**

Implement `onCloneSavedSession()` by calling `CommandManager::instance()->cloneSession(sessionId)`, checking `clone.id`, and passing the returned `SessionInfo` to `m_sessionManager->createSession(clone)`. Set `m_statusLabel` to `"Session cloned"` on success and `"Saved session not found"` on failure.

- [ ] **Step 5: Edit a saved profile and update an open terminal without reconnecting**

Implement `onEditSavedSession()` by looking up the profile ID, constructing `NewConnectionDialog dlg(this)`, calling `dlg.setSessionInfo(info)`, and, after `Accepted`, calling `CommandManager::instance()->updateSession(sessionId, updatedInfo)`. Force `updatedInfo.id = sessionId` before saving. Then call `m_sessionManager->updateSessionInfo(sessionId, updatedInfo)` so an open terminal reflects the renamed/displayed profile and future reconnects use the new endpoint/authentication data. Show a status-bar message when the profile is missing or the update returns `false`.

- [ ] **Step 6: Delete a profile with confirmation while preserving an open terminal**

Implement `onRemoveSavedSession()` by looking up the profile first, asking:

```cpp
QMessageBox::question(this, "Delete Session",
    QString("Delete saved session '%1'?").arg(displayName),
    QMessageBox::Yes | QMessageBox::No)
```

Only call `CommandManager::instance()->removeSession(sessionId)` after `Yes`. Do not call `closeSession`; the open terminal becomes a temporary row after `sessionsChanged()` refreshes the panel.

- [ ] **Step 7: Close listed active terminals through SessionManager**

Implement `onCloseListedSession(TerminalWidget *terminal)` as:

```cpp
void MainWindow::onCloseListedSession(TerminalWidget *terminal)
{
    if (terminal) {
        m_sessionManager->closeSession(terminal);
    }
}
```

- [ ] **Step 8: Refresh the panel for all open-terminal lifecycle changes**

The existing `sessionListChanged` connection refreshes after create/close. Add a connection in `onSessionCreated()` from each terminal's `connectionStateChanged` to `m_terminalListPanel->refresh()` in addition to updating `m_connectionLabel`. Also refresh after `titleChanged` if the title is used as a temporary row label. Keep the existing `sessionActivated` connection for SFTP/status updates.

## Task 6: Make Save/Connect and Quick Connect use the corrected profile lifecycle

**Files:**
- Modify: `src/MainWindow.cpp`
- Modify: `src/ui/NewConnectionDialog.cpp` if Task 3 did not cover the required field preservation

- [ ] **Step 1: Keep unsaved connections temporary**

Leave `onNewConnection()` and `onQuickConnect()` creating a terminal from `dlg.sessionInfo()` without automatically saving. If the user presses Save Session first, the dialog returns the generated `SessionInfo::id`, so the resulting terminal is associated with the saved profile. If the user presses Connect directly, the ID remains empty and the combined list shows a temporary row.

- [ ] **Step 2: Make duplicate temporary terminals explicit**

Keep `onDuplicateSession(TerminalWidget *)` copying `terminal->sessionInfo()`. Before creating the new terminal, clear the copied ID so a duplicate of a temporary terminal remains temporary. For a saved profile, the Sessions panel uses Clone instead; if the existing Duplicate action is retained for an active saved row, call `CommandManager::cloneSession()` so the new terminal gets a distinct saved profile ID rather than two terminals sharing one ID.

- [ ] **Step 3: Verify no code uses a Sessions visual row as a tab index**

Search for `m_list->row`, `reconnectSession(`, and `setCurrentIndex` in `TerminalListPanel.cpp`. The only valid tab-index use must remain inside `SessionManager` or MainWindow's center tab handling; the panel must emit a profile ID or terminal pointer.

## Task 7: Expose a visible `x` on terminal tabs

**Files:**
- Modify: `resources/style.qss`
- Verify: `src/MainWindow.cpp`, `src/SessionManager.cpp`

- [ ] **Step 1: Remove the QSS rule that hides close buttons**

Replace:

```css
QTabBar::close-button {
    image: none;
    subcontrol-position: right;
}
```

with:

```css
QTabBar::close-button {
    subcontrol-position: right;
    width: 14px;
    height: 14px;
}

QTabBar::close-button:hover {
    background-color: #5a1f1f;
    border-radius: 2px;
}
```

Do not add an external image file. Rebuild the resource target so the updated stylesheet is embedded.

- [ ] **Step 2: Verify the existing close signal path**

Confirm `m_tabWidget->setTabsClosable(true)` remains configured and `SessionManager` remains connected to `QTabWidget::tabCloseRequested`. Do not add a second tab-removal path unless the native Qt style still renders no control after the resource rebuild.

- [ ] **Step 3: If native close buttons remain invisible, add explicit tab buttons**

Only if manual verification shows no native button, add a right-side `QToolButton` in `SessionManager::createSession()`:

```cpp
auto *closeButton = new QToolButton(m_tabWidget);
closeButton->setText("x");
closeButton->setAutoRaise(true);
closeButton->setFixedSize(18, 18);
connect(closeButton, &QToolButton::clicked, this, [this, terminal]() {
    closeSession(terminal);
});
m_tabWidget->tabBar()->setTabButton(idx, QTabBar::RightSide, closeButton);
```

Add `<QToolButton>` and `<QTabBar>` includes only if this fallback is needed. Prefer the native close button path to keep the change small.

## Task 8: Record manual terminal input at the local send boundary

**Files:**
- Modify: `src/terminal/TerminalWidget.h`
- Modify: `src/terminal/TerminalWidget.cpp`
- Modify: `src/MainWindow.cpp`

- [ ] **Step 1: Add local input state and helper declarations**

In `TerminalWidget.h`, replace the command-detection members and declaration with:

```cpp
void recordCommand(const QString &cmd);
void appendLocalInput(const QString &text);
void submitLocalInput();

QString m_inputLine;
```

Remove `m_currentLine`, `m_detectingCommand`, and `detectAndRecordCommand()`.

- [ ] **Step 2: Implement one history-writing helper**

Implement:

```cpp
void TerminalWidget::recordCommand(const QString &cmd)
{
    QString normalized = cmd.trimmed();
    if (normalized.isEmpty()) {
        return;
    }

    CommandManager::instance()->addToHistory(normalized);
    emit commandEntered(normalized);
}
```

The helper is the only terminal method that writes manual/dispatch history. `MainWindow` must not also add history in response to `commandEntered`.

- [ ] **Step 3: Track printable input and submit on Enter**

Implement:

```cpp
void TerminalWidget::appendLocalInput(const QString &text)
{
    for (const QChar ch : text) {
        if (ch == QLatin1Char('\r') || ch == QLatin1Char('\n')) {
            submitLocalInput();
        } else {
            m_inputLine.append(ch);
        }
    }
}

void TerminalWidget::submitLocalInput()
{
    if (m_sshSession->isShellOpen()) {
        recordCommand(m_inputLine);
    }
    m_inputLine.clear();
}
```

Use `m_sshSession->isShellOpen()` so pressing Enter while disconnected does not create history. Keep the method independent from remote prompt text.

- [ ] **Step 4: Update `sendCommand()` to record exactly once**

Replace the method body with:

```cpp
void TerminalWidget::sendCommand(const QString &cmd)
{
    QString normalized = cmd.trimmed();
    if (normalized.isEmpty() || !m_sshSession->isShellOpen()) {
        return;
    }

    recordCommand(normalized);
    m_inputLine.clear();
    sendData((normalized + "\n").toUtf8());
}
```

This is the history path for custom commands and history-item dispatch. Do not add history in `MainWindow::onExecuteCommand()`.

- [ ] **Step 5: Update key, paste, middle-click, and input-method paths**

In `keyPressEvent()`:

- Before sending Return/Enter, call `submitLocalInput()` and then send `"\r"`.
- On printable text in the default branch, call `appendLocalInput(text)` before `sendData(data)`.
- On Backspace, remove one character from `m_inputLine` when non-empty before sending `0x7f`.
- On Ctrl+C, clear `m_inputLine` before sending the interrupt behavior if applicable.
- On Ctrl+U, clear `m_inputLine` before sending the control byte.
- Do not record arrow keys, function keys, escape, tab, or other control sequences as commands.

For paste and input-method text, call `appendLocalInput(text)` before `sendData(text.toUtf8())`. For middle-click selection paste, use the same helper. Newlines in pasted text submit each preceding local line through `submitLocalInput()`.

- [ ] **Step 6: Remove remote-output history detection**

Delete the `carriageReturn` parser connection that calls `detectAndRecordCommand()`. Delete `detectAndRecordCommand()` itself. A parser carriage return must only update the terminal buffer.

- [ ] **Step 7: Remove the duplicate MainWindow history writer**

Delete the `onSessionCreated()` connection:

```cpp
connect(terminal, &TerminalWidget::commandEntered, [](const QString &cmd) {
    CommandManager::instance()->addToHistory(cmd);
});
```

Delete `CommandManager::instance()->addToHistory(cmd);` from `MainWindow::onExecuteCommand()`. The method should only call `terminal->sendCommand(cmd)` or update the status label when no active connected terminal exists.

## Task 9: Fix custom command indexes and activation timing

**Files:**
- Modify: `src/ui/CommandPanel.h`
- Modify: `src/ui/CommandPanel.cpp`
- Test: `tests/CommandPanelTest.cpp` (create if the test target is enabled)

- [ ] **Step 1: Add command-click state and helper declarations**

Add includes for `<QTimer>` and `<QPersistentModelIndex>`, then add:

```cpp
private slots:
    void onCommandItemClicked(QTreeWidgetItem *item, int column);
    void onCommandItemDoubleClicked(QTreeWidgetItem *item, int column);
    void runPendingCommand();

private:
    bool commandIndexForItem(QTreeWidgetItem *item, int *index) const;
    void runCommandItem(QTreeWidgetItem *item);

    QTimer *m_commandClickTimer = nullptr;
    QPersistentModelIndex m_pendingCommandIndex;
```

- [ ] **Step 2: Store each child command's actual manager index**

In `refreshCustomCommands()`, iterate with an integer index:

```cpp
for (int index = 0; index < cmds.size(); ++index) {
    const CustomCommand &cmd = cmds[index];
    if (cmd.category != cat && !(cat == "General" && cmd.category.isEmpty())) {
        continue;
    }

    auto *cmdItem = new QTreeWidgetItem(catItem);
    cmdItem->setText(0, cmd.name);
    cmdItem->setText(1, cmd.command);
    cmdItem->setData(0, Qt::UserRole, index);
    cmdItem->setToolTip(1, cmd.command);
}
```

Category nodes must not receive a command index.

- [ ] **Step 3: Resolve child indexes through `Qt::UserRole`**

Implement:

```cpp
bool CommandPanel::commandIndexForItem(QTreeWidgetItem *item, int *index) const
{
    if (!item || !item->parent() || !index) {
        return false;
    }

    bool ok = false;
    int candidate = item->data(0, Qt::UserRole).toInt(&ok);
    auto commands = CommandManager::instance()->getCustomCommands();
    if (!ok || candidate < 0 || candidate >= commands.size()) {
        return false;
    }

    *index = candidate;
    return true;
}

void CommandPanel::runCommandItem(QTreeWidgetItem *item)
{
    int index = -1;
    if (!commandIndexForItem(item, &index)) {
        return;
    }

    const auto commands = CommandManager::instance()->getCustomCommands();
    emit executeCommand(commands[index].command);
}
```

Update `onEditCommand()`, `onRemoveCommand()`, and `onRunCommand()` to use this helper. Category rows must be ignored instead of being treated as command index zero or `-1`.

- [ ] **Step 4: Make single and double clicks execute once**

Create `m_commandClickTimer` in `setupUi()`, set it single-shot, and connect its timeout to `runPendingCommand()`. Replace the existing `itemDoubleClicked` lambda with:

```cpp
connect(m_cmdTree, &QTreeWidget::itemClicked,
        this, &CommandPanel::onCommandItemClicked);
connect(m_cmdTree, &QTreeWidget::itemDoubleClicked,
        this, &CommandPanel::onCommandItemDoubleClicked);
```

Implement:

```cpp
void CommandPanel::onCommandItemClicked(QTreeWidgetItem *item, int)
{
    int index = -1;
    if (!commandIndexForItem(item, &index)) {
        m_commandClickTimer->stop();
        m_pendingCommandIndex = QPersistentModelIndex();
        return;
    }

    m_pendingCommandIndex = m_cmdTree->indexFromItem(item);
    m_commandClickTimer->start(QApplication::doubleClickInterval());
}

void CommandPanel::onCommandItemDoubleClicked(QTreeWidgetItem *item, int)
{
    m_commandClickTimer->stop();
    m_pendingCommandIndex = QPersistentModelIndex();
    runCommandItem(item);
}

void CommandPanel::runPendingCommand()
{
    if (!m_pendingCommandIndex.isValid()) {
        return;
    }

    QTreeWidgetItem *item = m_cmdTree->itemFromIndex(m_pendingCommandIndex);
    m_pendingCommandIndex = QPersistentModelIndex();
    runCommandItem(item);
}
```

Include `<QApplication>` if needed for `doubleClickInterval()`. A category click cancels any pending command. A double click cancels the delayed single click, so one double click emits one `executeCommand` signal.

- [ ] **Step 5: Keep the Run button immediate**

Leave the Run button connected to `onRunCommand()`. It should call `runCommandItem(m_cmdTree->currentItem())` and must not use the delayed click timer.

- [ ] **Step 6: Add a categorized-item regression test**

If adding tests, create a `CommandPanel`, add a uniquely named categorized command through `CommandManager`, locate the child item by its text, select it, and use `QTest::mouseClick()` followed by a wait longer than `QApplication::doubleClickInterval()`. Assert `QSignalSpy` contains exactly one `executeCommand` signal with the stored command text. Then clear the spy, use `QTest::mouseDClick()`, wait for signal delivery, and assert exactly one signal. Invoke the Run button path and assert one signal as well.

## Task 10: Configure tests, build, and perform focused verification

**Files:**
- Modify: `CMakeLists.txt` only when adding `tests/CommandManagerTest.cpp` or `tests/CommandPanelTest.cpp`
- Verify: all modified production files and `resources/resources.qrc`

- [ ] **Step 1: Add a Qt Test target when available**

If `Qt6::Test` is available, extend `find_package(Qt6 REQUIRED COMPONENTS ...)` with `Test`, enable CTest, and add:

```cmake
enable_testing()

add_executable(SshHelperTests
    tests/CommandManagerTest.cpp
    tests/CommandPanelTest.cpp
    src/core/CommandManager.cpp
    src/ui/CommandPanel.cpp
)

target_include_directories(SshHelperTests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(SshHelperTests PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Test
)

add_test(NAME CommandManagerTest COMMAND SshHelperTests CommandManagerTest)
add_test(NAME CommandPanelTest COMMAND SshHelperTests CommandPanelTest)
```

If the test executable uses one `main()` and one test class per executable instead, create separate targets with the same source/link pattern and register their exact names. Do not add a test dependency that is unavailable in the configured Qt installation.

- [ ] **Step 2: Reconfigure and build the production target**

Run:

```sh
cmake -S . -B build/Desktop_Qt_6_11_1_Debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/Desktop_Qt_6_11_1_Debug --target SshHelper
```

Expected: CMake completes and the `SshHelper` target links successfully. Resource autogeneration must rerun after the QSS change.

- [ ] **Step 3: Run available automated tests**

Run:

```sh
ctest --test-dir build/Desktop_Qt_6_11_1_Debug --output-on-failure
```

If the project has no registered tests, report that CTest completed with zero tests rather than treating it as a product failure. If the new Qt Test targets exist, run them directly first:

```sh
ctest --test-dir build/Desktop_Qt_6_11_1_Debug -R '^(CommandManagerTest|CommandPanelTest)$' --output-on-failure
```

- [ ] **Step 4: Manually verify saved profile persistence and combined list behavior**

Launch `./build/Desktop_Qt_6_11_1_Debug/SshHelper` and verify in order:

1. Open New Connection, fill valid fields, click Save Session, then close/reopen the dialog; the saved profile remains selectable.
2. Close and restart the application; the profile appears in the Sessions panel before any tab is open.
3. Right-click empty Sessions space and confirm New Session opens.
4. Right-click a saved row and confirm Connect, Clone, Edit, and Delete are present.
5. Connect a saved row; the same row becomes active and single-click switches to its existing tab rather than opening a second tab.
6. Clone a saved row; the clone has a different ID/name and its own terminal row.
7. Edit a saved row; the row updates without forcibly disconnecting an already open terminal.
8. Delete a saved row while it is open; the terminal remains open and becomes a temporary row.
9. Connect without saving; the new terminal appears as a temporary row.

Use a reachable test SSH endpoint only; never enter real credentials into repository files or commit runtime JSON data.

- [ ] **Step 5: Manually verify tab closing and command history**

Confirm every terminal tab shows a visible `x`, clicking it disconnects/removes only that tab, and the Sessions list refreshes. In a connected shell, type a command and press Enter; check the History tab. Run a custom command and a history item; each appears once. Restart the application and confirm history persists. Press Enter with no connection and confirm no blank history entry is added.

- [ ] **Step 6: Manually verify custom-command activation paths**

Add a custom command under a non-General category, select its child row, and verify:

1. A single click executes once after the click interval.
2. A double click executes once, not twice.
3. The Run button executes once.
4. Clicking a category header does not execute the first command in that category.

- [ ] **Step 7: Review the final diff for scope and generated files**

Run:

```sh
```

Confirm no files under `build/`, `buld/`, `CMakeFiles/`, `*_autogen/`, or runtime data locations are included. Keep `.superpowers/` brainstorming artifacts out of the product change unless the repository intentionally adopts them; add `.superpowers/` to `.gitignore` if they should remain local.

## Commit Checkpoints

When implementation is explicitly being committed, use these checkpoints so each change remains reviewable:

1. `fix: add stable saved session identities`
2. `fix: manage saved sessions from combined panel`
3. `fix: record terminal command history reliably`
4. `fix: execute custom commands from all activation paths`
5. `fix: show terminal tab close controls`

Do not commit credentials, `sessions.json`, `history.json`, `custom_commands.json`, build outputs, or Qt Creator user files.
