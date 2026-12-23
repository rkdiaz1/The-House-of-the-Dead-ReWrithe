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
        pool.clear();
    }
    void end() { on = false, pool.clear(); }

    // a record of the chapter's script (kind 0: the plain creatures): its type and hit points as drawn, a type another
    // record of the chapter spawns with the same set-up (kind, flags, action, one-hit or not) when there is one
    void pick(int chap, uint32_t rec, uint32_t kind, uint32_t flags, uint16_t idFlags, int16_t action, int16_t& life, uint8_t& type)
    {
        if (!on || kind != 0)
            return;
        if (chap != chapter)
            chapter = chap, pool.clear();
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
        if (!same.empty() && h % 100 < 70) {
            const Tpl& t = *same[mix(h, 7) % same.size()];
            type = t.type, life = t.life;
            ++swapped;
        }
    }
};

inline Randomizer gRandomizer;

} // namespace hotd::port
