# AGENTS.md

Guidance for agentic coding assistants working in this repository.

## Project Overview
- `SshHelper` is a Qt 6 desktop SSH terminal client written in C++17.
- The app provides SSH terminal tabs, SFTP browsing, saved sessions, custom commands, and history.
- Build orchestration is via CMake; Qt autogen features are enabled (`AUTOMOC`, `AUTORCC`, `AUTOUIC`).
- Runtime UI styling lives in `resources/style.qss` and is embedded by `resources/resources.qrc`.
- SSH/SFTP support uses `libssh2`; when unavailable CMake defines `NO_LIBSSH2`.

## Repository Layout
- `CMakeLists.txt` declares the executable, source lists, dependencies, and compile settings.
- `src/main.cpp` initializes `QApplication`, loads `:/style.qss`, and shows `MainWindow`.
- `src/MainWindow.*` owns the main shell: menu bar, toolbar, splitters, panels, status, window state.
- `src/core/` contains session and command management (`SessionManager`, `CommandManager`).
- `src/ssh/` contains `SshSession` and `SftpChannel`, wrapping libssh2 and SFTP operations.
- `src/terminal/` contains terminal widget, buffer, and ANSI parser code.
- `src/ui/` contains dialogs and side panels.
- `resources/` contains Qt resources and QSS theme files.
- `build/Desktop_Qt_6_11_1_Debug/` is an existing local CMake build tree; do not edit generated files.
- `buld/` also appears generated/local; avoid modifying it unless the user explicitly asks.

## Agent Rules Found
- No `.cursor/rules/` directory was present when this file was created.
- No `.cursorrules` file was present when this file was created.
- No `.github/copilot-instructions.md` file was present when this file was created.
- If any of those files are added later, follow them and update this file with non-conflicting guidance.

## Build Commands
- Configure a fresh debug build:
  `cmake -S . -B build/Desktop_Qt_6_11_1_Debug -DCMAKE_BUILD_TYPE=Debug`
- Build using the existing generated tree:
  `cmake --build build/Desktop_Qt_6_11_1_Debug`
- Build the app target explicitly:
  `cmake --build build/Desktop_Qt_6_11_1_Debug --target SshHelper`
- Clean generated objects in the existing tree:
  `cmake --build build/Desktop_Qt_6_11_1_Debug --target clean`
- List available Makefile targets:
  `cmake --build build/Desktop_Qt_6_11_1_Debug --target help`
- Run the built app from the build tree:
  `./build/Desktop_Qt_6_11_1_Debug/SshHelper`

## Dependency Notes
- Required CMake version is 3.20 or newer.
- Required language standard is C++17.
- Required Qt components are `Core`, `Gui`, `Widgets`, and `Network`.
- Prefer Qt 6.11 if matching the existing build environment, but CMake asks generally for Qt6.
- `libssh2` is found via CMake config first, then `pkg-config`, then `LIBSSH2_DIR`/manual paths.
- On Windows, the target links `ws2_32` and is marked `WIN32_EXECUTABLE`.
- If libssh2 cannot be found, SSH code compiles behind `NO_LIBSSH2`; preserve that fallback.

## Test Commands
- There are currently no first-class test targets declared in `CMakeLists.txt`.
- The existing CTest log shows a test run with no registered tests.
- Run all registered tests, if tests are later added:
  `ctest --test-dir build/Desktop_Qt_6_11_1_Debug --output-on-failure`
- Run a single test by exact name, once tests exist:
  `ctest --test-dir build/Desktop_Qt_6_11_1_Debug -R '^TestName$' --output-on-failure`
- Run a single test verbosely:
  `ctest --test-dir build/Desktop_Qt_6_11_1_Debug -R '^TestName$' -V`
- If adding tests, prefer CMake/CTest integration with named targets and document names here.
- For Qt tests, prefer `Qt6::Test` and `add_test(NAME ... COMMAND ...)` in CMake.

## Lint And Formatting Commands
- No clang-format, clang-tidy, cppcheck, or repository lint config was present when this file was created.
- Before broad formatting, ask for or add an explicit `.clang-format`; do not reformat the whole tree casually.
- To format an individual changed file if a config is later added:
  `clang-format -i src/path/File.cpp src/path/File.h`
- To run clang-tidy if a compile database is available:
  `clang-tidy src/path/File.cpp -p build/Desktop_Qt_6_11_1_Debug`
- To generate `compile_commands.json`, configure with:
  `cmake -S . -B build/Desktop_Qt_6_11_1_Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON`
- Treat successful CMake build as the primary validation until lint/test targets are introduced.

## Coding Style
- Match the existing C++ style before introducing new patterns.
- Use C++17; do not use newer language/library features unless the project standard is raised.
- Use 4-space indentation and no tabs in C++ and QSS files.
- Opening braces for classes, functions, and control blocks are usually on the next line for functions/classes.
- Existing short lambdas and single-line guards may use compact formatting; keep readability first.
- Keep files ASCII unless editing a file that already intentionally uses non-ASCII text.
- Add comments only for non-obvious behavior, protocol details, or lifecycle constraints.
- Prefer small, focused functions that preserve Qt object ownership and signal/slot boundaries.

## Include Style
- Each `.cpp` includes its own header first, then project headers, then Qt/system headers.
- Project headers use quoted paths such as `"MainWindow.h"` or `"terminal/TerminalWidget.h"`.
- Qt headers use angle brackets such as `<QMessageBox>` and `<QTimer>`.
- Keep includes minimal; remove unused includes when touching files.
- Forward declare Qt/project classes in headers where practical, but include when needed for base classes or values.
- Preserve platform-specific includes under `#ifdef Q_OS_WIN` or equivalent guards.

