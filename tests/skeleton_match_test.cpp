// g++ -std=c++20 -Isrc tests/skeleton_match_test.cpp -o /tmp/skel_test && /tmp/skel_test
#include "game/skeleton_match.h"

#include <cmath>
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

// the source posed with a turn at every joint; then retargeted onto a body with other measures: every part must hang
// from its own joint on its new parent, the feet stay where they were, and a cut-off part takes its children along
static int retargetTest()
{
    using namespace hotd::skel;
    Node a = body(100, false, false), b = body(200, true, false);
    int role = 0;
    std::function<void(Node&)> number = [&](Node& x) {
        for (Node& k : x.kids) {
            k.role = role++;
            k.cls = k.model == 130 || k.model == 140 ? 10 : 0;
            number(k);
        }
    };
    number(a);
    std::function<void(Node&)> stretch = [&](Node& x) {
        for (Node& k : x.kids) {
            k.off[0] *= 1.2f, k.off[1] *= 0.7f, k.off[2] = 0.25f;
            stretch(k);
        }
    };
    stretch(b);
    std::map<int, Drawn> drawn;
    std::function<void(const Node&, const float*)> pose = [&](const Node& x, const float* pm) {
        for (const Node& k : x.kids) {
            Drawn d{};
            std::memcpy(d.parent, pm, sizeof d.parent);
            std::memcpy(d.off, k.off, sizeof d.off);
            hang(pm, k.off, d.m);
            const float c = std::cos(0.2f * float(k.role + 1)), s = std::sin(0.2f * float(k.role + 1));
            for (int i = 0; i < 3; ++i) {   // turned about its own z
                const float u = d.m[i], v = d.m[3 + i];
                d.m[i] = c * u + s * v, d.m[3 + i] = c * v - s * u;
            }
            drawn[k.role] = d;
            pose(k, d.m);
        }
    };
    const float start[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 5, 6, 7};
    pose(a, start);
    std::vector<std::pair<const Node*, const Node*>> pairs;
    match(a, b, pairs);
    std::map<const Node*, const Node*> srcOf;
    for (auto& [x, y] : pairs)
        srcOf[y] = x;
    int cut = -1;
    float lift[3];
    auto run = [&] {
        return retarget(b, srcOf, [&](int r, Drawn& d) { return r != cut && (d = drawn.at(r), true); }, lift);
    };
    const std::vector<Placed> all = run();
    int bad = 0;
    std::map<const Node*, const Placed*> at;
    for (const Placed& p : all)
        at[p.node] = &p;
    bad += int(all.size()) != parts(b);
    std::function<void(const Node&)> joints = [&](const Node& x) {
        for (const Node& k : x.kids) {
            if (&x != &b && at.count(&x) && at.count(&k)) {
                float want[12];
                hang(at[&x]->m, k.off, want);
                for (int i = 9; i < 12; ++i)
                    bad += std::fabs(want[i] - at[&k]->m[i]) > 1e-3f;
            }
            joints(k);
        }
    };
    joints(b);
    float feet[3] = {};
    for (const Placed& p : all)
        if (p.paired && (p.node->model == 232 || p.node->model == 242))
            for (int i = 0; i < 3; ++i)
                feet[i] += (p.m[9 + i] - drawn.at(p.role).m[9 + i]) / 2;
    for (float f : feet)
        bad += std::fabs(f) > 1e-3f;
    for (const auto& [y, x] : srcOf)
        if (x->model == 102)
            cut = x->role;   // the head cut off: its extra part goes with it
    const std::vector<Placed> less = run();
    bad += int(less.size()) != parts(b) - 2;
    if (bad)
        std::printf("retarget: %d wrong (%zu placed of %d)\n", bad, all.size(), parts(b));
    return bad ? 1 : 0;
}

int main()
{
    int bad = retargetTest();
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
