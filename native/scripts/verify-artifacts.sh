#!/usr/bin/env bash
# Verify CI build outputs: embedded NRO NACP, ZIP layout, SHA256SUMS, optional sidecar NACP.
set -euo pipefail

OUT="${1:?usage: verify-artifacts.sh <artifact-dir> <version>}"
VERSION="${2:?usage: verify-artifacts.sh <artifact-dir> <version>}"

OUT="$(cd "$OUT" && pwd -P)"

RELEASE_NRO="hongguo-native-${VERSION}.nro"
DEBUG_NRO="hongguo-native-debug-${VERSION}.nro"
DEBUG_ELF="hongguo-native-debug-${VERSION}.elf"
SD_ZIP="hongguo-native-${VERSION}-sd-install.zip"
FWD_ZIP="forwarder-input-${VERSION}.zip"
MANIFEST="build-manifest.json"
SUMS="SHA256SUMS"

for f in "$RELEASE_NRO" "$DEBUG_NRO" "$DEBUG_ELF" "$SD_ZIP" "$FWD_ZIP" "$MANIFEST" "$SUMS"; do
  if [[ ! -f "$OUT/$f" ]]; then
    echo "missing artifact: $OUT/$f" >&2
    exit 1
  fi
done

python3 - "$VERSION" "$OUT" "$RELEASE_NRO" "$DEBUG_NRO" "$SD_ZIP" "$SUMS" "$MANIFEST" <<'PY'
import hashlib
import re
import struct
import sys
import zipfile
from pathlib import Path

version, out_dir, release_name, debug_name, sd_zip_name, sums_name, manifest_name = sys.argv[1:8]
out = Path(out_dir)

REQUIRED = (
    release_name,
    debug_name,
    f"hongguo-native-debug-{version}.elf",
    sd_zip_name,
    f"forwarder-input-{version}.zip",
    manifest_name,
)

HEX64 = re.compile(r"^[0-9a-f]{64}$")


def read_embedded_nacp(nro: Path) -> bytes:
    data = nro.read_bytes()
    if len(data) < 0x1C:
        raise ValueError(f"{nro}: too small for NRO header")
    if data[0x10:0x14] != b"NRO0":
        raise ValueError(f"{nro}: expected NRO0 at 0x10, got {data[0x10:0x14]!r}")
    asset_offset = struct.unpack_from("<I", data, 0x18)[0]
    if asset_offset < 0x20 or asset_offset >= len(data):
        raise ValueError(f"{nro}: asset offset 0x{asset_offset:x} out of bounds")
    if data[asset_offset : asset_offset + 4] != b"ASET":
        raise ValueError(f"{nro}: expected ASET at 0x{asset_offset:x}")
    if asset_offset + 0x28 > len(data):
        raise ValueError(f"{nro}: ASET header truncated")
    nacp_rel, nacp_size = struct.unpack_from("<QQ", data, asset_offset + 0x18)
    if nacp_size != 0x4000:
        raise ValueError(f"{nro}: embedded NACP size {nacp_size} != 0x4000")
    nacp_start = asset_offset + nacp_rel
    nacp_end = nacp_start + nacp_size
    if nacp_start < asset_offset or nacp_end > len(data):
        raise ValueError(f"{nro}: embedded NACP [0x{nacp_start:x},0x{nacp_end:x}) outside file")
    return data[nacp_start:nacp_end]


def nacp_display_version(nacp: bytes) -> str:
    if len(nacp) < 0x3070:
        raise ValueError("NACP too small for display version")
    return nacp[0x3060:0x3070].split(b"\0", 1)[0].decode("utf-8")


def verify_nro_embedded(nro: Path, expected_version: str) -> None:
    nacp = read_embedded_nacp(nro)
    ver = nacp_display_version(nacp)
    if ver != expected_version:
        raise ValueError(f"{nro}: embedded NACP version {ver!r} != {expected_version!r}")
    sidecar = nro.with_suffix(".nacp")
    if sidecar.is_file():
        side_ver = nacp_display_version(sidecar.read_bytes())
        if side_ver != ver:
            raise ValueError(f"{nro}: sidecar NACP version {side_ver!r} != embedded {ver!r}")


def verify_zip_release(sd_zip: Path, release_nro: Path) -> None:
    entry = "switch/hongguo-native/hongguo-native.nro"
    with zipfile.ZipFile(sd_zip) as zf:
        if entry not in zf.namelist():
            raise ValueError(f"{sd_zip}: missing {entry}")
        z_hash = hashlib.sha256(zf.read(entry)).hexdigest()
    r_hash = hashlib.sha256(release_nro.read_bytes()).hexdigest()
    if z_hash != r_hash:
        raise ValueError("ZIP embedded NRO SHA256 != release NRO")


def parse_sha256sums(path: Path) -> dict[str, str]:
    if not path.is_file() or path.stat().st_size == 0:
        raise ValueError(f"{path}: empty or missing")
    entries: dict[str, str] = {}
    for lineno, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip():
            continue
        parts = line.split()
        if len(parts) != 2:
            raise ValueError(f"{path}:{lineno}: expected 'hash  filename'")
        digest, name = parts
        if not HEX64.match(digest):
            raise ValueError(f"{path}:{lineno}: invalid digest")
        if name != Path(name).name or name in (".", ".."):
            raise ValueError(f"{path}:{lineno}: rejected filename {name!r}")
        if ".." in name or name.startswith("/") or "\\" in name:
            raise ValueError(f"{path}:{lineno}: path traversal in {name!r}")
        if name in entries:
            raise ValueError(f"{path}:{lineno}: duplicate entry {name!r}")
        entries[name] = digest
    return entries


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


verify_nro_embedded(out / release_name, version)
verify_nro_embedded(out / debug_name, version)
verify_zip_release(out / sd_zip_name, out / release_name)

sums_path = out / sums_name
parsed = parse_sha256sums(sums_path)
for name in REQUIRED:
    if name not in parsed:
        raise ValueError(f"{sums_path}: missing required entry {name!r}")
for name, expected in parsed.items():
    target = out / name
    if not target.is_file() or target.stat().st_size == 0:
        raise ValueError(f"{sums_path}: file missing or empty: {name!r}")
    actual = sha256_file(target)
    if actual != expected:
        raise ValueError(f"{sums_path}: hash mismatch for {name!r}")

extra = set(parsed) - set(REQUIRED)
if extra:
    raise ValueError(f"{sums_path}: unexpected entries: {sorted(extra)}")

print("verify-artifacts: embedded NACP, ZIP, SHA256SUMS OK")
PY

echo "verify-artifacts: all checks passed"
