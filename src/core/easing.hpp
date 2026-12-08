#pragma once
// Animationen (Spec 3.1/3.6): 200 ms ease-out als Standard, sowie SmoothValue für ruckelfreies Scrollen.

#include <cmath>

namespace nl {

inline float easeOutCubic(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    const float u = 1.0f - t;
    return 1.0f - u * u * u;
}

// Wert, der in einer festen Dauer mit ease-out auf ein Ziel zuläuft.
class Tween {
public:
    void snap(float v) {
        from_ = to_ = v;
        elapsed_ = duration_ = 0.0f;
    }
    void to(float target, float durationMs) {
        from_ = value();
        to_ = target;
        elapsed_ = 0.0f;
        duration_ = durationMs > 0.0f ? durationMs : 0.0f;
    }
    void update(float dtMs) {
        if (dtMs > 0.0f) elapsed_ += dtMs;
        if (elapsed_ > duration_) elapsed_ = duration_;
    }
    float value() const {
        if (done()) return to_;
        return from_ + (to_ - from_) * easeOutCubic(elapsed_ / duration_);
    }
    float target() const { return to_; }
    bool done() const { return elapsed_ >= duration_; }

private:
    float from_ = 0.0f, to_ = 0.0f, elapsed_ = 0.0f, duration_ = 0.0f;
};

// Frame-rate-independent exponential smoothing for continuous scrolling (no velocity reset on repeated input).
class SmoothValue {
public:
    explicit SmoothValue(float tauMs = 55.0f) : tauMs_(tauMs) {}

    void snap(float v) { value_ = target_ = v; }
    void to(float target) { target_ = target; }
    void update(float dtMs) {
        if (dtMs <= 0.0f || done()) return;
        const float diff = target_ - value_;
        if (std::fabs(diff) <= 0.25f) {
            value_ = target_;
            return;
        }
        const float alpha = 1.0f - std::exp(-dtMs / tauMs_);
        value_ += diff * alpha;
        if (std::fabs(target_ - value_) <= 0.25f) value_ = target_;
    }
    float value() const { return value_; }
    float target() const { return target_; }
    bool done() const { return value_ == target_; }

private:
    float value_ = 0.0f, target_ = 0.0f, tauMs_ = 55.0f;
};

}  // namespace nl
