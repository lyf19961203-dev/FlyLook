#pragma once
// FlyTheme.h — Shared Curated Designer Theme System for FlyLook v1.4.0
// Zero external dependencies. Supports Atelier (Warm Editorial Paper), Apple (Minimal Light),
// Studio (Calibrated Pro Darkroom), and Auto (Follow Windows System Theme).

#include <windows.h>
#include <d2d1.h>
#include <stdint.h>

namespace FlyTheme {

enum ThemeMode : int {
    THEME_ATELIER = 0, // 纸艺暖白 (Warm Architectural Paper — Taste Skill inspired)
    THEME_APPLE   = 1, // 极简浅色 (macOS Minimal Light)
    THEME_STUDIO  = 2, // 暗房深灰 (Pro Color-Neutral Darkroom)
    THEME_AUTO    = 3, // 跟随系统 (Atelier in Light, Studio in Dark)
    THEME_GLASS   = 4  // 液态玻璃 (Apple Liquid Glass — frosted translucent slate + specular rim)
};

inline D2D1_COLOR_F Hex(uint32_t rgb, float a = 1.0f) {
    return D2D1::ColorF(
        static_cast<float>((rgb >> 16) & 0xFF) / 255.0f,
        static_cast<float>((rgb >> 8)  & 0xFF) / 255.0f,
        static_cast<float>( rgb        & 0xFF) / 255.0f,
        a);
}

struct Palette {
    bool isDark;
    const wchar_t *name;

    // Control Panel Surfaces
    D2D1_COLOR_F bgCanvas;
    D2D1_COLOR_F cardBg;
    D2D1_COLOR_F cardBgHover;
    D2D1_COLOR_F cardBorder;
    D2D1_COLOR_F divider;
    D2D1_COLOR_F subtlePillBg;
    D2D1_COLOR_F subtlePillHover;
    D2D1_COLOR_F subtlePillBorder;
    D2D1_COLOR_F segTrackBg;
    D2D1_COLOR_F segActiveBg;

    // Typography
    D2D1_COLOR_F textPrimary;
    D2D1_COLOR_F textSecondary;
    D2D1_COLOR_F textMuted;

    // Actions & Semantic Accents
    D2D1_COLOR_F primaryBtnBg;
    D2D1_COLOR_F primaryBtnHover;
    D2D1_COLOR_F primaryBtnText;
    D2D1_COLOR_F accent;
    D2D1_COLOR_F accentSoftBg;
    D2D1_COLOR_F accentText;
    D2D1_COLOR_F green;
    D2D1_COLOR_F greenSoftBg;
    D2D1_COLOR_F amber;
    D2D1_COLOR_F red;
    D2D1_COLOR_F redSoftBg;
    D2D1_COLOR_F toggleOffTrack;
    D2D1_COLOR_F toggleKnob;

    // Viewer & Folder Gallery Stage (Calibrated for crisp artwork inspection)
    D2D1_COLOR_F viewerStage;
    D2D1_COLOR_F viewerChrome;
    D2D1_COLOR_F viewerBorder;
    D2D1_COLOR_F viewerBtnBg;
    D2D1_COLOR_F viewerBtnHover;
    D2D1_COLOR_F viewerText;
    D2D1_COLOR_F viewerSubText;
    D2D1_COLOR_F tileBg;
    D2D1_COLOR_F tileHoverBg;
    D2D1_COLOR_F tileBorder;
    D2D1_COLOR_F checkerA;
    D2D1_COLOR_F checkerB;
};

inline bool IsWindowsSystemDark() {
    HKEY hk = nullptr;
    DWORD light = 1, type = 0, cb = sizeof(light);
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      0, KEY_QUERY_VALUE, &hk) == ERROR_SUCCESS) {
        RegQueryValueExW(hk, L"AppsUseLightTheme", nullptr, &type, reinterpret_cast<BYTE *>(&light), &cb);
        RegCloseKey(hk);
    }
    return (light == 0);
}

