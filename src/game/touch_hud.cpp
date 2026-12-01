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

// the reload button's picture: our own pixel art in the arcade's 90s manner, 40 x 40: three cartridges inside a ring
// of two chasing arrows, a black outline round each shape. Drawn in whole blocks of screen pixels, so it stays crisp
constexpr int kArt = 40;

// a cartridge, 5 wide: h/c/d the copper bullet (lit, middle, shade), k the crimp, w/y/b/s the brass case
constexpr const char* kCartridge[] = {"..h..", ".hcd.", ".hcd.", "hhccd", "hwccd", "hhccd", "kkkkk", "ywybs", "ywybs",
                                      "ywybs", "ywybs", "ywybs", "ywybs", "ywybs", "kssbk", "ywybs", "bbbss"};
constexpr int kCartridgeRows = int(sizeof kCartridge / sizeof kCartridge[0]);

uint32_t cartridgeColour(char c)
{
    switch (c) {
    case 'h': return 0xFFB070;
    case 'c': return 0xD86830;
    case 'd': return 0x8C3418;
    case 'k': return 0x5A3408;
    case 'w': return 0xFFFBD0;
    case 'y': return 0xF8D048;
    case 'b': return 0xC89020;
    case 's': return 0x845808;
    default: return 0;
    }
}

std::vector<uint32_t> reloadArt()   // 0xRRGGBB; 0: nothing there; kBlack: the outline
{
    constexpr uint32_t kBlack = 0x010101;
    std::vector<uint32_t> art(kArt * kArt, 0);
    const float c = float(kArt) * 0.5f, pi = 3.14159265f;
    // the two arrows: each an arc going clockwise (angles from 3 o'clock, y down), its head at the far end
    for (int y = 0; y < kArt; ++y)
        for (int x = 0; x < kArt; ++x) {
            const float dx = float(x) + 0.5f - c, dy = float(y) + 0.5f - c, r = std::sqrt(dx * dx + dy * dy);
            float deg = std::atan2(dy, dx) * 180.0f / pi;
            if (deg < 0)
                deg += 360.0f;
            const float a = std::fmod(deg + 180.0f - 35.0f, 180.0f);   // 0 at an arrow's tail (35 and 215 degrees)
            bool on = false;
            if (a <= 108.0f)
                on = r >= 14.0f && r <= 17.0f;
            else if (a <= 146.0f) {   // the head: a wedge narrowing to its point
                const float half = 5.0f * (146.0f - a) / 38.0f;
                on = std::fabs(r - 15.5f) <= half;
            }
            if (on)   // arcade shading: a light rim outside, a dark one inside
                art[size_t(y * kArt + x)] = r > 16.2f ? 0xFFE060 : r > 14.9f ? 0xF88818 : 0xC82010;
        }
    // the cartridges side by side, the middle one a step higher
    for (int i = 0; i < 3; ++i) {
        const int left = 11 + i * 6, top = i == 1 ? 10 : 12;
        for (int y = 0; y < kCartridgeRows; ++y)
            for (int x = 0; x < 5; ++x)
                if (const uint32_t col = cartridgeColour(kCartridge[y][x]))
                    art[size_t((top + y) * kArt + left + x)] = col;
    }
    const std::vector<uint32_t> shapes = art;
    for (int y = 0; y < kArt; ++y)
        for (int x = 0; x < kArt; ++x)
            if (!shapes[size_t(y * kArt + x)]) {
                for (int oy = -1; oy <= 1; ++oy)
                    for (int ox = -1; ox <= 1; ++ox)
                        if (x + ox >= 0 && x + ox < kArt && y + oy >= 0 && y + oy < kArt && shapes[size_t((y + oy) * kArt + x + ox)])
                            art[size_t(y * kArt + x)] = kBlack;
            }
    return art;
}

} // namespace

void drawReloadButton(const hotd::touch::Button& b, bool pressed, int ww, int wh)
{
    static Layer layer;
    if (b.r < 8.0f || !layer.init())
        return;
    const int block = std::max(1, int(b.r * 2.0f / float(kArt) + 0.5f)), d = kArt * block;
    const std::string key = std::to_string(d) + (pressed ? "p" : "");
    if (key != layer.key) {
        const std::vector<uint32_t> art = reloadArt();
        Picture p(d, d);
        for (int y = 0; y < d; ++y)
            for (int x = 0; x < d; ++x) {
                const int gx = x / block, gy = y / block;
                const float dx = float(gx) + 0.5f - float(kArt) * 0.5f, dy = float(gy) + 0.5f - float(kArt) * 0.5f;
                if (dx * dx + dy * dy <= 19.5f * 19.5f)   // a dark disc (a red flash while pressed), the scene seen through it
                    p.blend(x, y, pressed ? 190 : 10, pressed ? 40 : 6, pressed ? 16 : 14, pressed ? 190 : 130);
                if (const uint32_t col = art[size_t(gy * kArt + gx)])
                    p.blend(x, y, int(col >> 16), int((col >> 8) & 255), int(col & 255), 240);
            }
        layer.ov.setImage(p.px, d, d);
        layer.key = key;
    }
    layer.ov.drawAt(ww, wh, b.x, b.y);
}

void drawPauseButton(const hotd::touch::Button& b, int ww, int wh)
{
    static Layer layer;
    if (b.r < 8.0f || !layer.init())
        return;
    const int d = int(b.r * 2.0f) + 1;
    const std::string key = std::to_string(d);
    if (key != layer.key) {
        Picture p(d, d);
        const float c = float(d) * 0.5f;
        for (int y = 0; y < d; ++y)
            for (int x = 0; x < d; ++x) {
                const float dx = float(x) + 0.5f - c, dy = float(y) + 0.5f - c, r = std::sqrt(dx * dx + dy * dy);
                if (r > b.r)
                    continue;
                const bool bar = std::fabs(std::fabs(dx) - b.r * 0.22f) <= b.r * 0.11f && std::fabs(dy) <= b.r * 0.43f;
                if (bar)
                    p.blend(x, y, 240, 235, 225, 150);
                else if (r > b.r - std::max(2.0f, b.r * 0.07f))
                    p.blend(x, y, 230, 222, 210, 80);
                else
                    p.blend(x, y, 8, 6, 10, 65);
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
        const std::string text(1, k.ch);
        const uint8_t white[3] = {245, 240, 230};
        int tw = 0, th = 0;
        const int scale = std::max(2, int(k.h * 0.52f) / 9);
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
