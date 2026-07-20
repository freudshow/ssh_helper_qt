# Real SSH Terminal Design

## Goal

Make SshHelper connect to a real remote SSH terminal from the existing Qt UI, without requiring users to install libssh2 separately when the vendored dependency is available. Third-party source code will live under `3rd/`, with `3rd/libssh2` used as the preferred SSH backend source tree.

## Current State

The application already has the main pieces for an SSH terminal: `NewConnectionDialog` collects host, port, username, password, and key path; `TerminalWidget` owns a `SshSession`; `SshSession` contains libssh2-based socket, handshake, authentication, PTY, shell, read, write, resize, and SFTP entry points. The weak point is dependency availability: when CMake cannot find libssh2 it defines `NO_LIBSSH2`, so SSH is disabled. The connection path also needs more robust error reporting and runtime handling for real servers.

## Dependency Strategy

Use a vendored-first libssh2 strategy:

1. If `3rd/libssh2/CMakeLists.txt` exists, add it with `add_subdirectory` and link the exported libssh2 target.
2. If the vendored source is absent or cannot expose a target, fall back to existing system, vcpkg, pkg-config, and manual `LIBSSH2_DIR` discovery.
3. Only define `NO_LIBSSH2` when all dependency paths fail.

This keeps the project portable while preserving compatibility with developers who already provide libssh2 through package managers. The repository ignore rules should continue to ignore generated build outputs, but must not ignore `3rd/libssh2` source files.

## Runtime Architecture

`SshSession` remains the single SSH backend object. `TerminalWidget` continues to call `connectToHost`, forward user input through `writeShell`, and render remote output through the ANSI parser. `MainWindow` and `SessionManager` keep their current role of creating tabs and updating UI status.

The real connection flow is:

1. Resolve the requested host and open a TCP socket.
2. Initialize libssh2 and perform the SSH handshake.
3. Authenticate with private key when a key file is selected, otherwise use password auth.
4. Request an `xterm-256color` PTY sized from the terminal widget.
5. Open an interactive shell channel.
6. Switch the libssh2 session to non-blocking mode and poll remote output with the existing timer.
7. Emit data, state, and error signals to keep the terminal and status bar updated.

## Error Handling

User-visible failures should include the failing phase and libssh2 error details when available. Important cases are DNS failure, socket creation failure, TCP connect failure, SSH session creation failure, handshake failure, authentication failure, PTY failure, shell failure, write failure, channel EOF, and dependency-disabled builds. Cleanup must close channels, SFTP sessions, SSH sessions, and sockets on every failure path.

## Terminal Behavior

The terminal should behave as an interactive remote shell:

- Connection clears the previous buffer and starts the remote shell.
- Keyboard input and pasted text are written to the SSH channel.
- Remote output is processed by the existing ANSI parser and rendered by `TerminalBuffer`.
- Terminal resize events update the remote PTY size.
- Disconnect stops polling and releases libssh2/socket resources.

## Scope

In scope:

- Add `3rd/` dependency layout support.
- Integrate vendored libssh2 in CMake.
- Improve `SshSession` real-SSH reliability and error messages.
- Preserve password and private-key authentication support.
- Build and validate the Qt application target.

Out of scope for this pass:

- Replacing the terminal emulator.
- Adding encrypted credential storage.
- Implementing host key trust UI.
- Adding full SSH agent integration.
- Redesigning the application UI.

## Validation

Primary validation is a successful build:

```sh
cmake --build build/Desktop_Qt_6_11_1_Debug --target SshHelper
```

If a reachable SSH server is available, manually verify that a new connection opens an interactive shell, accepts typed commands, renders output, handles disconnect, and reports authentication failures clearly. If tests are added later, register them with CTest.
