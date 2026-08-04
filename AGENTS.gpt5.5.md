# AGENTS.md

Guidance for agentic coding assistants working in this repository.

## Project Overview
- `SshHelper` is a Qt 6 desktop SSH terminal client written in C++17.
- Features: SSH terminal tabs, SFTP browsing, saved sessions, custom commands, history.
- Build: CMake (3.20+) with Qt autogen (`AUTOMOC`, `AUTORCC`, `AUTOUIC`).
- UI theme is a dark, WindTerm/VS-Code-inspired QSS embedded via `resources/resources.qrc`.
- SSH/SFTP uses libssh2; when unavailable CMake defines `NO_LIBSSH2`.

## Repository Layout
- `src/main.cpp` initializes `QApplication` (org/app name both `"SshHelper"`), loads `:/style.qss`, shows `MainWindow`.
- `src/MainWindow.*` owns the shell: menus, toolbar, splitters, panels, status bar, window state.
- `src/core/` — `SessionManager` (tab/session lifecycle) and `CommandManager` (sessions, history, custom commands).
- `src/ssh/` — `SshSession` (libssh2 backend) and `SftpChannel` (SFTP ops); both emit `errorOccurred(const QString &)`.
- `src/terminal/` — `TerminalWidget`, `TerminalBuffer`, `AnsiParser`.
- `src/ui/` — dialogs and side panels (`NewConnectionDialog`, `SettingsDialog`, `SftpPanel`, etc.).
- `3rd/libssh2` — vendored, git-tracked libssh2 source tree; CMake adds it via `add_subdirectory` first (see `3rd/README.md`).
- `docs/superpowers/` — markdown plans and specs that document design decisions for recent features.
- `build/` — generated CMake trees (see Toolchain). Do not edit anything under `build/`; it is gitignored.

## Toolchain And Build
- The real build tree is **`build/Desktop_Qt_6_11_1_MinGW_64_bit_Debug`** (Qt 6.11.1, `MinGW Makefiles` generator). A matching `_Release` tree also exists.
- The `docs/superpowers/*` plans and specs still reference an older path `build/Desktop_Qt_6_11_1_Debug`; treat those command examples as stale and use the MinGW path below.
- The `Debug` tree is currently configured but has no built `SshHelper.exe`; expect to configure and build before running.
- Build on Windows requires the Qt MinGW toolchain (Qt's `mingw*_64/bin` and `Tools/mingw*/bin`) on `PATH`.
- Configure a fresh debug build:
  `cmake -S . -B build/Desktop_Qt_6_11_1_MinGW_64_bit_Debug -DCMAKE_BUILD_TYPE=Debug`
- Build the app:
  `cmake --build build/Desktop_Qt_6_11_1_MinGW_64_bit_Debug --target SshHelper`
- Clean / list targets:
  `cmake --build build/Desktop_Qt_6_11_1_MinGW_64_bit_Debug --target clean`
  `cmake --build build/Desktop_Qt_6_11_1_MinGW_64_bit_Debug --target help`
- Run the app:
  `build/Desktop_Qt_6_11_1_MinGW_64_bit_Debug/SshHelper.exe`

## Tests
- No test targets exist; `ctest` registers nothing. If adding tests, wire them into CMake/CTest (prefer `Qt6::Test` + `add_test`) and document names here.

## Lint And Format
- No clang-format/clang-tidy/cppcheck config or CI exists. A successful CMake build is the primary validation.
- Do not reformat the tree wholesale; if broad formatting is wanted, add an explicit `.clang-format` first.

## Architecture Notes
- `SshSession` is the single backend boundary; `TerminalWidget` is the terminal/UI boundary. `MainWindow` + `SessionManager` create tabs and forward status.
- Connection flow: resolve host → TCP socket → libssh2 handshake → auth (key file or password) → PTY (`xterm-256color`) → shell channel → non-blocking mode, then a `QTimer` polls `pollChannel()`.
- Setup phases run in blocking mode; channel I/O must stay non-blocking. Never block the UI thread with busy waits.
- Cleanup is centralized in `SshSession::cleanupLibssh2()` (closes socket/channel/SFTP/session). Extend it, don't add ad-hoc cleanup.
- State transitions go through `setState()` so signals (`stateChanged`, `connected`, `disconnected`) stay consistent.
- `SshSession` uses `#pragma once`; other headers follow the same pattern. No `.ui` files — widgets and layouts are built programmatically.

## Persistence And Secrets
- Two storage mechanisms:
  - `QSettings` — window geometry/splitter state (`MainWindow`) and app preferences (`SettingsDialog`).
  - `CommandManager` — JSON files under `QStandardPaths::AppDataLocation`: `settings.json`, `sessions.json`, `custom_commands.json`, `history.json`.
- **`sessions.json` stores passwords in plaintext.** Preserve backward compatibility of JSON keys, add defaults for missing keys, and never log/print/commit real credentials or saved session data.

## Dependencies
- Qt6 components: `Core`, `Gui`, `Widgets`, `Network`. Link new modules in both `find_package(Qt6 ...)` and `target_link_libraries`.
- libssh2 resolution order: vendored `3rd/libssh2` → `find_package(libssh2 CONFIG)` → pkg-config → `$LIBSSH2_DIR` manual paths → else `NO_LIBSSH2`.
- On Windows the vendored build forces `CRYPTO_BACKEND=WinCNG` and static libs; the target links `ws2_32` and `WIN32_EXECUTABLE` is set.
- All SSH/SFTP-specific code must compile behind `#ifndef NO_LIBSSH2` with safe fallbacks (see `SshSession.h`).

## Coding Conventions
- C++17 only; 4-space indentation, no tabs; keep files ASCII.
- Include own header first, then project headers (`"MainWindow.h"`, `"terminal/TerminalWidget.h"`), then Qt/system headers (`<QMessageBox>`). Platform includes under `#ifdef Q_OS_WIN` (e.g. `winsock2.h`).
- Classes PascalCase; methods lower camelCase; members `m_`, statics `s_`; slots `on...`; signals short event names.
- Qt patterns in use: `Q_OBJECT`, `QOverload` for overloaded signals, `deleteLater()` for tab/session teardown, signal/slot instead of cross-component coupling, `qBound`/`qMin`/`qMax` for terminal cursor bounds.
- Do not add comments except for non-obvious behavior (protocol details, lifecycle constraints).

## Gotchas
- Tab close teardown: `disconnectFromHost()` → `removeTab` → emit `sessionClosed` → `deleteLater()` (`SessionManager::closeSession`).
- Terminal must send PTY size before connect and on `resizeEvent` (via `SshSession::resizeTerminal(cols, rows)`).
- Don't introduce busy loops; polling is timer-driven. For reads, `LIBSSH2_ERROR_EAGAIN` is expected and must not be treated as failure.
- Check `QFile::open()` and libssh2 return codes; free sockets/handles on every early-return failure path.

## Validation Checklist
- Build after source or CMake changes:
  `cmake --build build/Desktop_Qt_6_11_1_MinGW_64_bit_Debug --target SshHelper`
- If touching SSH/SFTP, ensure both libssh2 and `NO_LIBSSH2` paths compile when practical.
- If adding `.cpp`/`.h`/resource files, add them to `SOURCES`/`HEADERS` in `CMakeLists.txt` and to `resources/resources.qrc` as needed.
- If adding files, verify they are referenced (CMake/resources); unlisted files silently don't build.
- Never modify generated files under `build/`, `*_autogen/`, `CMakeFiles/`, or Qt Creator user files (`.qtcreator/`, `*.user`).
- Update this file when adding tests, lint configs, new build modes, or repository-level rules.
