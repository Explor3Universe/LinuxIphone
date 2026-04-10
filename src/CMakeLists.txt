find_package(Qt6 REQUIRED COMPONENTS Core Bluetooth DBus)

set(DAEMON_SOURCES
    daemon/main.cpp
    service/linuxiphoneservice.cpp
    ble/iphonemanager.cpp
    ble/ancsmanager.cpp
    ble/continuityparser.cpp
)

set(DAEMON_HEADERS
    service/linuxiphoneservice.h
    ble/iphonemanager.h
    ble/ancsmanager.h
    ble/continuityparser.h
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
    ${CMAKE_SOURCE_DIR}/data/linuxiphone-daemon.service
    DESTINATION lib/systemd/user
)
install(FILES
    ${CMAKE_SOURCE_DIR}/data/me.linuxiphone.service
    DESTINATION share/dbus-1/services
)
install(FILES
    ${CMAKE_SOURCE_DIR}/data/90-linuxiphone.preset
    DESTINATION lib/systemd/user-preset
)
