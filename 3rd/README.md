# Third-Party Source

Third-party source code used by SshHelper lives in this directory.

## libssh2

Place the libssh2 source tree at `3rd/libssh2`. The top-level `CMakeLists.txt` detects `3rd/libssh2/CMakeLists.txt`, adds it with `add_subdirectory`, and links SshHelper against the vendored libssh2 target before falling back to system package discovery.

Do not place generated build trees inside `3rd/`; use the repository-level `build/` directory instead.