inline int LoadSavedThemeMode() {
    HKEY hk = nullptr;
    DWORD val = THEME_ATELIER, type = 0, cb = sizeof(val);
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\FlyLook", 0, KEY_QUERY_VALUE, &hk) == ERROR_SUCCESS) {
        if (RegQueryValueExW(hk, L"ThemeMode", nullptr, &type, reinterpret_cast<BYTE *>(&val), &cb) != ERROR_SUCCESS ||
            type != REG_DWORD || val > THEME_GLASS) {
            val = THEME_ATELIER;
        }
        RegCloseKey(hk);
    }
    return static_cast<int>(val);
}

inline void SaveThemeMode(int mode) {
    if (mode < THEME_ATELIER || mode > THEME_GLASS) mode = THEME_ATELIER;
    HKEY hk = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\FlyLook", 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hk, nullptr) == ERROR_SUCCESS) {
        DWORD v = static_cast<DWORD>(mode);
        RegSetValueExW(hk, L"ThemeMode", 0, REG_DWORD, reinterpret_cast<const BYTE *>(&v), sizeof(v));
        RegCloseKey(hk);
    }
}

inline Palette GetPalette(int mode) {
    int resolved = mode;
    if (resolved == THEME_AUTO) {
        resolved = IsWindowsSystemDark() ? THEME_STUDIO : THEME_ATELIER;
    }

    if (resolved == THEME_GLASS) {
        Palette p = {};
        p.isDark           = true;
        p.name             = L"玻璃";
        p.bgCanvas         = Hex(0x0F172A, 0.96f);
        p.cardBg           = Hex(0x1E293B, 0.78f);
        p.cardBgHover      = Hex(0x283548, 0.86f);
        p.cardBorder       = Hex(0xBAE6FD, 0.24f); // crisp icy specular glass hairline
        p.divider          = Hex(0xCBD5E1, 0.14f);
        p.subtlePillBg     = Hex(0x334155, 0.56f);
        p.subtlePillHover  = Hex(0x475569, 0.72f);
        p.subtlePillBorder = Hex(0xE0F2FE, 0.22f);
        p.segTrackBg       = Hex(0x0F172A, 0.60f);
        p.segActiveBg      = Hex(0x38BDF8, 0.28f);

        p.textPrimary      = Hex(0xF8FAFC);
        p.textSecondary    = Hex(0xCBD5E1);
        p.textMuted        = Hex(0x94A3B8);

        p.primaryBtnBg     = Hex(0x38BDF8);
        p.primaryBtnHover  = Hex(0x7DD3FC);
        p.primaryBtnText   = Hex(0x082F49);
        p.accent           = Hex(0x38BDF8);
        p.accentSoftBg     = Hex(0x38BDF8, 0.18f);
        p.accentText       = Hex(0x7DD3FC);
        p.green            = Hex(0x34D399);
        p.greenSoftBg      = Hex(0x34D399, 0.16f);
        p.amber            = Hex(0xFBBF24);
        p.red              = Hex(0xFB7185);
        p.redSoftBg        = Hex(0xFB7185, 0.16f);
        p.toggleOffTrack   = Hex(0x475569, 0.65f);
        p.toggleKnob       = Hex(0xF8FAFC);

        p.viewerStage      = Hex(0x0B1120);
        p.viewerChrome     = Hex(0x131C30, 0.90f);
        p.viewerBorder     = Hex(0xBAE6FD, 0.20f);
        p.viewerBtnBg      = Hex(0x1E293B, 0.78f);
        p.viewerBtnHover   = Hex(0x334155, 0.88f);
        p.viewerText       = Hex(0xF8FAFC);
        p.viewerSubText    = Hex(0x94A3B8);
        p.tileBg           = Hex(0x162033);
        p.tileHoverBg      = Hex(0x213049);
        p.tileBorder       = Hex(0xBAE6FD, 0.18f);
        p.checkerA         = Hex(0x162033);
        p.checkerB         = Hex(0x1F2D45);
        return p;
    }

    if (resolved == THEME_STUDIO) {
        Palette p = {};
        p.isDark           = true;
        p.name             = L"暗房";
        p.bgCanvas         = Hex(0x161618);
        p.cardBg           = Hex(0x1F1F23);
        p.cardBgHover      = Hex(0x26262C);
        p.cardBorder       = Hex(0x2F2F36);
        p.divider          = Hex(0x2B2B32);
        p.subtlePillBg     = Hex(0x28282E);
        p.subtlePillHover  = Hex(0x33333B);
        p.subtlePillBorder = Hex(0x3A3A44);
        p.segTrackBg       = Hex(0x242429);
        p.segActiveBg      = Hex(0x383842);

        p.textPrimary      = Hex(0xF3F3F6);
        p.textSecondary    = Hex(0xA1A1AA);
        p.textMuted        = Hex(0x71717A);

        p.primaryBtnBg     = Hex(0xF3F3F6);
        p.primaryBtnHover  = Hex(0xFFFFFF);
        p.primaryBtnText   = Hex(0x141416);
        p.accent           = Hex(0x0A84FF);
        p.accentSoftBg     = Hex(0x0A84FF, 0.16f);
        p.accentText       = Hex(0x52A8FF);
        p.green            = Hex(0x30D158);
        p.greenSoftBg      = Hex(0x30D158, 0.14f);
        p.amber            = Hex(0xFF9F0A);
        p.red              = Hex(0xFF453A);
        p.redSoftBg        = Hex(0xFF453A, 0.14f);
        p.toggleOffTrack   = Hex(0x3A3A44);
        p.toggleKnob       = Hex(0xFFFFFF);

        p.viewerStage      = Hex(0x141416);
        p.viewerChrome     = Hex(0x1E1E22);
        p.viewerBorder     = Hex(0x2F2F36);
        p.viewerBtnBg      = Hex(0x2A2A30);
        p.viewerBtnHover   = Hex(0x3A3A42);
        p.viewerText       = Hex(0xF3F3F6);
        p.viewerSubText    = Hex(0x9A9AA4);
        p.tileBg           = Hex(0x1E1E22);
        p.tileHoverBg      = Hex(0x282830);
        p.tileBorder       = Hex(0x2E2E36);
        p.checkerA         = Hex(0x24252A);
        p.checkerB         = Hex(0x303239);
        return p;
    }

    if (resolved == THEME_APPLE) {
        Palette p = {};
        p.isDark           = false;
        p.name             = L"浅色";
        p.bgCanvas         = Hex(0xF5F5F7);
        p.cardBg           = Hex(0xFFFFFF);
        p.cardBgHover      = Hex(0xFAFAFC);
        p.cardBorder       = Hex(0xE5E5EA);
        p.divider          = Hex(0xEFEFF4);
        p.subtlePillBg     = Hex(0xF2F2F7);
        p.subtlePillHover  = Hex(0xE6E6EC);
        p.subtlePillBorder = Hex(0xE0E0E6);
        p.segTrackBg       = Hex(0xE9E9EE);
        p.segActiveBg      = Hex(0xFFFFFF);

        p.textPrimary      = Hex(0x1D1D1F);
        p.textSecondary    = Hex(0x6E6E73);
        p.textMuted        = Hex(0x8E8E93);

        p.primaryBtnBg     = Hex(0x0071E3);
        p.primaryBtnHover  = Hex(0x0062C4);
        p.primaryBtnText   = Hex(0xFFFFFF);
        p.accent           = Hex(0x0071E3);
        p.accentSoftBg     = Hex(0x0071E3, 0.10f);
        p.accentText       = Hex(0x0066CC);
        p.green            = Hex(0x28A745);
        p.greenSoftBg      = Hex(0x28A745, 0.11f);
        p.amber            = Hex(0xD97706);
        p.red              = Hex(0xDC2626);
        p.redSoftBg        = Hex(0xDC2626, 0.10f);
        p.toggleOffTrack   = Hex(0xD1D1D6);
        p.toggleKnob       = Hex(0xFFFFFF);

        p.viewerStage      = Hex(0xF2F2F5);
        p.viewerChrome     = Hex(0xFFFFFF);
        p.viewerBorder     = Hex(0xE2E2E8);
        p.viewerBtnBg      = Hex(0xF0F0F5);
        p.viewerBtnHover   = Hex(0xE3E3EA);
        p.viewerText       = Hex(0x1D1D1F);
        p.viewerSubText    = Hex(0x6E6E73);
        p.tileBg           = Hex(0xFFFFFF);
        p.tileHoverBg      = Hex(0xF7F7FA);
        p.tileBorder       = Hex(0xE4E4EA);
        p.checkerA         = Hex(0xE5E5EA);
        p.checkerB         = Hex(0xF5F5F7);
        return p;
    }

    // Default: THEME_ATELIER (纸艺暖白 — Warm Architectural Paper, inspired by Taste Skill)
    Palette p = {};
    p.isDark           = false;
    p.name             = L"纸艺";
    p.bgCanvas         = Hex(0xF4F1EA); // Warm alabaster paper
    p.cardBg           = Hex(0xFCFBF8); // Crisp tactile off-white card
    p.cardBgHover      = Hex(0xF7F4EE);
    p.cardBorder       = Hex(0xE3DDD2); // 1px architectural stone hairline
    p.divider          = Hex(0xECE7DD);
    p.subtlePillBg     = Hex(0xEFECE4);
    p.subtlePillHover  = Hex(0xE5E0D5);
    p.subtlePillBorder = Hex(0xDCD6CA);
    p.segTrackBg       = Hex(0xE9E4DA);
    p.segActiveBg      = Hex(0xFCFBF8);

    p.textPrimary      = Hex(0x1C1A17); // High-contrast charcoal ink
    p.textSecondary    = Hex(0x69645C); // Warm muted stone
    p.textMuted        = Hex(0x938C82);

    p.primaryBtnBg     = Hex(0x1E1C19); // Signature matte charcoal-ink pill
    p.primaryBtnHover  = Hex(0x34312C);
    p.primaryBtnText   = Hex(0xFAF8F4);
    p.accent           = Hex(0xB45309); // Refined warm ochre-bronze accent
    p.accentSoftBg     = Hex(0xB45309, 0.10f);
    p.accentText       = Hex(0x9A4407);
    p.green            = Hex(0x2F7D4E); // Muted botanical emerald
    p.greenSoftBg      = Hex(0x2F7D4E, 0.11f);
    p.amber            = Hex(0xC27803);
    p.red              = Hex(0xC83E37);
    p.redSoftBg        = Hex(0xC83E37, 0.10f);
    p.toggleOffTrack   = Hex(0xD3CCC0);
    p.toggleKnob       = Hex(0xFCFBF8);

    // Warm dark-stone viewer chrome for Atelier (distraction-free proofing while keeping warm tone!)
    p.viewerStage      = Hex(0x191816);
    p.viewerChrome     = Hex(0x23211E);
    p.viewerBorder     = Hex(0x35322D);
    p.viewerBtnBg      = Hex(0x2E2B27);
    p.viewerBtnHover   = Hex(0x3E3A34);
    p.viewerText       = Hex(0xF5F2EB);
    p.viewerSubText    = Hex(0xA49E94);
    p.tileBg           = Hex(0x23211E);
    p.tileHoverBg      = Hex(0x2E2B26);
    p.tileBorder       = Hex(0x36332E);
    p.checkerA         = Hex(0x292724);
    p.checkerB         = Hex(0x35332F);
    return p;
}

} // namespace FlyTheme
