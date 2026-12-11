#include "app/banner_service.hpp"

#include <cstdlib>
#include <cstring>
#include <malloc.h>

#include <ogc/cache.h>
#include <ogc/lwp_watchdog.h>

#include "core/index_file.hpp"
#include "platform/log.hpp"

namespace nl::app {

namespace {
const char* reasonOf(ErrorCode c) {
    switch (c) {
        case ErrorCode::NotFound: return "missing";
        case ErrorCode::InvalidData: return "invalid";
        default: return "io";
    }
}
}  // namespace

BannerService::~BannerService() { shutdown(); }

void BannerService::shutdown() {
    worker_.join();
    static_cast<void>(worker_.take());
}

void BannerService::freeTexels() {
    if (texels_ == nullptr) return;
    renderer_.setBannerTexture(0, nullptr, 0, 0, 0);
    std::free(texels_);
    texels_ = nullptr;
}

void BannerService::stopSound() {
    if (gate_.playing()) log::line("NL_BANNER sound stop");
    gate_.reset();
    if (audio_ != nullptr) audio_->freeBanner();
    if (music_ != nullptr) music_->duck(false);
}

void BannerService::updateSound() {
    if (audio_ == nullptr) return;
    const u64 ms = ticks_to_millisecs(gettime() - focusTicks_);
    const u32 focusMs = ms > 0xFFFFFFFFu ? 0xFFFFFFFFu : static_cast<u32>(ms);
    const bool ended = gate_.playing() && audio_->bannerVoiceIdle();  // Ton ohne Schleife zu Ende
    switch (gate_.update(audio_->bannerLoaded(), audio_->sounds(), focusMs, ended)) {
        case BannerSoundGate::Action::Start:
            audio_->playBanner();
            if (music_ != nullptr) music_->duck(true);
            log::line("NL_BANNER sound play");
            if (logSounds_) log::line("NL_SOUND banner");
            break;
        case BannerSoundGate::Action::Stop:
            audio_->stopBanner();
            if (music_ != nullptr) music_->duck(false);
            log::line("NL_BANNER sound stop");
            break;
        case BannerSoundGate::Action::None: break;
    }
}

void BannerService::freeFrame() {
    stopSound();
    textures_.release();
    quads_.clear();
    texts_.clear();
    player_.reset(nullptr, nullptr);
    animTicks_ = 0;
    start_.reset();
    loop_.reset();
    layout_ = Layout{};
    frame_ = ui::BannerFrame{};
    haveFrame_ = false;
}

void BannerService::takeChannel(ChannelBanner& banner, const BannerPlan& plan) {
    // Budget (≤ 4 MiB MEM2 mit Texturen und PCM) und Texturgrenze plant der Banner-Thread (prepareBanner):
    // voll → nur erstes Bild → Cover. Gekürzt und umgewandelt ist schon; hier wird nur noch hochgeladen.
    log::line("NL_BANNER budget=%u level=%s", static_cast<unsigned>(plan.cost.total()), bannerLevelName(plan.level));
    if (plan.level == BannerLevel::Cover) {
        log::line("NL_BANNER_FALLBACK cover %s", plan.convertFailed ? "tpl" : plan.textureCut ? "textures" : "budget");
        return;
    }
    if (plan.budgetCut) log::line("NL_BANNER_FALLBACK static budget");
    else if (plan.textureCut) log::line("NL_BANNER_FALLBACK static textures");
    if (!textures_.upload(banner, renderer_)) {
        log::line("NL_BANNER_FALLBACK cover memory");
        return;
    }
    layout_ = std::move(banner.layout);
    start_ = std::move(banner.start);
    loop_ = std::move(banner.loop);
    player_.reset(start_ ? &*start_ : nullptr, loop_ ? &*loop_ : nullptr);
    std::vector<PaneState> state = initialState(layout_);
    player_.apply(layout_, state);
    quads_ = buildQuads(layout_, state);
    texts_ = buildTexts(layout_, state);
    u32 pictures = 0;
    for (const LytPane& p : layout_.panes) pictures += p.isPicture ? 1 : 0;
    frame_ = ui::BannerFrame{layout_.width, layout_.height, quads_, texts_};
    haveFrame_ = true;
    log::line("NL_BANNER panes=%u/%u skipped=%u tex=%u bytes=%u", static_cast<unsigned>(pictures),
              static_cast<unsigned>(layout_.panes.size()), static_cast<unsigned>(layout_.skipped),
              static_cast<unsigned>(layout_.textures.size()), static_cast<unsigned>(textures_.bytes()));
    log::line("NL_BANNER static quads=%u", static_cast<unsigned>(quads_.size()));
    if (banner.animInvalid) log::line("NL_BANNER_FALLBACK static brlan");
    if (banner.soundInvalid) log::line("NL_BANNER_FALLBACK mute bns");
    if (banner.sound && audio_ != nullptr) {
        const BnsSound& s = *banner.sound;
        if (audio_->loadBanner(s)) {
            log::line("NL_BANNER sound rate=%u samples=%u loop=%u bytes=%u", static_cast<unsigned>(s.sampleRate),
                      static_cast<unsigned>(s.pcm.size() / 2), static_cast<unsigned>(s.loop ? s.loopStart : 0),
                      static_cast<unsigned>(audio_->bannerBytes()));
        } else {
            log::line("NL_BANNER_FALLBACK mute memory");
        }
    }
    banner.sound.reset();  // nur eine PCM-Kopie im Speicher
    if (player_.current() != nullptr) {
        log::line("NL_BANNER anim start=%u loop=%u", static_cast<unsigned>(start_ ? start_->frames : 0),
                  static_cast<unsigned>(loop_ ? loop_->frames : 0));
    }  // das erste Bild setzt pump() direkt danach
}

void BannerService::animate() {
    if (player_.current() == nullptr) return;
    // Nach Zeit statt je Aufruf: BRLAN-Bilder sind 1/60 s, PAL (50 Hz) liefe sonst 17 % zu langsam.
    // Nach einem Hänger höchstens kAnimMaxStep Bilder auf einmal.
    const u64 now = gettime();
    if (animTicks_ != 0) {
        const float frames = static_cast<float>(ticks_to_microsecs(now - animTicks_)) * 60.0f / 1000000.0f;
        player_.advance(frames < kAnimMaxStep ? frames : kAnimMaxStep);
    }
    animTicks_ = now;
    std::vector<PaneState> state = initialState(layout_);
    player_.apply(layout_, state);
    quads_ = buildQuads(layout_, state);
    texts_ = buildTexts(layout_, state);
    frame_.quads = quads_;
    frame_.texts = texts_;
}

void BannerService::setEnabled(bool on) {
    enabled_ = on;
    if (!on) release();
}

void BannerService::release() {
    if (key_.empty() && texels_ == nullptr && !haveFrame_) return;  // läuft jeden Frame außerhalb der Detailansicht
    if (haveFrame_ || texels_ != nullptr) log::line("NL_BANNER stop");  // nur wenn ein Banner da war
    freeTexels();
    freeFrame();
    key_.clear();
    requested_ = false;
}

void BannerService::want(const Game& game) {
    const char* key = game.key != nullptr ? game.key : "";
    if (!enabled_ || key_ == key) return;
    // Anderes Spiel: Freigabe erst in pump(), der Renderer kann das alte Banner im laufenden Frame noch zeichnen.
    key_ = key;
    requested_ = false;
    focusTicks_ = gettime();
    path_.clear();
    gc_ = game.console == Console::Gc;
    wii_ = game.console == Console::Wii;
    emuChannel_ = game.console == Console::Channel;
    if ((game.flags & kFlagDisc) != 0) {
        requested_ = true;
        return;
    }
    if (emuChannel_) {
        titleId_.reset();
        path_ = game.path != nullptr ? game.path : "";
        requested_ = path_.empty();
        return;
    }
    titleId_ = gc_ || wii_ || vcMap_ == nullptr ? std::nullopt : vcMap_->titleFor(key);
    // Konsolen ohne Banner (und Emulator-Spiele ohne VC-Zuordnung) leise aufs Cover: kein Auftrag, kein Log.
    if (!gc_ && !wii_ && !titleId_ && debugFile_.empty()) requested_ = true;
    if ((gc_ || wii_) && game.device < roots_.size() && game.path != nullptr)
        path_ = joinPath(roots_[game.device], game.path);
}

ui::BannerView BannerService::view(const Game& game) const {
    if (game.key == nullptr || key_ != game.key) return {};
    if (haveFrame_) return ui::BannerView{0, layout_.width, layout_.height, &frame_};
    if (texels_ == nullptr) return {};
    return ui::BannerView{gfx::kBannerTextureBase, kGcBannerWidth, kGcBannerHeight};
}

void BannerService::pump() {
    if (auto r = worker_.take()) {
        if (r->key == key_) {
            freeTexels();
            freeFrame();
            if (r->channel) {
                takeChannel(*r->channel, r->plan);
            } else if (r->gc) {
                void* p = memalign(32, r->gc->rgb5a3.size());
                if (p != nullptr) {
                    std::memcpy(p, r->gc->rgb5a3.data(), r->gc->rgb5a3.size());
                    DCFlushRange(p, r->gc->rgb5a3.size());  // GX liest am Cache vorbei
                    texels_ = p;
                    renderer_.setBannerTexture(0, p, kGcBannerWidth, kGcBannerHeight, gfx::kTexFormatRgb5a3);
                    log::line("NL_BANNER gc ok %s", r->key.c_str());
                } else {
                    log::line("NL_BANNER_FALLBACK cover memory");
                }
            } else {
                log::line("NL_BANNER_FALLBACK cover %s %s", reasonOf(r->error), r->context.c_str());
            }
        }
    }
    if (haveFrame_) animate();  // pump() läuft einmal je Frame; animate() rechnet nach Zeit
    updateSound();
    if (key_.empty() || requested_ || worker_.running()) return;
    if (ticks_to_millisecs(gettime() - focusTicks_) < kFocusDelayMs) return;  // Fokus erst 1 s halten
    requested_ = true;
    freeTexels();  // altes Spiel: Renderer hat den Vorframe mit GX_DrawDone beendet
    freeFrame();
    if (!debugFile_.empty()) {
        if (!worker_.startChannel(fs_, key_, 0, debugFile_)) log::line("NL_BANNER_FALLBACK cover thread");
        return;
    }
    if (emuChannel_ && !path_.empty()) {
        if (!worker_.startChannel(fs_, key_, 0, path_)) log::line("NL_BANNER_FALLBACK cover thread");
        return;
    }
    if (titleId_) {
        if (!worker_.startChannel(fs_, key_, *titleId_, std::string())) log::line("NL_BANNER_FALLBACK cover thread");
        return;
    }
    if (path_.empty()) {
        log::line("NL_BANNER_FALLBACK cover missing");
        return;
    }
    if (wii_) {
        if (!worker_.startWii(fs_, key_, path_)) log::line("NL_BANNER_FALLBACK cover thread");
        return;
    }
    const bool shiftJis = key_.size() >= 4 && key_[3] == 'J';
    if (!worker_.startGc(fs_, key_, path_, german_ ? 1 : 0, shiftJis)) log::line("NL_BANNER_FALLBACK cover thread");
}

}  // namespace nl::app
