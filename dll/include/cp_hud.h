#pragma once

// HUD state and timing. No Win32 or GDI+ here: the script tick fills a HudState, the overlay thread folds it into a
// HudAnim, and the painter (cp_hud_paint.h) draws from that. tools/hud_tool tests all of it without the game.

#include <string>

namespace cp {

enum class HudMode { Following, Staying, Coming, Roaming, Attacking, Vehicle, EnteringVehicle, Carried, Spawning };
enum class HudStance { Defending, Passive, AttacksOff };
enum class HudSniff { None, Searching, Going, Found };
enum class HudDir { Ahead, Behind, Left, Right };
enum class ToastKind { Normal, Danger, Drugs };

// One snapshot from the script tick. Plain data.
struct HudState {
    bool present = false;  // false = no pet out: only messages are shown
    int species_icon = 0;  // OverlayIcon value
    HudMode mode = HudMode::Following;
    HudStance stance = HudStance::Defending;
    bool lethal = false, hurt = false;
    float health = 1.f;  // 0..1
    HudSniff sniff = HudSniff::None;
    float sniff_m = 0.f;
    HudDir sniff_dir = HudDir::Ahead;
    // UTF-8, already translated. Caps labels come capitalised from i18n.cpp: never uppercase in code (Turkish i/İ, ı/I).
    std::string name, mode_label, stance_label, tackle_label, hurt_label, sniff_label, drug;
};

constexpr unsigned kHudFlashMs = 2200;   // a chip shows its word this long after it changed
constexpr unsigned kHudHitMs = 5000;     // the health bar stays this long after a hit
constexpr unsigned kHudBarFadeMs = 600;  // bar fade in or out
constexpr float kHudFadedOpacity = 0.45f;

// Overlay thread only.
struct HudAnim {
    HudState shown;
    // Only one chip shows its word at a time: the one that changed last.
    unsigned long long mode_flash_until = 0, stance_flash_until = 0, tackle_flash_until = 0, hurt_flash_until = 0;
    unsigned long long hit_until = 0;
    float bar_alpha = 0.f;
    float last_health = 1.f;
    bool primed = false;  // the first snapshot, and a pet that has just appeared, never flash
};

// Folds a new snapshot in. True if anything visible changed.
bool hud_anim_apply(HudAnim& a, const HudState& next, unsigned long long now_ms);
// Advances the fades. True while something still moves or a timer is running (keep repainting).
bool hud_anim_tick(HudAnim& a, unsigned long long now_ms, unsigned dt_ms);
bool hud_bar_wanted(const HudAnim& a, unsigned long long now_ms);
bool hud_flash_live(const HudAnim& a, unsigned long long now_ms);
// Which chips show their word right now, as bits. The overlay repaints when this changes (a word closing).
int hud_flash_bits(const HudAnim& a, unsigned long long now_ms);
// visibility: 0 shown, 1 faded, 2 hidden.
float hud_panel_opacity(int visibility, const HudAnim& a, bool toast_live, unsigned long long now_ms);

// Where the window goes. Positions (the menu's "HUD position"): 0 under the game's bars (top left), 1 top centre,
// 2 top right, 3 bottom right, 4 bottom left, 5 beside the minimap. u = pixels per HUD unit (client height / 1440).
constexpr float kHudLeft = 47.f, kHudTop = 157.f;  // the game's bars start at x=47 and end near y=142
struct HudRect {
    int x = 0, y = 0, w = 0, h = 0;  // relative to the game client; always inside it
};
HudRect hud_place(int pos, int client_w, int client_h, int w, int h, float u, bool menu);
bool hud_pos_right(int pos);   // content hugs the right edge
bool hud_pos_bottom(int pos);  // content hugs the bottom edge

}  // namespace cp
