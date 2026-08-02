# Session Management And Command Interactions Design

## Goal

Fix four user-facing issues in SshHelper while preserving the existing Qt 6 desktop structure and dark terminal UI:

1. Saved remote terminal profiles must persist and appear in the Sessions panel, with context-menu actions for creating, connecting, cloning, editing, and deleting profiles.
2. Terminal tabs must expose a visible `x` close control.
3. Commands entered in the terminal and commands dispatched by the command panel must be recorded in persistent history.
4. Custom commands must execute when activated with either a single click, a double click, or the Run button.

The selected Sessions layout is option A: one combined list shows saved profiles together with currently open terminals and their connection state.

## Current Problems

The persistence layer already writes sessions, commands, and history JSON files, but the Sessions panel only enumerates open `TerminalWidget` instances. Consequently, a profile saved by `CommandManager` is not visible in that panel until it is opened.

The current list reconnect button passes a row number from the Sessions list to `SessionManager::reconnectSession`, even though that method expects a tab index. The two lists can have different contents and ordering.

Custom commands are grouped under category nodes in a `QTreeWidget`, but command actions use the selected item's top-level index. A command child therefore has no valid command index.

The terminal tab widget is already configured as closable, but `resources/style.qss` hides the close-button image. The close signal path exists and should be retained.

History currently depends on parsing remote output for a `$` or `#` prompt. Remote echo, prompt formats, ANSI control sequences, and non-shell applications make this unreliable. The local terminal input path is the reliable source for commands submitted by the user.

## Data Model And Persistence

### Stable session identity

Add a stable string `id` to `SessionInfo`. The ID is generated with `QUuid` when a new profile is first saved. It is independent of the display name, host, tab title, or list position.

`CommandManager` will use the ID for profile updates, deletes, clone operations, and matching an open terminal to its saved profile. Existing `sessions.json` files without an ID remain compatible: loading generates an ID for each legacy record and writes the upgraded records on the next save.

Session names are display labels, not keys. Clone operations generate a fresh ID and a non-conflicting name such as `<name> Copy`, adding a numeric suffix when necessary.

### CommandManager behavior

Keep the existing JSON files and keys, adding `id` to each session object. The manager will provide operations with the following semantics:

- Save a profile: assign an ID if missing, update an existing profile with the same ID, otherwise append it; persist immediately and emit `sessionsChanged()`.
- Update a profile: locate by ID, preserve the ID, persist immediately, and emit `sessionsChanged()`.
- Remove a profile: locate by ID, persist immediately, and emit `sessionsChanged()`.
- Clone a profile: copy all connection and terminal settings, assign a new ID and unique name, persist the new profile, and return the copy.
- Lookup operations return an empty `SessionInfo` when the ID is not found.

The existing history behavior remains bounded by `m_maxHistory`, removes duplicate entries, prepends the newest command, and persists after every change. History entries are trimmed before they are written and loaded.

Passwords and key paths retain the current storage behavior for compatibility. This change does not introduce a new credential-storage mechanism or log credential values.

## Sessions Panel

### Combined list contents

`TerminalListPanel` will build its list from two sources:

1. Every saved profile from `CommandManager` appears once. If an open terminal has the same session ID, the row displays its connected/disconnected status and references that terminal.
2. Every open terminal whose session ID is missing from the saved profiles appears as a temporary row. This covers quick connections and terminals whose saved profile was deleted while the terminal remained open.

The list item stores the stable profile ID and, when applicable, the associated `TerminalWidget` pointer in data roles. It never uses a visual row number as a tab index.

Suggested row labels:

- Saved profile: `● Name` when connected, `○ Name` when disconnected, and `Name` when not open.
- Temporary active terminal: the terminal's configured name or `username@host`, with a temporary marker in the tooltip.

The panel refreshes when saved profiles change, tabs are created or closed, and an open terminal changes connection state. The title count represents the number of displayed rows.

### Interaction rules

- Single-click on an open row activates its corresponding terminal tab.
- Single-click on a saved-but-closed row selects it without creating a connection.
- Double-click on a saved-but-closed row opens it in a new terminal tab. Double-click on an open row activates its existing tab.
- Right-click on empty list space opens `New Session`.
- Right-click on a saved row provides `Connect` (or activate if already open), `Clone`, `Edit`, and `Delete`.
- Right-click on an active row additionally provides `Close Tab`.
- The existing New, Clone, and reconnect controls remain available, but resolve profiles and terminals by ID/pointer rather than row number.

Deleting a saved profile never silently closes its active terminal. If the terminal remains open, it is displayed as a temporary row. Editing a profile updates the saved record and the associated open terminal's metadata without forcing a reconnect; the user can reconnect explicitly if endpoint or authentication data changed.

### MainWindow and SessionManager responsibilities

