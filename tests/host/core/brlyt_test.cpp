#include "core/brlyt.hpp"
#include "support/brlyt_images.hpp"

#include <limits>

#include <doctest/doctest.h>

using namespace nl;
using test::MatSpec;
using test::PaneSpec;

namespace {
std::vector<u8> sample() {
    PaneSpec root = test::pane("pan1", "RootPane", 0, 0, 608, 456);
    PaneSpec pic = test::pane("pic1", "logo", 10, 20, 40, 20);
    pic.material = 1;
    pic.vtx[1] = Color{1, 2, 3, 4};
    pic.uvs.push_back({0, 0, 2, 0, 0, 1, 2, 1});
    root.children.push_back(pic);
    root.children.push_back(test::pane("txt1", "title", 0, 0, 10, 10));
    return test::buildBrlyt(608, 456, {"a.tpl", "logo.tpl"},
                            {MatSpec{"bg", {0}, {}, {}}, MatSpec{"logo", {1}, {{0.5f, 0, 90, 2, 1}}, Color{10, 20, 30, 40}}},
                            {root});
}
}  // namespace

TEST_CASE("brlyt: Größe, Texturen, Materialien und Panes") {
    auto r = parseBrlyt(sample());
    REQUIRE(r.isOk());
    const Layout& l = r.value();
    CHECK(l.width == 608.0f);
    CHECK(l.height == 456.0f);
    REQUIRE(l.textures.size() == 2);
    CHECK(l.textures[1] == "logo.tpl");
    REQUIRE(l.materials.size() == 2);
    CHECK(l.materials[1].name == "logo");
    CHECK(l.materials[1].texIndex == 1);
    CHECK(l.materials[1].texSrt[2] == 90.0f);
    CHECK(l.materials[1].color == Color{10, 20, 30, 40});
    CHECK(l.materials[0].color == Color{255, 255, 255, 255});  // ohne Block weiß
    REQUIRE(l.panes.size() == 3);
    CHECK(l.panes[0].name == "RootPane");
    CHECK(l.panes[0].parent == -1);
    CHECK_FALSE(l.panes[0].isPicture);
    const LytPane& pic = l.panes[1];
    CHECK(pic.name == "logo");
    CHECK(pic.parent == 0);
    CHECK(pic.isPicture);
    CHECK(pic.material == 1);
    CHECK(pic.trans.x == 10.0f);
    CHECK(pic.size.y == 20.0f);
    CHECK(pic.vtxColor[1] == Color{1, 2, 3, 4});
    CHECK(pic.uv[1] == Vec2{2, 0});
    CHECK(l.panes[2].parent == 0);  // txt1 bleibt als Gruppe im Baum
    CHECK_FALSE(l.panes[2].isPicture);
}

TEST_CASE("brlyt: txt1 wird als Text-Pane gelesen statt übersprungen") {
    auto r = parseBrlyt(sample());
    REQUIRE(r.isOk());
    CHECK(r.value().skipped == 0);
    CHECK(r.value().panes[2].isText);
}

TEST_CASE("brlyt: unbekannter Abschnitt wird übersprungen, Kinder bleiben am richtigen Eltern-Pane") {
    PaneSpec root = test::pane("pan1", "root", 0, 0, 10, 10);
    PaneSpec bnd = test::pane("bnd1", "bound", 0, 0, 10, 10);
    bnd.children.push_back(test::pane("pan1", "inner", 0, 0, 1, 1));
    root.children.push_back(bnd);
    root.children.push_back(test::pane("pan1", "after", 0, 0, 1, 1));
    auto r = parseBrlyt(test::buildBrlyt(10, 10, {}, {}, {root}));
    REQUIRE(r.isOk());
    REQUIRE(r.value().panes.size() == 4);
    CHECK(r.value().panes[2].parent == 1);  // inner unter bound
    CHECK(r.value().panes[3].parent == 0);  // after wieder unter root
    CHECK(r.value().skipped == 1);
}

