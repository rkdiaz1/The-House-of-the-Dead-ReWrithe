// Pairs the parts of two creatures whose part trees differ (the Role Swap mod: the zombies have 18 joints, the humans
// 20). Siblings are paired by where they hang (the offset from the parent), how deep their own chains go and their
// part class; a part with no partner is left out. No ROM here: tested alone (tests/skeleton_match_test.cpp).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace hotd::skel {

struct Node {
    uint32_t model = 0;
    float off[3] = {};
    int role = -1, cls = 0;
    std::vector<Node> kids;
};

inline int height(const Node& n)
{
    int h = 0;
    for (const Node& k : n.kids)
        h = std::max(h, 1 + height(k));
    return h;
}
inline int parts(const Node& n)   // the nodes below n
{
    int c = 0;
    for (const Node& k : n.kids)
        c += 1 + parts(k);
    return c;
}
// the tree's shape, for the on-screen report: each node's children in brackets
inline std::string shape(const Node& n)
{
    std::string s;
    for (const Node& k : n.kids)
        s += "(" + shape(k) + ")";
    return s;
}

inline float pairCost(const Node& a, const Node& b, float scale)
{
    float d2 = 0;
    for (int i = 0; i < 3; ++i)
        d2 += (a.off[i] - b.off[i]) * (a.off[i] - b.off[i]);
    return 3.0f * std::sqrt(d2) / scale + 1.5f * float(std::abs(height(a) - height(b))) +
           0.3f * float(std::abs(int(a.kids.size()) - int(b.kids.size()))) + (a.cls != b.cls ? 1.0f : 0.0f);
}

// pairs (a part of `a`, its partner in `b`) below the two roots
inline void match(const Node& a, const Node& b, std::vector<std::pair<const Node*, const Node*>>& out, int depth = 0)
{
    const size_t na = std::min<size_t>(a.kids.size(), 8), nb = std::min<size_t>(b.kids.size(), 8);
    if (na == 0 || nb == 0 || depth > 16)
        return;
    float scale = 0.001f;
    for (const Node* n : {&a, &b})
        for (const Node& k : n->kids)
            scale = std::max(scale, std::sqrt(k.off[0] * k.off[0] + k.off[1] * k.off[1] + k.off[2] * k.off[2]));
    // the cheapest way to give each child of the smaller side its own partner (at most 8 children: all tried)
    const bool swap = na > nb;
    const size_t few = swap ? nb : na, many = swap ? na : nb;
    std::vector<int> pick(few, -1), best;
    std::vector<bool> used(many, false);
    float bestCost = 1e30f;
    auto rec = [&](auto&& self, size_t i, float cost) -> void {
        if (cost >= bestCost)
            return;
        if (i == few) {
            bestCost = cost;
            best = pick;
            return;
        }
        for (size_t j = 0; j < many; ++j) {
            if (used[j])
                continue;
            used[j] = true;
            pick[i] = int(j);
            self(self, i + 1, cost + pairCost(a.kids[swap ? j : i], b.kids[swap ? i : j], scale));
            used[j] = false;
        }
    };
    rec(rec, 0, 0.0f);
    for (size_t i = 0; i < best.size(); ++i) {
        const Node& ka = a.kids[swap ? size_t(best[i]) : i];
        const Node& kb = b.kids[swap ? i : size_t(best[i])];
        out.push_back({&ka, &kb});
        match(ka, kb, out, depth + 1);
    }
}

} // namespace hotd::skel
