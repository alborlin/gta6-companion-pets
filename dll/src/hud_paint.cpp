#include "cp_hud_paint.h"
#include "cp_overlay.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace cp {
namespace {

using namespace Gdiplus;

// Palette (the game's dusk HUD: navy panels, teal, pink, violet).
constexpr unsigned kInk = 0x14122B, kPale = 0xF4F1FF, kTeal = 0x2FE6CF, kHot = 0xFF4D7E, kViolet = 0xB39BFF,
                   kGold = 0xFFD66B, kDim = 0xB9B4D6, kGrey = 0x9490B3, kOrange = 0xFFB36B, kPanel = 0x1A1836,
                   kSoft = 0xDCD8F2, kOff = 0xA9A5C6, kHeader = 0x0F0D21;

// Layout, in HUD units.
constexpr float kRow = 30.f, kGap = 8.f, kBarY = 40.f, kBarH = 17.f, kBarW = 215.f, kBarInset = 40.f;
constexpr float kNextY = 67.f, kPillH = 40.f, kSlotGap = 10.f;
constexpr float kCardW = 400.f, kTabW = 64.f, kCardPadX = 16.f, kCardPadY = 10.f, kCardMinH = 62.f, kCardMaxH = 110.f;
constexpr float kToastFont = 22.f;
constexpr float kMaxW = 440.f;
constexpr float kBottomRoom = 8.f;    // under the bar when the content hugs the bottom: the name's descenders
constexpr float kChipMaxW = 286.f;    // an open chip: the face and three closed chips still fit beside it
constexpr float kMenuHeader = 50.f, kMenuRow = 32.f, kMenuFooter = 34.f;

Color col(unsigned rgb, float a = 1.f) {
    a = a < 0.f ? 0.f : a > 1.f ? 1.f : a;
    return Color(static_cast<BYTE>(a * 255.f + 0.5f), static_cast<BYTE>(rgb >> 16), static_cast<BYTE>(rgb >> 8),
                 static_cast<BYTE>(rgb));
}

std::wstring wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

void round_rect(GraphicsPath& p, float x, float y, float w, float h, float r) {
    r = std::min(r, std::min(w, h) / 2.f);
    const float d = r * 2.f;
    if (d <= 0.01f) {
        p.AddRectangle(RectF(x, y, w, h));
        return;
    }
    p.AddArc(x, y, d, d, 180.f, 90.f);
    p.AddArc(x + w - d, y, d, d, 270.f, 90.f);
    p.AddArc(x + w - d, y + h - d, d, d, 0.f, 90.f);
    p.AddArc(x, y + h - d, d, d, 90.f, 90.f);
    p.CloseFigure();
}

// Cached for the overlay thread's life (never freed: the overlay starts once and stops only at unload).
const StringFormat& tight() {
    static StringFormat* fmt = nullptr;
    if (!fmt) {
        fmt = StringFormat::GenericTypographic()->Clone();
        fmt->SetFormatFlags(fmt->GetFormatFlags() | StringFormatFlagsMeasureTrailingSpaces | StringFormatFlagsNoWrap);
    }
    return *fmt;
}

float text_w(Graphics& g, const std::wstring& s, const Font& font) {
    if (s.empty()) return 0.f;
    RectF box;
    g.MeasureString(s.c_str(), static_cast<INT>(s.size()), &font, PointF(0.f, 0.f), &tight(), &box);
    return box.Width;
}

// Top of the text cell that puts capital letters' middle on y_mid.
float cap_top(const FontFamily& fam, int style, float px, float y_mid) {
    const float em = static_cast<float>(fam.GetEmHeight(style));
    const float ascent = em > 0.f ? px * static_cast<float>(fam.GetCellAscent(style)) / em : px * 0.9f;
    return y_mid - ascent + px * 0.35f;  // capitals are about 0.7 em tall
}

void text_at(Graphics& g, const std::wstring& s, const FontFamily& fam, int style, float px, float x, float y_mid,
             Color c) {
    if (s.empty()) return;
    Font font(&fam, px, style, UnitPixel);
    SolidBrush br(c);
    g.DrawString(s.c_str(), static_cast<INT>(s.size()), &font, PointF(x, cap_top(fam, style, px, y_mid)), &tight(), &br);
}

// Wrapping and ellipsis are done here, not by GDI+: its trimming and line-limit flags behave differently under Wine
// (strings were dropped altogether), and the HUD must look the same on both.

// The longest start of s that fits max_w with an ellipsis after it.
std::wstring ellipsize(Graphics& g, const std::wstring& s, const Font& font, float max_w) {
    if (text_w(g, s, font) <= max_w) return s;
    size_t lo = 0, hi = s.size();
    while (lo < hi) {
        const size_t mid = (lo + hi + 1) / 2;
        if (text_w(g, s.substr(0, mid) + L"\u2026", font) <= max_w) lo = mid;
        else hi = mid - 1;
    }
    if (lo > 0 && s[lo - 1] >= 0xD800 && s[lo - 1] <= 0xDBFF) lo--;  // never half of a surrogate pair
    while (lo > 0 && s[lo - 1] == L' ') lo--;
    return lo ? s.substr(0, lo) + L"\u2026" : std::wstring();
}

// One line inside a width, cut with an ellipsis when it does not fit. right = ends at x + max_w.
void text_fit(Graphics& g, const std::wstring& s, const FontFamily& fam, int style, float px, float x, float y_mid,
              float max_w, Color c, bool right = false) {
    if (s.empty() || max_w <= 1.f) return;
    Font font(&fam, px, style, UnitPixel);
    const std::wstring shown = ellipsize(g, s, font, max_w);
    if (shown.empty()) return;
    const float at = right ? x + max_w - text_w(g, shown, font) : x;
    text_at(g, shown, fam, style, px, at, y_mid, c);
}

// Breaks s into at most max_lines lines no wider than max_w; the last line gets an ellipsis if text is left over.
std::vector<std::wstring> wrap_lines(Graphics& g, const std::wstring& s, const Font& font, float max_w, int max_lines) {
    std::vector<std::wstring> lines;
    size_t pos = 0;
    const size_t n = s.size();
    while (pos < n && static_cast<int>(lines.size()) < max_lines) {
        while (pos < n && s[pos] == L' ') pos++;
        if (pos >= n) break;
        if (static_cast<int>(lines.size()) == max_lines - 1) {  // last line: everything left, cut to fit
            lines.push_back(ellipsize(g, s.substr(pos), font, max_w));
            pos = n;
            break;
        }
        size_t end = pos, best = pos;
        while (end < n) {
            size_t next = s.find(L' ', end + 1);
            if (next == std::wstring::npos) next = n;
            if (text_w(g, s.substr(pos, next - pos), font) > max_w) break;
            best = end = next;
        }
        if (best == pos) {  // one word wider than the line: break inside it
            size_t cut = pos + 1;
            while (cut < n && s[cut] != L' ' && text_w(g, s.substr(pos, cut + 1 - pos), font) <= max_w) cut++;
            if (cut - pos > 1 && s[cut - 1] >= 0xD800 && s[cut - 1] <= 0xDBFF) cut--;
            best = cut;
        }
        lines.push_back(s.substr(pos, best - pos));
        pos = best;
    }
    return lines;
}

// ---- Glyphs: drawn in a 24-unit box (faces in a 48-unit box), original geometric art. ----

enum class Glyph { Follow, Stay, Come, Roam, Attack, Vehicle, Carried, Spawning, Scent, Shield, ShieldTick, ShieldOff,
                   Cuffs, Skull, Plus, Paw, Arrow };

void quad_to(GraphicsPath& p, PointF a, PointF q, PointF b) {
    p.AddBezier(a, PointF(a.X + (q.X - a.X) * 2.f / 3.f, a.Y + (q.Y - a.Y) * 2.f / 3.f),
                PointF(b.X + (q.X - b.X) * 2.f / 3.f, b.Y + (q.Y - b.Y) * 2.f / 3.f), b);
}

void shield_path(GraphicsPath& p) {
    p.AddLine(12.f, 3.f, 19.f, 6.f);
    p.AddLine(19.f, 6.f, 19.f, 11.f);
    p.AddBezier(19.f, 11.f, 19.f, 16.f, 16.f, 19.f, 12.f, 21.f);
    p.AddBezier(12.f, 21.f, 8.f, 19.f, 5.f, 16.f, 5.f, 11.f);
    p.AddLine(5.f, 11.f, 5.f, 6.f);
    p.CloseFigure();
}

void paw_fill(Graphics& g, Brush& br) {
    g.FillEllipse(&br, 4.4f, 8.2f, 3.8f, 4.8f);
    g.FillEllipse(&br, 8.1f, 4.1f, 3.8f, 5.f);
    g.FillEllipse(&br, 12.1f, 4.1f, 3.8f, 5.f);
    g.FillEllipse(&br, 15.8f, 8.2f, 3.8f, 4.8f);
    GraphicsPath pad;
    pad.AddBezier(12.f, 11.6f, 9.f, 11.6f, 6.4f, 14.6f, 7.f, 16.9f);
    pad.AddBezier(7.f, 16.9f, 7.4f, 18.7f, 9.3f, 19.f, 12.f, 19.f);
    pad.AddBezier(12.f, 19.f, 14.7f, 19.f, 16.6f, 18.7f, 17.f, 16.9f);
    pad.AddBezier(17.f, 16.9f, 17.6f, 14.6f, 15.f, 11.6f, 12.f, 11.6f);
    pad.CloseFigure();
    g.FillPath(&br, &pad);
}

// x, y = top left of the box; s = box size in pixels; turn = clockwise degrees (the scent arrow).
void glyph(Graphics& g, Glyph k, float x, float y, float s, Color c, float turn = 0.f) {
    GraphicsState saved = g.Save();
    g.TranslateTransform(x, y);
    g.ScaleTransform(s / 24.f, s / 24.f);
    if (turn != 0.f) {
        g.TranslateTransform(12.f, 12.f);
        g.RotateTransform(turn);
        g.TranslateTransform(-12.f, -12.f);
    }
    Pen pen(c, 2.2f);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
    SolidBrush br(c);
    auto lines = [&](std::initializer_list<PointF> pts) {
        std::vector<PointF> v(pts);
        g.DrawLines(&pen, v.data(), static_cast<INT>(v.size()));
    };
    switch (k) {
        case Glyph::Follow:
            lines({{6.f, 7.f}, {11.f, 12.f}, {6.f, 17.f}});
            lines({{13.f, 7.f}, {18.f, 12.f}, {13.f, 17.f}});
            break;
        case Glyph::Stay:
            lines({{8.5f, 6.f}, {8.5f, 18.f}});
            lines({{15.5f, 6.f}, {15.5f, 18.f}});
            break;
        case Glyph::Come:
            lines({{3.f, 12.f}, {12.5f, 12.f}});
            lines({{8.5f, 8.f}, {12.5f, 12.f}, {8.5f, 16.f}});
            g.DrawEllipse(&pen, 15.5f, 9.f, 6.f, 6.f);
            break;
        case Glyph::Roam:
            g.DrawBezier(&pen, 3.f, 15.f, 6.f, 6.f, 8.f, 21.f, 11.f, 13.f);
            g.DrawBezier(&pen, 11.f, 13.f, 14.f, 5.f, 16.f, 18.f, 21.f, 9.f);
            break;
        case Glyph::Attack:
            lines({{7.5f, 4.f}, {5.f, 20.f}});
            lines({{13.2f, 4.f}, {10.7f, 20.f}});
            lines({{19.f, 4.f}, {16.5f, 20.f}});
            break;
        case Glyph::Vehicle: {
            PointF body[] = {{3.f, 13.f}, {5.f, 7.5f}, {19.f, 7.5f}, {21.f, 13.f}, {21.f, 17.f}, {3.f, 17.f}};
            g.DrawPolygon(&pen, body, 6);
            lines({{3.f, 13.f}, {21.f, 13.f}});
            lines({{6.5f, 17.f}, {6.5f, 19.5f}});
            lines({{17.5f, 17.f}, {17.5f, 19.5f}});
            break;
        }
        case Glyph::Carried:
            lines({{12.f, 13.f}, {12.f, 4.f}});
            lines({{8.5f, 7.5f}, {12.f, 4.f}, {15.5f, 7.5f}});
            g.DrawBezier(&pen, 4.f, 15.f, 5.5f, 19.5f, 18.5f, 19.5f, 20.f, 15.f);
            break;
        case Glyph::Spawning:
            g.FillEllipse(&br, 4.5f, 10.3f, 3.4f, 3.4f);
            g.FillEllipse(&br, 10.3f, 10.3f, 3.4f, 3.4f);
            g.FillEllipse(&br, 16.1f, 10.3f, 3.4f, 3.4f);
            break;
        case Glyph::Scent:
            g.FillEllipse(&br, 10.6f, 16.6f, 2.8f, 2.8f);
            g.DrawArc(&pen, 7.f, 13.f, 10.f, 10.f, 225.f, 90.f);
            g.DrawArc(&pen, 2.5f, 8.5f, 19.f, 19.f, 225.f, 90.f);
            break;
        case Glyph::Shield:
        case Glyph::ShieldTick:
        case Glyph::ShieldOff: {
            GraphicsPath p;
            shield_path(p);
            g.DrawPath(&pen, &p);
            if (k == Glyph::ShieldTick) lines({{9.f, 11.5f}, {11.2f, 13.7f}, {15.f, 9.8f}});
            if (k == Glyph::ShieldOff) lines({{4.f, 4.f}, {20.f, 20.f}});
            break;
        }
        case Glyph::Cuffs:
            g.DrawEllipse(&pen, 3.5f, 10.f, 8.f, 8.f);
            g.DrawEllipse(&pen, 12.5f, 10.f, 8.f, 8.f);
            g.DrawBezier(&pen, 7.5f, 10.f, 7.5f, 4.5f, 16.5f, 4.5f, 16.5f, 10.f);
            break;
        case Glyph::Skull: {
            GraphicsPath p;
            p.AddArc(5.f, 3.f, 14.f, 14.f, 130.f, 280.f);
            p.AddLine(16.5f, 15.4f, 16.5f, 19.f);
            p.AddLine(16.5f, 19.f, 7.5f, 19.f);
            p.CloseFigure();
            g.DrawPath(&pen, &p);
            g.FillEllipse(&br, 8.f, 9.2f, 2.8f, 2.8f);
            g.FillEllipse(&br, 13.2f, 9.2f, 2.8f, 2.8f);
            lines({{12.f, 19.f}, {12.f, 16.8f}});
            break;
        }
        case Glyph::Plus:
            lines({{12.f, 6.f}, {12.f, 18.f}});
            lines({{6.f, 12.f}, {18.f, 12.f}});
            break;
        case Glyph::Paw:
            paw_fill(g, br);
            break;
        case Glyph::Arrow: {
            PointF pts[] = {{12.f, 3.f}, {17.5f, 18.f}, {12.f, 14.5f}, {6.5f, 18.f}};
            g.FillPolygon(&br, pts, 4);
            break;
        }
    }
    g.Restore(saved);
}

// The pet's face in the species ring. 48-unit box.
void face(Graphics& g, int species_icon, float x, float y, float s, Color c, Color ink) {
    GraphicsState saved = g.Save();
    g.TranslateTransform(x, y);
    g.ScaleTransform(s / 48.f, s / 48.f);
    SolidBrush br(c), dark(ink);
    GraphicsPath p;
    if (species_icon == OverlayIconCat) {
        p.AddLine(7.5f, 5.f, 18.f, 13.5f);
        quad_to(p, {18.f, 13.5f}, {24.f, 12.f}, {30.f, 13.5f});
        p.AddLine(30.f, 13.5f, 40.5f, 5.f);
        p.AddLine(40.5f, 5.f, 41.5f, 24.f);
        quad_to(p, {41.5f, 24.f}, {41.5f, 41.f}, {24.f, 41.5f});
        quad_to(p, {24.f, 41.5f}, {6.5f, 41.f}, {6.5f, 24.f});
        p.CloseFigure();
        g.FillPath(&br, &p);
        g.FillEllipse(&dark, 14.6f, 22.f, 4.6f, 6.2f);
        g.FillEllipse(&dark, 28.8f, 22.f, 4.6f, 6.2f);
        PointF nose[] = {{21.4f, 31.5f}, {26.6f, 31.5f}, {24.f, 35.f}};
        g.FillPolygon(&dark, nose, 3);
    } else if (species_icon == OverlayIconAlligator) {
        p.AddLine(10.f, 15.f, 10.f, 14.f);
        quad_to(p, {10.f, 14.f}, {10.f, 7.f}, {15.5f, 7.f});
        quad_to(p, {15.5f, 7.f}, {20.f, 7.f}, {20.5f, 13.f});
        p.AddLine(20.5f, 13.f, 27.5f, 13.f);
        quad_to(p, {27.5f, 13.f}, {28.f, 7.f}, {32.5f, 7.f});
        quad_to(p, {32.5f, 7.f}, {38.f, 7.f}, {38.f, 14.f});
        quad_to(p, {38.f, 14.f}, {42.f, 21.f}, {40.f, 31.f});
        quad_to(p, {40.f, 31.f}, {36.f, 43.f}, {24.f, 43.f});
        quad_to(p, {24.f, 43.f}, {12.f, 43.f}, {8.f, 31.f});
        quad_to(p, {8.f, 31.f}, {6.f, 21.f}, {10.f, 15.f});
        p.CloseFigure();
        g.FillPath(&br, &p);
        g.FillEllipse(&dark, 13.2f, 10.2f, 4.6f, 5.2f);
        g.FillEllipse(&dark, 30.2f, 10.2f, 4.6f, 5.2f);
        g.FillEllipse(&dark, 18.6f, 34.f, 3.2f, 3.6f);
        g.FillEllipse(&dark, 26.2f, 34.f, 3.2f, 3.6f);
    } else {
        p.AddLine(9.f, 4.f, 19.5f, 15.f);
        quad_to(p, {19.5f, 15.f}, {24.f, 13.4f}, {28.5f, 15.f});
        p.AddLine(28.5f, 15.f, 39.f, 4.f);
        p.AddLine(39.f, 4.f, 40.5f, 22.f);
        quad_to(p, {40.5f, 22.f}, {40.5f, 30.f}, {33.5f, 35.f});
        quad_to(p, {33.5f, 35.f}, {31.5f, 44.f}, {24.f, 44.f});
        quad_to(p, {24.f, 44.f}, {16.5f, 44.f}, {14.5f, 35.f});
        quad_to(p, {14.5f, 35.f}, {7.5f, 30.f}, {7.5f, 22.f});
        p.CloseFigure();
        g.FillPath(&br, &p);
        g.FillEllipse(&dark, 16.f, 22.2f, 4.6f, 4.6f);
        g.FillEllipse(&dark, 27.4f, 22.2f, 4.6f, 4.6f);
        g.FillEllipse(&dark, 20.4f, 33.8f, 7.2f, 5.4f);
    }
    g.Restore(saved);
}

// ---- Chips ----

struct Chip {
    Glyph glyph = Glyph::Follow;
    unsigned color = kPale;
    bool loud = false;    // filled: attacking, lethal
    bool dashed = false;  // in between: spawning, getting into a vehicle
    std::wstring label;   // drawn only while open
    bool open = false;
};

float chip_width(Graphics& g, const HudFonts& f, const Chip& c, float u) {
    if (!c.open || c.label.empty()) return kRow * u;
    Font font(f.caps, 19.f * u, f.caps_style, UnitPixel);
    return std::min((7.f + 16.f + 7.f + 9.f) * u + text_w(g, c.label, font), kChipMaxW * u);
}

void draw_chip(Graphics& g, const HudFonts& f, const Chip& c, float x, float y, float w, float u) {
    const float h = kRow * u, b = 2.f * u;
    GraphicsPath shape;
    round_rect(shape, x + b / 2.f, y + b / 2.f, w - b, h - b, (h - b) / 2.f);
    SolidBrush fill(c.loud ? col(c.color) : col(kInk, 0.86f));
    g.FillPath(&fill, &shape);
    Pen ring(col(c.color), b);
    if (c.dashed) ring.SetDashStyle(DashStyleDash);
    g.DrawPath(&ring, &shape);
    const Color fg = c.loud ? col(kInk) : col(c.color);
    glyph(g, c.glyph, x + 6.f * u, y + 6.f * u, 18.f * u, fg);
    if (c.open && !c.label.empty())
        text_fit(g, c.label, *f.caps, f.caps_style, 19.f * u, x + 30.f * u, y + h / 2.f, w - 38.f * u, fg);
}

Chip doing_chip(const HudState& s) {
    Chip c;
    if (s.sniff != HudSniff::None) {
        c.glyph = Glyph::Scent;
        c.color = kGold;
        c.label = wide(s.sniff_label);
        return c;
    }
    c.label = wide(s.mode_label);
    switch (s.mode) {
        case HudMode::Following: c.glyph = Glyph::Follow; break;
        case HudMode::Staying: c.glyph = Glyph::Stay; break;
        case HudMode::Coming: c.glyph = Glyph::Come; break;
        case HudMode::Roaming: c.glyph = Glyph::Roam; break;
        case HudMode::Attacking:
            c.glyph = Glyph::Attack;
            c.color = kHot;
            c.loud = true;
            break;
        case HudMode::Vehicle: c.glyph = Glyph::Vehicle; break;
        case HudMode::EnteringVehicle:
            c.glyph = Glyph::Vehicle;
            c.dashed = true;
            break;
        case HudMode::Carried: c.glyph = Glyph::Carried; break;
        case HudMode::Spawning:
            c.glyph = Glyph::Spawning;
            c.dashed = true;
            break;
    }
    return c;
}

// ---- Message card ----

struct ToastText {
    std::wstring title, sub;
    int max_title_lines = 3;
};

// "Lethal tackles: ON" reads better as a title over a detail. Lists ("a | b | c: d") stay one text.
ToastText split_toast(const std::string& text) {
    ToastText t;
    const size_t at = text.find(": ");
    if (at != std::string::npos && at > 0 && at <= 28 && at + 2 < text.size() && text.find('|') == std::string::npos) {
        t.title = wide(text.substr(0, at));
        t.sub = wide(text.substr(at + 2));
        t.max_title_lines = 2;
    } else {
        t.title = wide(text);
    }
    return t;
}

struct ToastLayout {
    std::vector<std::wstring> title;
    std::wstring sub;
    float line_h = 0.f, card_h = 0.f, text_w = 0.f;
};

ToastLayout layout_toast(Graphics& g, const HudFonts& f, const HudToast& t, float u) {
    ToastLayout L;
    const ToastText text = split_toast(t.text);
    L.text_w = (kCardW - kTabW - 2.f * kCardPadX) * u;
    Font font(f.text_bold, kToastFont * u, f.text_bold_style, UnitPixel);
    L.line_h = kToastFont * u * 1.27f;
    L.title = wrap_lines(g, text.title, font, L.text_w, text.max_title_lines);
    L.sub = text.sub;
    const float rows = static_cast<float>(L.title.size() + (L.sub.empty() ? 0 : 1));
    L.card_h = std::clamp(rows * L.line_h + 2.f * kCardPadY * u, kCardMinH * u, kCardMaxH * u);
    return L;
}

void draw_toast(Graphics& g, const HudFonts& f, const HudToast& t, const ToastLayout& L, float x, float y, float u) {
    const float w = kCardW * u, h = L.card_h, b = 2.f * u;
    GraphicsPath shape;
    round_rect(shape, x + b / 2.f, y + b / 2.f, w - b, h - b, 10.f * u);
    SolidBrush panel(col(kPanel, 0.94f));
    g.FillPath(&panel, &shape);
    const unsigned tab = t.kind == ToastKind::Danger ? kHot : t.kind == ToastKind::Drugs ? kGold : kTeal;
    {
        GraphicsState saved = g.Save();
        g.SetClip(&shape);
        SolidBrush tb(col(tab));
        g.FillRectangle(&tb, x + w - kTabW * u, y, kTabW * u, h);
        g.Restore(saved);
    }
    glyph(g, Glyph::Paw, x + w - kTabW * u + (kTabW - 36.f) * u / 2.f, y + (h - 36.f * u) / 2.f, 36.f * u, col(kInk));
    Pen border(col(kPale, 0.5f), b);
    g.DrawPath(&border, &shape);

    const float tx = x + kCardPadX * u;
    const float rows = static_cast<float>(L.title.size() + (L.sub.empty() ? 0 : 1));
    float mid = y + (h - rows * L.line_h) / 2.f + L.line_h / 2.f;
    for (const std::wstring& line : L.title) {
        text_at(g, line, *f.text_bold, f.text_bold_style, kToastFont * u, tx, mid, col(kPale));
        mid += L.line_h;
    }
    if (!L.sub.empty())
        text_fit(g, L.sub, *f.text, FontStyleRegular, kToastFont * u, tx, mid, L.text_w, col(kSoft));
}

// ---- Scent pill ----

struct PillLayout {
    std::wstring label, dist, drug;
    float w = 0.f;
};

PillLayout layout_pill(Graphics& g, const HudFonts& f, const HudState& s, float u) {
    PillLayout P;
    P.label = wide(s.sniff_label);
    wchar_t buf[32];
    swprintf(buf, 32, L"%.0f m", static_cast<double>(s.sniff_m < 0.f ? 0.f : s.sniff_m > 999.f ? 999.f : s.sniff_m));
    P.dist = buf;
    if (s.sniff == HudSniff::Found && !s.drug.empty()) P.drug = wide(s.drug);
    Font caps(f.caps, 21.f * u, f.caps_style, UnitPixel);
    Font text(f.text, 18.f * u, FontStyleRegular, UnitPixel);
    P.w = (5.f + 28.f + 10.f) * u + text_w(g, P.label, caps) + 10.f * u + text_w(g, P.dist, text) +
          (P.drug.empty() ? 0.f : 10.f * u + text_w(g, P.drug, text)) + 14.f * u;
    P.w = std::min(P.w, kMaxW * u);
    return P;
}

void draw_pill(Graphics& g, const HudFonts& f, const HudState& s, const PillLayout& P, float x, float y, float u) {
    const float h = kPillH * u, b = 2.f * u;
    GraphicsPath shape;
    round_rect(shape, x + b / 2.f, y + b / 2.f, P.w - b, h - b, (h - b) / 2.f);
    SolidBrush panel(col(kPanel, 0.92f));
    g.FillPath(&panel, &shape);
    Pen border(col(kGold), b);
    g.DrawPath(&border, &shape);
    Pen dots(col(kGold, 0.6f), 2.f * u);
    dots.SetDashStyle(DashStyleDot);
    g.DrawEllipse(&dots, x + 6.f * u, y + 6.f * u, 28.f * u, 28.f * u);
    const float turn = s.sniff_dir == HudDir::Right ? 90.f : s.sniff_dir == HudDir::Behind ? 180.f
                       : s.sniff_dir == HudDir::Left ? 270.f : 0.f;
    glyph(g, Glyph::Arrow, x + 10.f * u, y + 10.f * u, 20.f * u, col(kGold), turn);
    float tx = x + 43.f * u;
    const float mid = y + h / 2.f;
    Font caps(f.caps, 21.f * u, f.caps_style, UnitPixel);
    Font text(f.text, 18.f * u, FontStyleRegular, UnitPixel);
    const float right = x + P.w - 14.f * u, dist_w = text_w(g, P.dist, text);
    // The distance always shows whole. The label gets what is left, less a share for the drug's name.
    const float drug_room = P.drug.empty() ? 0.f : std::min(text_w(g, P.drug, text), 110.f * u) + 10.f * u;
    const float label_w = std::min(text_w(g, P.label, caps), std::max(0.f, right - tx - 10.f * u - dist_w - drug_room));
    text_fit(g, P.label, *f.caps, f.caps_style, 21.f * u, tx, mid, label_w + 0.5f, col(kGold));
    tx += label_w + 10.f * u;
    text_at(g, P.dist, *f.text, FontStyleRegular, 18.f * u, tx, mid, col(kPale));
    if (!P.drug.empty()) {
        tx += dist_w + 10.f * u;
        text_fit(g, P.drug, *f.text, FontStyleRegular, 18.f * u, tx, mid, right - tx, col(kGold));
    }
}

}  // namespace

