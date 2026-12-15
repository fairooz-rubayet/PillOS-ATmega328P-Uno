# PillOS for ATmega328P - CMake build (optional; make/build.py also work)
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build
cmake_minimum_required(VERSION 3.15)

if(NOT DEFINED CMAKE_C_COMPILER)
    set(CMAKE_C_COMPILER avr-gcc)
endif()
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

project(PillOS C)

set(TARGET PillOS)
set(FIRMWARE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/firmware)

file(GLOB SOURCES ${FIRMWARE_DIR}/*.c)
add_executable(${TARGET} ${SOURCES})

target_include_directories(${TARGET} PRIVATE ${FIRMWARE_DIR})
target_compile_definitions(${TARGET} PRIVATE F_CPU=16000000UL)

target_compile_options(${TARGET} PRIVATE
    -mmcu=atmega328p -std=c11 -O2 -g3 -Wall -Wextra
    -ffunction-sections -fdata-sections
)
target_link_options(${TARGET} PRIVATE
    -mmcu=atmega328p -Wl,--gc-sections
    -Wl,-Map=${TARGET}.map
)

add_custom_command(TARGET ${TARGET} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex -R .eeprom $<TARGET_FILE:${TARGET}> ${TARGET}.hex
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${TARGET}>
    COMMENT "Generating ${TARGET}.hex"
)
