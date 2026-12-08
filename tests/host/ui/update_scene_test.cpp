#include "ui/update_scene.hpp"

#include <doctest/doctest.h>

#include "support/fake_font.hpp"
#include "ui/dialog_scene.hpp"
#include "ui/strings.hpp"

using namespace nl;
using namespace nl::ui;

namespace {
const gfx::AtlasShapes kShapes{gfx::UvRect{0, 0, 0.01f, 0.01f}, gfx::UvRect{0.5f, 0.5f, 0.6f, 0.6f}};

struct Fixture {
    gfx::FontSet fonts = test::fakeFontSet(8, 16);
    UiContext ctx;
    gfx::DrawList dl{8192, 16};
    Fixture() {
        ctx.theme = &lightTheme();
        ctx.fonts = &fonts;
        ctx.shapes = &kShapes;
        ctx.width = 640.0f;
        ctx.height = 480.0f;
        setLanguage(Lang::De);
    }
    ~Fixture() { setLanguage(Lang::De); }

    static InputFrame allActions() {
        InputFrame f;
        f.actions = ~u32{0};
        f.pointerValid = true;
        f.pointerMoved = true;
        f.pointerX = 320.0f;
        f.pointerY = 240.0f;
        return f;
    }
};

class SpyScene final : public Scene {
public:
    u32 seenActions = 0;
    bool seenPointer = false;
    void update(const UiContext&, const InputFrame& in, float, SceneRequests&) override {
        seenActions |= in.actions;
        if (in.pointerValid) seenPointer = true;
    }
    void draw(const UiContext&, gfx::DrawList&) override {}
};
}  // namespace

TEST_CASE_FIXTURE(Fixture, "UpdateScene: blocks all user input and underlying scenes") {
    SpyScene base;
    UpdateScene popup;
    popup.open();
    CHECK(popup.isOverlay());

    SceneStack stack;
    stack.push(&base);
    stack.push(&popup);

    SceneRequests req;
    const AppCommand cmd = stack.update(ctx, allActions(), 16.0f, &req);
    CHECK(cmd == AppCommand::None);
    CHECK_FALSE(req.pop);
    CHECK(req.push == nullptr);
    CHECK(req.sound == UiSound::None);
    CHECK(stack.top() == &popup);
    CHECK(base.seenActions == 0);
    CHECK_FALSE(base.seenPointer);
}

TEST_CASE_FIXTURE(Fixture, "UpdateScene: progress states and percentage clamping") {
    UpdateScene popup;
    popup.open();
    CHECK_FALSE(popup.hasDeterminateProgress());
    CHECK(popup.percent() == 0);
    popup.draw(ctx, dl);
    CHECK(dl.quadCount() > 0);
    dl.clear();

    popup.setProgress(EmuStep::Download, 250, 1000);
    CHECK(popup.hasDeterminateProgress());
    CHECK(popup.percent() == 25);
    popup.draw(ctx, dl);
    CHECK(dl.quadCount() > 0);
    dl.clear();

    popup.setProgress(EmuStep::Download, 1500, 1000);
    CHECK(popup.percent() == 100);

    popup.setProgress(EmuStep::Verify, 0, 1);
    CHECK_FALSE(popup.hasDeterminateProgress());
    CHECK(popup.percent() == 0);
    popup.draw(ctx, dl);
    dl.clear();

    popup.setProgress(EmuStep::Extract, 3, 10);
    CHECK(popup.hasDeterminateProgress());
    CHECK(popup.percent() == 30);
    popup.draw(ctx, dl);
    dl.clear();

    setLanguage(Lang::En);
    popup.setProgress(EmuStep::Move, 4, 4);
    CHECK(popup.hasDeterminateProgress());
    CHECK(popup.percent() == 100);
    popup.draw(ctx, dl);
    CHECK(dl.quadCount() > 0);
}

TEST_CASE_FIXTURE(Fixture, "UpdateScene: requestClose transitions to result dialog") {
    SpyScene base;
    UpdateScene popup;
    DialogScene result;
    popup.open();
    result.open("Update", "Done");

    SceneStack stack;
    stack.push(&base);
    stack.push(&popup);
    // Finish fade-in.
    for (int i = 0; i < 20; ++i) stack.update(ctx, InputFrame{}, 16.0f);

    popup.requestClose(&result);
    stack.update(ctx, allActions(), 16.0f);
    // While fading out, result is queued and already reported as contained; base still gets no input.
    CHECK(stack.contains(&result));
    CHECK(base.seenActions == 0);

    for (int i = 0; i < 20; ++i) stack.update(ctx, InputFrame{}, 16.0f);
    CHECK(stack.top() == &result);
    CHECK_FALSE(stack.contains(&popup));
}
