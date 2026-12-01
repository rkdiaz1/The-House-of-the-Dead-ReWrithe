// Android phone / tablet port: the touch screen as the mouse (menus) and as the light gun (play).
// HOTD_TOUCH: 1 on an Android build without OpenXR (a phone; the Quest's VR build keeps its controllers), or forced
// with -DHOTD_TOUCH=1 (desktop testing). No SDL here: the gesture rules are tested alone (tests/touch_ui_test.cpp).
#pragma once

#ifndef HOTD_TOUCH
#if defined(__ANDROID__) && !defined(HOTD_OPENXR)
#define HOTD_TOUCH 1
#else
#define HOTD_TOUCH 0
#endif
#endif

#include <cmath>
#include <cstdint>
#include <deque>
#include <vector>

namespace hotd::touch {

struct Action {
    enum Type { Move, Down, Up, Wheel } type;
    float x = 0, y = 0;      // window coordinates
    float dx = 0, dy = 0;    // Move: the motion since the last one
    int wheel = 0;           // Wheel: +1 up, -1 down
};

// The menus. One finger (the first) is the pointer:
//   tap (lifted without moving)       -> move, button down, button up where it touched
//   vertical swipe                    -> mouse wheel (the content follows the finger)
//   horizontal swipe, or held still   -> button held and dragged (sliders, scroll bars, the Gallery's model)
// The button goes down only once the gesture is known, so a swipe never clicks what it starts on.
class UiGestures {
public:
    static constexpr uint64_t kHoldMs = 350;

    void setSize(float height)
    {
        slop_ = std::fmax(height / 40.0f, 6.0f);
        notch_ = std::fmax(height / 14.0f, 12.0f);
    }
    bool buttonHeld() const { return state_ == Drag; }
    bool tracking(int64_t finger) const { return state_ != Idle && finger == finger_; }

    std::vector<Action> down(int64_t finger, float x, float y, uint64_t ms)
    {
        if (state_ != Idle)
            return {};
        state_ = Pending;
        finger_ = finger;
        x0_ = lx_ = x;
        y0_ = ly_ = wy_ = y;
        t0_ = ms;
        return {{Action::Move, x, y}};
    }
    std::vector<Action> move(int64_t finger, float x, float y)
    {
        std::vector<Action> out;
        if (!tracking(finger))
            return out;
        if (state_ == Pending) {
            const float ax = std::fabs(x - x0_), ay = std::fabs(y - y0_);
            if (ax < slop_ && ay < slop_)
                return out;
            if (ay > ax)
                state_ = Scroll;
            else {
                state_ = Drag;
                out.push_back({Action::Down, x0_, y0_});
            }
        }
        if (state_ == Drag) {
            out.push_back({Action::Move, x, y, x - lx_, y - ly_});
        } else {
            for (; y - wy_ >= notch_; wy_ += notch_) out.push_back({Action::Wheel, x0_, y0_, 0, 0, 1});
            for (; wy_ - y >= notch_; wy_ -= notch_) out.push_back({Action::Wheel, x0_, y0_, 0, 0, -1});
        }
        lx_ = x;
        ly_ = y;
        return out;
    }
    // canceled: the system took the finger (an edge gesture): never a click
    std::vector<Action> up(int64_t finger, float x, float y, bool canceled)
    {
        std::vector<Action> out;
        if (!tracking(finger))
            return out;
        if (state_ == Pending && !canceled)
            out = {{Action::Down, x0_, y0_}, {Action::Up, x0_, y0_}};
        else if (state_ == Drag)
            out = {{Action::Up, x, y}};
        state_ = Idle;
        return out;
    }
    std::vector<Action> tick(uint64_t ms)
    {
        if (state_ != Pending || ms - t0_ < kHoldMs)
            return {};
        state_ = Drag;
        return {{Action::Down, x0_, y0_}};
    }

private:
    enum State { Idle, Pending, Drag, Scroll } state_ = Idle;
    int64_t finger_ = 0;
    float x0_ = 0, y0_ = 0, lx_ = 0, ly_ = 0, wy_ = 0, slop_ = 18, notch_ = 50;
    uint64_t t0_ = 0;
};

// Play: every finger put down is one shot where it landed. A gun takes one shot a game tick, so taps that come
// closer together than that wait their turn (none is lost or moved).
class Shots {
public:
    static constexpr size_t kMost = 4;   // (a longer backlog would shoot long after the fingers did)
    struct Shot { float x, y; };