HudSize hud_measure_max(float u) {
    HudSize s;
    s.w = static_cast<int>(std::ceil(kMaxW * u)) + 2;
    s.h = static_cast<int>(std::ceil((kNextY + kPillH + kSlotGap + kCardMaxH + kBottomRoom) * u)) + 2;
    return s;
}

HudSize hud_measure_menu(int rows, int cursor, float u, int max_h, int* first_row, int* visible_rows) {
    if (rows < 0) rows = 0;
    const float fixed = (kMenuHeader + kMenuFooter) * u;
    int fit = static_cast<int>(std::floor((static_cast<float>(max_h) - fixed) / (kMenuRow * u)));
    int vis = std::min(rows, std::max(3, fit));
    int first = 0;
    if (vis < rows) {
        first = cursor - vis / 2;
        first = std::clamp(first, 0, rows - vis);
    }
    if (first_row) *first_row = first;
    if (visible_rows) *visible_rows = vis;
    HudSize s;
    s.w = static_cast<int>(std::ceil(kCardW * u));
    s.h = static_cast<int>(std::ceil(fixed + static_cast<float>(vis) * kMenuRow * u));
    return s;
}

float hud_toast_height(Graphics& g, const HudFonts& f, const HudToast& t, float u) {
    return layout_toast(g, f, t, u).card_h;
}

