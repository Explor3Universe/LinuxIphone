cmake_minimum_required(VERSION 3.20)
project(LinuxIphone VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
include(GNUInstallDirs)

# A user-local installation must use the directories searched by the user's
# systemd manager, not ~/.local/lib/systemd/user.
if(CMAKE_INSTALL_PREFIX STREQUAL "$ENV{HOME}/.local")
    set(LINUXIPHONE_SYSTEMD_USER_DIR "${CMAKE_INSTALL_DATADIR}/systemd/user")
    set(LINUXIPHONE_SYSTEMD_PRESET_DIR "${CMAKE_INSTALL_DATADIR}/systemd/user-preset")
else()
    set(LINUXIPHONE_SYSTEMD_USER_DIR "lib/systemd/user")
    set(LINUXIPHONE_SYSTEMD_PRESET_DIR "lib/systemd/user-preset")
endif()

configure_file(data/linuxiphone-daemon.service.in
               ${CMAKE_CURRENT_BINARY_DIR}/linuxiphone-daemon.service @ONLY)
configure_file(data/me.linuxiphone.service.in
               ${CMAKE_CURRENT_BINARY_DIR}/me.linuxiphone.service @ONLY)

add_subdirectory(src)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

install(DIRECTORY plasmoid/
        DESTINATION ${CMAKE_INSTALL_DATADIR}/plasma/plasmoids/me.linuxiphone.plasmoid)
