#!/usr/bin/env python3
"""Integrity checks for data/breeds.json (MM3-64 low64 vs model name)."""

from __future__ import annotations

import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BREEDS = ROOT / "data" / "breeds.json"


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
    k1 = k2 = 0
    n = len(tail)
    if n >= 15: k2 ^= tail[14] << 48
    if n >= 14: k2 ^= tail[13] << 40
    if n >= 13: k2 ^= tail[12] << 32
    if n >= 12: k2 ^= tail[11] << 24
    if n >= 11: k2 ^= tail[10] << 16
    if n >= 10: k2 ^= tail[9] << 8
    if n >= 9:
        k2 ^= tail[8]
        k2 = (k2 * c2) & ((1 << 64) - 1)
        k2 = rotl64(k2, 33)
        k2 = (k2 * c1) & ((1 << 64) - 1)
        h2 ^= k2
    if n >= 8: k1 ^= tail[7] << 56
    if n >= 7: k1 ^= tail[6] << 48
    if n >= 6: k1 ^= tail[5] << 40
    if n >= 5: k1 ^= tail[4] << 32
    if n >= 4: k1 ^= tail[3] << 24
    if n >= 3: k1 ^= tail[2] << 16
    if n >= 2: k1 ^= tail[1] << 8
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
    rows = json.loads(BREEDS.read_text(encoding="utf-8"))
    errors = dogs = cats = alligators = 0
    for row in rows:
        model = row["model"]
        expect = int(row["hash64"], 16)
        got = murmur3_x64_128_h1(model.encode("ascii"))
        if got != expect:
            print(f"HASH MISMATCH {model}: catalog={expect:#x} mm3={got:#x}", file=sys.stderr)
            errors += 1
        if row["species"] == "dog": dogs += 1
        elif row["species"] == "cat": cats += 1
        elif row["species"] == "alligator": alligators += 1
        else: errors += 1
    print(f"ok: {len(rows)} breeds ({dogs} dogs, {cats} cats, {alligators} alligators)")
    return 1 if errors else 0


if __name__ == "__main__":
    raise SystemExit(main())
