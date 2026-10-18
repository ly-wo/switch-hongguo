#!/usr/bin/env bash
# Linux/WSL host regression tests (no devkitPro). Uses committed fixtures only.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
HOST_TESTS="$ROOT/native/host-tests"
FIX="${HONGGUO_FIXTURE_DIR:-$HOST_TESTS/fixtures}"
JOBS="${HONGGUO_PARALLEL_JOBS:-$(nproc 2>/dev/null || echo 4)}"
BUILD_ROOT="${HONGGUO_HOST_BUILD_ROOT:-}"

bash "$ROOT/native/scripts/validate-fixtures.sh"

if [[ -z "$BUILD_ROOT" ]]; then
  BUILD_DIR="$(mktemp -d /tmp/hongguo-host-tests.XXXXXX)"
  SAN_BUILD="$(mktemp -d /tmp/hongguo-host-san.XXXXXX)"
  CLEANUP=1
else
  mkdir -p "$BUILD_ROOT"
  BUILD_DIR="$BUILD_ROOT/release"
  SAN_BUILD="$BUILD_ROOT/sanitizer"
  CLEANUP=0
fi

cmake -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release -DHONGGUO_FIXTURE_DIR="$FIX" "$HOST_TESTS"
cmake --build "$BUILD_DIR" -j"$JOBS"

tests=(
  hongguo_parser_test
  hongguo_telemetry_test
  hongguo_layout_yoga_test
  hongguo_layout_reentry_test
  hongguo_log_sanitize_test
  hongguo_hgmedia_transport_test
  hongguo_public_social_test
  hongguo_player_episode_grid_test
  hongguo_player_layout_yoga_test
  hongguo_player_side_panel_yoga_test
  hongguo_seek_mapping_test
  hongguo_player_state_test
  hongguo_player_natural_eof_test
  hongguo_player_overlay_timer_test
  hongguo_player_overlay_runtime_test
  hongguo_catalog_filters_test
  hongguo_screen_orientation_test
  hongguo_mpv_orientation_vertex_test
  hongguo_wrap_spatial_focus_test
)

for t in "${tests[@]}"; do
  "$BUILD_DIR/$t"
done

cmake -B "$SAN_BUILD" -DCMAKE_BUILD_TYPE=Debug -DHONGGUO_FIXTURE_DIR="$FIX" "$HOST_TESTS"
cmake --build "$SAN_BUILD" -j"$JOBS" --target hongguo_log_sanitize_sanitizer_test
"$SAN_BUILD/hongguo_log_sanitize_sanitizer_test"

if [[ "$CLEANUP" -eq 1 ]]; then
  echo "host test build directories: $BUILD_DIR $SAN_BUILD"
else
  echo "host test build directories (retained): $BUILD_DIR $SAN_BUILD"
fi

echo "host tests OK"