void hud_paint(Graphics& g, const HudFonts& f, const HudAnim& a, const HudToast& t, float u, int w, int h,
               bool align_right, bool align_bottom, unsigned long long now_ms) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);  // not ClearType: the surface is see-through
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    const HudState& s = a.shown;
    const float W = static_cast<float>(w), H = static_cast<float>(h);
    // Right aligned content stops a pixel short of the edge: antialiasing would spill past it.
    auto left_of = [&](float row_w) { return align_right ? std::max(0.f, W - row_w - 1.f) : 0.f; };

    // Fixed slots, so nothing moves when the bar or a message comes and goes.
    float row_y = 0.f, bar_y = kBarY * u, next_y = kNextY * u;  // top anchored: next grows downward
    if (align_bottom) {
        bar_y = H - (kBarH + kBottomRoom) * u;
        row_y = bar_y - (kBarY) * u;
        next_y = row_y - kSlotGap * u;  // bottom anchored: next grows upward
    }

    if (s.present) {
        // Row 1: the pet's face, then the three chips (and the hurt chip).
        Chip chips[4];
        int n = 0;
        chips[n] = doing_chip(s);
        chips[n++].open = now_ms < a.mode_flash_until;
        {
            Chip c;
            c.label = wide(s.stance_label);
            c.glyph = s.stance == HudStance::Defending ? Glyph::ShieldTick
                      : s.stance == HudStance::Passive ? Glyph::Shield : Glyph::ShieldOff;
            c.color = s.stance == HudStance::Defending ? kTeal : s.stance == HudStance::Passive ? kDim : kGrey;
            c.open = now_ms < a.stance_flash_until;
            chips[n++] = c;
        }
        {
            Chip c;
            c.label = wide(s.tackle_label);
            c.glyph = s.lethal ? Glyph::Skull : Glyph::Cuffs;
            c.color = s.lethal ? kHot : kViolet;
            c.loud = s.lethal;
            c.open = now_ms < a.tackle_flash_until;
            chips[n++] = c;
        }
        if (s.hurt) {
            Chip c;
            c.label = wide(s.hurt_label);
            c.glyph = Glyph::Plus;
            c.color = kHot;
            c.open = now_ms < a.hurt_flash_until;
            chips[n++] = c;
        }
        float widths[4], row_w = (kRow + 10.f) * u;
        for (int i = 0; i < n; i++) {
            widths[i] = chip_width(g, f, chips[i], u);
            row_w += widths[i] + (i ? kGap * u : 0.f);
        }
        float x = left_of(row_w);
        const unsigned tone = s.hurt ? kHot : kOrange;
        {
            const float b = 2.f * u, d = kRow * u;
            SolidBrush fill(col(kInk, 0.88f));
            g.FillEllipse(&fill, x + b / 2.f, row_y + b / 2.f, d - b, d - b);
            Pen ring(col(tone), b);
            g.DrawEllipse(&ring, x + b / 2.f, row_y + b / 2.f, d - b, d - b);
            face(g, s.species_icon, x + 4.5f * u, row_y + 4.5f * u, 21.f * u, col(tone), col(kInk));
        }
        x += (kRow + 10.f) * u;
        for (int i = 0; i < n; i++) {
            draw_chip(g, f, chips[i], x, row_y, widths[i], u);
            x += widths[i] + kGap * u;
        }

        // Row 2: the health bar and the name, only while hurt or just hit.
        if (a.bar_alpha > 0.01f) {
            float al = a.bar_alpha;
            const std::wstring name = wide(s.name);
            Font nf(f.caps, 22.f * u, f.caps_style, UnitPixel);
            const float name_max = (kMaxW - kBarInset - kBarW - 10.f) * u;
            const float name_w = std::min(text_w(g, name, nf), name_max);
            const float bx = align_right ? W - kBarW * u - 1.f : kBarInset * u;
            SolidBrush track(col(0xFFFFFF, 0.22f * al));
            g.FillRectangle(&track, bx, bar_y, kBarW * u, kBarH * u);
            float pulse = 1.f;
            if (s.hurt) pulse = 0.45f + 0.55f * (0.5f + 0.5f * std::cos(static_cast<float>(now_ms % 1100) / 1100.f * 6.2831853f));
            SolidBrush fill(col(tone, al * pulse));
            g.FillRectangle(&fill, bx, bar_y, kBarW * u * s.health, kBarH * u);
            SolidBrush tick(col(kHeader, 0.55f * al));
            g.FillRectangle(&tick, bx + kBarW * u / 2.f - u, bar_y, 2.f * u, kBarH * u);
            const float nx = align_right ? bx - 10.f * u - name_w : bx + (kBarW + 10.f) * u;
            const float mid = bar_y + kBarH * u / 2.f;
            text_fit(g, name, *f.caps, f.caps_style, 22.f * u, nx + u, mid + u, name_max, col(kHeader, 0.7f * al));
            text_fit(g, name, *f.caps, f.caps_style, 22.f * u, nx, mid, name_max, col(kPale, al));
        }

        if (s.sniff != HudSniff::None) {
            const PillLayout P = layout_pill(g, f, s, u);
            const float y = align_bottom ? next_y - kPillH * u : next_y;
            draw_pill(g, f, s, P, left_of(P.w), y, u);
            next_y = align_bottom ? y - kSlotGap * u : y + (kPillH + kSlotGap) * u;
        }
    } else {
        next_y = align_bottom ? H : 0.f;
    }

    if (t.live && !t.text.empty()) {
        const ToastLayout L = layout_toast(g, f, t, u);
        const float y = align_bottom ? next_y - L.card_h : next_y;
        draw_toast(g, f, t, L, left_of(kCardW * u), y, u);
    }
}

