cmake_minimum_required(VERSION 3.13...3.27)

# Tests that run on the computer, not on the Pico. Refer to CLAUDE.md for the commands.
project(sensorclock_tests C)
set(CMAKE_C_STANDARD 11)
enable_testing()

# Use the SDK in PICO_SDK_PATH, or the SDK that the build of the firmware got from the internet.
set(SDK ${CMAKE_CURRENT_LIST_DIR}/../build/_deps/pico_sdk-src)
if(DEFINED ENV{PICO_SDK_PATH})
    set(SDK $ENV{PICO_SDK_PATH})
endif()
if(NOT EXISTS ${SDK}/lib/lwip)
    message(FATAL_ERROR "Build the firmware first, or set PICO_SDK_PATH to the directory of the Pico SDK")
endif()
set(LWIP ${SDK}/lib/lwip)

# These options stop a test if the code reads or writes at an incorrect address.
add_compile_options(-Wall -Wextra -g -O1 -fsanitize=address,undefined -fno-sanitize-recover)
add_link_options(-fsanitize=address,undefined)
include_directories(../src)

add_executable(settings_text_test settings_text_test.c ../src/setup/settings_text.c)
add_test(NAME settings_text COMMAND settings_text_test)

# lwIP needs a configuration file. The definitions of the protocol do not use its values.
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/lwipopts.h "#define NO_SYS 1\n")
add_executable(dns_message_test dns_message_test.c ../src/network/dns_message.c)
target_include_directories(dns_message_test PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR} ${LWIP}/src/include ${LWIP}/contrib/ports/unix/port/include)
add_test(NAME dns_message COMMAND dns_message_test)

add_executable(ntp_filter_test ntp_filter_test.c ../src/network/ntp_filter.c)
add_test(NAME ntp_filter COMMAND ntp_filter_test)
