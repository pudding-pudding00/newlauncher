#pragma once
// Built-in Homebrew Apps overlay scene: lists sd:/apps and usb:/apps entries and launches them
// via chainloader with Rivo's return stub so apps return straight back to Rivo.

#include <string>
#include <vector>

#include "core/homebrew_apps.hpp"
#include "ui/scene.hpp"

namespace nl::ui {

class HomebrewScene final : public Scene {
public:
    static constexpr int kVisibleRows = 8;

    void open(std::vector<HomebrewApp> apps);
    void setStatus(std::string s) { status_ = std::move(s); }

    const std::vector<HomebrewApp>& apps() const { return apps_; }
    int selected() const { return selected_; }
    const HomebrewApp* selectedApp() const;

    void update(const UiContext& ctx, const InputFrame& in, float dtMs, SceneRequests& out) override;
    void draw(const UiContext& ctx, gfx::DrawList& dl) override;
    bool isOverlay() const override { return true; }

private:
    void clampSelection();
    gfx::Rect cardRect(const UiContext& ctx) const;
    gfx::Rect listRect(const UiContext& ctx) const;
    gfx::Rect rowRect(const UiContext& ctx, int row) const;
    int hitTest(const UiContext& ctx, float x, float y) const;

    std::vector<HomebrewApp> apps_;
    std::string status_;
    int selected_ = -1;
    int scroll_ = 0;
    bool keysSincePointerMove_ = false;
};

}  // namespace nl::ui
