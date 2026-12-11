#include "core/banner_scene.hpp"

#include <cmath>
#include <numbers>

namespace nl {

namespace {
// Affine 3x4 matrix (row-major) for full XYZ pane transforms, projected orthographically to XY.
struct Mtx {
    float m[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
    Vec2 apply(Vec2 p) const {
        return {m[0][0] * p.x + m[0][1] * p.y + m[0][3], m[1][0] * p.x + m[1][1] * p.y + m[1][3]};
    }
};
Mtx mul(const Mtx& a, const Mtx& b) {
    Mtx r{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
        }
        r.m[i][3] = a.m[i][0] * b.m[0][3] + a.m[i][1] * b.m[1][3] + a.m[i][2] * b.m[2][3] + a.m[i][3];
    }
    return r;
}
// Pane local matrix: Scale(x, y, 1), then RotateX -> RotateY -> RotateZ (degrees, CCW), then Translate(x, y, z).
Mtx local(const PaneState& s) {
    constexpr float kDegToRad = std::numbers::pi_v<float> / 180.0f;
    const float rx = s.rot.x * kDegToRad, ry = s.rot.y * kDegToRad, rz = s.rot.z * kDegToRad;
    const float cx = std::cos(rx), sx = std::sin(rx);
    const float cy = std::cos(ry), sy = std::sin(ry);
    const float cz = std::cos(rz), sz = std::sin(rz);
    // R = Rz * Ry * Rx
    const float r00 = cz * cy;
    const float r01 = cz * sy * sx - sz * cx;
    const float r02 = cz * sy * cx + sz * sx;
    const float r10 = sz * cy;
    const float r11 = sz * sy * sx + cz * cx;
    const float r12 = sz * sy * cx - cz * sx;
    const float r20 = -sy;
    const float r21 = cy * sx;
    const float r22 = cy * cx;
    Mtx out{};
    out.m[0][0] = r00 * s.scale.x;
    out.m[0][1] = r01 * s.scale.y;
    out.m[0][2] = r02;
    out.m[0][3] = s.trans.x;
    out.m[1][0] = r10 * s.scale.x;
    out.m[1][1] = r11 * s.scale.y;
    out.m[1][2] = r12;
    out.m[1][3] = s.trans.y;
    out.m[2][0] = r20 * s.scale.x;
    out.m[2][1] = r21 * s.scale.y;
    out.m[2][2] = r22;
    out.m[2][3] = s.trans.z;
    return out;
}
u8 mul8(u32 x, u32 y) { return static_cast<u8>(x * y / 255); }

// Textur-SRT um die Texturmitte: skalieren, drehen, dann verschieben.
Vec2 srt(Vec2 uv, const std::array<float, 5>& t) {
    const float r = t[2] * std::numbers::pi_v<float> / 180.0f;
    const float cs = std::cos(r), sn = std::sin(r);
    const float x = (uv.x - 0.5f) * t[3], y = (uv.y - 0.5f) * t[4];
    return {cs * x - sn * y + 0.5f + t[0], sn * x + cs * y + 0.5f + t[1]};
}
}  // namespace

std::vector<PaneState> initialState(const Layout& l) {
    std::vector<PaneState> out;
    out.reserve(l.panes.size());
    for (const LytPane& p : l.panes) {
        PaneState s;
        s.trans = p.trans;
        s.rot = p.rot;
        s.scale = p.scale;
        s.size = p.size;
        s.alpha = p.alpha;
        s.visible = p.visible;
        s.vtxColor = p.vtxColor;
        if (p.material >= 0 && static_cast<std::size_t>(p.material) < l.materials.size()) {
            const LytMaterial& m = l.materials[static_cast<std::size_t>(p.material)];
            s.texSrt = m.texSrt;
            s.texIndex = m.texIndex;
            s.matColor = m.color;
        }
        out.push_back(s);
    }
    return out;
}

std::vector<Quad> buildQuads(const Layout& l, std::span<const PaneState> state) {
    std::vector<Quad> out;
    if (state.size() != l.panes.size()) return out;
    const std::size_t n = l.panes.size();
    std::vector<Mtx> world(n);
    std::vector<u8> alpha(n);    // wirksames Alpha des Panes
    std::vector<bool> shown(n);  // selbst und alle Vorfahren sichtbar
    for (std::size_t i = 0; i < n; ++i) {
        const LytPane& p = l.panes[i];
        const PaneState& s = state[i];
        const s32 par = p.parent;
        const bool hasParent = par >= 0 && static_cast<std::size_t>(par) < i;
        const std::size_t pi = hasParent ? static_cast<std::size_t>(par) : 0;
        world[i] = hasParent ? mul(world[pi], local(s)) : local(s);
        const bool inherit = hasParent && l.panes[pi].influencedAlpha;
        alpha[i] = inherit ? mul8(s.alpha, alpha[pi]) : s.alpha;
        shown[i] = s.visible && (!hasParent || shown[pi]);
        if (!shown[i] || !p.isPicture || p.material < 0) continue;
        if (s.texIndex >= 0 && static_cast<std::size_t>(s.texIndex) >= l.textures.size()) continue;

        // Ecken je Ursprung: horizontal links/Mitte/rechts, vertikal oben/Mitte/unten (+Y oben).
        const float w = s.size.x, h = s.size.y;
        const float left = -w * static_cast<float>(p.origin % 3) / 2.0f;
        const float top = h * static_cast<float>(p.origin / 3) / 2.0f;
        const Vec2 corner[4] = {{left, top}, {left + w, top}, {left, top - h}, {left + w, top - h}};
        Quad q;
        q.texIndex = s.texIndex;
        for (std::size_t k = 0; k < 4; ++k) {
            q.pos[k] = world[i].apply(corner[k]);
            q.uv[k] = srt(p.uv[k], s.texSrt);
            const Rgba v = s.vtxColor[k], m = s.matColor;
            q.color[k] = Rgba{mul8(v.r, m.r), mul8(v.g, m.g), mul8(v.b, m.b), mul8(mul8(v.a, m.a), alpha[i])};
        }
        out.push_back(q);
    }
    return out;
}

std::vector<BannerTextItem> buildTexts(const Layout& l, std::span<const PaneState> state) {
    std::vector<BannerTextItem> out;
    if (state.size() != l.panes.size()) return out;
    const std::size_t n = l.panes.size();
    std::vector<Mtx> world(n);
    std::vector<u8> alpha(n);
    std::vector<bool> shown(n);
    for (std::size_t i = 0; i < n; ++i) {
        const LytPane& p = l.panes[i];
        const PaneState& s = state[i];
        const s32 par = p.parent;
        const bool hasParent = par >= 0 && static_cast<std::size_t>(par) < i;
        const std::size_t pi = hasParent ? static_cast<std::size_t>(par) : 0;
        world[i] = hasParent ? mul(world[pi], local(s)) : local(s);
        const bool inherit = hasParent && l.panes[pi].influencedAlpha;
        alpha[i] = inherit ? mul8(s.alpha, alpha[pi]) : s.alpha;
        shown[i] = s.visible && (!hasParent || shown[pi]);
        if (!shown[i] || !p.isText || p.text.empty() || alpha[i] == 0) continue;

        const float w = s.size.x, h = s.size.y;
        const float left = -w * static_cast<float>(p.origin % 3) / 2.0f;
        const float top = h * static_cast<float>(p.origin / 3) / 2.0f;
        const Vec2 tl = world[i].apply({left, top});
        const Vec2 br = world[i].apply({left + w, top - h});
        BannerTextItem item;
        item.pos = tl;
        item.size = {std::abs(br.x - tl.x), std::abs(tl.y - br.y)};
        item.text = p.text;
        item.color = Rgba{p.textColor.r, p.textColor.g, p.textColor.b, mul8(p.textColor.a, alpha[i])};
        item.fontSize = p.textSize > 0.0f ? p.textSize : 18.0f;
        item.textOrigin = p.textOrigin;
        out.push_back(std::move(item));
    }
    return out;
}

}  // namespace nl
