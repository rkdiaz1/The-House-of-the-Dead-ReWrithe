// g++ -std=c++20 -Isrc tests/skeleton_match_test.cpp -o /tmp/skel_test && /tmp/skel_test
#include "game/skeleton_match.h"

#include <cstdio>
#include <map>

using hotd::skel::Node;

static Node n(uint32_t model, float x, float y, std::vector<Node> kids = {})
{
    Node r;
    r.model = model, r.off[0] = x, r.off[1] = y, r.kids = std::move(kids);
    return r;
}
// base: the model numbers' base; extra: the humans' second head part and coat tail (docs/formats.md's type 20 tree)
static Node body(uint32_t base, bool extra, bool reversed)
{
    auto arm = [&](uint32_t m, float side) {
        return n(base + m, side * 2, 1, {n(base + m + 1, side, -2, {n(base + m + 2, 0, -2, {n(base + m + 3, 0, -1)})})});
    };
    auto leg = [&](uint32_t m, float side) { return n(base + m, side, -1, {n(base + m + 1, 0, -4, {n(base + m + 2, 0, -4)})}); };
    Node head = n(base + 2, 0, 3);
    if (extra) head.kids.push_back(n(base + 3, 0, 1));
    std::vector<Node> torso = {head, arm(10, -1), arm(20, 1)}, hips = {leg(30, -1), leg(40, 1)};
    if (extra) hips.insert(hips.begin(), n(base + 4, 0, -1));
    if (reversed) std::reverse(torso.begin(), torso.end()), std::reverse(hips.begin(), hips.end());
    Node t = n(base + 1, 0, 1, torso), h = n(base + 5, 0, -0.5f, hips);
    return n(0, 0, 0, {t, h});
}

int main()
{
    int bad = 0;
    for (int pass = 0; pass < 4; ++pass) {
        const bool humanFirst = pass & 1, reversed = pass & 2;
        const Node a = body(100, humanFirst, false), b = body(200, !humanFirst, reversed);
        std::vector<std::pair<const Node*, const Node*>> pairs;
        hotd::skel::match(a, b, pairs);
        const int want = std::min(hotd::skel::parts(a), hotd::skel::parts(b));
        int wrong = 0;
        for (auto& [x, y] : pairs)
            wrong += x->model - 100 != y->model - 200;   // the same part of the body
        if (int(pairs.size()) != want || wrong)
            ++bad, std::printf("pass %d: %zu pairs of %d, %d wrong\n", pass, pairs.size(), want, wrong);
    }
    std::printf(bad ? "skeleton_match: FAILED\n" : "skeleton_match: all passed\n");
    return bad;
}
