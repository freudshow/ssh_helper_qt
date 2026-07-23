# Cross-Platform Qt Creator Build Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the project open, configure, build, and behave consistently in Qt Creator on Linux and Windows 11 with the same repository.

**Architecture:** Keep the app logic Qt-first and isolate platform-specific differences to dependency discovery and a few runtime defaults. Prefer the vendored `3rd/libssh2` tree so Qt Creator can configure the project from one checkout, and choose a Windows-native crypto backend so the Windows kit does not need an extra OpenSSL install.

**Tech Stack:** Qt 6, C++17, CMake, vendored libssh2, QStandardPaths, QFontDatabase, QKeySequence.

---

### Task 1: Make the top-level build truly cross-platform

**Files:**
- Modify: `CMakeLists.txt`
- Modify: `.gitignore`

- [ ] **Step 1: Update dependency discovery to prefer one portable source of truth**

Replace the Windows-only `C:/libssh2` lookup with a vendor-first flow that works from Qt Creator on both platforms.

```cmake
set(SSHHELPER_USE_VENDORED_LIBSSH2 ON CACHE BOOL "Use the vendored libssh2 tree")
set(SSHHELPER_LIBSSH2_TARGET "")

if(SSHHELPER_USE_VENDORED_LIBSSH2 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/3rd/libssh2/CMakeLists.txt")
    if(WIN32)
        set(CRYPTO_BACKEND WinCNG CACHE STRING "libssh2 crypto backend" FORCE)
        set(ENABLE_ECDSA_WINCNG ON CACHE BOOL "Enable WinCNG ECDSA support" FORCE)
    else()
        set(CRYPTO_BACKEND OpenSSL CACHE STRING "libssh2 crypto backend" FORCE)
    endif()
    set(BUILD_EXAMPLES OFF CACHE BOOL "Build libssh2 examples" FORCE)
    set(BUILD_TESTING OFF CACHE BOOL "Build tests" FORCE)
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/3rd/libssh2" "${CMAKE_CURRENT_BINARY_DIR}/3rd/libssh2")
endif()
```

Keep the existing fallback to a system `libssh2` package after the vendored tree, but delete any hardcoded Windows paths so the same `CMakeLists.txt` works in Linux Qt Creator and Windows 11 Qt Creator.

- [ ] **Step 2: Ignore local generated artifacts that come from configuring the vendored dependency**

Add ignore rules for the generated files already appearing in the workspace so Windows and Linux builds do not leave noisy untracked files behind.

```gitignore
.qt/
CPackConfig.cmake
CPackSourceConfig.cmake
3rd/libssh2/docs/Makefile.am.cmake
3rd/libssh2/src/Makefile.inc.cmake
3rd/libssh2/src/libssh2-config-version.cmake
3rd/libssh2/src/libssh2-config.cmake
3rd/libssh2/src/libssh2-targets.cmake
3rd/libssh2/src/libssh2.pc
3rd/libssh2/src/libssh2_config.h
```

- [ ] **Step 3: Verify CMake still links the app the same way on both platforms**

Keep the app target, include path, Qt links, and `ws2_32` linkage unchanged except where the vendored libssh2 target changes the source of truth.

Run:
```bash
cmake -S . -B build/Desktop_Qt_6_11_1_Debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/Desktop_Qt_6_11_1_Debug --target SshHelper
```

Expected: configure succeeds and the app target builds without depending on a machine-local `C:/libssh2` path.

### Task 2: Remove Windows-only runtime defaults

**Files:**
- Modify: `src/terminal/TerminalWidget.cpp`
- Modify: `src/core/CommandManager.h`
- Modify: `src/ui/SettingsDialog.cpp`
- Modify: `src/ui/NewConnectionDialog.cpp`
- Modify: `src/MainWindow.cpp`

- [ ] **Step 1: Replace the terminal's hardcoded Consolas default with a platform-neutral fixed font**

Use Qt's fixed-font selection so the initial terminal appearance works on both Linux and Windows.

```cpp
#include <QFontDatabase>

TerminalWidget::TerminalWidget(QWidget *parent)
    : QWidget(parent)
{
    m_font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    m_font.setStyleHint(QFont::Monospace);
    m_font.setFixedPitch(true);
    ...
}
```

Also update the session fallback so an empty saved font family still lands on the same Qt-selected fixed font instead of a Windows-only name.

```cpp
if (!info.fontFamily.isEmpty()) {
    m_font = QFont(info.fontFamily, info.fontSize);
} else {
    m_font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    m_font.setPointSize(info.fontSize);
}
```

- [ ] **Step 2: Remove the persisted `Consolas` default from session data and settings UI**

Change the `SessionInfo` default font family to an empty string so the runtime fallback chooses the right font per platform.

```cpp
struct SessionInfo {
    ...
    int fontSize = 12;
    QString fontFamily;
};
```

In `SettingsDialog.cpp`, load the current font from `QFontDatabase::systemFont(QFontDatabase::FixedFont)` when the stored value is missing, and keep saving the user-selected family as before.

```cpp
#include <QFontDatabase>

const QString defaultFixedFont = QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
m_fontCombo->setCurrentFont(QFont(settings.value("terminal/font", defaultFixedFont).toString()));
```

- [ ] **Step 3: Make file-picker defaults and shortcuts platform-native**

Use a home-directory calculation that stays portable and switch hardcoded shortcuts to Qt standard key sequences.

```cpp
QString sshDir = QDir(QStandardPaths::writableLocation(QStandardPaths::HomeLocation)).filePath(".ssh");
QString path = QFileDialog::getOpenFileName(this, "Select Private Key", sshDir, "All Files (*)");
```

```cpp
fileMenu->addAction("&New Connection...", QKeySequence::New, this, &MainWindow::onNewConnection);
fileMenu->addAction("&Quick Connect...", QKeySequence("Ctrl+Shift+N"), this, &MainWindow::onQuickConnect);
fileMenu->addAction("E&xit", QKeySequence::Quit, this, &QWidget::close);
sessionMenu->addAction("Close Tab", QKeySequence::Close, [this]() { ... });
editMenu->addAction("&Copy", QKeySequence::Copy, [this]() { ... });
editMenu->addAction("&Paste", QKeySequence::Paste, [this]() { ... });
editMenu->addAction("Select &All", QKeySequence::SelectAll, [this]() { ... });
```

This keeps keyboard behavior aligned with the platform conventions that Qt Creator users expect.

### Task 3: Verify behavior in both toolchains

**Files:**
- No code changes; verify from the repository root

- [ ] **Step 1: Rebuild the Linux tree after the portability edits**

Run:
```bash
cmake --build build/Desktop_Qt_6_11_1_Debug --target SshHelper
```

Expected: build completes cleanly.

- [ ] **Step 2: Open the project in Windows 11 Qt Creator and configure the same CMake file**

Use the repo root `CMakeLists.txt`, point the kit at the same source tree, and confirm CMake config succeeds without manual `C:/libssh2` edits.

Expected: Qt Creator can generate the build system from the project file alone.

- [ ] **Step 3: Smoke-test both platforms with the same user-visible behavior**

Confirm these flows behave the same in Linux and Windows builds:

```text
1. Launch the app
2. Open New Connection
3. Browse for a private key
4. Open a saved session
5. Close a tab with the standard shortcut
6. Open SFTP and upload/download a file
```

Expected: the UI labels, dialogs, default font behavior, and shortcuts feel the same except for native platform conventions that Qt supplies automatically.
