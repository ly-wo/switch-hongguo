#!/usr/bin/env bash
# Self-test verify-artifacts.sh (embedded NACP + SHA256SUMS policy). No Switch build.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
VERIFY="$ROOT/native/scripts/verify-artifacts.sh"
FIXTURE_NRO="$ROOT/hardware-debug/2026-10-19/run10-v0111/hongguo-native.nro"
FIXTURE_DBG_NRO="$ROOT/hardware-debug/2026-10-19/run10-v0111/hongguo-native-debug.nro"
FIXTURE_DBG_ELF="$ROOT/hardware-debug/2026-10-19/run10-v0111/hongguo-native-debug.elf"

if [[ ! -f "$FIXTURE_NRO" ]]; then
  echo "skip: v0.1.11 fixture NRO not present ($FIXTURE_NRO)" >&2
  exit 0
fi

work="$(mktemp -d /tmp/hongguo-verify-selftest.XXXXXX)"
trap 'rm -rf "$work"' EXIT
VER="0.1.11"

cp -f "$FIXTURE_NRO" "$work/hongguo-native-${VER}.nro"
cp -f "${FIXTURE_NRO%.nro}.nacp" "$work/hongguo-native-${VER}.nacp" 2>/dev/null || true
cp -f "$FIXTURE_DBG_NRO" "$work/hongguo-native-debug-${VER}.nro"
cp -f "${FIXTURE_DBG_NRO%.nro}.nacp" "$work/hongguo-native-debug-${VER}.nacp" 2>/dev/null || true
cp -f "$FIXTURE_DBG_ELF" "$work/hongguo-native-debug-${VER}.elf"

python3 - "$work" "$VER" <<'PY'
import zipfile
from pathlib import Path
import sys

work, ver = sys.argv[1:3]
nro = Path(work) / f"hongguo-native-{ver}.nro"
zip_path = Path(work) / f"hongguo-native-{ver}-sd-install.zip"
entry = "switch/hongguo-native/hongguo-native.nro"
with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED) as zf:
    zf.write(nro, entry)
PY

echo '{}' > "$work/build-manifest.json"
printf 'placeholder\n' > "$work/forwarder-input-${VER}.zip"

(
  cd "$work"
  sha256sum \
    "hongguo-native-${VER}.nro" \
    "hongguo-native-debug-${VER}.nro" \
    "hongguo-native-debug-${VER}.elf" \
    "hongguo-native-${VER}-sd-install.zip" \
    "forwarder-input-${VER}.zip" \
    "build-manifest.json" \
    > SHA256SUMS
)

bash "$VERIFY" "$work" "$VER"

# Negative: wrong version should fail embedded NACP check.
if bash "$VERIFY" "$work" "9.9.9" 2>/dev/null; then
  echo "expected failure for wrong version" >&2
  exit 1
fi

# Negative: path traversal in SHA256SUMS.
bad="$(mktemp -d /tmp/hongguo-verify-bad.XXXXXX)"
cp -a "$work/." "$bad/"
digest="$(sha256sum "$work/hongguo-native-${VER}.nro" | awk '{print $1}')"
printf '%s  ../hongguo-native-%s.nro\n' "$digest" "$VER" > "$bad/SHA256SUMS"
if bash "$VERIFY" "$bad" "$VER" 2>/dev/null; then
  echo "expected failure for path traversal in SHA256SUMS" >&2
  exit 1
fi

echo "test-verify-artifacts: OK"
