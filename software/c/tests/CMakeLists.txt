cmake_minimum_required(VERSION 3.13...3.27)

# Tests that run on the computer, not on the Pico. Refer to CLAUDE.md for the commands.
project(sensorclock_tests C)
set(CMAKE_C_STANDARD 11)
enable_testing()

if(NOT DEFINED ENV{PICO_SDK_PATH})
    message(FATAL_ERROR "Set PICO_SDK_PATH to the directory of the Pico SDK")
endif()
set(LWIP $ENV{PICO_SDK_PATH}/lib/lwip)

add_executable(dns_message_test dns_message_test.c ../src/network/dns_message.c)
target_include_directories(dns_message_test PRIVATE ../src ${LWIP}/src/include ${LWIP}/contrib/ports/unix/port/include)
# These options stop the test if the code reads or writes at an incorrect address.
target_compile_options(dns_message_test PRIVATE -Wall -Wextra -g -O1 -fsanitize=address,undefined -fno-sanitize-recover)
target_link_options(dns_message_test PRIVATE -fsanitize=address,undefined)
# lwIP needs a configuration file. The definitions of the protocol do not use its values.
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/lwipopts.h "#define NO_SYS 1\n")
target_include_directories(dns_message_test PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
add_test(NAME dns_message COMMAND dns_message_test)
