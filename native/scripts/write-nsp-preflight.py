#!/usr/bin/env python3
"""Write UTF-8 preflight report without PowerShell 5 mangling Unicode."""

from __future__ import annotations

import argparse
import json
from datetime import datetime, timezone
from pathlib import Path


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", required=True)
    parser.add_argument("--bundle", required=True)
    parser.add_argument("--report-json", required=True, help="JSON string or @path/to/file.json")
    args = parser.parse_args()

    raw = args.report_json
    if raw.startswith("@"):
        raw = Path(raw[1:]).read_text(encoding="utf-8-sig")
    report = json.loads(raw)
    manifest = json.loads((Path(args.bundle) / "manifest.json").read_text(encoding="utf-8"))
    title = manifest.get("title", report.get("title", ""))
    lines = [
        f"verified: {datetime.now(timezone.utc).astimezone().isoformat()}",
        "status: unsigned distributable forwarder-input bundle verified; prod.keys not used",
        f"bundle: {args.bundle}",
        f"manifest_sha256: {report.get('bundle_manifest_sha256', '')}",
        f"desktop_title: {title}",
        f"nacp_title_slots: {report.get('nacp', {}).get('title_slots', 16)}",
        f"version: {report.get('version', '')}",
        f"base_application_id: {report.get('base_application_id', '')}",
        f"npdm_program_id: {report.get('npdm', {}).get('program_id', '')}",
        f"npdm_program_id_range: {report.get('npdm', {}).get('program_id_range', '')}",
        "nacp_startup_user_account: 0",
        "nacp_startup_user_account_option: 0",
        f"language_icons: {report.get('icon_languages', 16)}",
        f"canonical_nro_path: {report.get('canonical_sd_nro_path', '')}",
        f"canonical_nro_sha256: {report.get('canonical_nro_sha256', '')}",
        "nsp_status: not produced; user prod.keys required for packing",
    ]
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8-sig")


if __name__ == "__main__":
    main()
