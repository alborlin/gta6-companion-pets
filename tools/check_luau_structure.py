#!/usr/bin/env python3
"""Lightweight Luau structure checks (balanced blocks, required modules)."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SCRIPTS = ROOT / "scripts"

REQUIRED = [
    "companion_pets.luau",
    "lib/companion_breeds.luau",
    "lib/companion_i18n.luau",
    "lib/companion_native.luau",
    "lib/companion_persist.luau",
    "lib/companion_controller.luau",
]

MAIN_REQUIRES = (
    "companion_breeds",
    "companion_i18n",
    "companion_native",
    "companion_persist",
    "companion_controller",
)


def check_balance(path: Path, text: str) -> list[str]:
    errors: list[str] = []
    stripped = re.sub(r'"([^"\\]|\\.)*"', '""', text)
    stripped = re.sub(r"--[^\n]*", "", stripped)
    opens = stripped.count("(") - stripped.count(")")
    braces = stripped.count("{") - stripped.count("}")
    if opens != 0:
        errors.append(f"{path.name}: unbalanced (), delta={opens}")
    if braces != 0:
        errors.append(f"{path.name}: unbalanced braces, delta={braces}")
    if path.parent.name == "lib" and "return " not in text:
        errors.append(f"{path.name}: missing return (library module)")
    return errors


def main() -> int:
    errors: list[str] = []
    for rel in REQUIRED:
        path = SCRIPTS / rel
        if not path.is_file():
            errors.append(f"missing {rel}")
            continue
        text = path.read_text(encoding="utf-8")
        if not text.lstrip().startswith("--!strict"):
            errors.append(f"{rel}: missing --!strict")
        errors.extend(check_balance(path, text))

    main_text = (SCRIPTS / "companion_pets.luau").read_text(encoding="utf-8")
    for mod in MAIN_REQUIRES:
        if f'require("{mod}")' not in main_text:
            errors.append(f'companion_pets.luau: missing require("{mod}")')

    for path in SCRIPTS.rglob("*.luau"):
        text = path.read_text(encoding="utf-8")
        # Ignore comments; forbid actual calls to story-save helpers.
        code = re.sub(r"--[^\n]*", "", text)
        if re.search(r"vise\.gameui\.save_", code, flags=re.I):
            errors.append(f"{path.relative_to(ROOT)}: must not use GameUI save APIs")

    if errors:
        print("FAIL:")
        for e in errors:
            print(" -", e)
        return 1
    print("OK: structure checks passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
