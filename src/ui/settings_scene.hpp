#pragma once
// Einstellungen hinter HOME → „Einstellungen“ (Spec 3.4): Kategorie-Kacheln (3×2) + Kategorie-Detailansicht.
// Die Szene ändert die Live-Config direkt; main wendet sie bei SettingsChanged an und schreibt sie bei
// SaveSettings. Overlay-Karte; Steuerkreuz oder Zeiger wählt, A öffnet/ändert, ◀▶ ändert, L/R wechselt Kategorie,
// B geht zurück bzw. schließt.

#include <optional>
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/settings_model.hpp"
#include "ui/input.hpp"
#include "ui/scene.hpp"

namespace nl::ui {

class SettingsScene final : public Scene {
public:
    static constexpr int kCount = static_cast<int>(SettingRow::Count);
    static constexpr int kCategoryCount = static_cast<int>(SettingCategory::Count);
    static constexpr int kTileCols = 3;
    static constexpr int kTileRows = 2;
    static constexpr int kVisibleRows = 10;

    // Beim Start aufrufen: die Quellen der Live-Config gelten als die laufenden (Hinweis „nach Neustart“).
    void setConfig(Config* live) {
        live_ = live;
        if (live != nullptr) bootSources_ = live->libraryRules.sources;
    }

    void update(const UiContext& ctx, const InputFrame& in, float dtMs, SceneRequests& out) override;
    void draw(const UiContext& ctx, gfx::DrawList& dl) override;
    bool isOverlay() const override { return true; }
    void onEnter() override;

    bool inCategory() const { return activeCategory_.has_value(); }
    SettingCategory activeCategory() const { return activeCategory_.value_or(SettingCategory::Appearance); }
    void openCategory(SettingCategory c);
    void closeCategory();

    int tileFocus() const { return tileFocus_; }
    int focus() const { return activeCategory_ ? focus_ : tileFocus_; }
    std::optional<SettingRow> focusedRow() const;
    int scroll() const { return scroll_; }
    void setThemePacks(std::vector<std::string> packs) { themePacks_ = std::move(packs); }  // gefundene Theme-Pakete
    void setActiveSources(const SourceSpec& running) { bootSources_ = running; }  // laufende Quellen (Rückfall auf SD)
    bool restartHintShown() const { return live_ != nullptr && !(live_->libraryRules.sources == bootSources_); }
    std::string valueTextFor(SettingRow row) const;  // angezeigter Wert einer Zeile (leer bei Aktionen)
    gfx::Rect tileRect(const UiContext& ctx, int tileIndex) const;
    gfx::Rect rowRect(const UiContext& ctx, int rowInCategory) const;
    float holdProgress() const { return holding_ ? holdMs_ / kHoldConfirmMs : 0.0f; }  // M24: 0..1

private:
    gfx::Rect cardRect(const UiContext& ctx) const;
    gfx::Rect backButtonRect(const UiContext& ctx) const;
    int hitTestTile(const UiContext& ctx, float x, float y) const;
    int hitTestRow(const UiContext& ctx, float x, float y) const;
    bool dirty() const;  // *live_ weicht vom zuletzt gespeicherten Stand ab

    Config* live_ = nullptr;
    std::vector<std::string> themePacks_;
    Config saved_;       // Stand bei onEnter bzw. nach dem letzten SaveSettings
    SourceSpec bootSources_;  // beim Start gültige Bibliotheksquellen
    AppCommand pendingAction_ = AppCommand::None;  // Aktion nach SaveSettings im nächsten Frame
    Console pendingConsole_ = Console::Wii;        // OpenOptions: Wii- oder GameCube-Spiele
    std::optional<SettingCategory> activeCategory_;
    int tileFocus_ = 0;
    int focus_ = 0;   // focused index within activeCategory_
    int scroll_ = 0;  // first visible row within activeCategory_
    SmoothValue scrollAnim_{55.0f};
    float edgeScrollMs_ = 0.0f;
    bool holding_ = false;  // M24: A wird auf „Cover-Cache löschen“ gehalten
    float holdMs_ = 0.0f;
    bool keysSincePointerMove_ = false;
};

}  // namespace nl::ui
