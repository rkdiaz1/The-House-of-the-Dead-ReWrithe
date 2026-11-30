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
    std::puts("touch_ui: all passed");
}
