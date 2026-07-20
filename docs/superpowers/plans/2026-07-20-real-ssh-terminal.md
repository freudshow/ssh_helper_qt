# Real SSH Terminal Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the Qt SSH client connect to real remote SSH terminals, using vendored libssh2 source from `3rd/libssh2` when available.

**Architecture:** Keep `SshSession` as the backend boundary and `TerminalWidget` as the terminal/UI boundary. CMake selects a vendored libssh2 target first, falls back to installed libssh2 providers, and only disables SSH when no backend exists. Runtime SSH flow uses blocking mode for setup, non-blocking mode for shell IO, and detailed cleanup/error paths.

**Tech Stack:** C++17, Qt 6 Widgets/Network, CMake, libssh2, POSIX/WinSock sockets.

---

## File Map

- Modify: `.gitignore` - keep ignoring generated files while allowing `3rd/` source code to be tracked.
- Create: `3rd/README.md` - document where third-party source code belongs and how `3rd/libssh2` is consumed.
- Modify: `CMakeLists.txt` - add vendored-first libssh2 discovery and link target selection.
- Modify: `src/ssh/SshSession.h` - add private helpers for socket closing, libssh2 errors, socket errors, and connection cleanup.
- Modify: `src/ssh/SshSession.cpp` - improve real SSH connection reliability, error reporting, cleanup, channel writes, polling, and platform socket handling.
- Modify: `src/terminal/TerminalWidget.cpp` - ensure terminal size is sent before connect and after resize.
- Validate: build target `SshHelper`; optionally run manual SSH verification against a reachable host.

---

### Task 1: Third-Party Directory Policy

**Files:**
- Modify: `.gitignore`
- Create: `3rd/README.md`

- [ ] **Step 1: Update ignore rules so 3rd source is trackable**

Edit `.gitignore` so generated directories remain ignored, but `3rd/` is not ignored. Add these lines after the CMake generated files block:

```gitignore
# Third-party source trees are tracked under 3rd/.
# Build third-party code only through the top-level build directory.
3rd/**/build/
3rd/**/cmake-build-*/
3rd/**/CMakeFiles/
3rd/**/CMakeCache.txt
```

Run: `git check-ignore -v 3rd/libssh2/CMakeLists.txt || true`
Expected: no output, proving vendored source files under `3rd/libssh2` are not ignored.

- [ ] **Step 2: Document third-party source placement**

Create `3rd/README.md` with this exact content:

```markdown
# Third-Party Source

Third-party source code used by SshHelper lives in this directory.

## libssh2

Place the libssh2 source tree at `3rd/libssh2`. The top-level `CMakeLists.txt` detects `3rd/libssh2/CMakeLists.txt`, adds it with `add_subdirectory`, and links SshHelper against the vendored libssh2 target before falling back to system package discovery.

Do not place generated build trees inside `3rd/`; use the repository-level `build/` directory instead.
```

- [ ] **Step 3: Verify repository status**

Run: `git status --short`
Expected: `.gitignore`, `3rd/README.md`, the approved spec, and this plan are visible as untracked or modified files; generated `build/` and `buld/` contents remain hidden.

---

### Task 2: CMake Vendored libssh2 Integration

**Files:**
- Modify: `CMakeLists.txt`

- [ ] **Step 1: Replace current libssh2 discovery block**

Replace lines 18-36 of `CMakeLists.txt` with this block:

