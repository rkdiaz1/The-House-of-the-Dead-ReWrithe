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

} // namespace hotd::touch
