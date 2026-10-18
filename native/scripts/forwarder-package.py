#!/usr/bin/env python3
"""Prepare and verify Hongguo forwarder inputs without handling private keys."""

from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import struct
import sys
from pathlib import Path


TITLE = "红果原生"
PUBLISHER = "hongguo-switch"
LANGUAGES = (
    "AmericanEnglish",
    "BritishEnglish",
    "Japanese",
    "French",
    "German",
    "LatinAmericanSpanish",
    "Spanish",
    "Italian",
    "Dutch",
    "CanadianFrench",
    "Portuguese",
    "Russian",
    "Korean",
    "TraditionalChinese",
    "SimplifiedChinese",
    "BrazilianPortuguese",
)


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest().upper()


def read_u32(data: bytes, offset: int) -> int:
    return struct.unpack_from("<I", data, offset)[0]


def read_u64(data: bytes, offset: int) -> int:
    return struct.unpack_from("<Q", data, offset)[0]


def write_u32(data: bytearray, offset: int, value: int) -> None:
    struct.pack_into("<I", data, offset, value)


def write_u64(data: bytearray, offset: int, value: int) -> None:
    struct.pack_into("<Q", data, offset, value)


def fixed_utf8(value: str, size: int) -> bytes:
    encoded = value.encode("utf-8")
    if len(encoded) >= size:
        raise ValueError(f"UTF-8 value is too long for {size}-byte field")
    return encoded + bytes(size - len(encoded))


def patch_nacp(source: Path, destination: Path, version: str, title_id: int) -> None:
    data = bytearray(source.read_bytes())
    if len(data) != 0x4000:
        raise ValueError(f"NACP must be exactly 0x4000 bytes: {source}")
    for index in range(16):
        base = index * 0x300
        data[base : base + 0x200] = fixed_utf8(TITLE, 0x200)
        data[base + 0x200 : base + 0x300] = fixed_utf8(PUBLISHER, 0x100)
    data[0x3025] = 0  # StartupUserAccount: None
    data[0x3141] = 0  # StartupUserAccountOption: None
    write_u32(data, 0x302C, 0xFFFF)
    data[0x3060:0x3070] = fixed_utf8(version, 0x10)
    write_u64(data, 0x3038, title_id)
    write_u64(data, 0x3070, title_id + 0x1000)
    write_u64(data, 0x3078, title_id)
    for index in range(8):
        write_u64(data, 0x30B0 + index * 8, title_id)
    destination.write_bytes(data)


def verify_npdm(path: Path, title_id: int) -> dict[str, str]:
    data = path.read_bytes()
    if len(data) < 0x80 or data[:4] != b"META":
        raise ValueError(f"invalid META NPDM: {path}")
    aci0 = read_u32(data, 0x70)
    acid = read_u32(data, 0x78)
    if aci0 + 0x18 > len(data) or acid + 0x220 > len(data):
        raise ValueError("NPDM section offset is out of bounds")
    actual = read_u64(data, aci0 + 0x10)
    minimum = read_u64(data, acid + 0x210)
    maximum = read_u64(data, acid + 0x218)
    if (actual, minimum, maximum) != (title_id, title_id, title_id):
        raise ValueError("NPDM program ID/range mismatch")
    return {
        "program_id": f"{actual:016x}",
        "program_id_range": f"{minimum:016x}-{maximum:016x}",
    }


def decode_field(data: bytes, offset: int, size: int) -> str:
    return data[offset : offset + size].split(b"\0", 1)[0].decode("utf-8")


def verify_nacp(path: Path, version: str, title_id: int) -> dict[str, object]:
    data = path.read_bytes()
    if len(data) != 0x4000:
        raise ValueError("NACP size is not 0x4000")
    for index in range(16):
        base = index * 0x300
        if decode_field(data, base, 0x200) != TITLE:
            raise ValueError(f"NACP title slot {index} is not {TITLE}")
        if decode_field(data, base + 0x200, 0x100) != PUBLISHER:
            raise ValueError(f"NACP publisher slot {index} mismatch")
    if decode_field(data, 0x3060, 0x10) != version:
        raise ValueError("NACP display version mismatch")
    if data[0x3025] != 0 or data[0x3141] != 0:
        raise ValueError("NACP unexpectedly requires a startup user")
    ids = [read_u64(data, 0x3038), read_u64(data, 0x3078)]
    ids.extend(read_u64(data, 0x30B0 + index * 8) for index in range(8))
    if any(value != title_id for value in ids):
        raise ValueError("NACP base application IDs do not agree")
    if read_u64(data, 0x3070) != title_id + 0x1000:
        raise ValueError("NACP add-on-content base ID mismatch")
    return {
        "title": TITLE,
        "title_slots": 16,
        "display_version": version,
        "startup_user_account": 0,
        "startup_user_account_option": 0,
        "supported_language_flags": f"0x{read_u32(data, 0x302C):08x}",
        "base_application_id": f"{title_id:016x}",
    }