    void tap(float x, float y)
    {
        if (queue_.size() < kMost)
            queue_.push_back({x, y});
    }
    // gunBusy: the last shot has not been taken by a game tick yet
    bool next(bool gunBusy, Shot& s)
    {
        if (gunBusy || queue_.empty())
            return false;
        s = queue_.front();
        queue_.pop_front();
        return true;
    }
    bool empty() const { return queue_.empty(); }
    void clear() { queue_.clear(); }

private:
    std::deque<Shot> queue_;
};

// Play's reload button (shown while Auto Reload is off): a round button above the player's rounds, which the arcade
// draws from row 38 of 48 in the bottom corner (player 1 left, player 2 right). Window pixels.
struct Button {
    float x = 0, y = 0, r = 0;   // centre and radius
    bool hit(float px, float py) const
    {
        const float dx = px - x, dy = py - y, reach = r * 1.2f;   // (a thumb is not exact)
        return r > 0 && dx * dx + dy * dy <= reach * reach;
    }
};
inline Button reloadButton(float ww, float wh, bool rightSide)
{
    const float r = wh * 0.085f, in = wh * 0.135f;
    return {rightSide ? ww - in : in, wh * 0.62f, r};
}

// Play's pause button: small, at the middle of the top edge (every game mode; the arcade draws nothing to tap there)
inline Button pauseButton(float ww, float wh) { return {ww * 0.5f, wh * 0.062f, wh * 0.042f}; }

// The Typing of the Dead 0's own keyboard: only the keys its words use, along the bottom of the screen. A row of
// digits is added only while a word on the screen needs one (the letters never move: the rows hang from the bottom).
struct Key {
    char ch = 0;
    float x = 0, y = 0, w = 0, h = 0;
};
struct Keyboard {
    std::vector<Key> keys;
    float top = 0;   // a finger below this line is the keyboard's, never a shot
    bool covers(float py) const { return !keys.empty() && py >= top; }
    // the key under the finger; between keys or just outside a row: the nearest one in that row (0: no keyboard there)
    int at(float px, float py) const
    {
        if (!covers(py))
            return -1;
        int best = -1;
        float bestD = 0;
        for (size_t i = 0; i < keys.size(); ++i) {
            const Key& k = keys[i];
            const float dx = std::fmax(std::fmax(k.x - px, px - (k.x + k.w)), 0.0f);
            const float dy = std::fmax(std::fmax(k.y - py, py - (k.y + k.h)), 0.0f);
            const float d = dx * dx + dy * dy * 4.0f;   // (the row counts more than the column)
            if (best < 0 || d < bestD)
                best = int(i), bestD = d;
        }
        return best >= 0 && bestD <= keys[size_t(best)].h * keys[size_t(best)].h ? best : -1;
    }
};
inline Keyboard keyboard(float ww, float wh, bool digits)
{
    // letters (and digits) only: the phone's prompts are single words (no space), punctuation passed over by itself
    // (game/typing.cpp)
    static const char* const kRows[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
    constexpr float kUnits = 10.0f;   // the widest row, in key widths
    Keyboard kb;
    // (a little narrower than the screen: the end keys clear of the rounded corners; tall keys down at the bottom edge,
    // a little less so with the digits' row up, the words' room above)
    const float unit = ww * 0.88f / kUnits, rowH = wh * (digits ? 0.095f : 0.112f), bottom = wh * 0.995f;
    const int first = digits ? 0 : 1;
    kb.top = bottom - rowH * float(4 - first);
    for (int row = first; row < 4; ++row) {
        float units = 0;
        for (const char* c = kRows[row]; *c; ++c)
            units += 1.0f;
        float x = (ww - units * unit) * 0.5f;
        const float y = kb.top + rowH * float(row - first), gap = unit * 0.035f;
        for (const char* c = kRows[row]; *c; ++c) {
            kb.keys.push_back({*c, x + gap, y + gap, unit - 2 * gap, rowH - 2 * gap});
            x += unit;
        }
    }
    return kb;
}

} // namespace hotd::touch
