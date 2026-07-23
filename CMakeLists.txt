cmake_minimum_required(VERSION 3.20)
project(SshHelper VERSION 1.0.0 LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Use an out-of-source build directory")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Find Qt6
find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Network
)

# Find libssh2 - prefer vendored source, then package managers/system installs
set(SSHHELPER_LIBSSH2_TARGET "")
set(SSHHELPER_VENDORED_LIBSSH2_DIR "${CMAKE_CURRENT_SOURCE_DIR}/3rd/libssh2")

if(EXISTS "${SSHHELPER_VENDORED_LIBSSH2_DIR}/CMakeLists.txt")
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build shared libraries" FORCE)
    set(BUILD_STATIC_LIBS ON CACHE BOOL "Build static libraries" FORCE)
    set(BUILD_EXAMPLES OFF CACHE BOOL "Build libssh2 examples" FORCE)
    set(BUILD_TESTING OFF CACHE BOOL "Build tests" FORCE)
    if(WIN32)
        set(CRYPTO_BACKEND WinCNG CACHE STRING "libssh2 crypto backend" FORCE)
        set(ENABLE_ECDSA_WINCNG ON CACHE BOOL "Enable WinCNG ECDSA support" FORCE)
    endif()
    add_subdirectory("${SSHHELPER_VENDORED_LIBSSH2_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/3rd/libssh2")

    if(TARGET libssh2::libssh2_static)
        set(SSHHELPER_LIBSSH2_TARGET libssh2::libssh2_static)
    elseif(TARGET libssh2::libssh2_shared)
        set(SSHHELPER_LIBSSH2_TARGET libssh2::libssh2_shared)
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
    if(TARGET libssh2::libssh2_static)
        set(SSHHELPER_LIBSSH2_TARGET libssh2::libssh2_static)
    elseif(TARGET libssh2::libssh2_shared)
        set(SSHHELPER_LIBSSH2_TARGET libssh2::libssh2_shared)
    endif()
endif()

if(NOT SSHHELPER_LIBSSH2_TARGET)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(LIBSSH2 QUIET libssh2)
    endif()
    if(NOT LIBSSH2_FOUND)
        find_path(LIBSSH2_INCLUDE_DIR libssh2.h PATHS "$ENV{LIBSSH2_DIR}/include")
        find_library(LIBSSH2_LIBRARY NAMES ssh2 libssh2 PATHS "$ENV{LIBSSH2_DIR}/lib")
        if(LIBSSH2_INCLUDE_DIR AND LIBSSH2_LIBRARY)
            set(LIBSSH2_FOUND TRUE)
            set(LIBSSH2_INCLUDE_DIRS ${LIBSSH2_INCLUDE_DIR})
            set(LIBSSH2_LIBRARIES ${LIBSSH2_LIBRARY})
        endif()
    endif()
endif()

set(SOURCES
    src/main.cpp
    src/MainWindow.cpp
    src/ssh/SshSession.cpp
    src/ssh/SftpChannel.cpp
    src/terminal/TerminalWidget.cpp
    src/terminal/TerminalBuffer.cpp
    src/terminal/AnsiParser.cpp
    src/ui/SftpPanel.cpp
    src/ui/TerminalListPanel.cpp
    src/ui/CommandPanel.cpp
    src/ui/SettingsDialog.cpp
    src/ui/NewConnectionDialog.cpp
    src/core/CommandManager.cpp
    src/core/SessionManager.cpp
    resources/resources.qrc
)

set(HEADERS
    src/MainWindow.h
    src/ssh/SshSession.h
    src/ssh/SftpChannel.h
    src/terminal/TerminalWidget.h
    src/terminal/TerminalBuffer.h
    src/terminal/AnsiParser.h
    src/ui/SftpPanel.h
    src/ui/TerminalListPanel.h
    src/ui/CommandPanel.h
    src/ui/SettingsDialog.h
    src/ui/NewConnectionDialog.h
    src/core/CommandManager.h
    src/core/SessionManager.h
)

add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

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

# Link Qt
target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
)

# Windows specific
if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE ws2_32)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
endif()
