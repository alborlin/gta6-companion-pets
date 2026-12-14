#!/usr/bin/env python3
"""Offscreen mockup of the GDI+ companion-pets menu — verifies every row fits."""
from __future__ import annotations

import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "docs" / "ui-mockup.png"

ROWS = [
    ("lang", "Dil: Türkçe"),
    ("alligator", "Timsah"),
    ("breed", "Irk: American Alligator"),
    ("name", "İsim: Chop"),
    ("summon", "Sahiplen / Çağır"),
    ("carry", "Kucağa al / bırak"),
    ("human", "Test: ambient insan pedi"),
    ("shield", "Ölümsüzlük: Açık"),
    ("blip", "Harita işareti: Açık"),
    ("hud", "HUD göster: Açık"),
    ("car", "Araç yolcusu: Açık"),
    ("attack", "Saldırı komutu: Açık"),
    ("help", "F6 menü | Num0 çağır | N1-8 komutlar"),
]


def sx(v: float, scale: float) -> int:
    return int(round(v * scale))


def menu_height(n: int, scale: float) -> int:
    rows_top = sx(86, scale)
    row_h = sx(30, scale)
    row_gap = sx(4, scale)
    footer = sx(40, scale)
    bottom_pad = sx(28, scale)
    rows = n * row_h + max(0, n - 1) * row_gap
    h = rows_top + rows + footer + bottom_pad
    return max(h, sx(200, scale))


