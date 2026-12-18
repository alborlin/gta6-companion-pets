#include "cp_hud.h"

#include <cmath>

namespace cp {
namespace {

float clean_health(float v, float keep) {
    if (std::isnan(v)) return keep;  // a pet being streamed out can hand back garbage: keep what was shown
    return v < 0.f ? 0.f : v > 1.f ? 1.f : v;
}

bool same_shown(const HudState& a, const HudState& b) {
    return a.present == b.present && a.species_icon == b.species_icon && a.mode == b.mode && a.stance == b.stance &&
           a.lethal == b.lethal && a.hurt == b.hurt && std::fabs(a.health - b.health) < 0.002f && a.sniff == b.sniff &&
           std::lround(a.sniff_m) == std::lround(b.sniff_m) && a.sniff_dir == b.sniff_dir && a.name == b.name &&
           a.mode_label == b.mode_label && a.stance_label == b.stance_label && a.tackle_label == b.tackle_label &&
           a.hurt_label == b.hurt_label && a.sniff_label == b.sniff_label && a.drug == b.drug;
}

void flash_only(HudAnim& a, unsigned long long HudAnim::*which, unsigned long long until) {
    a.mode_flash_until = a.stance_flash_until = a.tackle_flash_until = a.hurt_flash_until = 0;
    a.*which = until;
}

}  // namespace

bool hud_anim_apply(HudAnim& a, const HudState& next_in, unsigned long long now_ms) {
    HudState next = next_in;
    next.health = clean_health(next.health, a.primed ? a.shown.health : 1.f);

    if (!a.primed || !next.present || !a.shown.present) {
        const bool changed = !a.primed || !same_shown(a.shown, next);
        a.shown = next;
        a.last_health = next.health;
        a.primed = true;
        a.mode_flash_until = a.stance_flash_until = a.tackle_flash_until = a.hurt_flash_until = 0;
        a.hit_until = 0;
        return changed;
    }

    const HudState& was = a.shown;
    const bool changed = !same_shown(was, next);
    const unsigned long long until = now_ms + kHudFlashMs;
    const bool sniffing = next.sniff != HudSniff::None, sniffed = was.sniff != HudSniff::None;
    // The doing chip is the scent chip while sniffing, so a mode change behind it is not shown.
    const bool doing = sniffing != sniffed || (sniffing ? next.sniff != was.sniff : next.mode != was.mode);
    // Later lines win when several change at once: the tackle setting matters most.
    if (next.hurt && !was.hurt) flash_only(a, &HudAnim::hurt_flash_until, until);
    if (doing) flash_only(a, &HudAnim::mode_flash_until, until);
    if (next.stance != was.stance) flash_only(a, &HudAnim::stance_flash_until, until);
    if (next.lethal != was.lethal) flash_only(a, &HudAnim::tackle_flash_until, until);

    if (!std::isnan(next_in.health) && next.health < a.last_health - 0.01f) a.hit_until = now_ms + kHudHitMs;
    a.last_health = next.health;
    a.shown = next;
    return changed;
}

bool hud_flash_live(const HudAnim& a, unsigned long long now_ms) {
    return now_ms < a.mode_flash_until || now_ms < a.stance_flash_until || now_ms < a.tackle_flash_until ||
           now_ms < a.hurt_flash_until;
}

int hud_flash_bits(const HudAnim& a, unsigned long long now_ms) {
    return (now_ms < a.mode_flash_until ? 1 : 0) | (now_ms < a.stance_flash_until ? 2 : 0) |
           (now_ms < a.tackle_flash_until ? 4 : 0) | (now_ms < a.hurt_flash_until ? 8 : 0);
}

bool hud_bar_wanted(const HudAnim& a, unsigned long long now_ms) {
    return a.shown.present && (a.shown.health < 0.999f || now_ms < a.hit_until);
}

bool hud_anim_tick(HudAnim& a, unsigned long long now_ms, unsigned dt_ms) {
    const float target = hud_bar_wanted(a, now_ms) ? 1.f : 0.f;
    const float step = static_cast<float>(dt_ms) / static_cast<float>(kHudBarFadeMs);
    if (a.bar_alpha < target) a.bar_alpha = a.bar_alpha + step > target ? target : a.bar_alpha + step;
    else if (a.bar_alpha > target) a.bar_alpha = a.bar_alpha - step < target ? target : a.bar_alpha - step;
    if (!a.shown.present) return a.bar_alpha != target;
    // A hurt pet's bar pulses, so it keeps moving.
    return a.bar_alpha != target || hud_flash_live(a, now_ms) || now_ms < a.hit_until || a.shown.hurt;
}

float hud_panel_opacity(int visibility, const HudAnim& a, bool toast_live, unsigned long long now_ms) {
    if (visibility >= 2) return 0.f;
    if (visibility <= 0) return 1.f;
    return (toast_live || hud_flash_live(a, now_ms) || now_ms < a.hit_until) ? 1.f : kHudFadedOpacity;
}

bool hud_pos_right(int pos) { return pos == 2 || pos == 3; }
bool hud_pos_bottom(int pos) { return pos == 3 || pos == 4 || pos == 5; }

HudRect hud_place(int pos, int client_w, int client_h, int w, int h, float u, bool menu) {
    const int edge = 4;  // never touch the client's border
    HudRect r;
    r.w = w > client_w - 2 * edge ? (client_w - 2 * edge > 16 ? client_w - 2 * edge : 16) : w;
    r.h = h > client_h - 2 * edge ? (client_h - 2 * edge > 16 ? client_h - 2 * edge : 16) : h;
    const int left = static_cast<int>(kHudLeft * u + 0.5f), top = static_cast<int>(kHudTop * u + 0.5f);
    if (menu) pos = 0;
    switch (pos) {
        case 1:
            r.x = (client_w - r.w) / 2;
            r.y = static_cast<int>(24.f * u);
            break;
        case 2:  // under the money counter
            r.x = client_w - left - r.w;
            r.y = static_cast<int>(110.f * u);
            break;
        case 3:
            r.x = client_w - left - r.w;
            r.y = client_h - left - r.h;
            break;
        case 4:
            r.x = left;
            r.y = client_h - left - r.h;
            break;
        case 5:  // measured at 2560x1440: the map ends at x=445 (its icons at 465) and y=1402
            r.x = client_h * 490 / 1440;
            r.y = client_h * 1402 / 1440 - r.h;
            break;
        default:
            r.x = left;
            r.y = top;
            break;
    }
    if (r.x + r.w > client_w - edge) r.x = client_w - edge - r.w;
    if (r.y + r.h > client_h - edge) r.y = client_h - edge - r.h;
    if (r.x < edge) r.x = edge;
    if (r.y < edge) r.y = edge;
    return r;
}

}  // namespace cp
