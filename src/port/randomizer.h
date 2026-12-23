// Randomizer (ours, 2026-12-23; the user asked for a mode in the style of the HOTD2 recomp's randomizer): the story's
// creature records come out as another type that the same chapter spawns the same way, and the chapters' weapons and
// creature counts are drawn from a seed (main.cpp's chapter start; game/weapons.h `roulette`; game/horde.h's copies).
// Local games only. Nothing here runs with `on` false.
#pragma once

#include <cstdint>
#include <vector>

namespace hotd::port {

struct Randomizer {
    bool on = false;
    uint32_t seed = 0;
    int chapter = -1;
    struct Tpl {
        uint32_t kind, flags;
        uint16_t idFlags;
        int16_t action, life;
        uint8_t type;
    };
    std::vector<uint8_t> people;   // the researchers' types seen in this chapter
    std::vector<Tpl> pool;   // the records seen so far in this chapter (none of them changed)
    int swapped = 0, seen = 0;

    static uint32_t mix(uint32_t a, uint32_t b)
    {
        uint64_t x = (uint64_t(a) << 32 | b) + 0x9E3779B97F4A7C15ull;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
        return uint32_t((x ^ (x >> 31)) >> 8);
    }
    void begin(uint32_t s)
    {
        on = true, seed = s, chapter = -1, swapped = seen = 0;
        pool.clear(), people.clear();
    }
    void end() { on = false, pool.clear(), people.clear(); }

    // a record of the chapter's script (kind 0: the plain creatures): its type and hit points as drawn, a type another
    // record of the chapter spawns with the same set-up (kind, flags, action, one-hit or not) when there is one
    void pick(int chap, uint32_t rec, uint32_t kind, uint32_t flags, uint16_t idFlags, int16_t action, int16_t& life, uint8_t& type)
    {
        if (!on)
            return;
        if (chap != chapter)
            chapter = chap, pool.clear(), people.clear();
        if (kind == 100 || kind == 103) {   // the researchers: another look of their group (men 17 19 20 21 22 49, women 23 25 26 27)
            const auto group = [](uint8_t t) { return t == 23 || t == 25 || t == 26 || t == 27 ? 2 : t == 17 || (t >= 19 && t <= 22) || t == 49 ? 1 : 0; };
            const int g = group(type);
            if (g == 0)
                return;
            std::vector<uint8_t> same;
            bool known = false;
            for (uint8_t t : people) {
                known = known || t == type;
                if (t != type && group(t) == g)
                    same.push_back(t);
            }
            if (!known)
                people.push_back(type);
            if (!same.empty() && mix(seed, rec) % 100 < 70)
                type = same[mix(seed ^ 0x51u, rec) % same.size()], ++swapped;
            return;
        }
        if (kind != 0)
            return;
        ++seen;
        const Tpl own{kind, flags, idFlags, action, life, type};
        std::vector<const Tpl*> same;
        for (const Tpl& t : pool)
            if (t.kind == kind && t.flags == flags && t.idFlags == idFlags && t.action == action && (t.life <= 1) == (life <= 1) && t.type != type)
                same.push_back(&t);
        bool known = false;
        for (const Tpl& t : pool)
            known = known || (t.kind == kind && t.flags == flags && t.idFlags == idFlags && t.action == action && t.type == type && (t.life <= 1) == (life <= 1));
        if (!known && pool.size() < 96)
            pool.push_back(own);
        const uint32_t h = mix(seed, rec);
        if (!same.empty()) {   // (all of them, when this chapter has shown another with this set-up)
            const Tpl& t = *same[mix(h, 7) % same.size()];
            type = t.type, life = t.life;
            ++swapped;
        }
    }
};

inline Randomizer gRandomizer;

} // namespace hotd::port