def verify_icon(path: Path) -> None:
    data = path.read_bytes()
    if len(data) < 4 or not data.startswith(b"\xff\xd8") or not data.endswith(b"\xff\xd9"):
        raise ValueError(f"icon is not a complete JPEG: {path}")


def known_files(bundle: Path) -> list[Path]:
    files = [
        bundle / "exefs" / "main",
        bundle / "exefs" / "main.npdm",
        bundle / "control" / "control.nacp",
        bundle / "sd" / "switch" / "hongguo-native" / "hongguo-native.nro",
        bundle / "README.txt",
    ]
    files.extend(bundle / "control" / f"icon_{language}.dat" for language in LANGUAGES)
    return files


def write_manifest(bundle: Path, version: str, title_id: int) -> None:
    entries = {}
    for path in known_files(bundle):
        relative = path.relative_to(bundle).as_posix()
        entries[relative] = {"size": path.stat().st_size, "sha256": sha256(path)}
    manifest = {
        "schema": 1,
        "title": TITLE,
        "publisher": PUBLISHER,
        "version": version,
        "base_application_id": f"{title_id:016x}",
        "canonical_sd_nro_path": "sdmc:/switch/hongguo-native/hongguo-native.nro",
        "files": entries,
    }
    (bundle / "manifest.json").write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
    )


def prepare(args: argparse.Namespace) -> None:
    bundle = args.bundle.resolve()
    exefs = bundle / "exefs"
    control = bundle / "control"
    nro_dir = bundle / "sd" / "switch" / "hongguo-native"
    for directory in (bundle, exefs, control, nro_dir):
        directory.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(args.main, exefs / "main")
    shutil.copyfile(args.npdm, exefs / "main.npdm")
    patch_nacp(args.nacp, control / "control.nacp", args.version, args.title_id)
    verify_icon(args.icon)
    for language in LANGUAGES:
        shutil.copyfile(args.icon, control / f"icon_{language}.dat")
    shutil.copyfile(args.nro, nro_dir / "hongguo-native.nro")
    (bundle / "README.txt").write_text(
        "红果原生 forwarder input bundle\n"
        f"Version: {args.version}\n"
        f"Base application ID: {args.title_id:016x}\n"
        "Desktop title: 红果原生 (all 16 NACP language slots)\n"
        "Canonical SD payload: sdmc:/switch/hongguo-native/hongguo-native.nro\n"
        "This bundle is unsigned input, not an NSP. Packing requires the user's own prod.keys.\n"
        "Use native/scripts/pack-nsp.ps1 -VerifyOnly to revalidate it.\n",
        encoding="utf-8",
    )
    write_manifest(bundle, args.version, args.title_id)
    verify_bundle(bundle)


def verify_bundle(bundle: Path, verify_manifest_hashes: bool = True) -> dict[str, object]:
    manifest_path = bundle / "manifest.json"
    if not manifest_path.is_file():
        raise ValueError(f"prepared manifest missing: {manifest_path}")
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    if manifest.get("schema") != 1:
        raise ValueError("unsupported manifest schema")
    title_id = int(manifest["base_application_id"], 16)
    version = manifest["version"]
    if manifest.get("title") != TITLE:
        raise ValueError("manifest desktop title mismatch")
    if title_id & 0xFFF:
        raise ValueError("base application ID must be aligned to 0x1000")
    for relative, expected in manifest["files"].items():
        path = bundle / relative
        if not path.is_file():
            raise ValueError(f"manifest file missing: {relative}")
        if verify_manifest_hashes and (
            path.stat().st_size != expected["size"] or sha256(path) != expected["sha256"]
        ):
            raise ValueError(f"manifest hash/size mismatch: {relative}")
    main = bundle / "exefs" / "main"
    if main.read_bytes()[:4] != b"NSO0":
        raise ValueError("forwarder main is not NSO0")
    npdm = verify_npdm(bundle / "exefs" / "main.npdm", title_id)
    nacp = verify_nacp(bundle / "control" / "control.nacp", version, title_id)
    icon_hashes = set()
    for language in LANGUAGES:
        icon = bundle / "control" / f"icon_{language}.dat"
        verify_icon(icon)
        icon_hashes.add(sha256(icon))
    if len(icon_hashes) != 1:
        raise ValueError("language icon hashes differ")
    nro = bundle / "sd" / "switch" / "hongguo-native" / "hongguo-native.nro"
    nro_data = nro.read_bytes()
    if len(nro_data) < 0x14 or nro_data[0x10:0x14] != b"NRO0":
        raise ValueError("canonical SD payload is not NRO0")
    return {
        "status": "unsigned forwarder input bundle verified",
        "title": TITLE,
        "version": version,
        "base_application_id": f"{title_id:016x}",
        "npdm": npdm,
        "nacp": nacp,
        "icon_languages": len(LANGUAGES),
        "canonical_sd_nro_path": manifest["canonical_sd_nro_path"],
        "canonical_nro_sha256": sha256(nro),
        "bundle_manifest_sha256": sha256(manifest_path),
    }


