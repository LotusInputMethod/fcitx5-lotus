cmake_minimum_required(VERSION 3.16)

project(fcitx5-lotus VERSION 7.1.1)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
option(BUILD_TESTING "Build Lotus tests" OFF)
option(BUILD_UINPUT "Build the Lotus uinput server, service files, and server tests" ON)
option(BUILD_QML_SETTING "Build the Qt Quick settings GUI and its tests" ON)

# The addon entry point is intentionally excluded: headless tests link the
# production implementation through the lotus_test_core target, never the
# module build itself.
set(fcitx_lotus_core_sources
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-engine.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-kb-sender.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/apphook/lotus-apphook-server.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/apphook/lotus-apphook-protocol.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/common/common-abstract-socket.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-dbus.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-x11.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-fcitx-text.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-mode.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-mode-menu.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-state.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-candidates.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-utils.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-monitor.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/window_focus_tracker.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-plasma-theme.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-key-buffer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-injection-scheduler.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-notify.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/emoji.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-wlr-virtual-keyboard.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-delayed-task-runner.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-x11-keyboard.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/lotus-x11-mouse.cpp
)

set(REQUIRED_FCITX_VERSION 5.0.14)
find_package(ECM 1.0.0 REQUIRED)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH} ${CMAKE_MODULE_PATH})
include(FeatureSummary)
include(GNUInstallDirs)
include(ECMUninstallTarget)

find_package(PkgConfig REQUIRED)
find_package(Fcitx5Core ${REQUIRED_FCITX_VERSION} REQUIRED)
find_package(Fcitx5ModuleEmoji REQUIRED)
set(THREADS_PREFER_PTHREAD_FLAG TRUE)
find_package(Threads REQUIRED)
find_package(Gettext REQUIRED)
pkg_check_modules(LIBNOTIFY REQUIRED IMPORTED_TARGET libnotify)
pkg_check_modules(DBUS REQUIRED IMPORTED_TARGET dbus-1)
pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb)
pkg_check_modules(XCB_XINPUT REQUIRED IMPORTED_TARGET xcb-xinput)
pkg_check_modules(XCB_XTEST REQUIRED IMPORTED_TARGET xcb-xtest)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
set(LOTUS_VK_XML "${CMAKE_CURRENT_SOURCE_DIR}/protocols/virtual-keyboard-unstable-v1.xml")

include("${FCITX_INSTALL_CMAKECONFIG_DIR}/Fcitx5Utils/Fcitx5CompilerSettings.cmake")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_definitions(-DFCITX_GETTEXT_DOMAIN=\"fcitx5-lotus\") 

if (Fcitx5Utils_VERSION VERSION_GREATER_EQUAL "5.1.13")
    add_definitions(-DLOTUS_USE_MODERN_FCITX_API)
    message(STATUS "Fcitx5 version ${Fcitx5Utils_VERSION} detected: Using modern API")
else()
    message(STATUS "Fcitx5 version ${Fcitx5Utils_VERSION} detected: Using legacy API")
endif()
fcitx5_add_i18n_definition()

file(GLOB LOTUS_TINYGETTEXT_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/tinygettext/src/*.cpp")
add_library(lotus_i18n STATIC
    ${LOTUS_TINYGETTEXT_SOURCES}
    ${CMAKE_CURRENT_SOURCE_DIR}/common/common-i18n.cpp
)
set_target_properties(lotus_i18n PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)
target_include_directories(lotus_i18n PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/common
    ${CMAKE_CURRENT_SOURCE_DIR}/tinygettext/include
)
target_compile_definitions(lotus_i18n PUBLIC TINYGETTEXT_UTF8_ONLY)
target_compile_definitions(lotus_i18n PRIVATE
    LOTUS_PO_INSTALL_DIR="${FCITX_INSTALL_PKGDATADIR}/lotus/po"
    LOTUS_PO_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/po"
)
target_link_libraries(lotus_i18n PUBLIC Fcitx5::Config)

# Absolute paths that every packaging has to override.
set(LOTUS_FCITX5_EXECUTABLE "/usr/bin/fcitx5" CACHE STRING
    "fcitx5 executable allowed to connect to the Lotus uinput/mouse sockets")
set(LOTUS_SERVER_EXECUTABLE "/usr/bin/fcitx5-lotus-server" CACHE STRING
    "fcitx5-lotus-server executable allowed to connect to the Lotus mouse socket")
set(LOTUS_ALT_EXECUTABLE_PREFIX "" CACHE STRING
    "Additional prefix whose <prefix>*bin/<name> executables are accepted too (NixOS: /nix/store/)")
set(LOTUS_SETFACL_EXECUTABLE "/usr/bin/setfacl" CACHE FILEPATH
    "setfacl used by the udev rule and the service units")

add_subdirectory(common)
add_subdirectory(po)
add_subdirectory(lotus)
add_subdirectory(src)
add_subdirectory(data)
if(BUILD_UINPUT)
    add_subdirectory(server)
    add_subdirectory(misc)
endif()
if(BUILD_QML_SETTING)
    add_subdirectory(settings-gui)
endif()

if (BUILD_TESTING)
    include(CTest)
    add_subdirectory(test)
endif()

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/org.fcitx.Fcitx5.Addon.Lotus.metainfo.xml.in.in"
    "${CMAKE_CURRENT_BINARY_DIR}/org.fcitx.Fcitx5.Addon.Lotus.metainfo.xml.in"
    @ONLY
)

fcitx5_translate_desktop_file(
    "${CMAKE_CURRENT_BINARY_DIR}/org.fcitx.Fcitx5.Addon.Lotus.metainfo.xml.in"
    org.fcitx.Fcitx5.Addon.Lotus.metainfo.xml
    XML
)

install(FILES "${CMAKE_CURRENT_BINARY_DIR}/org.fcitx.Fcitx5.Addon.Lotus.metainfo.xml" DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

install(FILES 
        LICENSE
        DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/${PROJECT_NAME}
)

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
