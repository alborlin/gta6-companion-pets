#include "cp_hud_fonts.h"
#include "cp_log.h"

#include <string>

namespace cp {
namespace {

using namespace Gdiplus;

struct Loaded {
    PrivateFontCollection* files[3]{};
    FontFamily* own[3]{};       // families we allocated
    HudFonts fonts;
    bool done = false;
};
Loaded g_fonts;

// One collection per file: GDI+ only tells regular/bold/italic apart inside a family, and these are separate weights.
FontFamily* load_file(const std::wstring& path, int slot) {
    auto* pfc = new PrivateFontCollection();
    if (pfc->AddFontFile(path.c_str()) != Ok || pfc->GetFamilyCount() < 1) {
        delete pfc;
        return nullptr;
    }
    auto* fam = new FontFamily();
    int found = 0;
    if (pfc->GetFamilies(1, fam, &found) != Ok || found < 1 || !fam->IsAvailable()) {
        delete fam;
        delete pfc;
        return nullptr;
    }
    g_fonts.files[slot] = pfc;
    g_fonts.own[slot] = fam;
    return fam;
}

FontFamily* fallback_family(int slot) {
    auto* fam = new FontFamily(L"Tahoma");
    if (!fam->IsAvailable()) {
        delete fam;
        fam = FontFamily::GenericSansSerif()->Clone();
    }
    g_fonts.own[slot] = fam;
    return fam;
}

}  // namespace

const HudFonts& hud_fonts_load(const wchar_t* dir) {
    if (g_fonts.done) return g_fonts.fonts;
    g_fonts.done = true;
    const std::wstring base = std::wstring(dir ? dir : L"") + L"\\";
    HudFonts& f = g_fonts.fonts;
    f.caps = load_file(base + L"BarlowCondensed-SemiBold.ttf", 0);
    f.text = load_file(base + L"Lexend-Regular.ttf", 1);
    f.text_bold = load_file(base + L"Lexend-SemiBold.ttf", 2);
    f.bundled = f.caps && f.text && f.text_bold;
    if (!f.caps) {
        f.caps = fallback_family(0);
        f.caps_style = FontStyleBold;
    }
    if (!f.text) f.text = fallback_family(1);
    if (!f.text_bold) {
        f.text_bold = fallback_family(2);
        f.text_bold_style = FontStyleBold;
    }
    if (!f.bundled) logf("hud: bundled fonts missing in the fonts folder - using a system font instead");
    return f;
}

void hud_fonts_free() {
    for (int i = 0; i < 3; i++) {
        delete g_fonts.own[i];
        delete g_fonts.files[i];
        g_fonts.own[i] = nullptr;
        g_fonts.files[i] = nullptr;
    }
    g_fonts.fonts = HudFonts{};
    g_fonts.done = false;
}

}  // namespace cp
