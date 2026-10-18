#!/usr/bin/env bash
# Ensure host-test HTML fixtures are present and canonical-player-page matches test/fixtures.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
FIX="$ROOT/native/host-tests/fixtures"
CANON_SRC="$ROOT/test/fixtures/canonical-player-page.html"
CANON_DST="$FIX/canonical-player-page.html"

required=(
  canonical-player-page.html
  catalog-ui-reference.html
  ranking-ui-reference.html
  player-ui-public-reference.html
)

missing=0
for name in "${required[@]}"; do
  if [[ ! -f "$FIX/$name" ]]; then
    echo "missing fixture: native/host-tests/fixtures/$name" >&2
    missing=1
  fi
done
if [[ "$missing" -ne 0 ]]; then
  exit 1
fi

if [[ ! -f "$CANON_SRC" ]]; then
  echo "missing: test/fixtures/canonical-player-page.html" >&2
  exit 1
fi

src_hash="$(sha256sum "$CANON_SRC" | awk '{print $1}')"
dst_hash="$(sha256sum "$CANON_DST" | awk '{print $1}')"
if [[ "$src_hash" != "$dst_hash" ]]; then
  echo "canonical-player-page.html out of sync:" >&2
  echo "  test/fixtures:              $src_hash" >&2
  echo "  native/host-tests/fixtures: $dst_hash" >&2
  echo "Copy test/fixtures/canonical-player-page.html into native/host-tests/fixtures/." >&2
  exit 1
fi

echo "fixtures OK (${#required[@]} reference files, canonical synced)"