`TerminalListPanel` emits semantic requests rather than tab indexes: create new profile, connect profile by ID, clone profile by ID, edit profile by ID, delete profile by ID, duplicate temporary terminal, and close an active terminal.

`MainWindow` handles dialogs, confirmation prompts, and `CommandManager` mutations. `SessionManager` remains responsible for creating, activating, reconnecting, and closing terminal widgets. It gains lookup helpers for finding an open terminal by session ID and for updating a terminal's `SessionInfo` after profile editing.

When a connection dialog saves a profile and then accepts for connection, the dialog retains the saved profile ID so the newly opened terminal is associated with that saved row instead of becoming a duplicate temporary row. Editing uses the same dialog fields but saves by the retained ID rather than appending a duplicate profile.

## Tab Close Control

Keep `QTabWidget::setTabsClosable(true)` and the existing `tabCloseRequested` signal handling. Make the close control visible by removing the QSS rule that sets the tab close-button image to `none`. If the platform style does not expose a sufficiently clear native close control, install a small right-side `QToolButton` containing `x` for each created tab and route it through `SessionManager::closeSession(TerminalWidget*)`; the close operation must remain centralized so tab buttons, menus, and panel actions behave identically.

Closing a tab disconnects the SSH session, removes the tab, emits the existing session signals, and deletes the terminal asynchronously as it does today.

## Command History

Record commands at the local send boundary rather than by inspecting remote output.

### Manual terminal input

`TerminalWidget` maintains a local input line for ordinary printable input, paste/input-method commits, and backspace edits. On Enter, it trims the local line, adds a non-empty command to `CommandManager`, emits `commandEntered`, clears the local line, and sends the Enter key to the remote shell. Interrupt and line-clear controls clear or preserve the local line according to their terminal semantics; arrow keys and other control sequences are not recorded as commands.

Remove the current parser `carriageReturn` hook to `detectAndRecordCommand`. A carriage return in remote output is not evidence that the user submitted a command and must not create duplicate or fabricated history entries.

### Command panel dispatch

`TerminalWidget::sendCommand` records the trimmed command exactly once when it dispatches a command to an active shell. `MainWindow::onExecuteCommand` only validates the active terminal and calls `sendCommand`; it no longer adds a second history entry. This covers custom commands and history-item execution through one path.

The history panel continues to refresh through `CommandManager::historyChanged`. Existing filtering, clearing, and double-click dispatch remain supported.

## Custom Command Activation

Each command child in the categorized `QTreeWidget` stores its actual `CommandManager` index in `Qt::UserRole`. Category header nodes have no command index and are not executable.

All activation paths resolve that stored index:

- Run button executes the selected command.
- Single click executes the selected command.
- Double click executes the selected command once, not twice.

To avoid two sends from Qt's click and double-click event sequence, the implementation will use a short single-click timer: a single click executes after the double-click interval, while a double click cancels the pending single-click action and executes immediately. The command panel will show no error for category-row clicks and will ignore invalid or stale indexes after a refresh.

## Error Handling And Edge Cases

- Empty or invalid connection fields continue to be rejected by the dialog before creating or saving a profile.
- A missing profile ID during an edit, connect, clone, or delete request is treated as a no-op with a status-bar message rather than using a row index fallback.
- If a saved profile is deleted while its terminal is open, the terminal remains usable and is represented as temporary.
- If a profile is edited while open, the current SSH connection is not interrupted. Reconnect uses the updated profile data.
- History records only non-empty commands and does not record disconnected sends.
- No user credentials are added to status messages, tooltips, or debug output.

## Scope

In scope:

- Stable saved-session IDs and backward-compatible JSON persistence.
- Combined saved/open Sessions panel with semantic context-menu actions.
- Correct profile-to-tab matching and reconnect behavior.
- Visible tab close controls.
- Reliable local command history recording and deduplication.
- Single/double-click and Run activation for categorized custom commands.
- Build and focused manual verification of the affected flows.

Out of scope:

- Encrypted password storage or host-key trust management.
- Redesigning the terminal emulator or changing the SSH protocol implementation.
- Adding a new external test framework when the project currently has no test targets.
- Broad UI restyling unrelated to the requested interactions.

## Validation

Primary build validation:

```sh
cmake --build build/Desktop_Qt_6_11_1_Debug --target SshHelper
```

Focused manual checks:

1. Save a profile, restart the application, and confirm it appears in Sessions.
2. Use blank-space and row context menus to create, connect, clone, edit, and delete profiles.
3. Open both saved and temporary terminals, switch them from the combined list, and close them through the visible tab `x`.
4. Type a command manually, run a custom command, run a history entry, restart, and confirm history persists without duplicate entries.
5. Activate a categorized custom command by single click, double click, and Run; confirm each user activation sends one command.
6. Run `ctest --test-dir build/Desktop_Qt_6_11_1_Debug --output-on-failure` and report that no tests are registered if the project still has no CTest targets.
