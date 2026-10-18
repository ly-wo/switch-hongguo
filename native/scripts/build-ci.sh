#!/usr/bin/env bash
# Portable Switch CI build (Linux / devkitPro container). No prod.keys / NSP output.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
NATIVE="$ROOT/native"
VERSION="$(tr -d '\r\n' < "$NATIVE/VERSION")"
JOBS="${HONGGUO_PARALLEL_JOBS:-$(nproc 2>/dev/null || echo 4)}"
DKP_IMAGE="${HONGGUO_DKP_IMAGE:-devkitpro/devkita64:20251117}"

export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITA64="${DEVKITA64:-$DEVKITPRO/devkitA64}"
export PATH="$DEVKITPRO/tools/bin:$DEVKITA64/bin:$PATH"

if [[ -n "${GITHUB_REF:-}" && "$GITHUB_REF" == refs/tags/v* ]]; then
  tag="${GITHUB_REF#refs/tags/}"
  if [[ "$tag" != "v$VERSION" ]]; then
    echo "tag $tag does not match native/VERSION v$VERSION" >&2
    exit 1
  fi
fi

validate_out_dir() {
  local candidate="$1"
  if [[ "$candidate" != /* ]]; then
    echo "HONGGUO_CI_OUT must be an absolute path: $candidate" >&2
    exit 1
  fi
  if [[ "$candidate" == "/" ]]; then
    echo "refusing HONGGUO_CI_OUT=/" >&2
    exit 1
  fi
  if [[ -n "${HOME:-}" && "$candidate" == "$HOME" ]]; then
    echo "refusing HONGGUO_CI_OUT=\$HOME" >&2
    exit 1
  fi
  if [[ "$candidate" == "$ROOT" ]]; then
    echo "refusing HONGGUO_CI_OUT=repository root" >&2
    exit 1
  fi
  if [[ "$candidate" == "$ROOT"/* ]]; then
    echo "refusing HONGGUO_CI_OUT under repository (use /tmp): $candidate" >&2
    exit 1
  fi
  case "$ROOT" in
    "$candidate"|"$candidate"/*)
      echo "refusing HONGGUO_CI_OUT as ancestor of repository: $candidate" >&2
      exit 1
      ;;
  esac
  if [[ -e "$candidate" ]]; then
    if [[ ! -d "$candidate" ]]; then
      echo "HONGGUO_CI_OUT exists and is not a directory: $candidate" >&2
      exit 1
    fi
    if [[ -n "$(ls -A "$candidate" 2>/dev/null)" ]]; then
      echo "refusing nonempty HONGGUO_CI_OUT (use an empty directory or omit for mktemp): $candidate" >&2
      exit 1
    fi
  else
    mkdir -p "$candidate"
  fi
  OUT="$(cd "$candidate" && pwd -P)"
}

resolve_out_dir() {
  if [[ -n "${HONGGUO_CI_OUT:-}" ]]; then
    validate_out_dir "$HONGGUO_CI_OUT"
  else
    OUT="$(mktemp -d /tmp/hongguo-ci-out.XXXXXX)"
  fi
}

install_dkp_packages() {
  if ! command -v dkp-pacman >/dev/null 2>&1; then
    echo "dkp-pacman not found (expected in devkitPro container)" >&2
    exit 1
  fi
  local pkgs=(
    switch-dev
    switch-libmpv
    switch-curl
    switch-ffmpeg
    switch-sdl2
  )
  dkp-pacman -Syu --noconfirm "${pkgs[@]}"
}

maybe_install_host_tools() {
  if command -v cmake >/dev/null && command -v ninja >/dev/null && command -v python3 >/dev/null; then
    return 0
  fi
  if command -v apt-get >/dev/null 2>&1; then
    export DEBIAN_FRONTEND=noninteractive
    apt-get update -qq
    apt-get install -y -qq cmake ninja-build python3 zip pkg-config
  fi
}

verify_mpv_pkg() {
  export PKG_CONFIG_PATH="$DEVKITPRO/portlibs/switch/lib/pkgconfig"
  if ! pkg-config --exists mpv; then
    echo "pkg-config mpv missing after dkp-pacman install" >&2
    exit 1
  fi
  echo "mpv pkg-config: $(pkg-config --modversion mpv)"
}

build_one() {
  local build_type="$1"
  local build_dir="$2"
  local nro_target="$3"
  cmake -B "$build_dir" -DCMAKE_BUILD_TYPE="$build_type" -G Ninja "$NATIVE"
  cmake --build "$build_dir" -j"$JOBS" --target "$nro_target" hongguo_forwarder.pfs0
}

write_build_manifest() {
  local release_build="$1"
  local debug_build="$2"
  local manifest="$OUT/build-manifest.json"
  python3 - "$manifest" "$VERSION" "$DKP_IMAGE" "${GITHUB_SHA:-}" "$release_build" "$debug_build" <<'PY'
import json
import os
import subprocess
import sys
from datetime import datetime, timezone

manifest_path, version, image, gh_sha, rel_build, dbg_build = sys.argv[1:7]

def pacman_versions():
    names = [
        "switch-dev",
        "switch-libmpv",
        "switch-curl",
        "switch-ffmpeg",
        "switch-sdl2",
        "devkitA64",
    ]
    out = {}
    for name in names:
        try:
            line = subprocess.check_output(
                ["dkp-pacman", "-Q", name], text=True, stderr=subprocess.DEVNULL
            ).strip()
            out[name] = line
        except (subprocess.CalledProcessError, FileNotFoundError):
            out[name] = None
    return out

data = {
    "schema": 1,
    "version": version,
    "built_at": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
    "devkitpro_container_image": image,
    "github_sha": gh_sha or None,
    "native_version_file": version,
    "release_build_dir": os.path.basename(rel_build),
    "debug_build_dir": os.path.basename(dbg_build),
    "dkp_packages": pacman_versions(),
    "artifacts": [
        f"hongguo-native-{version}.nro",
        f"hongguo-native-debug-{version}.nro",
        f"hongguo-native-debug-{version}.elf",
        f"hongguo-native-{version}-sd-install.zip",
        f"forwarder-input-{version}.zip",
        "build-manifest.json",
        "SHA256SUMS",
    ],
}
with open(manifest_path, "w", encoding="utf-8") as stream:
    json.dump(data, stream, indent=2)
    stream.write("\n")
PY
}

stage_artifacts() {
  local release_build="$1"
  local debug_build="$2"

  local rel_nro="$OUT/hongguo-native-${VERSION}.nro"
  local dbg_nro="$OUT/hongguo-native-debug-${VERSION}.nro"
  local dbg_elf="$OUT/hongguo-native-debug-${VERSION}.elf"
  local rel_nacp="$OUT/hongguo-native-${VERSION}.nacp"
  local dbg_nacp="$OUT/hongguo-native-debug-${VERSION}.nacp"
  local sd_zip="$OUT/hongguo-native-${VERSION}-sd-install.zip"

  cp -f "$release_build/hongguo-native.nro" "$rel_nro"
  cp -f "$release_build/hongguo-native.nacp" "$rel_nacp"
  cp -f "$debug_build/hongguo-native-debug.nro" "$dbg_nro"
  cp -f "$debug_build/hongguo-native-debug.nacp" "$dbg_nacp"
  cp -f "$debug_build/hongguo-native.elf" "$dbg_elf"

  local stage
  stage="$(mktemp -d /tmp/hongguo-sd-stage.XXXXXX)"
  mkdir -p "$stage/switch/hongguo-native"
  cp -f "$rel_nro" "$stage/switch/hongguo-native/hongguo-native.nro"
  (cd "$stage" && zip -qr "$sd_zip" switch)
  rm -rf "$stage"

  local bundle
  bundle="$(mktemp -d /tmp/hongguo-forwarder-bundle.XXXXXX)"
  python3 "$NATIVE/scripts/forwarder-package.py" prepare \
    --bundle "$bundle" \
    --main "$release_build/forwarder/exefs/main" \
    --npdm "$release_build/forwarder/exefs/main.npdm" \
    --nacp "$release_build/forwarder/control/control.nacp" \
    --icon "$NATIVE/resources/icon.jpg" \
    --nro "$rel_nro" \
    --version "$VERSION" \
    --title-id 0500ff00ffff1000
  python3 "$NATIVE/scripts/forwarder-package.py" verify --bundle "$bundle"
  (cd "$bundle" && zip -qr "$OUT/forwarder-input-${VERSION}.zip" .)
  rm -rf "$bundle"

  write_build_manifest "$release_build" "$debug_build"

  (
    cd "$OUT"
    sha256sum \
      "hongguo-native-${VERSION}.nro" \
      "hongguo-native-debug-${VERSION}.nro" \
      "hongguo-native-debug-${VERSION}.elf" \
      "hongguo-native-${VERSION}-sd-install.zip" \
      "forwarder-input-${VERSION}.zip" \
      "build-manifest.json" \
      > SHA256SUMS
  )

  bash "$NATIVE/scripts/verify-artifacts.sh" "$OUT" "$VERSION"
}

main() {
  resolve_out_dir
  maybe_install_host_tools
  install_dkp_packages
  verify_mpv_pkg

  local rel_build="$NATIVE/build-ci-release"
  local dbg_build="$NATIVE/build-ci-debug"

  build_one Release "$rel_build" hongguo-native.nro
  build_one Debug "$dbg_build" hongguo-native-debug.nro

  stage_artifacts "$rel_build" "$dbg_build"
  echo "CI build OK → $OUT (version $VERSION)"
}

main "$@"
