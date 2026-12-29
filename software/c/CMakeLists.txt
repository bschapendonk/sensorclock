cmake_minimum_required(VERSION 3.18...3.27)

# The board must be the Pico W, because the clock uses WiFi.
set(PICO_BOARD pico_w)

# Find the SDK with PICO_SDK_PATH. This line must be before project().
include(pico_sdk_import.cmake)

project(sensorclock C CXX ASM)
set(CMAKE_C_STANDARD 11)

# Start the SDK.
pico_sdk_init()

# The hardware test. It does not use WiFi.
add_executable(bringup
    src/bringup.c
    src/board.c
    src/display/digits.c
    src/display/display.c
    src/display/rgb_leds.c
)
target_compile_options(bringup PRIVATE -Wall -Wextra)
target_include_directories(bringup PRIVATE src)
target_link_libraries(bringup pico_stdlib pico_multicore hardware_i2c hardware_spi)
pico_enable_stdio_uart(bringup 0)
pico_enable_stdio_usb(bringup 1)
pico_add_extra_outputs(bringup)

# The clock firmware.
add_executable(clock
    src/clock.c
    src/board.c
    src/monitor.c
    src/timekeeping.c
    src/display/digits.c
    src/display/display.c
    src/display/effects.c
    src/display/preview.c
    src/display/rgb_leds.c
    src/network/device_name.c
    src/network/dns_client.c
    src/network/dns_message.c
    src/network/dns_servers.c
    src/network/network.c
    src/network/ntp.c
    src/network/ntp_filter.c
    src/network/server_check.c
    src/setup/button.c
    src/setup/settings.c
    src/setup/settings_text.c
    src/setup/setup.c
    src/setup/setup_bluetooth.c
)
# The code of the SDK also uses these options. It has warnings with -Wextra.
target_compile_options(clock PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wall>)
# src/libraries contains the configuration of lwIP and BTstack.
target_include_directories(clock PRIVATE src src/libraries ${CMAKE_CURRENT_BINARY_DIR}/version)
# Update version.h at each build.
add_custom_target(version COMMAND ${CMAKE_COMMAND} -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/version/version.h -P version.cmake
    WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR})
add_dependencies(clock version)
# The default stack of each core is 2 KB. The functions for text, for the time zone and for the
# encryption can need more. If a stack is full, the guard stops the core and the watchdog restarts
# the Pico.
target_compile_definitions(clock PRIVATE PICO_CORE1_STACK_SIZE=0x1000 PICO_STACK_SIZE=0x1000 PICO_USE_STACK_GUARDS=1)
target_link_libraries(clock
    pico_stdlib
    pico_multicore
    pico_flash
    hardware_flash
    hardware_i2c
    hardware_spi
    hardware_watchdog
    pico_cyw43_arch_lwip_poll
    pico_btstack_ble
    pico_btstack_cyw43
    pico_lwip_sntp
    pico_rand
)
pico_btstack_make_gatt_header(clock PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src/setup/bluetooth_service.gatt)
# The UART is slow and its pins do not connect to the clock. Use only USB.
pico_enable_stdio_uart(clock 0)
pico_enable_stdio_usb(clock 1)
pico_add_extra_outputs(clock)
