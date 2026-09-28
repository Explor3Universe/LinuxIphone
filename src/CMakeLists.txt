find_package(Qt6 REQUIRED COMPONENTS Core Bluetooth DBus)

set(DAEMON_SOURCES
    daemon/main.cpp
    service/linuxiphoneservice.cpp
    ble/iphonemanager.cpp
    ble/ancsmanager.cpp
    ble/ancsprotocol.cpp
    ble/continuityparser.cpp
    usb/usbdevicemanager.cpp
)

set(DAEMON_HEADERS
    service/linuxiphoneservice.h
    ble/iphonemanager.h
    ble/ancsmanager.h
    ble/ancsprotocol.h
    ble/continuityparser.h
    usb/usbdevicemanager.h
    dbus/linuxiphonedbusadaptor.h
    models/notification.h
    models/devicestate.h
)

add_executable(linuxiphone-daemon ${DAEMON_SOURCES} ${DAEMON_HEADERS})

target_link_libraries(linuxiphone-daemon PRIVATE
    Qt6::Core
    Qt6::Bluetooth
    Qt6::DBus
)

target_include_directories(linuxiphone-daemon PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

install(TARGETS linuxiphone-daemon DESTINATION bin)
install(FILES
    ${CMAKE_BINARY_DIR}/linuxiphone-daemon.service
    DESTINATION ${LINUXIPHONE_SYSTEMD_USER_DIR}
)
install(FILES
    ${CMAKE_BINARY_DIR}/me.linuxiphone.service
    DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services
)
install(FILES
    ${CMAKE_SOURCE_DIR}/data/90-linuxiphone.preset
    DESTINATION ${LINUXIPHONE_SYSTEMD_PRESET_DIR}
)