def verify_pfs0(path: Path, nca_dir: Path) -> dict[str, object]:
    data = path.read_bytes()
    if len(data) < 0x10 or data[:4] != b"PFS0":
        raise ValueError("NSP is not PFS0")
    count, string_size = struct.unpack_from("<II", data, 4)
    if count < 3 or count > 32:
        raise ValueError(f"unexpected PFS0 entry count: {count}")
    entries_end = 0x10 + count * 0x18
    strings_end = entries_end + string_size
    if entries_end > len(data) or strings_end > len(data):
        raise ValueError("PFS0 header/string table is out of bounds")
    strings = data[entries_end:strings_end]
    names = []
    records = []
    for index in range(count):
        offset, size, name_offset, _ = struct.unpack_from("<QQII", data, 0x10 + index * 0x18)
        if name_offset >= len(strings):
            raise ValueError("PFS0 name offset is out of bounds")
        terminator = strings.find(b"\0", name_offset)
        if terminator < 0:
            raise ValueError("PFS0 name is not terminated")
        name = strings[name_offset:terminator].decode("ascii")
        if not name.endswith(".nca") or "/" in name or "\\" in name:
            raise ValueError(f"unexpected PFS0 entry name: {name}")
        start = strings_end + offset
        end = start + size
        if start < strings_end or end < start or end > len(data):
            raise ValueError(f"PFS0 entry is out of bounds: {name}")
        names.append(name)
        records.append((name, size, hashlib.sha256(data[start:end]).hexdigest().upper()))
    if len(set(names)) != len(names):
        raise ValueError("PFS0 contains duplicate entry names")
    staged = {item.name: item for item in nca_dir.glob("*.nca") if item.is_file()}
    if set(names) != set(staged):
        raise ValueError("PFS0 entries do not agree with generated NCA set")
    for name, size, digest in records:
        if staged[name].stat().st_size != size or sha256(staged[name]) != digest:
            raise ValueError(f"PFS0 content differs from staged NCA: {name}")
    return {"pfs0_entries": count, "nca_names": sorted(names), "pfs0_size": len(data)}


def parser() -> argparse.ArgumentParser:
    result = argparse.ArgumentParser()
    commands = result.add_subparsers(dest="command", required=True)
    prepare_cmd = commands.add_parser("prepare")
    prepare_cmd.add_argument("--bundle", type=Path, required=True)
    prepare_cmd.add_argument("--main", type=Path, required=True)
    prepare_cmd.add_argument("--npdm", type=Path, required=True)
    prepare_cmd.add_argument("--nacp", type=Path, required=True)
    prepare_cmd.add_argument("--icon", type=Path, required=True)
    prepare_cmd.add_argument("--nro", type=Path, required=True)
    prepare_cmd.add_argument("--version", required=True)
    prepare_cmd.add_argument("--title-id", type=lambda value: int(value, 16), required=True)
    verify_cmd = commands.add_parser("verify")
    verify_cmd.add_argument("--bundle", type=Path, required=True)
    stage_cmd = commands.add_parser("verify-stage")
    stage_cmd.add_argument("--bundle", type=Path, required=True)
    pfs0_cmd = commands.add_parser("verify-pfs0")
    pfs0_cmd.add_argument("--nsp", type=Path, required=True)
    pfs0_cmd.add_argument("--nca-dir", type=Path, required=True)
    return result


def main() -> int:
    args = parser().parse_args()
    if args.command == "prepare":
        prepare(args)
        report = verify_bundle(args.bundle.resolve())
    elif args.command == "verify":
        report = verify_bundle(args.bundle.resolve())
    elif args.command == "verify-stage":
        report = verify_bundle(args.bundle.resolve(), verify_manifest_hashes=False)
    else:
        report = verify_pfs0(args.nsp.resolve(), args.nca_dir.resolve())
    # ASCII JSON keeps PowerShell/native-pipe decoding deterministic on Windows;
    # ConvertFrom-Json restores the UTF-8 title from \u escapes.
    print(json.dumps(report, ensure_ascii=True, sort_keys=True))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, KeyError, json.JSONDecodeError) as error:
        print(f"error: {error}", file=sys.stderr)
        raise SystemExit(2)