## Naming Conventions
- Classes and structs use PascalCase: `MainWindow`, `SshSession`, `SessionInfo`.
- Member variables use `m_` prefix: `m_tabWidget`, `m_session`, `m_lastError`.
- Static class members use `s_` prefix: `s_instance`, `s_defaultCell`.
- Functions and methods use lower camelCase: `connectToHost`, `setupUi`, `saveHistory`.
- Slots handling UI events use `on...` names: `onNewConnection`, `onExecuteCommand`.
- Signals use concise event names: `sessionCreated`, `errorOccurred`, `transferProgress`.
- Constants are not heavily established; when adding them, prefer clear scoped names over macros.

## Qt Patterns
- Use `Q_OBJECT` for QObject subclasses that define signals, slots, or Qt properties.
- Construct child widgets with a parent when possible; otherwise ensure ownership through layouts or Qt containers.
- Use `deleteLater()` for QObject instances removed during event processing, as in tab/session teardown.
- Prefer signal/slot communication over direct cross-component coupling.
- Use typed signal/slot connect syntax; for overloaded Qt signals, use `QOverload` as existing code does.
- Use `QSettings` for user preferences/window state and `QStandardPaths::AppDataLocation` for app data files.
- Keep UI construction consistent with current code: programmatic widgets and layouts, not `.ui` files currently.

## Error Handling
- UI validation errors are shown with `QMessageBox::warning` or status labels.
- Backend SSH/SFTP errors should call or emit `errorOccurred(const QString &)` when user-visible.
- Functions that can fail often return `bool` or empty result containers; preserve and check those return values.
- After libssh2 failures, release handles, reset pointers to `nullptr`, and restore state flags.
- Maintain state transitions through helper functions such as `setState()` so signals are emitted consistently.
- Avoid throwing exceptions; this codebase follows Qt-style return values and signals.
- For file I/O, check `QFile::open()` before reading/writing and emit or display meaningful errors.
- Be careful not to leak sockets, channels, SFTP sessions, or file handles on early returns.

## SSH And SFTP Guidance
- Keep libssh2-specific code inside `#ifndef NO_LIBSSH2` blocks when necessary.
- Ensure fallback branches still compile and return safe values when `NO_LIBSSH2` is defined.
- `SshSession::cleanupLibssh2()` centralizes resource cleanup; reuse or extend it carefully.
- Blocking mode is temporarily used for setup operations, then reset to non-blocking for channel I/O.
- Polling currently uses a `QTimer`; do not introduce busy waits or blocking operations on the UI thread.
- Passwords/session data are currently persisted in JSON; avoid worsening security or logging secrets.
- Never print, log, or commit real host credentials, passwords, private keys, or saved session data.

## Terminal Guidance
- ANSI parsing state lives in `AnsiParser`; terminal screen state lives in `TerminalBuffer`.
- Keep cursor bounds clamped with Qt helpers such as `qBound`, `qMin`, and `qMax`.
- Preserve scrollback limits and avoid unbounded memory growth in terminal buffers.
- Terminal rendering should handle large incoming data without excessive per-character UI updates.
- When changing escape handling, add focused tests if a test framework is introduced.

## UI And QSS Guidance
- Preserve the current dark, WindTerm/VS-Code-inspired visual language unless the task asks for redesign.
- Add styling in `resources/style.qss` and ensure new resource files are listed in `resources/resources.qrc`.
- Keep widget names/classes aligned with selectors already used by the QSS.
- Prefer Qt layout managers over fixed geometry; existing dialogs use `QVBoxLayout`, `QHBoxLayout`, and `QFormLayout`.
- Validate required inputs before accepting dialogs.
- Keep keyboard shortcuts conventional and avoid conflicting with existing actions.

## CMake Guidance
- Add new `.cpp`, `.h`, and resource files to the appropriate `SOURCES`/`HEADERS` lists in `CMakeLists.txt`.
- Preserve `target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)`.
- Link new Qt modules explicitly in `find_package(Qt6 REQUIRED COMPONENTS ...)` and `target_link_libraries`.
- Keep platform-specific logic guarded with `if(WIN32)` or Qt platform macros.
- Do not edit generated CMake files under `build/`, `buld/`, `CMakeFiles/`, or `*_autogen/`.

## Persistence And Data Files
- `CommandManager` writes JSON files under `QStandardPaths::AppDataLocation`.
- Existing files include `settings.json`, `sessions.json`, `custom_commands.json`, and `history.json`.
- Preserve backward compatibility when changing serialized JSON keys.
- Add default values when reading missing or older keys.
- Do not commit locally generated user data, build products, or Qt Creator user files.

## Validation Checklist
- Build after source or CMake changes:
  `cmake --build build/Desktop_Qt_6_11_1_Debug --target SshHelper`
- Run CTest if adding or changing tests:
  `ctest --test-dir build/Desktop_Qt_6_11_1_Debug --output-on-failure`
- If changing resources/QSS, rebuild so Qt resource generation runs.
- If touching SSH/SFTP code, verify both libssh2 and `NO_LIBSSH2` compile paths when practical.
- If touching UI state, verify startup, close, and restore paths still work.
- If adding files, ensure they are not only present on disk but also referenced by CMake/resources as needed.

## Agent Workflow
- Read relevant files before editing; this repository is small enough to inspect nearby classes directly.
- Prefer targeted patches over broad rewrites.
- Do not modify generated build artifacts, Qt Creator user files, or local cache files.
- Keep changes consistent with existing Qt idioms, ownership, and naming.
- Update this file when adding tests, lint configs, new build modes, or repository-level coding rules.
