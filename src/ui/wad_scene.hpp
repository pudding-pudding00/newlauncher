#pragma once
// WAD Manager overlay scene (M35): installs .wad files and uninstalls manageable titles on EmuNAND or SysNAND.

#include <string>
#include <vector>

#include "core/wad_safety.hpp"
#include "ui/scene.hpp"

namespace nl::ui {

enum class WadMode : u8 { Install, Installed };

struct WadListItem {
    std::string label;
    std::string detail;
    std::string path;  // Install mode: full path to .wad
    u64 titleId = 0;   // Installed mode: 64-bit Title ID
    WadTitleCategory category = WadTitleCategory::Unknown;
};

struct WadView {
    WadTarget target = WadTarget::EmuNand;
    WadMode mode = WadMode::Install;
    bool emuNandReady = false;
    std::string targetInfo;
    std::vector<WadListItem> items;
    bool busy = false;
    float progress = 0.0f;  // 0.0 .. 1.0
    std::string status;
};

class WadScene final : public Scene {
public:
    static constexpr int kVisibleRows = 8;

    void open(WadView view);
    void setView(WadView view);
    void setStatus(std::string s) { view_.status = std::move(s); }
    void setProgress(bool busy, float progress, std::string status);

    const WadView& view() const { return view_; }
    WadTarget target() const { return view_.target; }
    WadMode mode() const { return view_.mode; }
    int selected() const { return selected_; }
    const WadListItem* selectedItem() const;

    void update(const UiContext& ctx, const InputFrame& in, float dtMs, SceneRequests& out) override;
    void draw(const UiContext& ctx, gfx::DrawList& dl) override;
    bool isOverlay() const override { return true; }

private:
    void clampSelection();
    gfx::Rect cardRect(const UiContext& ctx) const;

    WadView view_;
    int selected_ = -1;
    int scroll_ = 0;
};

}  // namespace nl::ui
