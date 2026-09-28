find_package(Qt6 REQUIRED COMPONENTS Core Test)

add_executable(linuxiphone-protocol-tests
    protocoltest.cpp
    ${CMAKE_SOURCE_DIR}/src/ble/ancsprotocol.cpp
    ${CMAKE_SOURCE_DIR}/src/ble/continuityparser.cpp
)
target_include_directories(linuxiphone-protocol-tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(linuxiphone-protocol-tests PRIVATE Qt6::Core Qt6::Test)
add_test(NAME protocol COMMAND linuxiphone-protocol-tests)

add_executable(linuxiphone-usb-tests
    usbtest.cpp
    ${CMAKE_SOURCE_DIR}/src/usb/usbdevicemanager.cpp
    ${CMAKE_SOURCE_DIR}/src/usb/usbdevicemanager.h
)
target_include_directories(linuxiphone-usb-tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(linuxiphone-usb-tests PRIVATE Qt6::Core Qt6::Test)
add_test(NAME usb COMMAND linuxiphone-usb-tests)