```cmake
# Find libssh2 - prefer vendored source, then package managers/system installs
set(SSHHELPER_LIBSSH2_TARGET "")
set(SSHHELPER_VENDORED_LIBSSH2_DIR "${CMAKE_CURRENT_SOURCE_DIR}/3rd/libssh2")

if(EXISTS "${SSHHELPER_VENDORED_LIBSSH2_DIR}/CMakeLists.txt")
    set(BUILD_EXAMPLES OFF CACHE BOOL "Build libssh2 examples" FORCE)
    set(BUILD_TESTING OFF CACHE BOOL "Build tests" FORCE)
    set(CRYPTO_BACKEND OpenSSL CACHE STRING "libssh2 crypto backend" FORCE)
    add_subdirectory("${SSHHELPER_VENDORED_LIBSSH2_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/3rd/libssh2")

    if(TARGET libssh2::libssh2_shared)
        set(SSHHELPER_LIBSSH2_TARGET libssh2::libssh2_shared)
    elseif(TARGET libssh2::libssh2_static)
        set(SSHHELPER_LIBSSH2_TARGET libssh2::libssh2_static)
    elseif(TARGET libssh2_shared)
        set(SSHHELPER_LIBSSH2_TARGET libssh2_shared)
    elseif(TARGET libssh2_static)
        set(SSHHELPER_LIBSSH2_TARGET libssh2_static)
    elseif(TARGET ssh2)
        set(SSHHELPER_LIBSSH2_TARGET ssh2)
    endif()
endif()

if(NOT SSHHELPER_LIBSSH2_TARGET)
    find_package(libssh2 CONFIG QUIET)
    if(TARGET libssh2::libssh2_shared)
        set(SSHHELPER_LIBSSH2_TARGET libssh2::libssh2_shared)
    elseif(TARGET libssh2::libssh2_static)
        set(SSHHELPER_LIBSSH2_TARGET libssh2::libssh2_static)
    endif()
endif()

if(NOT SSHHELPER_LIBSSH2_TARGET)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(LIBSSH2 QUIET libssh2)
    endif()
    if(NOT LIBSSH2_FOUND)
        find_path(LIBSSH2_INCLUDE_DIR libssh2.h PATHS "$ENV{LIBSSH2_DIR}/include" "C:/libssh2/include")
        find_library(LIBSSH2_LIBRARY NAMES ssh2 libssh2 PATHS "$ENV{LIBSSH2_DIR}/lib" "C:/libssh2/lib")
        if(LIBSSH2_INCLUDE_DIR AND LIBSSH2_LIBRARY)
            set(LIBSSH2_FOUND TRUE)
            set(LIBSSH2_INCLUDE_DIRS ${LIBSSH2_INCLUDE_DIR})
            set(LIBSSH2_LIBRARIES ${LIBSSH2_LIBRARY})
        endif()
    endif()
endif()
```

- [ ] **Step 2: Replace current link libssh2 block**

Replace lines 78-89 of `CMakeLists.txt` with this block:

```cmake
# Link libssh2
if(SSHHELPER_LIBSSH2_TARGET)
    target_link_libraries(${PROJECT_NAME} PRIVATE ${SSHHELPER_LIBSSH2_TARGET})
elseif(LIBSSH2_FOUND)
    target_include_directories(${PROJECT_NAME} PRIVATE ${LIBSSH2_INCLUDE_DIRS})
    target_link_libraries(${PROJECT_NAME} PRIVATE ${LIBSSH2_LIBRARIES})
else()
    message(STATUS "libssh2 not found; SSH features will be disabled.")
    target_compile_definitions(${PROJECT_NAME} PRIVATE NO_LIBSSH2)
endif()
```

- [ ] **Step 3: Configure to verify fallback behavior**

Run: `cmake -S . -B build/Desktop_Qt_6_11_1_Debug -DCMAKE_BUILD_TYPE=Debug`
Expected: configure completes. If `3rd/libssh2` is absent and system libssh2 is absent, output may include `libssh2 not found; SSH features will be disabled.` This is acceptable until vendored source is added.

---

### Task 3: SshSession Helpers and Error Details

**Files:**
- Modify: `src/ssh/SshSession.h`
- Modify: `src/ssh/SshSession.cpp`

- [ ] **Step 1: Add helper declarations**

In `src/ssh/SshSession.h`, add these private declarations after `cleanupLibssh2();`:

```cpp
    void closeSocket();
    void failConnection(const QString &error);
    QString socketErrorString() const;

#ifndef NO_LIBSSH2
    QString libssh2ErrorString(const QString &fallback) const;
#endif
```

- [ ] **Step 2: Add required includes**

