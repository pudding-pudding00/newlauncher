#include "ui/main_scene.hpp"

#include <algorithm>
#include <cstdio>

#include "core/game_manage.hpp"
#include "core/text_fold.hpp"
#include "gfx/text.hpp"
#include "ui/icons.hpp"
#include "ui/strings.hpp"

namespace nl::ui {

namespace {
float infoBarH(const UiContext& ctx) { return gridMetrics(ctx.width).infoBarH; }  // M24: 60 statt 72
using gfx::FontSize;
using gfx::FontWeight;
using gfx::Rect;

constexpr float kBarPadX = 24.0f;
constexpr float kPillH = 28.0f, kPillY = 14.0f, kMinBarGap = 6.0f;
constexpr float kButtonR = 20.0f;
constexpr float kBottomBarShiftY = 4.0f;
constexpr float kFocusScale = 0.08f;
constexpr float kToastMs = 2000.0f;
constexpr float kAnimMs = 200.0f;
constexpr float kCoverInset = 2.0f;  // M24
constexpr float kTileRadius = 10.0f;
constexpr float kCoverRadius = 8.0f;  // Concentric with kTileRadius - kCoverInset for crisp rounded covers
constexpr float kEdgeScrollPx = 56.0f, kEdgeRowMs = 250.0f;  // Pointer edge-scroll strip and max speed at edge
constexpr float kEdgeOvershootTop = 26.0f, kEdgeOvershootBottom = 32.0f;  // Lenient scroll beyond grid edges
constexpr int kTitleLines = 3;

bool contains(Rect r, float x, float y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

Rect grow(Rect r, float d) { return Rect{r.x - d, r.y - d, r.w + 2 * d, r.h + 2 * d}; }

const char* barLabel(const BarEntry& e) {
    if (e.kind == BarKind::Favorites) return tr(Str::Favorites);
    if (e.kind == BarKind::Recent) return tr(Str::Recent);
    return consoleLabel(e.console);
}
}  // namespace

MainScene::MainScene(const Library& lib) : lib_(lib), scratch_(lib.games.size()) {
    rebuildBar();
    int start = 0;
    for (int i = 0; i < barCount_; ++i) {
        if (!gamesFor(lib_, bar_[i], scratch_).empty()) {
            start = i;
            break;
        }
    }
    selectBar(start, 640.0f, 480.0f);
}

std::string MainScene::focusedKey() const {
    const Game* g = focusedGame();
    return g != nullptr ? std::string(g->key) : std::string();
}

void MainScene::setLibrary(const Library& lib, std::string_view focusKey) {
    // Nur Werte merken, keine Zeiger der alten Bibliothek lesen (sie sind hier schon ungültig).
    const BarEntry oldEntry = bar_[barIndex_];
    const int oldIndex = barIndex_;
    games_ = {};
    base_ = {};

    lib_ = lib;
    scratch_.assign(lib_.games.size(), nullptr);
    if (searchActive_) setQuery(std::string(searchQuery_));  // Treffer neu aus lib_ (Kopie: setQuery überschreibt searchQuery_)
    rebuildBar();
    int index = -1;
    for (int i = 0; i < barCount_ && index < 0; ++i) {
        const bool sameKind = bar_[i].kind == oldEntry.kind;
        if (sameKind && (oldEntry.kind != BarKind::ConsoleEntry || bar_[i].console == oldEntry.console)) index = i;
    }
    if (index < 0) index = oldIndex < barCount_ ? oldIndex : barCount_ - 1;
    selectBar(index, gridWidth_, gridHeight_);
    for (std::size_t i = 0; i < games_.size() && !focusKey.empty(); ++i) {
        if (focusKey == games_[i]->key) {
            grid_.setFocus(static_cast<int>(i));
            scroll_.snap(grid_.targetScroll());
            break;
        }
    }
    infoGame_ = nullptr;  // Infozeile neu aufbauen: alte Zeiger sind ungültig
    infoBuf_[0] = '\0';
    hoverBar_ = -1;
}

void MainScene::showToast(const char* text) {
    std::snprintf(toastBuf_, sizeof toastBuf_, "%s", text);
    toastMs_ = kToastMs;
}

void MainScene::selectBar(int index, float width, float height) {
    if (index < 0 || index >= barCount_) return;
    const bool sameEntry = filterEntryKnown_ && bar_[index].kind == filterEntry_.kind &&
                           (bar_[index].kind != BarKind::ConsoleEntry || bar_[index].console == filterEntry_.console);
    if (!sameEntry) filter_ = GameFilter{};  // Filter gilt je Leisten-Eintrag
    filterEntry_ = bar_[index];
    filterEntryKnown_ = true;
    barIndex_ = index;
    loadBase(index);
    gridWidth_ = width;
    gridHeight_ = height;
    applyCurrentFilter({});
}

void MainScene::loadBase(int index) {
    if (bar_[index].kind == BarKind::Search) {
        base_ = searchResults_;
        return;
    }
    base_ = gamesFor(lib_, bar_[index], scratch_);
    if (bar_[index].kind == BarKind::ConsoleEntry && sort_ != SortOrder::Title) {
        static const PlayStats kNoStats;
        // Konsolen-Einträge liegen in scratch_ (gamesFor), also dort sortieren.
        sortGames(std::span<const Game*>(scratch_.data(), base_.size()), sort_,
                  playStats_ != nullptr ? *playStats_ : kNoStats);
    }
}

float tagAlpha(bool disc, float coverAlpha) { return disc ? 1.0f : 1.0f - std::clamp(coverAlpha, 0.0f, 1.0f); }

std::string MainScene::sortLabel() const {
    constexpr Str kNames[] = {Str::SortTitle, Str::SortYear, Str::SortRecent, Str::SortMost};
    const int i = static_cast<int>(sort_);
    return std::string(tr(Str::SortOrder)) + ": " + tr(kNames[i >= 0 && i < 4 ? i : 0]);
}

void MainScene::setSort(SortOrder order, const PlayStats* stats) {
    sort_ = order;
    playStats_ = stats;
    if (barIndex_ < 0 || barIndex_ >= barCount_ || bar_[barIndex_].kind != BarKind::ConsoleEntry) return;
    const std::string key = focusedKey();
    loadBase(barIndex_);
    applyCurrentFilter(key);
}

void MainScene::applyCurrentFilter(std::string_view keepKey) {
    static const Categories kNoCategories;
    const Categories& cats = cats_ != nullptr ? *cats_ : kNoCategories;
    const LibraryStore* favs = store_ != nullptr ? store_ : detailsStore_;
    choices_ = filterChoices(base_, cats);
    // Ein Genre ohne Treffer fehlt in filterChoices; es bleibt wählbar, damit die Zeile nicht „Alle“ zeigt.
    if (std::find(choices_.begin(), choices_.end(), filter_) == choices_.end()) choices_.push_back(filter_);
    filtered_ = applyFilter(base_, filter_, favs, cats);
    if (hidden_ != nullptr && !showHidden_) {
        filtered_.erase(
            std::remove_if(filtered_.begin(), filtered_.end(),
                           [this](const Game* g) { return g != nullptr && g->key != nullptr && hidden_->isHidden(g->key); }),
            filtered_.end());
    }
    games_ = filtered_;
    // M23: in einer Konsolenliste folgt die Kachelhöhe dem Cover-Format; gemischte Listen bleiben 5:7.
    const bool consoleList = filterEntryKnown_ && filterEntry_.kind == BarKind::ConsoleEntry;
    const GridMetrics m = gridMetrics(gridWidth_, consoleList ? coverAspect(filterEntry_.console) : 5.0f / 7.0f, density_);
    // M24: gemischte Listen (Favoriten, Zuletzt, Suche) im Cover-Format je Spiel (Variante B); Liste hat feste Höhe.
    tileHeights_.clear();
    if (!consoleList && density_ != GridDensity::List)
        for (const Game* g : games_) tileHeights_.push_back(gridMetrics(gridWidth_, coverAspect(g->console), density_).tileH);
    grid_.reset(static_cast<int>(games_.size()), m, gridHeight_ - m.topBarH - m.infoBarH, tileHeights_);
    scroll_.snap(0.0f);
    animFocus_ = -1;
    bucketMask_ = 0;
    for (const Game* g : games_) {
        const char b = letterBucket(g->title);
        bucketMask_ |= 1u << (b == '#' ? 0 : b - 'A' + 1);
    }
    for (std::size_t i = 0; i < games_.size() && !keepKey.empty(); ++i) {
        if (keepKey == games_[i]->key) {
            grid_.setFocus(static_cast<int>(i));
            scroll_.snap(grid_.targetScroll());
            break;
        }
    }
    infoGame_ = nullptr;
}

int MainScene::filterIndex() const {
    for (std::size_t i = 0; i < choices_.size(); ++i)
        if (choices_[i] == filter_) return static_cast<int>(i);
    return 0;
}

std::string MainScene::filterLabel(int index) const {
    if (index < 0 || index >= static_cast<int>(choices_.size())) return {};
    const GameFilter& f = choices_[static_cast<std::size_t>(index)];
    switch (f.kind) {
    case GameFilter::All: return tr(Str::FilterAll);
    case GameFilter::Favorites: return tr(Str::Favorites);
    case GameFilter::Genre: return genreLabel(f.genre);
    case GameFilter::Category: return f.category;
    }
    return {};
}

void MainScene::setFilterIndex(int index) {
    if (index < 0 || index >= static_cast<int>(choices_.size())) return;
    filter_ = choices_[static_cast<std::size_t>(index)];
    applyCurrentFilter(focusedKey());
}

void MainScene::setCategories(const Categories* cats) {
    cats_ = cats;
    refreshFilter();
}

void MainScene::setHiddenGames(const HiddenGames* hidden, bool showHidden) {
    hidden_ = hidden;
    showHidden_ = showHidden;
    refreshFilter();
}

void MainScene::setGridDensity(GridDensity density) {
    if (density_ == density) return;
    density_ = density;
    refreshFilter();
}

const Game* MainScene::pickRandom(u64 seed) {
    const int idx = pickRandomIndex(static_cast<int>(games_.size()), grid_.focus(), seed);
    if (idx < 0 || idx >= static_cast<int>(games_.size())) return nullptr;
    grid_.setFocus(idx, true);
    scroll_.snap(grid_.targetScroll());
    infoGame_ = nullptr;
    return games_[static_cast<std::size_t>(idx)];
}

int MainScene::setFilter(const GameFilter& f) {
    filter_ = f;
    applyCurrentFilter({});
    return static_cast<int>(games_.size());
}

void MainScene::refreshFilter() { applyCurrentFilter(focusedKey()); }

void MainScene::syncDetailsCategories(std::string_view key) {
    if (details_ == nullptr) return;
    std::vector<std::string> names;
    std::vector<bool> checked;
    if (cats_ != nullptr) {
        for (const std::string& name : cats_->names()) {
            names.push_back(name);
            checked.push_back(cats_->contains(name, key));
        }
    }
    details_->setCategories(std::move(names), std::move(checked));
}

void MainScene::rebuildBar() {
    int offset = 0;
    if (searchActive_) {
        bar_[0] = BarEntry{BarKind::Search, Console::Nes, 0};
        offset = 1;
    }
    barCount_ = offset + buildBarEntries(lib_, std::span<BarEntry>(bar_ + offset, kMaxBarEntries));
}

const char* MainScene::barLabelText(int index) const {
    if (index < 0 || index >= barCount_) return "";
    if (bar_[index].kind == BarKind::Search) return searchLabel_;
    return barLabel(bar_[index]);
}

void MainScene::setQuery(std::string_view query) {
    const std::string folded = foldForSearch(query);
    if (folded.empty()) {
        if (!searchActive_) return;
        const GameFilter kept = filter_;  // Tastatur kann noch offen sein: Filter der Zeile bleibt
        searchActive_ = false;
        searchResults_.clear();
        rebuildBar();
        int index = 0;
        for (int i = 0; i < barCount_; ++i) {
            const bool same = bar_[i].kind == entryBeforeSearch_.kind &&
                              (entryBeforeSearch_.kind != BarKind::ConsoleEntry || bar_[i].console == entryBeforeSearch_.console);
            if (same) {
                index = i;
                break;
            }
        }
        selectBar(index, gridWidth_, gridHeight_);
        if (!(filter_ == kept)) {
            filter_ = kept;
            applyCurrentFilter({});
        }
        return;
    }
    const bool starting = !searchActive_;
    if (starting) {
        entryBeforeSearch_ = bar_[barIndex_];
        searchActive_ = true;
    }
    const GameFilter carried = filter_;  // Filter aus dem Overlay gilt auch für die Treffer
    searchQuery_.assign(query);
    std::snprintf(searchLabel_, sizeof searchLabel_, "%s: %s", tr(Str::Search), searchQuery_.c_str());
    searchResults_.clear();
    for (const Game& g : lib_.games)
        if (matchesQuery(foldForSearch(g.title), folded)) searchResults_.push_back(&g);
    std::stable_sort(searchResults_.begin(), searchResults_.end(),
                     [](const Game* a, const Game* b) { return compareTitles(a->title, b->title) < 0; });
    rebuildBar();
    selectBar(0, gridWidth_, gridHeight_);
    if (starting && !(filter_ == carried)) {
        filter_ = carried;
        applyCurrentFilter({});
    }
    infoGame_ = nullptr;
}

void MainScene::jumpToBucket(char bucket) {
    const int i = firstIndexForBucket(games_, bucket);
    if (i >= 0) grid_.setFocus(i);
}

bool MainScene::hasBucket(char bucket) const {
    const int bit = bucket == '#' ? 0 : bucket - 'A' + 1;
    return bit >= 0 && bit < 27 && (bucketMask_ & (1u << bit)) != 0;
}

char MainScene::currentBucket() const {
    const Game* g = focusedGame();
    return g != nullptr ? letterBucket(g->title) : '#';
}

const Game* MainScene::focusedGame() const {
    const int f = grid_.focus();
    return (f >= 0 && f < static_cast<int>(games_.size())) ? games_[f] : nullptr;
}

const char* MainScene::infoTitle() const {
    const Game* g = focusedGame();
    return g != nullptr ? g->title : dateBuf_;
}

const char* MainScene::infoLineText() const { return toastMs_ > 0.0f ? toastBuf_ : infoBuf_; }

Rect MainScene::homeRect(const UiContext& ctx) const {
    return Rect{kBarPadX, ctx.height - infoBarH(ctx) / 2 - kButtonR - kBottomBarShiftY, 2 * kButtonR, 2 * kButtonR};
}

Rect MainScene::searchRect(const UiContext& ctx) const {
    const Rect home = homeRect(ctx);
    return Rect{home.x + home.w + 10.0f, home.y, 2 * kButtonR, 2 * kButtonR};
}

Rect MainScene::gearRect(const UiContext& ctx) const {
    return Rect{ctx.width - kBarPadX - 2 * kButtonR, ctx.height - infoBarH(ctx) / 2 - kButtonR - kBottomBarShiftY,
                2 * kButtonR, 2 * kButtonR};
}

Rect MainScene::wifiRect(const UiContext& ctx) const {
    const float barH = infoBarH(ctx), top = ctx.height - barH;
    const Rect gear = gearRect(ctx);
    const gfx::FontFace& clock = ctx.fonts->face(FontSize::Body, FontWeight::Medium);
    const float clockW = gfx::measureText(clock, clockBuf_[0] != '\0' ? clockBuf_ : "00:00");
    const float clockX = gear.x - 12.0f - clockW;
    constexpr float kWifiW = 42.0f, kWifiH = 44.0f;
    return Rect{clockX - 12.0f - kWifiW, top + (barH - kWifiH) / 2.0f - kBottomBarShiftY, kWifiW, kWifiH};
}

Rect MainScene::barRect(int index) const {
    if (index < 0 || index >= barCount_) return Rect{0, 0, 0, 0};
    Rect r = barRects_[index];
    r.x -= barScroll_.value();
    return r;
}

void MainScene::layoutBar(const UiContext& ctx) {
    // Einträge bündig mit den Rasterrändern und gleichmäßig über die Breite verteilt; reicht der
    // Platz nicht, rücken sie auf den Mindestabstand zusammen und die Leiste scrollt.
    const gfx::FontFace& pill = ctx.fonts->face(FontSize::Body, FontWeight::Medium);
    const float margin = gridMetrics(ctx.width).marginX;
    float widths[kMaxBarEntries + 1];
    float sum = 0.0f;
    for (int i = 0; i < barCount_; ++i) {
        widths[i] = gfx::measureText(pill, barLabelText(i)) + 24.0f;
        sum += widths[i];
    }
    float gap = barCount_ > 1 ? (ctx.width - 2.0f * margin - sum) / static_cast<float>(barCount_ - 1) : 0.0f;
    if (gap < kMinBarGap) gap = kMinBarGap;
    float x = margin;
    for (int i = 0; i < barCount_; ++i) {
        barRects_[i] = Rect{x, kPillY, widths[i], kPillH};
        x += widths[i] + gap;
    }

    // Aktiven Eintrag in den sichtbaren Bereich scrollen.
    const Rect a = barRects_[barIndex_];
    float target = barScroll_.target();
    if (a.x + a.w > ctx.width - margin + target) target = a.x + a.w - (ctx.width - margin);
    if (a.x - margin < target) target = a.x - margin;
    if (target < 0.0f) target = 0.0f;
    if (target != barScroll_.target()) barScroll_.to(target);
}

void MainScene::refreshTexts(const UiContext& ctx) {
    if (ctx.minuteOfDay != clockMinute_) {
        clockMinute_ = ctx.minuteOfDay;
        formatClock(clockMinute_, clockBuf_, sizeof clockBuf_);
    }
    const int dateKey = (ctx.year * 13 + ctx.month) * 32 + ctx.day;
    if (dateKey != dateKey_) {
        dateKey_ = dateKey;
        formatDate(ctx.weekday, ctx.day, ctx.month, ctx.year, dateBuf_, sizeof dateBuf_);
    }
    const Game* g = focusedGame();
    if (g != infoGame_) {
        infoGame_ = g;
        if (g != nullptr) {
            infoLine(*g, infoBuf_, sizeof infoBuf_);
        } else {
            infoBuf_[0] = '\0';
        }
    }
}

void MainScene::handlePointer(const UiContext& ctx, const InputFrame& in, float dtMs) {
    if (!in.pointerValid) {
        hover_ = Hover::None;
        hoverBar_ = -1;
        pointerOnTile_ = false;
        return;
    }
    // Hover folgt jeden Frame der aktuellen Position (auch nach einem Overlay ohne Bewegung);
    // der Rasterfokus ändert sich dagegen nur bei echter Bewegung.
    const float x = in.pointerX, y = in.pointerY;
    const float viewBottom = grid_.viewTop() + grid_.viewHeight();
    hover_ = Hover::None;
    hoverBar_ = -1;
    if (contains(homeRect(ctx), x, y)) {
        hover_ = Hover::Home;
    } else if ((keyboard_ != nullptr || jumpBar_ != nullptr) && contains(searchRect(ctx), x, y)) {
        hover_ = Hover::Search;
    } else if (contains(gearRect(ctx), x, y)) {
        hover_ = Hover::Gear;
    } else if (wifi_ != nullptr && contains(wifiRect(ctx), x, y)) {
        hover_ = Hover::Wifi;
    } else if (y >= viewBottom) {
        hover_ = Hover::InfoBar;
    } else if (y < grid_.viewTop()) {
        for (int i = 0; i < barCount_; ++i) {
            if (contains(barRect(i), x, y)) {
                hover_ = Hover::Bar;
                hoverBar_ = i;
                break;
            }
        }
    } else {
        // Smooth quadratic edge-scroll near top/bottom of grid viewport (max ~1 row per 0.25 s at edge).
        const float top = grid_.viewTop(), bottom = viewBottom;
        float depth = 0.0f;
        if (y < top + kEdgeScrollPx) {
            const float d = (top + kEdgeScrollPx - y) / kEdgeScrollPx;
            depth = -(0.2f * d + 0.8f * d * d);
        } else if (y > bottom - kEdgeScrollPx) {
            const float d = (y - (bottom - kEdgeScrollPx)) / kEdgeScrollPx;
            depth = 0.2f * d + 0.8f * d * d;
        }
        bool scrolled = false;
        if (depth != 0.0f) {
            const float before = grid_.targetScroll();
            grid_.scrollBy(depth * grid_.rowPitch() / kEdgeRowMs * dtMs);
            scrolled = grid_.targetScroll() != before;
            if (scrolled) scroll_.snap(grid_.targetScroll());
        }
        if (in.pointerMoved || scrolled) {
            // Leere Fläche löscht den Fokus nur, wenn der Zeiger vorher eine Kachel fokussiert hatte;
            // ein Zeiger, der irgendwo neben dem Raster auftaucht, nimmt den Fokus nicht weg.
            const int hit = grid_.hitTest(x, y, scroll_.value());
            if (hit >= 0 || pointerOnTile_) grid_.setFocus(hit, false);
            pointerOnTile_ = hit >= 0;
        }
        return;
    }
    if (in.pointerMoved) {
        if (pointerOnTile_ && y >= viewBottom) grid_.setFocus(-1, false);
        pointerOnTile_ = false;
    }
    // Lenient edge-scroll when drifting slightly above or below the grid (without hovering interactive buttons/pills).
    if (hover_ == Hover::None || hover_ == Hover::InfoBar) {
        const float top = grid_.viewTop(), bottom = viewBottom;
        float depth = 0.0f;
        if (y < top && y >= top - kEdgeOvershootTop) {
            depth = -1.0f;
        } else if (y >= bottom && y <= bottom + kEdgeOvershootBottom) {
            depth = 1.0f;
        }
        if (depth != 0.0f) {
            const float before = grid_.targetScroll();
            grid_.scrollBy(depth * grid_.rowPitch() / kEdgeRowMs * dtMs);
            if (grid_.targetScroll() != before) scroll_.snap(grid_.targetScroll());
        }
    }
}

void MainScene::update(const UiContext& ctx, const InputFrame& in, float dtMs, SceneRequests& out) {
    if (ctx.width != gridWidth_ || ctx.height != gridHeight_) {
        const int focus = grid_.focus();
        selectBar(barIndex_, ctx.width, ctx.height);
        grid_.setFocus(focus);
        scroll_.snap(grid_.targetScroll());
    }
    if (!modeKnown_ || ctx.themeMode != lastMode_) {
        if (modeKnown_) {
            std::snprintf(toastBuf_, sizeof toastBuf_, "%s: %s", tr(Str::Appearance), tr(ctx.themeMode == ThemeMode::Light ? Str::ThemeLight : ctx.themeMode == ThemeMode::Dark ? Str::ThemeDark : Str::ThemeAuto));
            toastMs_ = kToastMs;
        }
        modeKnown_ = true;
        lastMode_ = ctx.themeMode;
    } else if (toastMs_ > 0.0f) {
        toastMs_ -= dtMs;
    }

    wifiAnimMs_ = ctx.wifi == WifiStatus::Connecting ? wifiAnimMs_ + dtMs : 0.0f;
    if (wifiAnimMs_ > 60000.0f) wifiAnimMs_ = 0.0f;

    const int focusBefore = grid_.focus(), barBefore = barIndex_;
    layoutBar(ctx);
    handlePointer(ctx, in, dtMs);

    if (in.pressed(Action::PrevConsole) && barIndex_ > 0) selectBar(barIndex_ - 1, ctx.width, ctx.height);
    if (in.pressed(Action::NextConsole) && barIndex_ + 1 < barCount_) selectBar(barIndex_ + 1, ctx.width, ctx.height);
    if (in.pressed(Action::Left)) grid_.move(-1, 0);
    if (in.pressed(Action::Right)) grid_.move(1, 0);
    if (in.pressed(Action::Up)) grid_.move(0, -1);
    if (in.pressed(Action::Down)) grid_.move(0, 1);

    if (in.pressed(Action::Home) && home_ != nullptr) out.push = home_;
    if (in.pressed(Action::Search) && jumpBar_ != nullptr) out.push = jumpBar_;
    if (in.pressed(Action::Back) && searchActive_) {
        setQuery("");
        out.sound = UiSound::Back;
    }
    if (in.pressed(Action::Favorite)) {
        if (const Game* g = focusedGame()) {
            out.command = AppCommand::ToggleFavorite;
            out.game = g;
        }
    }
    if (in.pressed(Action::Confirm)) {
        if (hover_ == Hover::Home && home_ != nullptr) {
            out.push = home_;
        } else if (hover_ == Hover::Search && (keyboard_ != nullptr || jumpBar_ != nullptr)) {
            out.push = keyboard_ != nullptr ? keyboard_ : jumpBar_;
        } else if (hover_ == Hover::Gear) {
            out.command = AppCommand::CycleTheme;
        } else if (hover_ == Hover::Wifi && wifi_ != nullptr) {
            out.push = wifi_;
        } else if (hover_ == Hover::Bar && hoverBar_ >= 0) {
            selectBar(hoverBar_, ctx.width, ctx.height);
            out.sound = UiSound::Confirm;
        } else if (hover_ == Hover::InfoBar) {
            // Klick auf freie Fläche der unteren Leiste öffnet kein Spiel.
        } else if (const Game* g = focusedGame(); g != nullptr && details_ != nullptr) {
            const bool fav = detailsStore_ != nullptr && detailsStore_->isFavorite(g->key);
            const u32 last = detailsStore_ != nullptr ? detailsStore_->lastPlayed(g->key) : 0;
            details_->open(*g, fav, last);
            if (playStats_ != nullptr) details_->setStats(playStats_->get(g->key));
            if ((g->flags & kFlagDisc) != 0) {
                char devLine[64];
                std::snprintf(devLine, sizeof devLine, tr(Str::DeviceLine), tr(Str::Disc));
                details_->setDeviceLine(devLine);
            } else if (g->console == Console::Channel) {
                char devLine[64];
                std::snprintf(devLine, sizeof devLine, tr(Str::DeviceLine), "EmuNAND");
                details_->setDeviceLine(devLine);
            } else if (detailsStore_ != nullptr) {
                details_->setDeviceLine(detailsDeviceLine(detailsStore_->devices(), g->device, detailsStore_->alsoOn(*g)));
            }
            syncDetailsCategories(g->key);
            out.push = details_;
        }
    }
    deriveSound(out, (grid_.focus() != focusBefore && grid_.focus() >= 0) || barIndex_ != barBefore);

    layoutBar(ctx);
    if (grid_.targetScroll() != scroll_.target()) scroll_.to(grid_.targetScroll());
    if (grid_.focus() != animFocus_) {
        animFocus_ = grid_.focus();
        focusAnim_.snap(0.0f);
        focusAnim_.to(1.0f, kAnimMs);
    }
    scroll_.update(dtMs);
    barScroll_.update(dtMs);
    focusAnim_.update(dtMs);
    refreshTexts(ctx);
    requestCovers();
}

void MainScene::requestCovers() {
    if (covers_ == nullptr) return;
    const float scroll = scroll_.value();
    const float top = grid_.viewTop(), bottom = top + grid_.viewHeight();
    const float ahead = 2.0f * grid_.rowPitch();
    const int n = std::min(grid_.count(), static_cast<int>(games_.size()));
    for (int i = 0; i < n; ++i) {
        const Rect r = grid_.tileRect(i, scroll);
        if (r.y + r.h < top - ahead) continue;
        if (r.y > bottom + ahead) break;  // Kacheln sind zeilenweise sortiert
        const bool visible = r.y + r.h >= top && r.y <= bottom;
        covers_->want(*games_[i], visible ? CoverPriority::Visible : CoverPriority::Prefetch);
    }
}

bool MainScene::isGameLocked(const Game& g) const {
    if (parental_ == nullptr) return false;
    return isLocked(*parental_, g.rating, overrides_ != nullptr && overrides_->locked(g.key));
}

void MainScene::drawTile(const UiContext& ctx, gfx::DrawList& dl, int index, Rect r, bool focused) const {
    const Theme& t = *ctx.theme;
    const gfx::AtlasShapes& s = *ctx.shapes;
    const bool valid = index >= 0 && index < static_cast<int>(games_.size());
    CoverView cv{};
    float coverAlpha = 0.0f;
    if (valid && covers_ != nullptr) {
        cv = covers_->view(*games_[index]);
        if (cv.texture != 0) coverAlpha = std::clamp(cv.alpha, 0.0f, 1.0f);
    }

    if (density_ == GridDensity::List) {
        gfx::wiiButton(dl, s, r, 10.0f, focused ? t.tileFocus : t.tile, focused ? t.accent : t.barBorder, focused,
                       t.accent);
        if (!valid) return;
        const Game& g = *games_[index];
        const Rect thumbBox{r.x + 8.0f, r.y + 4.0f, 36.0f, r.h - 8.0f};
        if (cv.texture != 0 && cv.alpha > 0.0f) {
            const Rect fit = fitAspectRect(thumbBox, 0.0f, cv.aspect);
            const u8 a = static_cast<u8>(std::clamp(cv.alpha, 0.0f, 1.0f) * 255.0f);
            gfx::roundTexturedRect(dl, cv.texture, fit, cv.uv, 4.0f, Color{255, 255, 255, a});
        } else {
            gfx::roundRect(dl, s, thumbBox, 4.0f, t.accentSoft);
        }
        const gfx::FontFace& titleF = ctx.fonts->face(FontSize::Body, FontWeight::Medium);
        const gfx::FontFace& subF = ctx.fonts->face(FontSize::Small, FontWeight::Regular);
        const float textX = thumbBox.x + thumbBox.w + 12.0f;
        float rightEdge = r.x + r.w - 14.0f;
        if (store_ != nullptr && store_->isFavorite(g.key)) {
            const float fx = rightEdge - 8.0f, fy = r.y + r.h * 0.5f;
            gfx::circle(dl, s, fx, fy, 8.5f, t.accentSoft);
            drawIconStar(dl, s, fx, fy, 5.8f, t.accent);
            rightEdge -= 24.0f;
        }
        if (isGameLocked(g)) {
            const float cx = rightEdge - 8.0f, cy = r.y + r.h * 0.5f;
            gfx::circle(dl, s, cx, cy, 9.0f, t.accentSoft);
            drawIconLock(dl, s, cx, cy, t.accentSoftText, t.accentSoft);
            rightEdge -= 24.0f;
        }
        if (hidden_ != nullptr && hidden_->isHidden(g.key)) {
            const char* htag = tr(Str::HiddenTag);
            const float hw = gfx::measureText(subF, htag) + 12.0f;
            const Rect hr{rightEdge - hw, r.y + (r.h - 18.0f) * 0.5f, hw, 18.0f};
            gfx::roundRect(dl, s, hr, 9.0f, t.accentSoft);
            gfx::drawText(dl, subF, hr.x + 6.0f, hr.y + 9.0f + (subF.ascent - subF.descent) / 2.0f, htag,
                          t.accentSoftText);
            rightEdge -= hw + 8.0f;
        }
        const float maxW = std::max(20.0f, rightEdge - textX);
        gfx::drawTextEllipsis(dl, titleF, textX, r.y + 18.0f + (titleF.ascent - titleF.descent) * 0.25f, maxW,
                              g.title, t.text);
        char subBuf[64];
        infoLine(g, subBuf, sizeof subBuf);
        gfx::drawTextEllipsis(dl, subF, textX, r.y + r.h - 8.0f, maxW, subBuf, t.text2);
        return;
    }

    const Rect coverRect = fitAspectRect(r, kCoverInset, cv.aspect);

    // Focus ring: the rounded tile ring for the placeholder, fading into a ring that follows the cover's own
    // shape (its alpha silhouette dilated by 3 px), so rounded or disc-shaped covers get a matching border.
    if (focused) {
        gfx::roundRect(dl, s, Rect{r.x, r.y + 3.0f, r.w, r.h}, kTileRadius + 1.0f, Color{0, 0, 0, 44});
    }
    if (focused && coverAlpha < 1.0f) {
        Color halo = t.accent;
        halo.a = static_cast<u8>(static_cast<float>(halo.a) * (1.0f - coverAlpha) * 0.30f);
        gfx::roundRect(dl, s, grow(r, 5.5f), kTileRadius + 5.5f, halo);
        Color ring = t.accent;
        ring.a = static_cast<u8>(static_cast<float>(ring.a) * (1.0f - coverAlpha));
        gfx::roundRect(dl, s, grow(r, 3), kTileRadius + 3.0f, ring);
    }
    gfx::roundRect(dl, s, r, kTileRadius, t.barBorder);
    gfx::roundRect(dl, s, Rect{r.x + 1.0f, r.y + 1.0f, r.w - 2.0f, r.h - 2.0f}, kTileRadius - 1.0f,
                   focused ? t.tileFocus : t.tile);
    if (focused && coverAlpha > 0.0f) {
        Color ring = t.accent;
        ring.a = static_cast<u8>(static_cast<float>(ring.a) * coverAlpha);
        constexpr float kRing = 3.0f, kDiag = 2.1213203f;  // 3 px in 8 directions
        constexpr float kOffsets[8][2] = {{kRing, 0},  {-kRing, 0}, {0, kRing},     {0, -kRing},
                                          {kDiag, kDiag}, {-kDiag, kDiag}, {kDiag, -kDiag}, {-kDiag, -kDiag}};
        for (const auto& o : kOffsets)
            gfx::roundTexturedRect(dl, cv.texture, Rect{coverRect.x + o[0], coverRect.y + o[1], coverRect.w, coverRect.h},
                                   cv.uv, kCoverRadius, ring, true);
    }
    if (!valid) return;
    const Game& g = *games_[index];

    // Platzhalter (Titel) blendet mit dem Cover aus (bei schmalen/hohen Covern sonst links/rechts dahinter sichtbar).
    const float textA = std::clamp(1.0f - coverAlpha, 0.0f, 1.0f);
    if (textA > 0.0f) {
        Color textColor = t.text;
        textColor.a = static_cast<u8>(static_cast<float>(textColor.a) * textA);
        const gfx::FontFace& body = ctx.fonts->face(FontSize::Small, FontWeight::Regular);
        const float maxW = r.w - 16.0f;
        gfx::Line lines[kTitleLines];
        const std::string_view title(g.title);
        const int n = gfx::wrapText(body, title, maxW, lines);
        float baseline = r.y + 34.0f + body.ascent;
        for (int i = 0; i < n; ++i) {
            const std::string_view line = title.substr(lines[i].start, lines[i].length);
            if (baseline + body.descent > r.y + r.h) break;
            gfx::drawTextEllipsis(dl, body, r.x + 8, baseline, maxW, line, textColor);
            baseline += body.lineHeight;
        }
    }

    if (cv.texture != 0 && cv.alpha > 0.0f) {
        const u8 a = static_cast<u8>(std::clamp(cv.alpha, 0.0f, 1.0f) * 255.0f);
        gfx::roundTexturedRect(dl, cv.texture, coverRect, cv.uv, kCoverRadius, Color{255, 255, 255, a});
    }

    const gfx::FontFace& label = ctx.fonts->face(FontSize::Small, FontWeight::Medium);
    const bool disc = (g.flags & kFlagDisc) != 0;
    const bool isHidden = hidden_ != nullptr && hidden_->isHidden(g.key);
    const char* tag = isHidden ? tr(Str::HiddenTag) : (disc ? tr(Str::Disc) : consoleLabel(g.console));
    const float tagA = tagAlpha(disc || isHidden, coverAlpha);
    auto faded = [tagA](Color c) {
        c.a = static_cast<u8>(static_cast<float>(c.a) * tagA);
        return c;
    };
    const float tagW = gfx::measureText(label, tag) + 12.0f;
    if (tagA > 0.0f) gfx::roundRect(dl, s, Rect{r.x + 8, r.y + 8, tagW, 18}, 9, faded(t.accentSoft));
    if (store_ != nullptr && store_->isFavorite(g.key)) {
        // Glossy Wii-style favorite star badge
        const float fx = r.x + r.w - 15.0f, fy = r.y + 17.0f;
        gfx::circle(dl, s, fx, fy, 8.5f, t.accentSoft);
        drawIconStar(dl, s, fx, fy, 5.8f, t.accent);
    }
    if (isGameLocked(g)) {  // Padlock badge left of favorite star
        const float cx = r.x + r.w - 35.0f, cy = r.y + 17.0f;
        gfx::circle(dl, s, cx, cy, 9.0f, t.accentSoft);
        drawIconLock(dl, s, cx, cy, t.accentSoftText, t.accentSoft);
    }
    if (tagA > 0.0f)
        gfx::drawText(dl, label, r.x + 14, r.y + 8 + 9 + (label.ascent - label.descent) / 2, tag, faded(t.accentSoftText));
}

void MainScene::drawTopBar(const UiContext& ctx, gfx::DrawList& dl) const {
    const Theme& t = *ctx.theme;
    const gfx::AtlasShapes& s = *ctx.shapes;
    const float barH = grid_.viewTop();
    gfx::wiiBar(dl, s, Rect{0, 0, ctx.width, barH}, t.bar, t.barBorder, t.accent, true);

    const gfx::FontFace& pill = ctx.fonts->face(FontSize::Body, FontWeight::Medium);
    for (int i = 0; i < barCount_; ++i) {
        const Rect r = barRect(i);
        if (r.x > ctx.width || r.x + r.w < 0) continue;
        Color text = t.text2;
        if (i == barIndex_) {
            gfx::wiiButton(dl, s, r, kPillH / 2, t.accent, t.barBorder, false, t.accent);
            text = t.onAccent;
        } else if (i == hoverBar_) {
            gfx::wiiButton(dl, s, r, kPillH / 2, t.accentSoft, t.barBorder, false, t.accent);
            text = t.accentSoftText;
        }
        gfx::drawText(dl, pill, r.x + 12, r.y + kPillH / 2 + (pill.ascent - pill.descent) / 2, barLabelText(i), text);
    }
}

void MainScene::drawInfoBar(const UiContext& ctx, gfx::DrawList& dl) const {
    const Theme& t = *ctx.theme;
    const gfx::AtlasShapes& s = *ctx.shapes;
    const float barH = infoBarH(ctx), top = ctx.height - barH, mid = top + barH / 2 - kBottomBarShiftY;
    gfx::wiiBar(dl, s, Rect{0, top, ctx.width, barH}, t.bar, t.barBorder, t.accent, false);

    const Rect home = homeRect(ctx), gear = gearRect(ctx);
    const bool homeHover = hover_ == Hover::Home;
    const Color homeBg = homeHover ? t.accentSoft : t.tile;
    gfx::wiiCircleButton(dl, s, home.x + kButtonR, home.y + kButtonR, kButtonR, homeBg,
                         t.barBorder, homeHover, t.accent);
    drawIconHome(dl, s, home.x + kButtonR, home.y + kButtonR, homeHover ? t.accentSoftText : t.text, homeBg);

    const bool hasSearchBtn = keyboard_ != nullptr || jumpBar_ != nullptr;
    const Rect search = searchRect(ctx);
    if (hasSearchBtn) {
        const bool searchHover = hover_ == Hover::Search;
        const Color searchBg = searchActive_ ? t.accent : (searchHover ? t.accentSoft : t.tile);
        const Color searchFg = searchActive_ ? t.onAccent : (searchHover ? t.accentSoftText : t.text);
        gfx::wiiCircleButton(dl, s, search.x + kButtonR, search.y + kButtonR, kButtonR, searchBg, t.barBorder,
                             searchHover || searchActive_, t.accent);
        drawIconSearch(dl, s, search.x + kButtonR, search.y + kButtonR, searchFg, searchBg);
    }

    const bool gearHover = hover_ == Hover::Gear;
    const Color gearBg = gearHover ? t.accentSoft : t.tile;
    gfx::wiiCircleButton(dl, s, gear.x + kButtonR, gear.y + kButtonR, kButtonR, gearBg, t.barBorder, gearHover,
                         t.accent);
    const bool darkNow = (static_cast<int>(t.bg.r) + static_cast<int>(t.bg.g) + static_cast<int>(t.bg.b)) < 384;
    drawIconTheme(dl, s, gear.x + kButtonR, gear.y + kButtonR, darkNow, gearHover ? t.accentSoftText : t.text, gearBg);

    const gfx::FontFace& clock = ctx.fonts->face(FontSize::Body, FontWeight::Medium);
    const float clockW = gfx::measureText(clock, clockBuf_);
    const float clockX = gear.x - 12.0f - clockW;
    gfx::drawText(dl, clock, clockX, mid + (clock.ascent - clock.descent) / 2, clockBuf_, t.text2);

    const Rect wifi = wifiRect(ctx);
    if (hover_ == Hover::Wifi) gfx::wiiButton(dl, s, wifi, 10.0f, t.accentSoft, t.barBorder, true, t.accent);
    drawIconWifi(dl, s, wifi.x + wifi.w * 0.5f, wifi.y + 23.0f, ctx.wifi, wifiAnimMs_, t);
    const gfx::FontFace& wifiFont = ctx.fonts->face(FontSize::Small, FontWeight::Medium);
    const char* wifiLabel = tr(Str::Wifi);
    const float wifiW = gfx::measureText(wifiFont, wifiLabel);
    const Color wifiColor = ctx.wifi == WifiStatus::Connected || ctx.wifi == WifiStatus::Limited ? t.accent
                          : ctx.wifi == WifiStatus::Connecting                                   ? t.text2
                                                                                                 : t.textMuted;
    gfx::drawText(dl, wifiFont, wifi.x + (wifi.w - wifiW) / 2.0f, wifi.y + 39.0f, wifiLabel, wifiColor);

    const float textX = (hasSearchBtn ? (search.x + search.w) : (home.x + home.w)) + 16.0f;
    const float maxW = wifi.x - 16.0f - textX;
    const gfx::FontFace& title = ctx.fonts->face(FontSize::Title, FontWeight::Medium);
    const gfx::FontFace& body = ctx.fonts->face(FontSize::Body, FontWeight::Regular);
    const char* line = infoLineText();
    if (line[0] == '\0') {
        gfx::drawTextEllipsis(dl, title, textX, mid + (title.ascent - title.descent) / 2, maxW, infoTitle(), t.text);
    } else {
        gfx::drawTextEllipsis(dl, title, textX, mid - 5, maxW, infoTitle(), t.text);
        gfx::drawTextEllipsis(dl, body, textX, mid + 17, maxW, line, t.text2);
    }
}

void MainScene::draw(const UiContext& ctx, gfx::DrawList& dl) {
    const Theme& t = *ctx.theme;
    gfx::fillRect(dl, *ctx.shapes, Rect{0, 0, ctx.width, ctx.height}, t.bg);
    if (ctx.background) {  // Hintergrundbild unter allem, auf den ganzen Bildschirm gestreckt
        dl.quad(gfx::kBackgroundTexture, Rect{0, 0, ctx.width, ctx.height},
                gfx::UvRect{0.0f, 0.0f, ctx.backgroundU1, ctx.backgroundV1}, Color{255, 255, 255, 255});
    } else {
        // Classic subtle Wii System Menu horizontal pinstripes
        const Color stripe{t.barBorder.r, t.barBorder.g, t.barBorder.b, 38};
        for (float y = grid_.viewTop() + 4.0f; y < ctx.height - infoBarH(ctx); y += 8.0f) {
            gfx::fillRect(dl, *ctx.shapes, Rect{0.0f, y, ctx.width, 2.0f}, stripe);
        }
    }

    const float scroll = scroll_.value();
    const float viewTop = grid_.viewTop(), viewBottom = viewTop + grid_.viewHeight();
    const int focus = grid_.focus();
    for (int i = 0; i < grid_.count(); ++i) {
        if (i == focus) continue;
        const Rect r = grid_.tileRect(i, scroll);
        if (r.y + r.h < viewTop || r.y > viewBottom) continue;
        drawTile(ctx, dl, i, r, false);
    }
    if (grid_.count() == 0) {
        const gfx::FontFace& f = ctx.fonts->face(FontSize::Title, FontWeight::Regular);
        const char* empty = searchActive_ && bar_[barIndex_].kind == BarKind::Search ? tr(Str::NoResults) : tr(Str::NoGames);
        const float w = gfx::measureText(f, empty);
        gfx::drawText(dl, f, (ctx.width - w) / 2, viewTop + grid_.viewHeight() / 2, empty, t.textMuted);
    }

    const float maxScroll = grid_.maxScroll();
    if (maxScroll > 0.0f) {
        const float trackTop = viewTop + 10.0f;
        const float trackH = viewBottom - viewTop - 20.0f;
        if (trackH > 24.0f) {
            const float totalH = (viewBottom - viewTop) + maxScroll;
            const float thumbH = std::max(28.0f, trackH * ((viewBottom - viewTop) / totalH));
            const float frac = std::clamp(scroll / maxScroll, 0.0f, 1.0f);
            const float thumbY = trackTop + frac * (trackH - thumbH);
            const float trackX = ctx.width - 8.0f;
            Color trackCol = t.barBorder;
            trackCol.a = static_cast<u8>(trackCol.a / 2);
            gfx::roundRect(dl, *ctx.shapes, Rect{trackX, trackTop, 4.0f, trackH}, 2.0f, trackCol);
            Color thumbCol = t.accent;
            thumbCol.a = 190;
            gfx::roundRect(dl, *ctx.shapes, Rect{trackX, thumbY, 4.0f, thumbH}, 2.0f, thumbCol);
        }
    }

    drawTopBar(ctx, dl);
    drawInfoBar(ctx, dl);
    // Die vergrößerte Fokus-Kachel ragt oben leicht in die Konsolenleiste, unten schneidet sie an der Taskbar ab.
    if (focus >= 0) {
        const Rect r = grid_.tileRect(focus, scroll);
        const float k = kFocusScale * focusAnim_.value();
        const Rect scaled{r.x - r.w * k / 2, r.y - r.h * k / 2, r.w * (1 + k), r.h * (1 + k)};
        const float pop = r.h * k / 2 + 3.0f;
        dl.setClip(Rect{0, viewTop - pop, ctx.width, viewBottom - viewTop + pop});
        drawTile(ctx, dl, focus, scaled, true);
        dl.clearClip();
    }
}

}  // namespace nl::ui
