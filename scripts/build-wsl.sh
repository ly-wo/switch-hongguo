#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
export DEVKITPRO=/opt/devkitpro
export DEVKITA64="$DEVKITPRO/devkitA64"
export PATH="$DEVKITPRO/tools/bin:$DEVKITA64/bin:$PATH"

LOG="$ROOT/dist/build.log"
mkdir -p "$ROOT/dist" "$ROOT/sd_install/switch"

echo "=== hongguo-switch build $(date -Iseconds) ===" | tee "$LOG"

# devkitA64 rules
if [[ ! -f "$DEVKITPRO/devkitA64/base_rules" ]]; then
  tar -xzf /opt/dkp-cache/devkita64-rules.tar.gz -C /tmp
  install -D -m 0644 /tmp/devkita64-rules-master/base_rules /opt/devkitpro/devkitA64/base_rules
  install -D -m 0644 /tmp/devkita64-rules-master/base_tools /opt/devkitpro/devkitA64/base_tools
fi

# host tools
if [[ ! -x "$DEVKITPRO/tools/bin/bin2s" ]]; then
  mkdir -p "$DEVKITPRO/tools/bin"
  gcc -O2 -o "$DEVKITPRO/tools/bin/bin2s" \
    "$ROOT/tools/general-tools-master/bin2s.c" 2>>"$LOG" || \
    gcc -O2 -o "$DEVKITPRO/tools/bin/bin2s" \
    -x c - <<< "$(tar -xOf "$ROOT/tools/general-tools.tar.gz" general-tools-master/bin2s.c)"
fi

if [[ ! -x "$DEVKITPRO/tools/bin/elf2nro" ]]; then
  export DEBIAN_FRONTEND=noninteractive
  apt-get install -y -qq liblz4-dev zlib1g-dev >/dev/null 2>&1 || true
  ST="$ROOT/.build/switch-tools-1.13.1"
  rm -rf "$ST"
  mkdir -p "$ST"
  tar -xzf /opt/dkp-cache/switch-tools-1.13.1.tar.gz -C "$ST" --strip-components=1
  gcc -O2 -I"$ST/src" "$ST/src/sha256.c" "$ST/src/romfs.c" "$ST/src/filepath.c" \
    "$ST/src/elf2nro.c" -llz4 -lz -o "$DEVKITPRO/tools/bin/elf2nro"
  gcc -O2 -I"$ST/src" "$ST/src/nacptool.c" -o "$DEVKITPRO/tools/bin/nacptool"
fi

# libnx
if [[ ! -f "$DEVKITPRO/libnx/lib/libnx.a" ]]; then
  LN="$ROOT/.build/libnx-4.12.0"
  rm -rf "$LN"
  mkdir -p "$LN"
  tar -xzf /opt/dkp-cache/libnx-4.12.0.tar.gz -C "$LN" --strip-components=1
  make -C "$LN" install DESTDIR= 2>>"$LOG"
fi

# node tests
node "$ROOT/test/bridge-logic.test.js" | tee -a "$LOG"

# switch nro
make -C "$ROOT/switch" clean all 2>>"$LOG"
cp -f "$ROOT/switch/hongguo-switch.nro" "$ROOT/dist/hongguo-switch.nro"
cp -f "$ROOT/switch/hongguo-switch.nro" "$ROOT/sd_install/switch/hongguo-switch.nro"

ELF="$ROOT/switch/hongguo-switch.elf"
{
  echo "--- file elf ---"
  file "$ELF"
  readelf -h "$ELF" | sed -n '1,20p'
  echo "--- nro magic ---"
  dd if="$ROOT/dist/hongguo-switch.nro" bs=1 count=4 2>/dev/null | xxd -p
  echo "--- sha256 ---"
  sha256sum "$ROOT/dist/hongguo-switch.nro" "$ELF"
} | tee -a "$LOG"

echo "BUILD_OK" | tee -a "$LOG"
