#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VER="0.1.0"
OUT="$ROOT/release/gta6-companion-pets-v${VER}"
rm -rf "$OUT"
mkdir -p "$OUT/scripts/lib"
cp "$ROOT/scripts/companion_pets.luau" "$OUT/scripts/"
cp "$ROOT/scripts/lib/companion_"*.luau "$OUT/scripts/lib/"
cp "$ROOT/README.md" "$OUT/"
cp "$ROOT/CHANGELOG.md" "$OUT/"
cp "$ROOT/LICENSE" "$OUT/"
(
  cd "$ROOT/release"
  rm -f "gta6-companion-pets-v${VER}.zip"
  zip -r "gta6-companion-pets-v${VER}.zip" "gta6-companion-pets-v${VER}"
)
echo "Packed $OUT and release/gta6-companion-pets-v${VER}.zip"
