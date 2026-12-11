#include "ui/banner_view.hpp"

#include <algorithm>

#include "gfx/text.hpp"

namespace nl::ui {

void drawBanner(gfx::DrawList& dl, const gfx::AtlasShapes& shapes, gfx::Rect dst, const BannerFrame& frame,
                const gfx::FontFace* font) {
    if (frame.width <= 0.0f || frame.height <= 0.0f || dst.w <= 0.0f || dst.h <= 0.0f) return;
    const float scale = std::min(dst.w / frame.width, dst.h / frame.height);
    const float cx = dst.x + dst.w / 2.0f, cy = dst.y + dst.h / 2.0f;
    // Weißes Atlas-Feld: Mitte nehmen, damit lineare Filterung nicht in den Rand greift.
    const float wu = (shapes.white.u0 + shapes.white.u1) / 2.0f, wv = (shapes.white.v0 + shapes.white.v1) / 2.0f;
    static constexpr int kOrder[4] = {0, 1, 3, 2};  // Quad: TL, TR, BL, BR → DrawList: im Uhrzeigersinn
    dl.setClip(dst);
    for (const Quad& q : frame.quads) {
        gfx::TextureId tex = 0;
        if (q.texIndex >= 0) {
            if (q.texIndex >= gfx::kBannerTextureSlots) continue;
            tex = static_cast<gfx::TextureId>(gfx::kBannerTextureBase + q.texIndex);
        }
        gfx::Vertex v[4];
        for (int i = 0; i < 4; ++i) {
            const int k = kOrder[i];
            const float u = tex == 0 ? wu : q.uv[k].x, vv = tex == 0 ? wv : q.uv[k].y;
            v[i] = gfx::Vertex{cx + q.pos[k].x * scale, cy - q.pos[k].y * scale, u, vv, q.color[k]};
        }
        dl.quadVerts(tex, v);
    }
    if (font != nullptr) {
        for (const BannerTextItem& t : frame.texts) {
            if (t.text.empty()) continue;
            const float x0 = cx + t.pos.x * scale;
            const float y0 = cy - t.pos.y * scale;
            const float w = std::max(1.0f, t.size.x * scale);
            const float h = std::max(font->lineHeight, t.size.y * scale);
            const float tw = gfx::measureText(*font, t.text);
            float tx = x0;
            if (t.textOrigin % 3 == 1) tx = x0 + (w - std::min(w, tw)) * 0.5f;
            else if (t.textOrigin % 3 == 2) tx = x0 + w - std::min(w, tw);
            float ty = y0 + font->ascent;
            if (t.textOrigin / 3 == 1) ty = y0 + (h - font->lineHeight) * 0.5f + font->ascent;
            else if (t.textOrigin / 3 == 2) ty = y0 + h - font->lineHeight + font->ascent;
            gfx::drawTextEllipsis(dl, *font, tx, ty, w, t.text, t.color);
        }
    }
    dl.clearClip();
}

}  // namespace nl::ui
