cmake_minimum_required(VERSION 3.13)

if (NOT DEFINED ENV{DEVKITPRO})
    message(FATAL_ERROR "Set DEVKITPRO")
endif ()
set(DEVKITPRO $ENV{DEVKITPRO})
include(${DEVKITPRO}/cmake/Switch.cmake REQUIRED)

project(hongguo_forwarder C ASM)
set(PROJECT_TITLEID "0500ff00ffff1000")
set(PROJECT_AUTHOR "hongguo-switch")
if (NOT DEFINED HONGGUO_APP_VERSION)
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION" HONGGUO_FORWARDER_VERSION_RAW)
    string(STRIP "${HONGGUO_FORWARDER_VERSION_RAW}" HONGGUO_APP_VERSION)
endif ()

add_executable(hongguo_forwarder source/main.c source/trampoline.s)
target_link_libraries(hongguo_forwarder PRIVATE nx)
target_link_options(hongguo_forwarder PRIVATE -Wl,-wrap,exit)
target_compile_definitions(hongguo_forwarder PRIVATE VERSION="v2.4.5-hongguo")

add_custom_target(hongguo_forwarder.pfs0 DEPENDS hongguo_forwarder
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/exefs
        ${CMAKE_CURRENT_BINARY_DIR}/control
    COMMAND ${NX_ELF2NSO_EXE} ${CMAKE_CURRENT_BINARY_DIR}/hongguo_forwarder.elf ${CMAKE_CURRENT_BINARY_DIR}/exefs/main
    COMMAND ${NX_NPDMTOOL_EXE} ${CMAKE_CURRENT_SOURCE_DIR}/hongguo_forwarder.json
        ${CMAKE_CURRENT_BINARY_DIR}/exefs/main.npdm
    # nacptool on Windows is ANSI-only. This ASCII NACP is an intermediate;
    # pack-nsp.ps1 writes and verifies the UTF-8 Chinese title in all 16 slots.
    COMMAND ${NX_NACPTOOL_EXE} --create "Hongguo Native" ${PROJECT_AUTHOR} ${HONGGUO_APP_VERSION}
        ${CMAKE_CURRENT_BINARY_DIR}/control/control.nacp --titleid=${PROJECT_TITLEID}
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/../resources/icon.jpg
        ${CMAKE_CURRENT_BINARY_DIR}/control/icon_AmericanEnglish.dat
)
