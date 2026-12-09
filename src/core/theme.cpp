#include "core/theme.hpp"

namespace nl {

namespace {
constexpr Color hex(u32 rgb) { return Color::fromHex(rgb); }

// Wii-era ceramic white & disc-slot aqua light palette.
const Theme kLight{hex(0xE8EEF5), hex(0xF8FBFE), hex(0xBCC8D6), hex(0xFFFFFF), hex(0xF0FAFF),
                   hex(0x22303E), hex(0x5E7082), hex(0x8A9AA9), hex(0x20B4EC), hex(0xFFFFFF),
                   hex(0xDCF4FD), hex(0x085E82), Color::fromHex(0x0B1522, 0x80), hex(0xD62828)};

// Wii midnight slate & glowing disc-slot cyan dark palette.
const Theme kDark{hex(0x0E1621), hex(0x162233), hex(0x314663), hex(0x1D2B40), hex(0x273B57),
                  hex(0xF2F7FC), hex(0x9BB0C9), hex(0x637892), hex(0x36C2F5), hex(0x071B26),
                  hex(0x1B3B50), hex(0x8AE0FF), Color::fromHex(0x040A12, 0xA6), hex(0xF28482)};

u8 mix(u8 a, u8 b, float t) {
    const float v = static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * t;
    return static_cast<u8>(v + 0.5f);
}

Color mix(Color a, Color b, float t) {
    return Color{mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t), mix(a.a, b.a, t)};
}
}  // namespace

const Theme& lightTheme() { return kLight; }
const Theme& darkTheme() { return kDark; }

Theme lerp(const Theme& a, const Theme& b, float t) {
    if (t <= 0.0f) return a;
    if (t >= 1.0f) return b;
    return Theme{mix(a.bg, b.bg, t),         mix(a.bar, b.bar, t),
                 mix(a.barBorder, b.barBorder, t), mix(a.tile, b.tile, t),
                 mix(a.tileFocus, b.tileFocus, t), mix(a.text, b.text, t),
                 mix(a.text2, b.text2, t),   mix(a.textMuted, b.textMuted, t),
                 mix(a.accent, b.accent, t), mix(a.onAccent, b.onAccent, t),
                 mix(a.accentSoft, b.accentSoft, t), mix(a.accentSoftText, b.accentSoftText, t),
                 mix(a.overlayDim, b.overlayDim, t), mix(a.danger, b.danger, t)};
}

bool isDarkAt(ThemeMode mode, int minuteOfDay, int darkFromMin, int darkToMin) {
    if (mode == ThemeMode::Light) return false;
    if (mode == ThemeMode::Dark) return true;
    if (darkFromMin == darkToMin) return false;
    if (darkFromMin < darkToMin) return minuteOfDay >= darkFromMin && minuteOfDay < darkToMin;
    return minuteOfDay >= darkFromMin || minuteOfDay < darkToMin;
}

ThemeMode nextMode(ThemeMode m) {
    switch (m) {
        case ThemeMode::Light: return ThemeMode::Dark;
        case ThemeMode::Dark: return ThemeMode::Auto;
        case ThemeMode::Auto: break;
    }
    return ThemeMode::Light;
}

const char* themeModeName(ThemeMode m) {
    switch (m) {
        case ThemeMode::Light: return "Hell";
        case ThemeMode::Dark: return "Dunkel";
        case ThemeMode::Auto: break;
    }
    return "Automatisch";
}

void ThemeState::setTarget(bool dark, bool animate) {
    dark_ = dark;
    const float target = dark ? 1.0f : 0.0f;
    if (animate) {
        if (mix_.target() != target) mix_.to(target, kThemeTransitionMs);
    } else {
        mix_.snap(target);
    }
    recompute();
}

void ThemeState::update(float dtMs) {
    if (mix_.done()) return;
    mix_.update(dtMs);
    recompute();
}

void ThemeState::setThemes(const Theme& light, const Theme& dark) {
    lightTheme_ = light;
    darkTheme_ = dark;
    recompute();
}

void ThemeState::recompute() { current_ = lerp(lightTheme_, darkTheme_, mix_.value()); }

}  // namespace nl