def draw_icon(draw: ImageDraw.ImageDraw, kind: str, x: int, y: int, s: int, fill):
    if kind == "paw":
        draw.ellipse((x + s * 0.32, y + s * 0.42, x + s * 0.68, y + s * 0.82), fill=fill)
        for ox, oy in ((0.08, 0.18), (0.30, 0.08), (0.52, 0.08), (0.70, 0.18)):
            draw.ellipse((x + s * ox, y + s * oy, x + s * (ox + 0.22), y + s * (oy + 0.26)), fill=fill)
    elif kind == "dog":
        # floppy-eared dog head
        draw.ellipse((x + s * 0.02, y + s * 0.18, x + s * 0.30, y + s * 0.72), fill=fill)
        draw.ellipse((x + s * 0.70, y + s * 0.18, x + s * 0.98, y + s * 0.72), fill=fill)
        draw.ellipse((x + s * 0.18, y + s * 0.10, x + s * 0.82, y + s * 0.80), fill=fill)
        draw.ellipse((x + s * 0.32, y + s * 0.50, x + s * 0.68, y + s * 0.92), fill=fill)
        draw.ellipse((x + s * 0.33, y + s * 0.32, x + s * 0.43, y + s * 0.44), fill=(255, 255, 255, 255))
        draw.ellipse((x + s * 0.57, y + s * 0.32, x + s * 0.67, y + s * 0.44), fill=(255, 255, 255, 255))
        draw.ellipse((x + s * 0.43, y + s * 0.56, x + s * 0.57, y + s * 0.67), fill=(30, 20, 20, 255))
    elif kind == "cat":
        # pointy-eared cat head
        draw.polygon([(x + s * 0.12, y + s * 0.40), (x + s * 0.18, y + s * 0.04), (x + s * 0.44, y + s * 0.24)], fill=fill)
        draw.polygon([(x + s * 0.88, y + s * 0.40), (x + s * 0.82, y + s * 0.04), (x + s * 0.56, y + s * 0.24)], fill=fill)
        draw.ellipse((x + s * 0.10, y + s * 0.18, x + s * 0.90, y + s * 0.90), fill=fill)
        draw.ellipse((x + s * 0.28, y + s * 0.42, x + s * 0.42, y + s * 0.56), fill=(255, 235, 120, 255))
        draw.ellipse((x + s * 0.58, y + s * 0.42, x + s * 0.72, y + s * 0.56), fill=(255, 235, 120, 255))
        draw.polygon([(x + s * 0.44, y + s * 0.62), (x + s * 0.56, y + s * 0.62), (x + s * 0.50, y + s * 0.70)], fill=(255, 170, 190, 255))
    elif kind == "alligator":
        # side-view alligator: tail, body, long snout, legs, eye and teeth
        draw.polygon([(x - s * 0.10, y + s * 0.56), (x + s * 0.30, y + s * 0.44), (x + s * 0.30, y + s * 0.66)], fill=fill)
        draw.ellipse((x + s * 0.18, y + s * 0.40, x + s * 0.72, y + s * 0.70), fill=fill)
        draw.rounded_rectangle((x + s * 0.60, y + s * 0.44, x + s * 1.12, y + s * 0.62), radius=max(1, int(s * 0.08)), fill=fill)
        for lx in (0.28, 0.56):
            draw.rectangle((x + s * lx, y + s * 0.62, x + s * (lx + 0.09), y + s * 0.80), fill=fill)
        for bx in (0.30, 0.42, 0.54):
            draw.polygon([(x + s * bx, y + s * 0.42), (x + s * (bx + 0.05), y + s * 0.32), (x + s * (bx + 0.10), y + s * 0.42)], fill=fill)
        draw.ellipse((x + s * 0.64, y + s * 0.36, x + s * 0.78, y + s * 0.50), fill=fill)
        draw.ellipse((x + s * 0.68, y + s * 0.39, x + s * 0.74, y + s * 0.46), fill=(255, 230, 90, 255))
        for tx in (0.80, 0.90, 1.00):
            draw.polygon([(x + s * tx, y + s * 0.60), (x + s * (tx + 0.05), y + s * 0.60), (x + s * (tx + 0.025), y + s * 0.67)], fill=(255, 255, 255, 255))
    else:
        draw.rounded_rectangle((x + s * 0.15, y + s * 0.2, x + s * 0.85, y + s * 0.8), radius=s // 5, fill=fill)


def render_panel(scale: float) -> Image.Image:
    n = len(ROWS)
    w = sx(460, scale)
    h = menu_height(n, scale)
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    # shadow + panel
    d.rounded_rectangle((sx(10, scale), sx(12, scale), w - sx(4, scale), h - sx(4, scale)), radius=sx(22, scale), fill=(0, 0, 0, 90))
    d.rounded_rectangle((sx(6, scale), sx(6, scale), w - sx(12, scale), h - sx(16, scale)), radius=sx(20, scale), fill=(28, 24, 32, 220))
    d.rounded_rectangle((sx(18, scale), sx(18, scale), w - sx(24, scale), sx(18, scale) + sx(56, scale)), radius=sx(16, scale), fill=(255, 158, 170, 235))

    draw_icon(d, "paw", sx(28, scale), sx(28, scale), sx(36, scale), (90, 50, 60, 255))
    draw_icon(d, "dog", sx(68, scale), sx(28, scale), sx(34, scale), (130, 80, 55, 255))
    draw_icon(d, "cat", sx(108, scale), sx(28, scale), sx(34, scale), (95, 80, 120, 255))
    draw_icon(d, "alligator", sx(150, scale), sx(26, scale), sx(38, scale), (55, 120, 65, 255))

    try:
        font_title = ImageFont.truetype("DejaVuSans-Bold.ttf", sx(16, scale))
        font_row = ImageFont.truetype("DejaVuSans.ttf", sx(13, scale))
        font_bold = ImageFont.truetype("DejaVuSans-Bold.ttf", sx(13, scale))
    except OSError:
        font_title = font_row = font_bold = ImageFont.load_default()

    d.text((sx(204, scale), sx(36, scale)), "Companion Pets", fill=(55, 35, 45, 255), font=font_title)

    y = sx(86, scale)
    row_h = sx(30, scale)
    pad_x = sx(22, scale)
    inner_w = w - sx(48, scale)
    for i, (kind, text) in enumerate(ROWS):
        sel = i == 1
        if sel:
            d.rounded_rectangle((pad_x, y, pad_x + inner_w, y + row_h), radius=sx(12, scale), fill=(255, 176, 140, 230))
        icon_fill = (120, 55, 40, 255) if sel else (230, 220, 225, 255)
        draw_icon(d, kind if kind in ("alligator", "paw") else "paw", pad_x + sx(10 if kind == "alligator" else 8, scale), y + sx(4, scale), sx(22, scale), icon_fill)
        d.text((pad_x + sx(36, scale), y + sx(6, scale)), text, fill=(50, 30, 35, 255) if sel else (245, 240, 245, 255), font=font_bold if sel else font_row)
        y += row_h + sx(4, scale)

    # last-row bottom must stay above footer
    footer_y = h - sx(36, scale)
    assert y <= footer_y + sx(4, scale), f"rows overflow: y={y} footer={footer_y} h={h} scale={scale}"
    d.text((sx(24, scale), footer_y), "v1.0.4 · every row visible", fill=(255, 220, 140, 255), font=font_row)
    return img


def main() -> None:
    # Primary mockup at 1080p-ish 100% DPI; also validate 1440p/4K scales.
    scales = {
        "1080p": 1.0,
        "1440p": 1.333,
        "4k": 2.0,
    }
    for label, scale in scales.items():
        h = menu_height(len(ROWS), scale)
        # On a 1080/1440/4K screen the panel must leave room under the last row.
        screen_h = {"1080p": 1080, "1440p": 1440, "4k": 2160}[label]
        assert h < screen_h * 0.85, f"{label}: panel too tall H={h} screen={screen_h}"
        img = render_panel(scale)
        print(f"ok {label}: {img.size[0]}x{img.size[1]} (H={h})")

    OUT.parent.mkdir(parents=True, exist_ok=True)
    render_panel(2.0).save(OUT)
    print(f"wrote {OUT}")


if __name__ == "__main__":
    main()
