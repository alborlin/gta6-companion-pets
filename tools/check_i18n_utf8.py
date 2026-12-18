#!/usr/bin/env python3
"""CI: i18n Turkish strings are valid UTF-8 and round-trip UTF-8 ↔ UTF-16."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
I18N = ROOT / "dll" / "src" / "i18n.cpp"

# Lowercase Turkish specials must appear; uppercase variants counted via casefold.
REQUIRED_TR_CHARS = set("çğıöşü")
# Dotted capital I is a distinct codepoint and must appear in source.
REQUIRED_EXACT = set("İ")


def unescape_c(s: str) -> str:
    out = []
    i = 0
    while i < len(s):
        if s[i] == "\\" and i + 1 < len(s):
            n = s[i + 1]
            if n == "n":
                out.append("\n")
            elif n == "t":
                out.append("\t")
            elif n == '"':
                out.append('"')
            elif n == "\\":
                out.append("\\")
            else:
                out.append(n)
            i += 2
            continue
        out.append(s[i])
        i += 1
    return "".join(out)


def extract_tr_strings(src: str) -> list[str]:
    rows = re.findall(
        r'\{\s*"[^"]+"\s*,\s*"((?:\\.|[^"\\])*)"\s*,\s*"((?:\\.|[^"\\])*)"\s*\}',
        src,
    )
    return [unescape_c(tr) for tr, _en in rows]


def main() -> int:
    raw = I18N.read_bytes()
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError as e:
        print(f"FAIL: i18n.cpp is not UTF-8: {e}", file=sys.stderr)
        return 1

    trs = extract_tr_strings(text)
    if len(trs) < 10:
        print(f"FAIL: expected many TR strings, got {len(trs)}", file=sys.stderr)
        return 1

    found: set[str] = set()
    for s in trs:
        if s.encode("utf-8").decode("utf-8") != s:
            print(f"FAIL: UTF-8 round-trip: {s!r}", file=sys.stderr)
            return 1
        if s.encode("utf-16-le").decode("utf-16-le") != s:
            print(f"FAIL: UTF-16-LE round-trip: {s!r}", file=sys.stderr)
            return 1
        found |= set(s)

    folded = {c.casefold() for c in found}
    missing = {c for c in REQUIRED_TR_CHARS if c.casefold() not in folded and c not in found}
    missing |= REQUIRED_EXACT - found
    if missing:
        print(f"FAIL: Turkish glyphs missing from i18n TR strings: {sorted(missing)}", file=sys.stderr)
        return 1

    # The window is overlay.cpp; the drawing (and so the text) is hud_paint.cpp.
    overlay = "".join((ROOT / "dll" / "src" / f).read_text(encoding="utf-8") for f in ("overlay.cpp", "hud_paint.cpp"))
    if "DrawTextA" in overlay or "TextOutA" in overlay:
        print("FAIL: overlay still uses ANSI GDI (*A) APIs", file=sys.stderr)
        return 1
    if "MultiByteToWideChar" not in overlay:
        print("FAIL: overlay must use MultiByteToWideChar for UTF-8 → wide", file=sys.stderr)
        return 1
    # GDI DrawTextW and/or GDI+ DrawString (wide) are both acceptable.
    if "DrawTextW" not in overlay and "DrawString" not in overlay:
        print("FAIL: overlay must draw wide text (DrawTextW or GDI+ DrawString)", file=sys.stderr)
        return 1
    if "/utf-8" not in (ROOT / "dll" / "CMakeLists.txt").read_text(encoding="utf-8"):
        print("FAIL: CMakeLists.txt missing /utf-8", file=sys.stderr)
        return 1

    print(f"ok: {len(trs)} TR strings UTF-8↔UTF-16; glyphs {''.join(sorted(REQUIRED_TR_CHARS))}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