void hud_paint_menu(Graphics& g, const HudFonts& f, const HudMenu& m, const HudToast& t, float u, int w, int h,
                    int first_row, int visible_rows) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    const float W = static_cast<float>(w), H = static_cast<float>(h), b = 2.f * u, pad = 16.f * u;
    GraphicsPath shape;
    round_rect(shape, b / 2.f, b / 2.f, W - b, H - b, 10.f * u);
    SolidBrush panel(col(kPanel, 0.95f));
    g.FillPath(&panel, &shape);
    GraphicsState saved = g.Save();
    g.SetClip(&shape);

    SolidBrush head(col(kHeader, 0.7f));
    g.FillRectangle(&head, 0.f, 0.f, W, kMenuHeader * u);
    {
        Font key(f.caps, 20.f * u, f.caps_style, UnitPixel);
        const std::wstring k = L"F6";
        const float kw = text_w(g, k, key);
        text_at(g, k, *f.caps, f.caps_style, 20.f * u, W - pad - kw, kMenuHeader * u / 2.f, col(kTeal));
        text_fit(g, wide(m.title), *f.caps, f.caps_style, 28.f * u, pad, kMenuHeader * u / 2.f, W - 3.f * pad - kw,
                 col(kPale));
    }

    const std::wstring on = wide(m.on_word), off = wide(m.off_word);
    const int rows = static_cast<int>(m.lines.size());
    for (int i = 0; i < visible_rows && first_row + i < rows; i++) {
        const int idx = first_row + i;
        const float y = (kMenuHeader + kMenuRow * static_cast<float>(i)) * u, mid = y + kMenuRow * u / 2.f;
        const bool sel = idx == m.cursor;
        if (sel) {
            SolidBrush hl(col(kTeal));
            g.FillRectangle(&hl, 0.f, y, W, kMenuRow * u);
        }
        const std::string& line = m.lines[idx];
        std::wstring label, value;
        const size_t at = line.rfind(": ");
        if (at != std::string::npos && at > 0 && line.find('|') == std::string::npos) {  // not the help line's list
            label = wide(line.substr(0, at));
            value = wide(line.substr(at + 2));
        } else {
            label = wide(line);
        }
        Font vf(f.text, 18.f * u, FontStyleRegular, UnitPixel);
        const float avail = W - 2.f * pad;
        const float vw = std::min(text_w(g, value, vf), avail * 0.6f);
        const unsigned vcol = sel ? kInk : value == on ? kTeal : value == off ? kOff : kSoft;
        if (!value.empty())
            text_fit(g, value, *f.text, FontStyleRegular, 18.f * u, W - pad - vw - u, mid, vw + 2.f * u, col(vcol), true);
        const FontFamily& lf = sel ? *f.text_bold : *f.text;
        const int ls = sel ? f.text_bold_style : FontStyleRegular;
        text_fit(g, label, lf, ls, 18.f * u, pad, mid, avail - vw - (value.empty() ? 0.f : 12.f * u), col(sel ? kInk : kPale));
    }

    // Scroll marks.
    SolidBrush mark(col(kPale, 0.75f));
    const float cx = W / 2.f, s = 6.f * u;
    if (first_row > 0) {
        const float y = kMenuHeader * u - 2.f * u;
        PointF up[] = {{cx - s, y}, {cx + s, y}, {cx, y - s}};
        g.FillPolygon(&mark, up, 3);
    }
    const float rows_end = (kMenuHeader + kMenuRow * static_cast<float>(visible_rows)) * u;
    if (first_row + visible_rows < rows) {
        const float y = rows_end + 3.f * u;
        PointF dn[] = {{cx - s, y}, {cx + s, y}, {cx, y + s}};
        g.FillPolygon(&mark, dn, 3);
    }

    // A message while the menu is open sits in the footer.
    if (t.live && !t.text.empty()) {
        const unsigned c = t.kind == ToastKind::Danger ? kHot : kGold;
        text_fit(g, wide(t.text), *f.text, FontStyleRegular, 17.f * u, pad, rows_end + kMenuFooter * u / 2.f + 2.f * u,
                 W - 2.f * pad, col(c));
    }

    g.Restore(saved);
    Pen border(col(kPale, 0.5f), b);
    g.DrawPath(&border, &shape);
}

}  // namespace cp
