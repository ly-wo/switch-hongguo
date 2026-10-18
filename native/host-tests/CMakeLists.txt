cmake_minimum_required(VERSION 3.15)
project(hongguo_host_tests CXX)
set(CMAKE_CXX_STANDARD 17)

if(NOT HONGGUO_FIXTURE_DIR)
    set(HONGGUO_FIXTURE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/fixtures" CACHE PATH "Parser HTML fixtures")
endif()

set(BOREALIS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../deps/borealis)
set(YOGA_DIR ${BOREALIS_DIR}/library/lib/extern/yoga)
add_subdirectory(${YOGA_DIR}/yoga ${CMAKE_BINARY_DIR}/yogacore-host EXCLUDE_FROM_ALL)
set(CORE_SRC
    ../core/src/media_guard.cpp
    ../core/src/router_json.cpp
    ../core/src/html_scan.cpp
    ../core/src/url_util.cpp
    ../core/src/hongguo_web.cpp
    ../core/src/catalog.cpp
    ../core/src/search.cpp
)

add_executable(hongguo_parser_test parser_test.cpp ${CORE_SRC})
target_include_directories(hongguo_parser_test PRIVATE ../core/include
    ${BOREALIS_DIR}/library/include/borealis/extern)
target_compile_definitions(hongguo_parser_test PRIVATE HONGGUO_FIXTURE_DIR="${HONGGUO_FIXTURE_DIR}")

add_executable(hongguo_telemetry_test telemetry_test.cpp ../core/src/telemetry.cpp)
target_include_directories(hongguo_telemetry_test PRIVATE ../core/include)

add_executable(hongguo_layout_yoga_test layout_yoga_test.cpp ../core/src/main_ui_layout.cpp)
target_link_libraries(hongguo_layout_yoga_test PRIVATE yogacore)
target_include_directories(hongguo_layout_yoga_test PRIVATE ${YOGA_DIR} ../core/include)

add_executable(hongguo_layout_reentry_test layout_reentry_test.cpp ../core/src/main_ui_layout.cpp)
target_link_libraries(hongguo_layout_reentry_test PRIVATE yogacore)
target_include_directories(hongguo_layout_reentry_test PRIVATE ${YOGA_DIR} ../core/include)

add_executable(hongguo_log_sanitize_test log_sanitize_test.cpp ../core/src/log_sanitize.cpp ../core/src/native_log.cpp)
target_include_directories(hongguo_log_sanitize_test PRIVATE ../core/include)

add_executable(hongguo_hgmedia_transport_test hgmedia_transport_test.cpp ../core/src/hgmedia_transport.cpp)
target_include_directories(hongguo_hgmedia_transport_test PRIVATE ../core/include)

add_executable(hongguo_public_social_test public_social_test.cpp ../core/src/public_social.cpp ../core/src/router_json.cpp
    ../core/src/html_scan.cpp)
target_include_directories(hongguo_public_social_test PRIVATE ../core/include
    ${BOREALIS_DIR}/library/include/borealis/extern)
target_compile_definitions(hongguo_public_social_test PRIVATE HONGGUO_FIXTURE_DIR="${HONGGUO_FIXTURE_DIR}")

add_executable(hongguo_player_episode_grid_test player_episode_grid_test.cpp)
target_include_directories(hongguo_player_episode_grid_test PRIVATE ../core/include)

add_executable(hongguo_player_layout_yoga_test player_layout_yoga_test.cpp ../core/src/player_yoga_layout.cpp)
target_link_libraries(hongguo_player_layout_yoga_test PRIVATE yogacore)
target_include_directories(hongguo_player_layout_yoga_test PRIVATE ${YOGA_DIR})

add_executable(hongguo_player_side_panel_yoga_test player_side_panel_yoga_test.cpp ../core/src/player_yoga_layout.cpp)
target_link_libraries(hongguo_player_side_panel_yoga_test PRIVATE yogacore)
target_include_directories(hongguo_player_side_panel_yoga_test PRIVATE ${YOGA_DIR} ../core/include)

add_executable(hongguo_seek_mapping_test seek_mapping_test.cpp)
target_include_directories(hongguo_seek_mapping_test PRIVATE ../core/include)

add_executable(hongguo_player_state_test player_state_test.cpp)
target_include_directories(hongguo_player_state_test PRIVATE ../core/include ../app)

add_executable(hongguo_player_natural_eof_test player_natural_eof_test.cpp)
target_include_directories(hongguo_player_natural_eof_test PRIVATE ../core/include ../app)

add_executable(hongguo_player_overlay_timer_test player_overlay_timer_test.cpp)
target_include_directories(hongguo_player_overlay_timer_test PRIVATE ../core/include)

add_executable(hongguo_player_overlay_runtime_test player_overlay_runtime_test.cpp)
target_include_directories(hongguo_player_overlay_runtime_test PRIVATE ../core/include)

add_executable(hongguo_catalog_filters_test catalog_filters_test.cpp)
target_include_directories(hongguo_catalog_filters_test PRIVATE ../core/include)

add_executable(hongguo_screen_orientation_test screen_orientation_test.cpp ../core/src/screen_orientation.cpp
    ../core/src/orientation_mapping.cpp)
target_include_directories(hongguo_screen_orientation_test PRIVATE ../core/include)

add_executable(hongguo_mpv_orientation_vertex_test mpv_orientation_vertex_test.cpp ../core/src/orientation_mapping.cpp)
target_include_directories(hongguo_mpv_orientation_vertex_test PRIVATE ../core/include)

add_executable(hongguo_wrap_spatial_focus_test wrap_spatial_focus_test.cpp ../core/src/wrap_spatial_focus.cpp)
target_include_directories(hongguo_wrap_spatial_focus_test PRIVATE ../core/include)

target_include_directories(hongguo_player_layout_yoga_test PRIVATE ../core/include)

add_executable(hongguo_log_sanitize_sanitizer_test log_sanitize_sanitizer_test.cpp ../core/src/log_sanitize.cpp
    ../core/src/native_log.cpp)
target_include_directories(hongguo_log_sanitize_sanitizer_test PRIVATE ../core/include)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_compile_options(hongguo_log_sanitize_sanitizer_test PRIVATE -fsanitize=address,undefined)
    target_link_options(hongguo_log_sanitize_sanitizer_test PRIVATE -fsanitize=address,undefined)
endif()

if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(hongguo_parser_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_telemetry_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_layout_yoga_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_layout_reentry_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_log_sanitize_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_hgmedia_transport_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_public_social_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_player_layout_yoga_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_player_side_panel_yoga_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_player_episode_grid_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_seek_mapping_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_player_state_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_player_natural_eof_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_player_overlay_timer_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_player_overlay_runtime_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_catalog_filters_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_screen_orientation_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_mpv_orientation_vertex_test PRIVATE -UNDEBUG)
    target_compile_options(hongguo_log_sanitize_sanitizer_test PRIVATE -UNDEBUG)
endif()

# Fixtures live in native/host-tests/fixtures (validated by native/scripts/validate-fixtures.sh).