TEST_CASE("brlyt: kaputte Dateien → InvalidData") {
    auto bad = sample();
    bad[0] = 'X';
    CHECK(parseBrlyt(bad).error().code == ErrorCode::InvalidData);
    auto cut = sample();
    cut.resize(cut.size() - 8);
    CHECK(parseBrlyt(cut).error().code == ErrorCode::InvalidData);
    auto tiny = sample();
    test::putBe32(tiny, 0x10 + 4, 4);  // lyt1 mit Länge < 8
    CHECK(parseBrlyt(tiny).error().code == ErrorCode::InvalidData);
    CHECK(parseBrlyt(std::vector<u8>(4, 0)).error().code == ErrorCode::InvalidData);
    // pae1 ohne pas1
    PaneSpec root = test::pane("pan1", "r", 0, 0, 1, 1);
    auto extra = test::buildBrlyt(1, 1, {}, {}, {root});
    const std::vector<u8> pae{'p', 'a', 'e', '1', 0, 0, 0, 8};
    extra.insert(extra.end(), pae.begin(), pae.end());
    test::putBe32(extra, 8, static_cast<u32>(extra.size()));
    extra[0x0F] = static_cast<u8>(extra[0x0F] + 1);
    CHECK(parseBrlyt(extra).error().code == ErrorCode::InvalidData);
}

TEST_CASE("brlyt: Breite oder Höhe 0, negativ, NaN oder unendlich → InvalidData") {
    PaneSpec root = test::pane("pan1", "r", 0, 0, 1, 1);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    for (float w : {0.0f, -10.0f, nan, inf}) {
        const auto wide = parseBrlyt(test::buildBrlyt(w, 456, {}, {}, {root}));
        const auto tall = parseBrlyt(test::buildBrlyt(608, w, {}, {}, {root}));
        CHECK((!wide.isOk() && wide.error().code == ErrorCode::InvalidData));
        CHECK((!tall.isOk() && tall.error().code == ErrorCode::InvalidData));
    }
    CHECK(parseBrlyt(test::buildBrlyt(608, 456, {}, {}, {root})).isOk());
}

TEST_CASE("brlyt: Bild mit Materialindex außerhalb behält material = -1") {
    PaneSpec pic = test::pane("pic1", "p", 0, 0, 1, 1);
    pic.material = 7;
    auto r = parseBrlyt(test::buildBrlyt(1, 1, {"t.tpl"}, {MatSpec{"m", {0}, {}, {}}}, {pic}));
    REQUIRE(r.isOk());
    CHECK(r.value().panes[0].material == -1);
}

TEST_CASE("brlyt: Texturname über 255 Zeichen wird abgelehnt") {
    test::PaneSpec root = test::pane("pan1", "root", 0, 0, 608, 456);
    CHECK_FALSE(parseBrlyt(test::buildBrlyt(608, 456, {std::string(300, 't')}, {}, {root})).isOk());
    CHECK(parseBrlyt(test::buildBrlyt(608, 456, {std::string(255, 't')}, {}, {root})).isOk());
}

#include "core/banner_scene.hpp"

