#include "game/touch_hud.h"

#include "game/typing_hud.h"
#include "render/overlay.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace hotd::game {

namespace {

struct Picture {
    int w, h;
    std::vector<uint8_t> px;
    Picture(int w_, int h_) : w(w_), h(h_), px(size_t(w_) * size_t(h_) * 4, 0) {}
    // straight-alpha "over"
    void blend(int x, int y, int r, int g, int b, int a)
    {
        if (x < 0 || y < 0 || x >= w || y >= h || a <= 0)
            return;
        uint8_t* d = &px[(size_t(y) * size_t(w) + size_t(x)) * 4];
        const int under = d[3] * (255 - a) / 255, out = a + under;
        const int c[3] = {r, g, b};
        for (int i = 0; i < 3; ++i)
            d[i] = uint8_t((c[i] * a + d[i] * under) / out);
        d[3] = uint8_t(out);
    }
};

struct Layer {
    Overlay ov;
    bool tried = false, ready = false;
    std::string key;
    bool init()
    {
        if (!tried) {
            tried = true;
            std::string err;
            ready = ov.init(err);
        }
        return ready;
    }
};

// our own pistol drawing, in a square from -1 to 1 (y down): slide, frame, trigger guard and grip
bool inPistol(float u, float v)
{
    const auto box = [&](float x0, float y0, float x1, float y1) { return u >= x0 && u <= x1 && v >= y0 && v <= y1; };
    if (box(-0.56f, -0.34f, 0.50f, -0.08f) || box(-0.50f, -0.42f, -0.40f, -0.34f) || box(0.34f, -0.42f, 0.46f, -0.34f))
        return true;   // the slide and its sights
    if (box(-0.44f, -0.08f, 0.50f, 0.06f))
        return true;   // the frame
    if (v >= 0.06f && v <= 0.52f) {   // the grip, leaning back
        const float lean = (v - 0.06f) * 0.42f;
        if (u >= 0.14f + lean && u <= 0.44f + lean)
            return true;
    }
    return box(-0.14f, 0.06f, 0.20f, 0.26f) && !box(-0.07f, 0.06f, 0.20f, 0.19f);   // the trigger guard
}

} // namespace

void drawReloadButton(const hotd::touch::Button& b, bool pressed, int ww, int wh)
{
    static Layer layer;
    if (b.r < 8.0f || !layer.init())
        return;
    const int d = int(b.r * 2.0f) + 2;
    const std::string key = std::to_string(d) + (pressed ? "p" : "");
    if (key != layer.key) {
        Picture p(d, d);
        const float c = float(d) * 0.5f, ring = std::max(3.0f, b.r * 0.08f);
        for (int y = 0; y < d; ++y)
            for (int x = 0; x < d; ++x) {
                const float dx = float(x) + 0.5f - c, dy = float(y) + 0.5f - c, dist = std::sqrt(dx * dx + dy * dy);
                const int cover = int(std::clamp(b.r - dist + 0.5f, 0.0f, 1.0f) * 255.0f);
                if (!cover)
                    continue;
                if (dist > b.r - ring)
                    p.blend(x, y, 210, 36, 24, cover * 225 / 255);
                else
                    p.blend(x, y, pressed ? 150 : 12, pressed ? 24 : 10, pressed ? 16 : 10, pressed ? 200 : 125);
                int hits = 0;   // 4 samples a pixel: the pistol's edges smooth
                for (int s = 0; s < 4; ++s)
                    hits += inPistol((dx + float(s & 1) * 0.5f - 0.25f) / (b.r * 0.92f),
                                     (dy + float(s >> 1) * 0.5f - 0.25f) / (b.r * 0.92f)) ? 1 : 0;
                if (hits)
                    p.blend(x, y, 245, 238, 228, hits * 235 / 4);
            }
        layer.ov.setImage(p.px, d, d);
        layer.key = key;
    }
    layer.ov.drawAt(ww, wh, b.x, b.y);
}

void drawTouchKeyboard(const hotd::touch::Keyboard& kb, int pressed, int ww, int wh)
{
    static Layer board, lit;
    if (kb.keys.empty() || !board.init() || !lit.init())
        return;
    const auto face = [](Picture& p, const hotd::touch::Key& k, float ox, float oy, bool on) {
        const int x0 = int(k.x - ox), y0 = int(k.y - oy), x1 = int(k.x - ox + k.w), y1 = int(k.y - oy + k.h);
        const int corner = std::max(4, int(k.h * 0.16f));
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                const int cx = std::max({x0 + corner - x, x - (x1 - 1 - corner), 0});
                const int cy = std::max({y0 + corner - y, y - (y1 - 1 - corner), 0});
                if (cx * cx + cy * cy > corner * corner)
                    continue;
                const bool edge = x < x0 + 2 || x >= x1 - 2 || y < y0 + 2 || y >= y1 - 2;
                if (on)
                    p.blend(x, y, 190, 40, 28, 225);
                else
                    p.blend(x, y, edge ? 215 : 8, edge ? 205 : 8, edge ? 195 : 10, edge ? 105 : 95);
            }
        const std::string text = k.ch == ' ' ? "SPACE" : std::string(1, k.ch);
        const uint8_t white[3] = {245, 240, 230};
        int tw = 0, th = 0;
        const int scale = std::max(2, int(k.h * (k.ch == ' ' ? 0.36f : 0.52f)) / 10);
        const std::vector<uint8_t> img = TypingHud::textImage(text, white, scale, tw, th);
        const int tx = x0 + (x1 - x0 - tw) / 2, ty = y0 + (y1 - y0 - th) / 2;
        for (int y = 0; y < th; ++y)
            for (int x = 0; x < tw; ++x) {
                const uint8_t* s = &img[(size_t(y) * size_t(tw) + size_t(x)) * 4];
                p.blend(tx + x, ty + y, s[0], s[1], s[2], s[3] * 235 / 255);
            }
    };
    const int top = int(kb.top);
    const std::string key = std::to_string(ww) + "x" + std::to_string(wh) + "|" + std::to_string(kb.keys.size());
    if (key != board.key) {
        Picture p(ww, wh - top);
        for (const hotd::touch::Key& k : kb.keys)
            face(p, k, 0.0f, float(top), false);
        board.ov.setImage(p.px, p.w, p.h);
        board.key = key;
    }
    board.ov.drawAnchored(ww, wh, 0.0f, float(top), 0.0f, 0.0f);
    if (pressed >= 0 && pressed < int(kb.keys.size())) {
        const hotd::touch::Key& k = kb.keys[size_t(pressed)];
        const std::string lkey = key + "|" + std::to_string(pressed);
        if (lkey != lit.key) {
            Picture p(int(k.w) + 1, int(k.h) + 1);
            face(p, k, k.x, k.y, true);
            lit.ov.setImage(p.px, p.w, p.h);
            lit.key = lkey;
        }
        lit.ov.drawAnchored(ww, wh, k.x, k.y, 0.0f, 0.0f);
    }
}

} // namespace hotd::game
