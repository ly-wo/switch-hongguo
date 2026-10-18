cmake_minimum_required(VERSION 3.15)

set(BOREALIS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/deps/borealis)
set(BOREALIS_LIBRARY ${BOREALIS_DIR}/library)

include(${BOREALIS_LIBRARY}/cmake/commonOption.cmake)

set(PLATFORM_SWITCH ON CACHE BOOL "" FORCE)
set(USE_SDL2 ON CACHE BOOL "" FORCE)
# Switch SDL uses GL 4.3 core (see borealis sdl_video.cpp __SWITCH__); NanoVG must be GL3 not GLES2.
set(USE_GLES2 OFF CACHE BOOL "" FORCE)
set(USE_GLES3 OFF CACHE BOOL "" FORCE)
set(USE_GL2 OFF CACHE BOOL "" FORCE)
set(USE_GL3 ON CACHE BOOL "" FORCE)
set(BRLS_UNITY_BUILD OFF CACHE BOOL "" FORCE)

include(${BOREALIS_LIBRARY}/cmake/toolchain.cmake)

project(hongguo-native CXX C ASM)
set(CMAKE_CXX_STANDARD 17)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" HONGGUO_VERSION_RAW)
string(STRIP "${HONGGUO_VERSION_RAW}" APP_VERSION)
set(HONGGUO_APP_VERSION ${APP_VERSION})
set(HONGGUO_GENERATED_DIR ${CMAKE_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${HONGGUO_GENERATED_DIR}/hongguo)
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/core/include/hongguo/version.hpp.in
    ${HONGGUO_GENERATED_DIR}/hongguo/version.hpp
    @ONLY)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(HONGGUO_NRO_BASENAME "hongguo-native-debug")
    set(HONGGUO_NACP_TITLE "hongguo-native-debug")
else()
    set(HONGGUO_NRO_BASENAME "hongguo-native")
    set(HONGGUO_NACP_TITLE "hongguo-native")
endif()

set(APP_PLATFORM_OPTION -DHONGGUO_NATIVE)
find_package(PkgConfig REQUIRED)
set(ENV{PKG_CONFIG_PATH} "$ENV{DEVKITPRO}/portlibs/switch/lib/pkgconfig")
pkg_check_modules(MPV_DEPS REQUIRED IMPORTED_TARGET mpv)
list(APPEND APP_PLATFORM_LIB PkgConfig::MPV_DEPS curl mbedtls mbedx509 mbedcrypto z)

# CPR for HTTPS
set(BUILD_SHARED_LIBS OFF)
set(CPR_ENABLE_SSL ON)
set(CPR_USE_SYSTEM_CURL ON)
set(CPR_FORCE_MBEDTLS_BACKEND ON)
add_subdirectory(deps/cpr EXCLUDE_FROM_ALL)

add_library(pystring STATIC deps/pystring/pystring.cpp)
target_include_directories(pystring PUBLIC deps/pystring)

add_subdirectory(deps/borealis/library)
target_include_directories(borealis PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/core/include
    ${BOREALIS_DIR}/library/lib/core)
target_sources(borealis PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/core/src/wrap_spatial_focus.cpp)

set(CORE_SRC
    core/src/media_guard.cpp
    core/src/router_json.cpp
    core/src/html_scan.cpp
    core/src/url_util.cpp
    core/src/hongguo_web.cpp
    core/src/catalog.cpp
    core/src/search.cpp
    core/src/http_client.cpp
    core/src/history.cpp
    core/src/main_ui_layout.cpp
    core/src/native_log.cpp
    core/src/log_sanitize.cpp
    core/src/hgmedia_transport.cpp
    core/src/public_social.cpp
    core/src/player_yoga_layout.cpp
    core/src/telemetry.cpp
    core/src/screen_orientation.cpp
    core/src/orientation_mapping.cpp
)

add_library(hongguo_core STATIC ${CORE_SRC})
target_include_directories(hongguo_core PUBLIC ${HONGGUO_GENERATED_DIR} core/include
    ${BOREALIS_LIBRARY}/include/borealis/extern
    ${BOREALIS_LIBRARY}/include)
target_link_libraries(hongguo_core PUBLIC cpr::cpr borealis)
if(PLATFORM_SWITCH)
    target_compile_definitions(hongguo_core PUBLIC __SWITCH__ HAVE_LIBNX SWITCH)
endif()
target_compile_options(hongguo_core PRIVATE -ffunction-sections -fdata-sections)

set(APP_SRC
    app/main.cpp
    app/hongguo_activities.cpp
    app/hongguo_player_screen.cpp
    app/ui/layout_diagnostics.cpp
    app/ui/hongguo_player_view.cpp
    app/ui/hongguo_seek_slider.cpp
    app/ui/player_seek_controller.cpp
    app/ui/system_status_bar.cpp
    app/ui/player_chrome_button.cpp
    app/ui/chrome_icon_button.cpp
    app/ui/ui_theme.cpp
    app/ui/player_more_menu.cpp
    app/playback/mpv_core.cpp
    app/playback/event_helper.cpp
    app/playback/hgmedia_stream.cpp
    app/playback/media_protocol_log.cpp
    app/platform/early_guard_switch.cpp
    app/platform/frame_orientation_runtime.cpp
    ${BOREALIS_LIBRARY}/lib/platforms/switch/switch_wrapper.c
)

program_target(hongguo-native "${APP_SRC}")
set_target_properties(hongguo-native PROPERTIES UNITY_BUILD ${BRLS_UNITY_BUILD})
target_include_directories(hongguo-native PRIVATE
    app
    app/ui
    app/playback
    app/stubs
    ${HONGGUO_GENERATED_DIR}
    core/include
    ${APP_PLATFORM_INCLUDE})
target_compile_options(hongguo-native PRIVATE -ffunction-sections -fdata-sections -Wunused-variable ${APP_PLATFORM_OPTION})
target_link_libraries(hongguo-native PRIVATE borealis hongguo_core pystring ${APP_PLATFORM_LIB} avformat)
target_link_options(hongguo-native PRIVATE ${APP_PLATFORM_LINK_OPTION})

set(PROJECT_AUTHOR "hongguo-switch")
set(PROJECT_ICON ${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.jpg)

add_custom_target(${HONGGUO_NRO_BASENAME}.nro
    DEPENDS hongguo-native
    COMMAND ${NX_NACPTOOL_EXE} --create ${HONGGUO_NACP_TITLE} ${PROJECT_AUTHOR} ${APP_VERSION}
        ${HONGGUO_NRO_BASENAME}.nacp
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/resources ${CMAKE_BINARY_DIR}/resources
    COMMAND ${NX_ELF2NRO_EXE} hongguo-native.elf ${HONGGUO_NRO_BASENAME}.nro --icon=${PROJECT_ICON}
        --nacp=${HONGGUO_NRO_BASENAME}.nacp --romfsdir=${CMAKE_BINARY_DIR}/resources
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

add_subdirectory(forwarder EXCLUDE_FROM_ALL)
