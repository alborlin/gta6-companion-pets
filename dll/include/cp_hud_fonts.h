#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

namespace cp {

// The HUD's three faces. Bundled files (OFL, see NOTICE.md) are loaded from a folder next to the DLL, because the
// usual Windows UI fonts do not exist under Wine/Proton. Missing files fall back to Tahoma, then any sans serif.
struct HudFonts {
    Gdiplus::FontFamily* caps = nullptr;       // condensed, for the capital labels
    Gdiplus::FontFamily* text = nullptr;       // regular text
    Gdiplus::FontFamily* text_bold = nullptr;  // emphasised text
    int caps_style = Gdiplus::FontStyleRegular;       // the bundled faces are already the right weight:
    int text_bold_style = Gdiplus::FontStyleRegular;  // only a fallback face is asked for bold
    bool bundled = false;                      // all three came from the bundled files
};

// dir = folder with the .ttf files. GDI+ must be started. Loads once; later calls return the same fonts.
const HudFonts& hud_fonts_load(const wchar_t* dir);
void hud_fonts_free();  // before GdiplusShutdown

}  // namespace cp
