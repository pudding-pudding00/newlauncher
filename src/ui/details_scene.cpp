#include "ui/details_scene.hpp"

#include <algorithm>
#include <cstdio>

#include "core/library_merge.hpp"
#include "gfx/text.hpp"
#include "ui/icons.hpp"
#include "ui/launch_text.hpp"
#include "ui/layout.hpp"
#include "ui/strings.hpp"

namespace nl::ui {

namespace {
using gfx::FontSize;
using gfx::FontWeight;
using gfx::Rect;

constexpr float kMargin = 32.0f, kTop = 32.0f, kCoverW = 200.0f, kCoverH = 280.0f, kInfoBarH = 72.0f;
constexpr float kButtonW = 168.0f, kButtonH = 44.0f;
constexpr float kMethodH = 40.0f, kMethodGap = 16.0f;
constexpr int kChoiceCount = 1 + static_cast<int>(kN64MethodCount);

constexpr N64Method methodOf(int choice) { return static_cast<N64Method>(choice - 1); }

const char* whyText(N64Unavailable why) {
    switch (why) {
        case N64Unavailable::NotMapped: return tr(Str::WhyNotMapped);
        case N64Unavailable::NotInstalled: return tr(Str::WhyNotInstalled);
        case N64Unavailable::DolMissing: return tr(Str::WhyDolMissing);
        case N64Unavailable::None: break;
    }
    return "";
}

bool contains(Rect r, float x, float y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

// Tage seit 1970-01-01 → Jahr/Monat/Tag (proleptischer Gregorianischer Kalender, H. Hinnant).
void civilFromDays(long z, int& y, int& m, int& d) {
    z += 719468;
    const long era = (z >= 0 ? z : z - 146096) / 146097;
    const long doe = z - era * 146097;
    const long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long mp = (5 * doy + 2) / 153;
    d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    y = static_cast<int>(yoe + era * 400 + (m <= 2 ? 1 : 0));
}

void appendf(char* out, std::size_t cap, int& len, const char* fmt, const char* a, unsigned b = 0) {
    if (len < 0 || static_cast<std::size_t>(len) + 1 >= cap) return;
    const int n = std::snprintf(out + len, cap - static_cast<std::size_t>(len), fmt, a, b);
    if (n > 0) len = static_cast<std::size_t>(len + n) >= cap ? static_cast<int>(cap) - 1 : len + n;
}
}  // namespace

std::string detailsDeviceLine(std::span<const std::string> devices, u8 device, std::span<const u8> alsoOn) {
    if (devices.size() < 2 || device >= devices.size()) return {};
    const auto fill = [](const char* fmt, const std::string& v) {
        std::string s(fmt);
        const std::size_t at = s.find("%s");
        if (at != std::string::npos) s.replace(at, 2, v);
        return s;
    };
    std::string line = fill(tr(Str::DeviceLine), deviceLabel(devices[device]));
    std::string others;
    for (u8 d : alsoOn) {
        if (d >= devices.size()) continue;
        if (!others.empty()) others += ", ";
        others += deviceLabel(devices[d]);
    }
    if (!others.empty()) line += " (" + fill(tr(Str::AlsoOn), others) + ")";
    return line;
}

int detailsInfoLine(const Game& g, u32 lastPlayedUnix, char* out, std::size_t cap) {
    if (cap == 0) return 0;
    out[0] = '\0';
    int len = 0;
    const ConsoleInfo& c = consoleInfo(g.console);
    appendf(out, cap, len, "%s \xC2\xB7 Gen %u", consoleLabel(g.console), c.generation);
    if (g.year != 0) appendf(out, cap, len, "%s%u", " \xC2\xB7 ", g.year);
    if (g.players != 0) {
        appendf(out, cap, len, "%s%u", " \xC2\xB7 ", g.players);
        appendf(out, cap, len, " %s", tr(Str::Player));
    }
    if (lastPlayedUnix != 0) {
        char date[32];
        formatDate(lastPlayedUnix, date, sizeof date);
        appendf(out, cap, len, " \xC2\xB7 %s", tr(Str::LastPlayed));
        appendf(out, cap, len, " %s", date);
    }
    return len;
}

int formatDate(u32 unixTime, char* out, std::size_t cap) {
    if (cap == 0) return 0;
    int y = 0, m = 0, d = 0;
    civilFromDays(static_cast<long>(unixTime / 86400u), y, m, d);
    const int n = language() == Lang::En ? std::snprintf(out, cap, "%04d-%02d-%02d", y, m, d)
                                         : std::snprintf(out, cap, "%02d.%02d.%04d", d, m, y);
    return n < 0 ? 0 : std::min(n, static_cast<int>(cap) - 1);
}

int detailsStatsLine(PlayStat s, char* out, std::size_t cap) {
    if (cap == 0) return 0;
    out[0] = '\0';
    if (s.starts == 0) return 0;
    const auto fill = [](const char* fmt, std::string_view tag, const std::string& v) {
        std::string r(fmt);
        const std::size_t at = r.find(tag);
        if (at != std::string::npos) r.replace(at, tag.size(), v);
        return r;
    };
    std::string line = s.starts == 1 ? std::string(tr(Str::StatsOnce))
                                     : fill(tr(Str::StatsStarts), "%u", std::to_string(s.starts));
    if (s.last != 0) {
        char date[32];
        formatDate(s.last, date, sizeof date);
        line += fill(tr(Str::StatsLast), "%s", date);
    }
    return static_cast<int>(copyEllipsized(out, cap, line));
}

void DetailsScene::setStats(PlayStat s) {
    if (!hasGame_) return;
    detailsStatsLine(s, stats_, sizeof stats_);
    detailsInfoLine(game_, s.starts != 0 ? 0u : lastPlayed_, info_, sizeof info_);
}

int n64HintLine(const N64Decision& d, char* out, std::size_t cap) {
    if (cap == 0) return 0;
    std::string s;
    if (d.overrideIgnored || d.mappingIgnored) s = tr(Str::OverrideIgnored);
    bool first = true;
    for (int i = 0; i < static_cast<int>(kN64MethodCount); ++i) {
        const N64Unavailable why = d.why[static_cast<std::size_t>(i)];
        if (why == N64Unavailable::None) continue;
        if (!first) s += " \xC2\xB7 ";
        else if (!s.empty()) s += ' ';
        first = false;
        s += n64MethodLabel(static_cast<N64Method>(i));
        s += ": ";
        s += whyText(why);
    }
    return static_cast<int>(copyEllipsized(out, cap, s));
}

void DetailsScene::setN64(const N64Decision& decision, std::optional<N64Method> override_) {
    if (!hasGame_ || game_.console != Console::N64) return;
    hasN64_ = true;
    n64_ = decision;
    choice_ = override_ ? 1 + static_cast<int>(*override_) : 0;
    n64HintLine(n64_, hint_, sizeof hint_);
    refreshN64Text();
}

bool DetailsScene::choiceAllowed(int c) const { return c == 0 || n64_.available(methodOf(c)); }

void DetailsScene::refreshN64Text() {
    char value[80];
    if (choice_ != 0) {
        std::snprintf(value, sizeof value, "%s", n64MethodLabel(methodOf(choice_)));
    } else {
        const char* autoLabel = nullptr;
        for (int c = 1; c < kChoiceCount && autoLabel == nullptr; ++c)
            if (n64_.available(methodOf(c))) autoLabel = n64MethodLabel(methodOf(c));
        if (autoLabel != nullptr) std::snprintf(value, sizeof value, tr(Str::MethodAuto), autoLabel);
        else std::snprintf(value, sizeof value, "%s", tr(Str::MethodAutoNone));
    }
    std::snprintf(method_, sizeof method_, tr(Str::Method), value);
}

void DetailsScene::open(const Game& game, bool favorite, u32 lastPlayedUnix) {
    key_ = game.key != nullptr ? game.key : "";
    title_ = game.title != nullptr ? game.title : "";
    description_ = game.description != nullptr ? game.description : "";
    path_ = game.path != nullptr ? game.path : "";
    game_ = game;
    game_.key = key_.c_str();
    game_.title = title_.c_str();
    game_.description = description_.empty() ? nullptr : description_.c_str();
    game_.path = path_.c_str();
    hasGame_ = true;
    device_.clear();
    favorite_ = favorite;
    lastPlayed_ = lastPlayedUnix;
    focus_ = 0;
    keysSincePointerMove_ = false;
    hasN64_ = false;
    hasCheats_ = game.console == Console::Wii || game.console == Console::Gc;
    hasSave_ = false;
    n64_ = N64Decision{};
    choice_ = 0;
    method_[0] = '\0';
    hint_[0] = '\0';
    catNames_.clear();
    catChecked_.clear();
    catIndex_ = 0;
    hidden_ = false;
    canDelete_ = false;
    stats_[0] = '\0';
    detailsInfoLine(game_, lastPlayed_, info_, sizeof info_);
}

Rect DetailsScene::coverRect() const {
    const Rect slot{kMargin, kTop, kCoverW, kCoverH};
    if (!hasGame_) return slot;
    float aspect = coverAspect(game_.console);
    const BannerView bv = banners_ != nullptr ? banners_->view(game_) : BannerView{};
    if (bv.frame != nullptr && bv.frame->width > 0.0f && bv.frame->height > 0.0f) {
        aspect = bv.frame->width / bv.frame->height;
    } else if (covers_ != nullptr) {
        const CoverView cv = covers_->view(game_);
        if (cv.texture != 0 && cv.alpha > 0.0f && cv.aspect > 0.0f) aspect = cv.aspect;
    }
    return fitAspectRect(slot, 0.0f, aspect);
}

Rect DetailsScene::buttonRect([[maybe_unused]] const UiContext& ctx, int index) const {
    const float x = kMargin + kCoverW + 32.0f + static_cast<float>(index) * (kButtonW + 16.0f);
    return Rect{x, kTop + kCoverH - kButtonH, kButtonW, kButtonH};
}

Rect DetailsScene::hideRect(const UiContext& ctx) const {
    const Rect b0 = buttonRect(ctx, 0);
    return Rect{b0.x, b0.y + kButtonH + 10.0f, kButtonW, 30.0f};
}

Rect DetailsScene::deleteRect(const UiContext& ctx) const {
    const Rect b1 = buttonRect(ctx, 1);
    return Rect{b1.x, b1.y + kButtonH + 10.0f, kButtonW, 30.0f};
}

Rect DetailsScene::categoriesRect(const UiContext& ctx) const {
    const Rect b0 = buttonRect(ctx, 0);
    return Rect{b0.x, b0.y - kMethodGap - kMethodH, 2 * kButtonW + 16.0f, kMethodH};
}

Rect DetailsScene::cheatsRect(const UiContext& ctx) const {
    const Rect b0 = buttonRect(ctx, 0);
    const float rows = hasCategories() ? 2.0f : 1.0f;  // mit Kategorien eine Zeile höher
    return Rect{b0.x, b0.y - rows * (kMethodGap + kMethodH), kButtonW, kMethodH};
}

Rect DetailsScene::saveRect(const UiContext& ctx) const {
    const Rect upper = cheatsRect(ctx);
    if (hasN64_) {
        constexpr float kSaveW = 112.0f;
        return Rect{upper.x + (2 * kButtonW + 16.0f) - kSaveW, upper.y, kSaveW, kMethodH};
    }
    const float dx = hasCheats_ ? kButtonW + 16.0f : 0.0f;  // allein steht sie links
    return Rect{upper.x + dx, upper.y, kButtonW, kMethodH};
}

void DetailsScene::setHasSave(bool hasSave) {
    if (!hasGame_) return;
    hasSave_ = hasSave;
    if (!hasSave_ && focus_ == kFocusSave) focus_ = 0;
}

void DetailsScene::setCategories(std::vector<std::string> names, std::vector<bool> checked) {
    checked.resize(names.size(), false);
    catNames_ = std::move(names);
    catChecked_ = std::move(checked);
    const int slots = categorySlotCount();
    if (catIndex_ >= slots) catIndex_ = 0;
    if (slots == 0 && focus_ == kFocusCategories) focus_ = 0;
}

int DetailsScene::upperRowFocus() const {
    if (hasCheats_) return kFocusCheats;
    if (hasN64_) return kFocusMethod;
    if (hasSave_) return kFocusSave;
    return -1;
}

void DetailsScene::update(const UiContext& ctx, const InputFrame& in, float, SceneRequests& out) {
    FocusSound sound(out, focus_);
    if (covers_ != nullptr && hasGame_) covers_->want(game_, CoverPriority::Visible);
    if (banners_ != nullptr && hasGame_) banners_->want(game_);  // der Dienst entscheidet, was ein Banner hat
    if (ctx.minuteOfDay != clockMinute_) {
        clockMinute_ = ctx.minuteOfDay;
        formatClock(clockMinute_, clock_, sizeof clock_);
    }
    const auto methodRect = [&]() -> Rect {
        const Rect upper = cheatsRect(ctx);
        const float fullW = 2 * kButtonW + 16.0f;
        const float w = hasSave_ ? (fullW - 112.0f - 12.0f) : fullW;
        return Rect{upper.x, upper.y, w, kMethodH};
    };
    const auto hasGameOptions = [&]() -> bool {
        return hasGame_ &&
               (game_.console == Console::Wii || game_.console == Console::Gc || (hasN64_ && n64_.available(N64Method::Vc)));
    };
    const bool showHide = allowManage_ || hidden_;
    const bool showDelete = canDelete_;
    int hit = -1;
    if (in.pointerValid) {
        for (int i = 0; i < 2; ++i)
            if (contains(buttonRect(ctx, i), in.pointerX, in.pointerY)) hit = i;
        if (hasCheats_ && contains(cheatsRect(ctx), in.pointerX, in.pointerY)) hit = kFocusCheats;
        if (hasN64_ && contains(methodRect(), in.pointerX, in.pointerY)) hit = kFocusMethod;
        if (hasSave_ && contains(saveRect(ctx), in.pointerX, in.pointerY)) hit = kFocusSave;
        if (hasCategories() && contains(categoriesRect(ctx), in.pointerX, in.pointerY)) hit = kFocusCategories;
        if (showHide && contains(hideRect(ctx), in.pointerX, in.pointerY)) hit = kFocusHide;
        if (showDelete && contains(deleteRect(ctx), in.pointerX, in.pointerY)) hit = kFocusDelete;
        if (in.pointerMoved) {
            if (hit >= 0) focus_ = hit;
            keysSincePointerMove_ = false;
        }
    }
    auto stepN64Choice = [&](int dir) {
        int c = choice_;
        do c = (c + dir + kChoiceCount) % kChoiceCount;
        while (!choiceAllowed(c));
        choice_ = c;
        refreshN64Text();
        out.command = AppCommand::SetN64Method;
        out.game = &game_;
        out.n64Choice = static_cast<u8>(choice_);
    };
    if (focus_ == kFocusMethod) {
        const int dir = in.pressed(Action::Right) ? 1 : in.pressed(Action::Left) ? -1 : 0;
        if (dir != 0) {
            keysSincePointerMove_ = true;
            stepN64Choice(dir);
            return;
        }
        if (in.pressed(Action::Down)) {
            focus_ = hasCategories() ? kFocusCategories : 0;
            keysSincePointerMove_ = true;
        } else if (in.pressed(Action::Up) && hasSave_) {
            focus_ = kFocusSave;
            keysSincePointerMove_ = true;
        }
    } else if (focus_ == kFocusCheats || focus_ == kFocusSave) {
        if (in.pressed(Action::Down)) {
            focus_ = hasCategories() ? kFocusCategories : 0;
            keysSincePointerMove_ = true;
        } else if (in.pressed(Action::Right) && focus_ == kFocusCheats && hasSave_) {
            focus_ = kFocusSave;
            keysSincePointerMove_ = true;
        } else if (in.pressed(Action::Left) && focus_ == kFocusSave && (hasCheats_ || hasN64_)) {
            focus_ = upperRowFocus();
            keysSincePointerMove_ = true;
        }
    } else if (focus_ == kFocusCategories) {
        const int count = categorySlotCount();
        const int dir = in.pressed(Action::Right) ? 1 : in.pressed(Action::Left) ? -1 : 0;
        if (dir != 0 && count > 0) {
            catIndex_ = (catIndex_ + dir + count) % count;
            out.sound = UiSound::Move;
        }
        if (in.pressed(Action::Up) && upperRowFocus() >= 0) focus_ = upperRowFocus();
        if (in.pressed(Action::Down)) focus_ = 0;
        if (dir != 0 || in.pressed(Action::Up) || in.pressed(Action::Down)) keysSincePointerMove_ = true;
    } else if (focus_ == kFocusHide || focus_ == kFocusDelete) {
        if (in.pressed(Action::Up)) focus_ = focus_ == kFocusDelete ? 1 : 0;
        if (in.pressed(Action::Right) && focus_ == kFocusHide && showDelete) focus_ = kFocusDelete;
        if (in.pressed(Action::Left) && focus_ == kFocusDelete && showHide) focus_ = kFocusHide;
        if (in.pressed(Action::Up) || in.pressed(Action::Left) || in.pressed(Action::Right)) keysSincePointerMove_ = true;
    } else {
        if (in.pressed(Action::Left) && focus_ > 0) --focus_;
        if (in.pressed(Action::Right) && focus_ < 1) ++focus_;
        if (in.pressed(Action::Up)) {
            if (hasCategories()) focus_ = kFocusCategories;
            else if (upperRowFocus() >= 0) focus_ = upperRowFocus();
        }
        if (in.pressed(Action::Down) && (showHide || showDelete)) {
            if (focus_ == 1 && showDelete) focus_ = kFocusDelete;
            else focus_ = showHide ? kFocusHide : kFocusDelete;
        }
        if (in.pressed(Action::Left) || in.pressed(Action::Right) || in.pressed(Action::Up) || in.pressed(Action::Down))
            keysSincePointerMove_ = true;
    }

    if (in.pressed(Action::Back)) {
        out.pop = true;
        return;
    }
    if (in.pressed(Action::Options) && hasGameOptions()) {
        out.command = AppCommand::OpenOptions;
        out.game = &game_;
        return;
    }
    if (in.pressed(Action::Favorite) && hasGame_) {
        out.command = AppCommand::ToggleFavorite;
        out.game = &game_;
        return;
    }
    const bool pointerOff = in.pointerValid && hit < 0 && !keysSincePointerMove_;
    if (in.pressed(Action::Confirm) && !pointerOff && focus_ == kFocusMethod && hasGame_) {
        stepN64Choice(1);
        out.sound = UiSound::Confirm;
        return;
    }
    if (in.pressed(Action::Confirm) && !pointerOff && focus_ == kFocusCheats && hasGame_) {
        out.command = AppCommand::OpenCheats;
        out.game = &game_;
        return;
    }
    if (in.pressed(Action::Confirm) && !pointerOff && focus_ == kFocusSave && hasGame_) {
        out.command = AppCommand::OpenSaves;
        out.game = &game_;
        return;
    }
    if (in.pressed(Action::Confirm) && !pointerOff && focus_ == kFocusCategories && hasGame_) {
        if (catIndex_ == static_cast<int>(catNames_.size())) {
            out.command = AppCommand::NewCategory;
            out.game = &game_;
        } else {
            out.command = AppCommand::ToggleCategory;
            out.game = &game_;
            out.category = static_cast<u8>(catIndex_);
        }
        return;
    }
    if (in.pressed(Action::Confirm) && !pointerOff && focus_ == kFocusHide && hasGame_) {
        out.command = AppCommand::ToggleHidden;
        out.game = &game_;
        return;
    }
    if (in.pressed(Action::Confirm) && !pointerOff && focus_ == kFocusDelete && hasGame_) {
        out.command = AppCommand::DeleteGame;
        out.game = &game_;
        return;
    }
    if (in.pressed(Action::Confirm) && !pointerOff && hasGame_ && focus_ != kFocusMethod) {
        out.command = focus_ == 0 ? AppCommand::Launch : AppCommand::ToggleFavorite;
        out.game = &game_;
    }
}

void DetailsScene::draw(const UiContext& ctx, gfx::DrawList& dl) {
    const Theme& t = *ctx.theme;
    const gfx::AtlasShapes& s = *ctx.shapes;
    gfx::fillRect(dl, s, Rect{0, 0, ctx.width, ctx.height}, t.bg);
    const Color stripe{t.barBorder.r, t.barBorder.g, t.barBorder.b, 38};
    for (float y = 4.0f; y < ctx.height - kInfoBarH; y += 8.0f) {
        gfx::fillRect(dl, s, Rect{0.0f, y, ctx.width, 2.0f}, stripe);
    }
    if (!hasGame_) return;

    // Cover / banner frame adapted to the actual cover or banner aspect ratio (no awkward empty bars).
    constexpr float kCoverPad = 4.0f;
    constexpr float kCoverRadius = 9.0f;
    const Rect art = coverRect();
    const Rect frame{art.x - kCoverPad, art.y - kCoverPad, art.w + 2.0f * kCoverPad, art.h + 2.0f * kCoverPad};
    gfx::wiiPanel(dl, s, frame, kCoverRadius + kCoverPad, t.tile, t.barBorder);

    const gfx::FontFace& big = ctx.fonts->face(FontSize::Title, FontWeight::Medium);
    const gfx::FontFace& small = ctx.fonts->face(FontSize::Small, FontWeight::Medium);
    const BannerView bv = banners_ != nullptr ? banners_->view(game_) : BannerView{};
    CoverView cv{};
    float coverAlpha = 0.0f;
    if (bv.frame == nullptr && covers_ != nullptr) {
        cv = covers_->view(game_);
        if (cv.texture != 0) coverAlpha = std::clamp(cv.alpha, 0.0f, 1.0f);
    }

    // Fade out placeholder console label as cover fades in; never draw behind an active channel banner.
    if (bv.frame == nullptr && coverAlpha < 1.0f) {
        const char* label = consoleLabel(game_.console);
        const float lw = gfx::measureText(big, label);
        Color ph = t.accentSoftText;
        ph.a = static_cast<u8>(static_cast<float>(ph.a) * (1.0f - coverAlpha));
        gfx::drawText(dl, big, art.x + (art.w - lw) * 0.5f, art.y + art.h * 0.5f + (big.ascent - big.descent) * 0.5f,
                      label, ph);
    }

    if (bv.frame != nullptr) {
        drawBanner(dl, s, art, *bv.frame, &small);
    } else if (cv.texture != 0 && coverAlpha > 0.0f) {
        const u8 a = static_cast<u8>(coverAlpha * 255.0f);
        gfx::roundTexturedRect(dl, cv.texture, art, cv.uv, kCoverRadius, Color{255, 255, 255, a});
    }

    // Static GC banner (M18) centered below the adapted cover frame when space permits.
    if (bv.frame == nullptr && bv.texture != 0) {
        const float bw = bv.width * 2.0f, bh = bv.height * 2.0f;
        const float by = frame.y + frame.h + 12.0f;
        if (by + bh + 6.0f <= ctx.height - kInfoBarH) {
            const Rect br{art.x + (art.w - bw) * 0.5f, by, bw, bh};
            gfx::wiiPanel(dl, s, Rect{br.x - 3.0f, br.y - 3.0f, br.w + 6.0f, br.h + 6.0f}, 7.0f, t.tile, t.barBorder);
            gfx::roundTexturedRect(dl, bv.texture, br, gfx::UvRect{0, 0, 1, 1}, 4.0f, Color{255, 255, 255, 255});
        }
    }

    // Right column: console badge + favorite indicator, title (2 lines), metadata, divider, description.
    const float x = kMargin + kCoverW + 32.0f;
    const float w = ctx.width - x - kMargin;
    const gfx::FontFace& body = ctx.fonts->face(FontSize::Body, FontWeight::Regular);

    // Compact console badge pill + favorite star indicator above title.
    const char* conTag = (game_.flags & kFlagDisc) != 0 ? tr(Str::Disc) : consoleLabel(game_.console);
    const float tagW = gfx::measureText(small, conTag) + 16.0f;
    const Rect tagRect{x, kTop, tagW, 20.0f};
    gfx::roundRect(dl, s, tagRect, 10.0f, t.accentSoft);
    gfx::drawText(dl, small, tagRect.x + 8.0f, tagRect.y + 10.0f + (small.ascent - small.descent) * 0.5f, conTag,
                  t.accentSoftText);
    if (favorite_) {
        const float sx = tagRect.x + tagRect.w + 14.0f, sy = tagRect.y + 10.0f;
        gfx::circle(dl, s, sx, sy, 9.5f, t.accentSoft);
        drawIconStar(dl, s, sx, sy, 6.0f, t.accent);
    }

    float y = kTop + 26.0f + big.ascent;
    gfx::Line lines[4];
    const std::string_view title(title_);
    int n = gfx::wrapText(big, title, w, std::span<gfx::Line>(lines, 2));
    for (int i = 0; i < n; ++i) {
        gfx::drawTextEllipsis(dl, big, x, y, w, title.substr(lines[i].start, lines[i].length), t.text);
        y += big.lineHeight;
    }
    y += 2.0f;
    gfx::drawTextEllipsis(dl, body, x, y + body.ascent, w, info_, t.text2);
    y += body.lineHeight;
    if (stats_[0] != '\0') {
        gfx::drawTextEllipsis(dl, body, x, y + body.ascent, w, stats_, t.text2);
        y += body.lineHeight;
    }
    if (!device_.empty()) {
        gfx::drawTextEllipsis(dl, body, x, y + body.ascent, w, device_, t.text2);
        y += body.lineHeight;
    }

    // Compute remaining space above the highest interactive control row for clean description layout.
    float controlsTop = buttonRect(ctx, 0).y;
    if (hasCategories()) controlsTop = std::min(controlsTop, categoriesRect(ctx).y);
    if (hasN64_ || hasCheats_ || hasSave_) controlsTop = std::min(controlsTop, cheatsRect(ctx).y);

    if (!description_.empty() && y + 10.0f + body.lineHeight <= controlsTop - 6.0f) {
        const Color div{t.barBorder.r, t.barBorder.g, t.barBorder.b, 120};
        gfx::fillRect(dl, s, Rect{x, y + 4.0f, w, 1.0f}, div);
        y += 10.0f;
        const float availH = controlsTop - 6.0f - y;
        const int maxLines = std::clamp(static_cast<int>(availH / body.lineHeight), 0, 4);
        const std::string_view desc(description_);
        n = gfx::wrapText(body, desc, w, std::span<gfx::Line>(lines, static_cast<std::size_t>(maxLines)));
        for (int i = 0; i < n; ++i) {
            gfx::drawTextEllipsis(dl, body, x, y + body.ascent, w, desc.substr(lines[i].start, lines[i].length), t.text);
            y += body.lineHeight;
        }
    }

    // N64: Startmethode zwischen Beschreibung und Knöpfen, Gründe unter den Knöpfen
    if (hasN64_) {
        const Rect b0 = buttonRect(ctx, 0);
        const Rect upper = cheatsRect(ctx);
        const float fullW = 2 * kButtonW + 16.0f;
        const Rect row{upper.x, upper.y, hasSave_ ? (fullW - 112.0f - 12.0f) : fullW, kMethodH};
        const bool focused = focus_ == kFocusMethod;
        gfx::wiiButton(dl, s, row, kMethodH / 2, focused ? t.tileFocus : t.tile, t.barBorder, focused, t.accent);
        const std::string methodDisplay = focused ? ("< " + std::string(method_) + " >") : std::string(method_);
        gfx::drawTextEllipsis(dl, body, row.x + 14, row.y + row.h / 2 + (body.ascent - body.descent) / 2, row.w - 28,
                              methodDisplay, t.text);
        if (hint_[0] != '\0')
            gfx::drawTextEllipsis(dl, body, b0.x, b0.y + kButtonH + ((allowManage_ || hidden_ || canDelete_) ? 44.0f : 12.0f) + body.ascent,
                                  w, hint_, t.text2);
    }

    // Wii/GC: Zeile „Cheats“ an der Stelle der N64-Startmethode (M15)
    if (hasCheats_) {
        const Rect row = cheatsRect(ctx);
        const bool focused = focus_ == kFocusCheats;
        gfx::wiiButton(dl, s, row, kMethodH / 2, focused ? t.tileFocus : t.tile, t.barBorder, focused, t.accent);
        gfx::drawTextEllipsis(dl, body, row.x + 16, row.y + row.h / 2 + (body.ascent - body.descent) / 2, row.w - 32,
                              tr(Str::DetailsCheats), t.text);
    }

    // Spielstand (M26): rechts neben Cheats bzw. Startmethode, sonst links
    if (hasSave_) {
        const Rect row = saveRect(ctx);
        const bool focused = focus_ == kFocusSave;
        gfx::wiiButton(dl, s, row, kMethodH / 2, focused ? t.tileFocus : t.tile, t.barBorder, focused, t.accent);
        gfx::drawTextEllipsis(dl, body, row.x + 16, row.y + row.h / 2 + (body.ascent - body.descent) / 2, row.w - 32,
                              tr(Str::DetailsSave), t.text);
    }

    // Kategorien (M17/M36): "Kategorien:  < [x] Party >" or "+ Neue Kategorie"
    if (hasCategories()) {
        const Rect row = categoriesRect(ctx);
        const bool focused = focus_ == kFocusCategories;
        gfx::wiiButton(dl, s, row, kMethodH / 2, focused ? t.tileFocus : t.tile, t.barBorder, focused, t.accent);
        std::string text;
        if (catIndex_ == static_cast<int>(catNames_.size())) {
            text = std::string(tr(Str::Categories)) + ":  < " + tr(Str::NewCategory) + " >";
        } else {
            const std::size_t i = static_cast<std::size_t>(catIndex_);
            text = std::string(tr(Str::Categories)) + ":  < " + (catChecked_[i] ? "[x] " : "[ ] ") + catNames_[i] + " >";
        }
        gfx::drawTextEllipsis(dl, body, row.x + 16, row.y + row.h / 2 + (body.ascent - body.descent) / 2, row.w - 32,
                              text, t.text);
    }

    // Action buttons with Wii-era icons (Play triangle & Favorite star)
    const gfx::FontFace& bf = ctx.fonts->face(FontSize::Body, FontWeight::Medium);
    const char* labels[2] = {tr(Str::Start), favorite_ ? tr(Str::FavRemove) : tr(Str::Favorite)};
    for (int i = 0; i < 2; ++i) {
        const Rect r = buttonRect(ctx, i);
        const bool focused = i == focus_;  // kFocusMethod does not highlight a bottom button
        const Color bg = focused ? t.accent : (i == 0 ? t.accentSoft : t.tile);
        const Color fg = focused ? t.onAccent : (i == 0 ? t.accentSoftText : t.text);
        gfx::wiiButton(dl, s, r, kButtonH / 2, bg, t.barBorder, focused, t.accent);
        const float tw = gfx::measureText(bf, labels[i]);
        constexpr float kIconGap = 16.0f;
        const bool fitsWithIcon = (tw + kIconGap) < (r.w - 20.0f);
        const float cy = r.y + r.h * 0.5f;
        const float base = cy + (bf.ascent - bf.descent) * 0.5f;
        if (fitsWithIcon) {
            const float startX = r.x + (r.w - (tw + kIconGap)) * 0.5f;
            if (i == 0) {
                drawIconPlay(dl, s, startX + 5.0f, cy, 5.5f, fg);
            } else {
                drawIconStar(dl, s, startX + 5.5f, cy, 6.2f, favorite_ && !focused ? t.accent : fg);
            }
            gfx::drawText(dl, bf, startX + kIconGap, base, labels[i], fg);
        } else {
            gfx::drawTextEllipsis(dl, bf, tw < r.w - 16 ? r.x + (r.w - tw) / 2 : r.x + 8, base, r.w - 16, labels[i], fg);
        }
    }

    // Secondary management row (M36): Hide/Unhide & PIN-protected Delete
    if (allowManage_ || hidden_) {
        const Rect r = hideRect(ctx);
        const bool focused = focus_ == kFocusHide;
        gfx::wiiButton(dl, s, r, r.h * 0.5f, focused ? t.tileFocus : t.tile, t.barBorder, focused, t.accent);
        const char* lbl = tr(hidden_ ? Str::UnhideGame : Str::HideGame);
        const float tw = gfx::measureText(small, lbl);
        gfx::drawTextEllipsis(dl, small, tw < r.w - 16 ? r.x + (r.w - tw) * 0.5f : r.x + 8.0f,
                              r.y + r.h * 0.5f + (small.ascent - small.descent) * 0.5f, r.w - 16.0f, lbl, t.text2);
    }
    if (canDelete_) {
        const Rect r = deleteRect(ctx);
        const bool focused = focus_ == kFocusDelete;
        gfx::wiiButton(dl, s, r, r.h * 0.5f, focused ? t.tileFocus : t.tile, t.barBorder, focused, t.accent);
        const char* lbl = tr(Str::DeleteGame);
        const float tw = gfx::measureText(small, lbl);
        gfx::drawTextEllipsis(dl, small, tw < r.w - 16 ? r.x + (r.w - tw) * 0.5f : r.x + 8.0f,
                              r.y + r.h * 0.5f + (small.ascent - small.descent) * 0.5f, r.w - 16.0f, lbl, t.text2);
    }

    // Infoleiste: Tastenhilfe, Uhrzeit
    const float top = ctx.height - kInfoBarH;
    gfx::wiiBar(dl, s, Rect{0, top, ctx.width, kInfoBarH}, t.bar, t.barBorder, t.accent, false);
    const bool showOptionsHint =
        game_.console == Console::Wii || game_.console == Console::Gc || (hasN64_ && n64_.available(N64Method::Vc));
    gfx::drawTextEllipsis(dl, body, kMargin, top + 36 + (body.ascent - body.descent) / 2, ctx.width - 2 * kMargin - 80,
                          tr(showOptionsHint ? Str::DetailsHelpOptions : Str::DetailsHelp),
                          t.text2);
    const gfx::FontFace& clock = ctx.fonts->face(FontSize::Body, FontWeight::Medium);
    const float cw = gfx::measureText(clock, clock_);
    gfx::drawText(dl, clock, ctx.width - kMargin - cw, top + 36 + (clock.ascent - clock.descent) / 2, clock_, t.text2);
}

}  // namespace nl::ui
