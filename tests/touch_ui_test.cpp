#include <string>
// The touch rules of util/touch_ui.h:  g++ -std=c++20 -Isrc tests/touch_ui_test.cpp -o t && ./t
#include "util/touch_ui.h"
#include <cstdio>
#include <cstdlib>
using namespace hotd::touch;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); std::exit(1); } } while (0)
int main()
{
    UiGestures g;
    g.setSize(1080);
    // tap: only the pointer moves on touch; the click comes at the lift, where the finger touched
    auto a = g.down(1, 100, 200, 0);
    CHECK(a.size() == 1 && a[0].type == Action::Move);
    CHECK(g.move(1, 105, 204).empty());
    a = g.up(1, 105, 204, false);
    CHECK(a.size() == 2 && a[0].type == Action::Down && a[1].type == Action::Up && a[0].x == 100 && a[1].y == 200);
    // swipe down: wheel up, never a click
    g.down(1, 300, 200, 0);
    a = g.move(1, 302, 400);
    CHECK(!a.empty());
    for (auto& x : a) CHECK(x.type == Action::Wheel && x.wheel == 1);
    a = g.move(1, 302, 200);
    CHECK(!a.empty() && a[0].wheel == -1);
    CHECK(g.up(1, 302, 200, false).empty());
    // horizontal drag: button down at the start, motion with deltas, up at the end
    g.down(1, 100, 100, 0);
    a = g.move(1, 200, 105);
    CHECK(a.size() == 2 && a[0].type == Action::Down && a[1].type == Action::Move && a[1].dx == 100 && g.buttonHeld());
    a = g.up(1, 210, 105, false);
    CHECK(a.size() == 1 && a[0].type == Action::Up && !g.buttonHeld());
    // held still: button down after kHoldMs
    g.down(1, 10, 10, 1000);
    CHECK(g.tick(1100).empty());
    a = g.tick(1000 + UiGestures::kHoldMs);
    CHECK(a.size() == 1 && a[0].type == Action::Down);
    CHECK(g.up(1, 10, 10, false).size() == 1);
    // a canceled finger never clicks; a second finger is ignored
    g.down(1, 10, 10, 0);
    CHECK(g.down(2, 50, 50, 0).empty() && g.up(2, 50, 50, false).empty());
    CHECK(g.up(1, 10, 10, true).empty());
    // play: taps keep their order and place; one waits while the gun is busy; the backlog is bounded
    Shots s;
    Shots::Shot o{};
    s.tap(1, 2);
    s.tap(3, 4);
    CHECK(!s.next(true, o));
    CHECK(s.next(false, o) && o.x == 1 && o.y == 2);
    CHECK(s.next(false, o) && o.x == 3 && o.y == 4);
    CHECK(!s.next(false, o));
    for (int i = 0; i < 10; ++i) s.tap(float(i), 0);
    int n = 0;
    while (s.next(false, o)) ++n;
    CHECK(n == int(Shots::kMost));
    // the reload button: in its corner, above the player's bullets (row 38 of 48); a tap elsewhere is a shot
    const auto b = hotd::touch::reloadButton(2340, 1080, false);
    CHECK(b.hit(b.x, b.y) && !b.hit(1170, 540) && b.x < 400 && b.y + b.r < 1080.0f * 38 / 48);
    CHECK(hotd::touch::reloadButton(2340, 1080, true).x > 2340 - 400);
    // the typing keyboard: every character of the game's words, on screen, no key over another
    for (const bool digits : {false, true}) {
        const auto kb = hotd::touch::keyboard(2340, 1080, digits);
        const std::string need = std::string("ABCDEFGHIJKLMNOPQRSTUVWXYZ") + (digits ? "0123456789" : "");
        for (const char c : need) {
            int found = 0;
            for (const auto& k : kb.keys) found += k.ch == c;
            CHECK(found == 1);
        }
        CHECK(kb.keys.size() == need.size());
        for (size_t i = 0; i < kb.keys.size(); ++i) {
            const auto& k = kb.keys[i];
            CHECK(k.x >= 0 && k.x + k.w <= 2340 && k.y >= kb.top && k.y + k.h <= 1080);
            CHECK(kb.at(k.x + k.w / 2, k.y + k.h / 2) == int(i));
            for (size_t j = i + 1; j < kb.keys.size(); ++j) {
                const auto& o = kb.keys[j];
                CHECK(k.x + k.w <= o.x || o.x + o.w <= k.x || k.y + k.h <= o.y || o.y + o.h <= k.y);
            }
        }
        for (const auto& k : kb.keys)   // large keys, and no space bar (single words only)
            CHECK(k.ch != ' ' && k.w > 2340 * 0.08f && k.h > 1080 * (digits ? 0.08f : 0.095f));
        CHECK(!kb.covers(kb.top - 1) && kb.at(1170, kb.top - 1) == -1);
        CHECK(kb.top > 1080 * (digits ? 0.60f : 0.65f));   // the words keep most of the screen
    }
    std::puts("touch_ui: all passed");
}