TEST_CASE("brlyt: wnd1 content quad and txt1 UTF-16BE text parsing") {
    // Start from a minimal valid BRLYT with 1 texture & 1 material and append full wnd1 and txt1 sections.
    std::vector<u8> buf = test::buildBrlyt(608, 456, {"bg.tpl"}, {MatSpec{"m", {0}, {}, {}}}, {});
    auto pushBe16 = [](std::vector<u8>& v, u16 x) {
        v.push_back(static_cast<u8>(x >> 8));
        v.push_back(static_cast<u8>(x & 0xFF));
    };
    auto pushBe32 = [](std::vector<u8>& v, u32 x) {
        v.push_back(static_cast<u8>(x >> 24));
        v.push_back(static_cast<u8>(x >> 16));
        v.push_back(static_cast<u8>(x >> 8));
        v.push_back(static_cast<u8>(x & 0xFF));
    };
    auto pushF32 = [&](std::vector<u8>& v, float f) { pushBe32(v, std::bit_cast<u32>(f)); };
    auto makePaneHeader = [&](const char* magic, const char* name, float w, float h) {
        std::vector<u8> s(0x4C, 0);
        std::memcpy(s.data(), magic, 4);
        s[8] = 1;  // visible
        s[9] = 4;  // center origin
        s[10] = 255;
        std::memcpy(s.data() + 0x0C, name, std::min<std::size_t>(std::strlen(name), 16));
        // scale = (1, 1) at 0x3C, size = (w, h) at 0x44
        auto putF = [&](std::size_t at, float f) {
            const u32 bits = std::bit_cast<u32>(f);
            s[at] = static_cast<u8>(bits >> 24);
            s[at + 1] = static_cast<u8>(bits >> 16);
            s[at + 2] = static_cast<u8>(bits >> 8);
            s[at + 3] = static_cast<u8>(bits & 0xFF);
        };
        putF(0x3C, 1.0f);
        putF(0x40, 1.0f);
        putF(0x44, w);
        putF(0x48, h);
        return s;
    };

    // Build wnd1 section with content block at 0x68
    std::vector<u8> wnd = makePaneHeader("wnd1", "win", 200.0f, 100.0f);
    for (int i = 0; i < 4; ++i) pushF32(wnd, 0.0f);  // inflation
    wnd.push_back(0); wnd.push_back(0); pushBe16(wnd, 0);  // frameCount, flags, pad
    pushBe32(wnd, 0x68);  // contentOffset
    pushBe32(wnd, 0);     // frameTableOffset
    // Content block at 0x68: 4 RGBA colors, u16 mat=0, u8 uvSets=0, pad
    for (int i = 0; i < 4; ++i) { wnd.push_back(200); wnd.push_back(210); wnd.push_back(220); wnd.push_back(255); }
    pushBe16(wnd, 0);
    wnd.push_back(0); wnd.push_back(0);
    test::putBe32(wnd, 4, static_cast<u32>(wnd.size()));

    // Build txt1 section with UTF-16BE "Rivo" at 0x74
    std::vector<u8> txt = makePaneHeader("txt1", "label", 160.0f, 32.0f);
    pushBe16(txt, 10);  // maxBytes
    pushBe16(txt, 10);  // textBytes ("Rivo\0" = 5 * 2)
    pushBe16(txt, 0);   // material
    pushBe16(txt, 0);   // fontIdx
    txt.push_back(4); txt.push_back(1); pushBe16(txt, 0);  // textOrigin, lineAlign, pad
    pushBe32(txt, 0x74);  // textOffset
    txt.push_back(10); txt.push_back(20); txt.push_back(30); txt.push_back(255);  // topColor
    txt.push_back(10); txt.push_back(20); txt.push_back(30); txt.push_back(255);  // bottomColor
    pushF32(txt, 18.0f); pushF32(txt, 22.0f); pushF32(txt, 0.0f); pushF32(txt, 0.0f);
    for (u16 ch : {u16{'R'}, u16{'i'}, u16{'v'}, u16{'o'}, u16{0}}) pushBe16(txt, ch);
    test::putBe32(txt, 4, static_cast<u32>(txt.size()));

    buf.insert(buf.end(), wnd.begin(), wnd.end());
    buf.insert(buf.end(), txt.begin(), txt.end());
    test::putBe32(buf, 8, static_cast<u32>(buf.size()));
    const u16 secCount = static_cast<u16>((buf[0x0E] << 8) | buf[0x0F]);
    buf[0x0E] = static_cast<u8>((secCount + 2) >> 8);
    buf[0x0F] = static_cast<u8>((secCount + 2) & 0xFF);

    auto r = parseBrlyt(buf);
    REQUIRE(r.isOk());
    const Layout& l = r.value();
    CHECK(l.skipped == 0);
    REQUIRE(l.panes.size() == 2);
    CHECK(l.panes[0].isPicture);
    CHECK(l.panes[0].material == 0);
    CHECK(l.panes[1].isText);
    CHECK(l.panes[1].text == "Rivo");
    CHECK(l.panes[1].textSize == 22.0f);

    const auto state = initialState(l);
    const auto quads = buildQuads(l, state);
    REQUIRE(quads.size() == 1);
    CHECK(quads[0].texIndex == 0);
    const auto texts = buildTexts(l, state);
    REQUIRE(texts.size() == 1);
    CHECK(texts[0].text == "Rivo");
    CHECK(texts[0].color == Rgba{10, 20, 30, 255});
}
