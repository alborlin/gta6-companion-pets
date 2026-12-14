#!/usr/bin/env python3
"""Integrity checks for companion_breeds.luau (no game required)."""

from __future__ import annotations

import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BREEDS = ROOT / "scripts" / "lib" / "companion_breeds.luau"


def murmur3_x64_128_h1(key: bytes, seed: int = 0) -> int:
    def rotl64(x: int, r: int) -> int:
        x &= (1 << 64) - 1
        return ((x << r) | (x >> (64 - r))) & ((1 << 64) - 1)

    def fmix64(k: int) -> int:
        k &= (1 << 64) - 1
        k ^= k >> 33
        k = (k * 0xFF51AFD7ED558CCD) & ((1 << 64) - 1)
        k ^= k >> 33
        k = (k * 0xC4CEB9FE1A85EC53) & ((1 << 64) - 1)
        k ^= k >> 33
        return k

    length = len(key)
    nblocks = length // 16
    h1 = seed & ((1 << 64) - 1)
    h2 = seed & ((1 << 64) - 1)
    c1 = 0x87C37B91114253D5
    c2 = 0x4CF5AD432745937F
    for i in range(nblocks):
        k1, k2 = struct.unpack_from("<QQ", key, i * 16)
        k1 = (k1 * c1) & ((1 << 64) - 1)
        k1 = rotl64(k1, 31)
        k1 = (k1 * c2) & ((1 << 64) - 1)
        h1 ^= k1
        h1 = rotl64(h1, 27)
        h1 = (h1 + h2) & ((1 << 64) - 1)
        h1 = (h1 * 5 + 0x52DCE729) & ((1 << 64) - 1)
        k2 = (k2 * c2) & ((1 << 64) - 1)
        k2 = rotl64(k2, 33)
        k2 = (k2 * c1) & ((1 << 64) - 1)
        h2 ^= k2
        h2 = rotl64(h2, 31)
        h2 = (h2 + h1) & ((1 << 64) - 1)
        h2 = (h2 * 5 + 0x38495AB5) & ((1 << 64) - 1)
    tail = key[nblocks * 16 :]
    k1 = 0
    k2 = 0
    n = len(tail)
    if n >= 15:
        k2 ^= tail[14] << 48
    if n >= 14:
        k2 ^= tail[13] << 40
    if n >= 13:
        k2 ^= tail[12] << 32
    if n >= 12:
        k2 ^= tail[11] << 24
    if n >= 11:
        k2 ^= tail[10] << 16
    if n >= 10:
        k2 ^= tail[9] << 8
    if n >= 9:
        k2 ^= tail[8]
        k2 = (k2 * c2) & ((1 << 64) - 1)
        k2 = rotl64(k2, 33)
        k2 = (k2 * c1) & ((1 << 64) - 1)
        h2 ^= k2
    if n >= 8:
        k1 ^= tail[7] << 56
    if n >= 7:
        k1 ^= tail[6] << 48
    if n >= 6:
        k1 ^= tail[5] << 40
    if n >= 5:
        k1 ^= tail[4] << 32
    if n >= 4:
        k1 ^= tail[3] << 24
    if n >= 3:
        k1 ^= tail[2] << 16
    if n >= 2:
        k1 ^= tail[1] << 8
    if n >= 1:
        k1 ^= tail[0]
        k1 = (k1 * c1) & ((1 << 64) - 1)
        k1 = rotl64(k1, 31)
        k1 = (k1 * c2) & ((1 << 64) - 1)
        h1 ^= k1
    h1 = (h1 ^ length) & ((1 << 64) - 1)
    h2 = (h2 ^ length) & ((1 << 64) - 1)
    h1 = (h1 + h2) & ((1 << 64) - 1)
    h2 = (h2 + h1) & ((1 << 64) - 1)
    h1 = fmix64(h1)
    h2 = fmix64(h2)
    h1 = (h1 + h2) & ((1 << 64) - 1)
    return h1


def main() -> int:
    # Sanity vs known VISE examples
    assert murmur3_x64_128_h1(b"a_c_alligator_01") == 0xE16499EB1B7A6734
    assert murmur3_x64_128_h1(b"banshee") == 0x4892BE1F9E76DE37

    text = BREEDS.read_text(encoding="utf-8")
    entries = re.findall(
        r'model\s*=\s*"([^"]+)".*?hash64\s*=\s*"(0x[0-9A-Fa-f]+)"',
        text,
        flags=re.S,
    )
    if len(entries) < 40:
        print(f"FAIL: expected >=40 breed entries, got {len(entries)}", file=sys.stderr)
        return 1

    dogs = [m for m, _ in entries if m.startswith("crm_dog_")]
    cats = [m for m, _ in entries if m.startswith("crm_cat_")]
    if len(dogs) != 43:
        print(f"FAIL: expected 43 dogs, got {len(dogs)}", file=sys.stderr)
        return 1
    if len(cats) < 2:
        print(f"FAIL: expected >=2 cats, got {len(cats)}", file=sys.stderr)
        return 1

    mismatches = []
    for model, hash64 in entries:
        expected = f"0x{murmur3_x64_128_h1(model.lower().encode('ascii')):016X}"
        if expected != hash64.upper().replace("0X", "0x"):
            # normalize
            if int(hash64, 16) != int(expected, 16):
                mismatches.append((model, hash64, expected))

    if mismatches:
        print("FAIL: hash64 mismatches:", file=sys.stderr)
        for row in mismatches[:10]:
            print(f"  {row}", file=sys.stderr)
        return 1

    print(f"OK: {len(dogs)} dogs, {len(cats)} cats, hashes match MM3-64")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