In `src/ssh/SshSession.cpp`, add these includes after the existing Qt includes:

```cpp
#include <QByteArray>
#include <cerrno>
```

In the POSIX include block, keep the existing includes and add:

```cpp
#include <errno.h>
```

- [ ] **Step 3: Implement helper methods**

Add this code after `cleanupLibssh2()` in `src/ssh/SshSession.cpp`:

```cpp
void SshSession::closeSocket()
{
    if (m_socket < 0)
        return;

#ifdef Q_OS_WIN
    closesocket(m_socket);
#else
    close(m_socket);
#endif
    m_socket = -1;
}

void SshSession::failConnection(const QString &error)
{
    m_pollTimer->stop();
    setError(error);
    cleanupLibssh2();
    setState(Disconnected);
}

QString SshSession::socketErrorString() const
{
#ifdef Q_OS_WIN
    return QString("socket error %1").arg(WSAGetLastError());
#else
    return QString::fromLocal8Bit(strerror(errno));
#endif
}

#ifndef NO_LIBSSH2
QString SshSession::libssh2ErrorString(const QString &fallback) const
{
    if (!m_session)
        return fallback;

    char *message = nullptr;
    int rc = libssh2_session_last_error(m_session, &message, nullptr, 0);
    if (rc == 0 || !message)
        return fallback;

    return QString("%1: %2").arg(fallback, QString::fromUtf8(message));
}
#endif
```

- [ ] **Step 4: Use closeSocket inside cleanup**

Replace the socket close block inside `cleanupLibssh2()` with:

```cpp
    closeSocket();
```

Expected: no duplicated `closesocket` or `close` code remains inside `cleanupLibssh2()`.

---

### Task 4: Robust SSH Connect and Shell Setup

**Files:**
- Modify: `src/ssh/SshSession.cpp`

- [ ] **Step 1: Improve connect failure paths**

In `connectToHost`, replace direct socket close and repeated `setError`/`setState` failure blocks with `failConnection`. The important replacements are:

```cpp
if (rc != 0 || !res) {
    failConnection(QString("Cannot resolve host %1: %2").arg(host, QString::fromLocal8Bit(gai_strerror(rc))));
    return;
}
```

```cpp
if (m_socket < 0) {
    freeaddrinfo(res);
    failConnection(QString("Cannot create socket: %1").arg(socketErrorString()));
    return;
}
```

```cpp
if (rc != 0) {
    QString error = socketErrorString();
    freeaddrinfo(res);
    closeSocket();
    failConnection(QString("Cannot connect to %1:%2: %3").arg(host).arg(port).arg(error));
    return;
}
freeaddrinfo(res);
```

```cpp
if (!m_session) {
    failConnection("Cannot create SSH session");
    return;
}
```

```cpp
if (rc != 0) {
    failConnection(libssh2ErrorString("SSH handshake failed"));
    return;
}
```

```cpp
if (rc != 0) {
    failConnection(libssh2ErrorString("Authentication failed"));
    return;
}
```

- [ ] **Step 2: Initialize WinSock before Windows sockets**

Near the start of `connectToHost`, immediately after `initLibssh2();`, add:

```cpp
#ifdef Q_OS_WIN
    static bool winsockInitialized = false;
    if (!winsockInitialized) {
        WSADATA data;
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
            failConnection("Cannot initialize WinSock");
            return;
        }
        winsockInitialized = true;
    }
#endif
```

- [ ] **Step 3: Fail the connection when shell setup fails**

Replace this block near the end of `connectToHost`:

```cpp
    setState(Connected);
    emit connected();

    // Open shell
    openShell();

    // Start polling
    m_pollTimer->start();
```

with:

```cpp
    if (!openShell()) {
        failConnection(m_lastError.isEmpty() ? QString("Cannot open shell") : m_lastError);
        return;
    }

    setState(Connected);
    emit connected();
    m_pollTimer->start();
```

- [ ] **Step 4: Improve shell setup errors**

In `openShell`, change error setters to include libssh2 details:

