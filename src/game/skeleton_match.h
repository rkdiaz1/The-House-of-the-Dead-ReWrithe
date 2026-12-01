// Pairs the parts of two creatures whose part trees differ (the Role Swap mod: the zombies have 18 joints, the humans
// 20). Siblings are paired by where they hang (the offset from the parent), how deep their own chains go and their
// part class; a part with no partner is left out. No ROM here: tested alone (tests/skeleton_match_test.cpp).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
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

// Retargeting: the other skeleton posed by this one's motion. Each paired part keeps the drawn part's turn but hangs
// from the other skeleton's own joint, so its necks, waists and shoulders close as on its own body. Matrices are 12
// floats: three axis columns, then the translation; a joint offset is applied as (x, y, -z), as the game does.
struct Drawn {
    float parent[12];   // the matrix the part hung from
    float m[12];        // the part as drawn
    float off[3];       // its joint offset
};
struct Placed {
    const Node* node;     // the other skeleton's part
    int role;             // the drawn part it follows (an unpaired part: its parent's)
    bool paired;
    float m[12];
    float move[3];        // paired: how far it went from the drawn part
};

inline void hang(const float* parent, const float* off, float* out)
{
    float t[3];
    for (int k = 0; k < 3; ++k)
        t[k] = parent[9 + k] + parent[k] * off[0] + parent[3 + k] * off[1] - parent[6 + k] * off[2];
    std::memcpy(out, parent, 9 * sizeof(float));
    std::memcpy(out + 9, t, sizeof t);
}

// srcOf: a part of `dst` -> its partner. drawn(role, d): the partner as drawn this frame; false: not drawn (cut off:
// nothing below it is placed either). lift: what was taken off every part so that the feet stay where they were drawn
inline std::vector<Placed> retarget(const Node& dst, const std::map<const Node*, const Node*>& srcOf,
                                    const std::function<bool(int, Drawn&)>& drawn, float* lift = nullptr)
{
    std::vector<Placed> out;
    float feet[3] = {};
    int nFeet = 0;
    // the matrix the first level hangs from
    float root[12];
    bool haveRoot = false;
    for (const Node& k : dst.kids) {
        Drawn d;
        if (auto it = srcOf.find(&k); !haveRoot && it != srcOf.end() && drawn(it->second->role, d)) {
            std::memcpy(root, d.parent, sizeof root);
            haveRoot = true;
        }
    }
    if (!haveRoot)
        return out;
    // inLeg: under a thigh (class 10 / 11); true back: a paired part below took the foot's place
    std::function<bool(const Node&, const float*, int, const float*, bool)> walk =
        [&](const Node& n, const float* nm, int role, const float* move, bool inLeg) {
            bool deeper = false;
            for (const Node& k : n.kids) {
                Placed p{&k, role, false, {}, {}};
                const auto it = srcOf.find(&k);
                if (it == srcOf.end()) {
                    hang(nm, k.off, p.m);
                    if (k.model != 0)
                        out.push_back(p);
                    walk(k, p.m, role, move, false);
                    continue;
                }
                Drawn d;
                if (!drawn(it->second->role, d))
                    continue;
                p.role = it->second->role;
                p.paired = true;
                std::memcpy(p.m, d.m, sizeof p.m);
                const float x = k.off[0] - d.off[0], y = k.off[1] - d.off[1], z = k.off[2] - d.off[2];
                for (int i = 0; i < 3; ++i) {
                    p.move[i] = move[i] + d.parent[i] * x + d.parent[3 + i] * y - d.parent[6 + i] * z;
                    p.m[9 + i] += p.move[i];
                }
                if (k.model != 0)
                    out.push_back(p);
                const bool leg = inLeg || it->second->cls == 10 || it->second->cls == 11;
                if (!walk(k, p.m, p.role, p.move, leg) && leg) {
                    for (int i = 0; i < 3; ++i)
                        feet[i] += p.move[i];
                    ++nFeet;
                }
                deeper = true;
            }
            return deeper;
        };
    const float still[3] = {};
    walk(dst, root, -1, still, false);
    for (int i = 0; i < 3; ++i) {
        const float up = nFeet ? feet[i] / float(nFeet) : 0.0f;
        for (Placed& p : out)
            p.m[9 + i] -= up;
        if (lift)
            lift[i] = up;
    }
    return out;
}

} // namespace hotd::skel
