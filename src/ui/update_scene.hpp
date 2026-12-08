#pragma once
// Blocking modal popup shown while checking, downloading, and installing a self-update.
// Ignores all user input so nothing underneath can be clicked until closed by main.

#include "core/emu_install.hpp"
#include "ui/scene.hpp"

namespace nl::ui {

class UpdateScene final : public Scene {
public:
    void open();
    void setProgress(EmuStep step, u32 done, u32 total);
    void requestClose(Scene* next = nullptr);

    EmuStep step() const { return step_; }
    u32 done() const { return done_; }
    u32 total() const { return total_; }
    bool hasDeterminateProgress() const;
    unsigned percent() const;

    void update(const UiContext& ctx, const InputFrame& in, float dtMs, SceneRequests& out) override;
    void draw(const UiContext& ctx, gfx::DrawList& dl) override;
    bool isOverlay() const override { return true; }

private:
    EmuStep step_ = EmuStep::Download;
    u32 done_ = 0;
    u32 total_ = 0;
    float elapsedMs_ = 0.0f;
    bool closeRequested_ = false;
    Scene* nextScene_ = nullptr;
};

}  // namespace nl::ui