```cpp
        setError(libssh2ErrorString("Cannot open channel"));
```

```cpp
        setError(libssh2ErrorString("Cannot request PTY"));
```

```cpp
        setError(libssh2ErrorString("Cannot open shell"));
```

Expected: failed PTY or shell setup disconnects the session instead of reporting connected with no shell.

---

### Task 5: Robust Channel IO and Terminal Resize

**Files:**
- Modify: `src/ssh/SshSession.cpp`
- Modify: `src/terminal/TerminalWidget.cpp`

- [ ] **Step 1: Make channel writes non-busy and detailed**

Replace `writeShell` with this implementation:

```cpp
bool SshSession::writeShell(const QByteArray &data)
{
#ifndef NO_LIBSSH2
    if (!m_channel || !m_shellOpen)
        return false;

    qsizetype total = 0;
    int eagainCount = 0;
    while (total < data.size()) {
        ssize_t written = libssh2_channel_write(m_channel, data.constData() + total, data.size() - total);
        if (written == LIBSSH2_ERROR_EAGAIN) {
            if (++eagainCount > 100)
                return false;
            QThread::msleep(1);
            continue;
        }
        if (written < 0) {
            setError(libssh2ErrorString("Write failed"));
            return false;
        }
        if (written == 0)
            return false;

        eagainCount = 0;
        total += written;
    }
    return true;
#else
    return false;
#endif
}
```

- [ ] **Step 2: Improve poll error messages**

In `pollChannel`, replace the non-EAGAIN error branch with:

```cpp
        } else if (nread < 0 && nread != LIBSSH2_ERROR_EAGAIN) {
            QString error = libssh2ErrorString("Channel read failed");
            m_pollTimer->stop();
            closeShell();
            setError(error);
            setState(Disconnected);
            emit disconnected();
            break;
        }
```

- [ ] **Step 3: Send initial terminal size before connect**

In `TerminalWidget::connectToHost`, after `m_buffer->clear();`, add:

```cpp
    m_sshSession->resizeTerminal(m_cols, m_rows);
```

- [ ] **Step 4: Send resize updates to remote PTY**

In `TerminalWidget::resizeEvent`, after `recalcSize();`, add:

```cpp
    m_sshSession->resizeTerminal(m_cols, m_rows);
```

Expected: remote shells receive an accurate PTY size before and after the window changes.

---

### Task 6: Build and Manual Verification

**Files:**
- Validate: full project build

- [ ] **Step 1: Configure project**

Run: `cmake -S . -B build/Desktop_Qt_6_11_1_Debug -DCMAKE_BUILD_TYPE=Debug`
Expected: configuration completes. If `3rd/libssh2` exists and OpenSSL is available, SSH support should remain enabled. If neither vendored nor system libssh2 is available, CMake explicitly reports SSH features disabled.

- [ ] **Step 2: Build app target**

Run: `cmake --build build/Desktop_Qt_6_11_1_Debug --target SshHelper`
Expected: build completes without C++ or link errors.

- [ ] **Step 3: Check no generated files are staged by default**

Run: `git status --short`
Expected: source/config/docs changes are visible; generated build artifacts under `build/` and `buld/` are not visible.

- [ ] **Step 4: Manual SSH smoke test when credentials are available**

Run: `./build/Desktop_Qt_6_11_1_Debug/SshHelper`
Expected manual result: File -> New Connection opens a tab, valid host credentials produce a remote shell prompt, `pwd` returns output, bad credentials show an authentication error in the terminal, and closing the tab disconnects cleanly.

---

## Self-Review

- Spec coverage: dependency layout is covered by Tasks 1-2; real SSH connection and errors by Tasks 3-5; terminal behavior by Task 5; validation by Task 6.
- Placeholder scan: no TBD/TODO placeholders remain; all code edits include concrete snippets and exact files.
- Type consistency: helper names are declared in `SshSession.h` and implemented/called consistently in `SshSession.cpp`; terminal resize calls use the existing `SshSession::resizeTerminal(int, int)` signature.
