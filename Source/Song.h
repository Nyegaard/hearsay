#pragma once
// A song, and what happens to it when somebody hears it and sings it back.
// Notes are steps of the scale rather than fixed pitches, so a tune can change key and still be itself. Every note has
// a syllable, so the words drift along with the melody.
//
// How memory bends a tune follows what Frederic Bartlett found in 1932 when he had people retell a story one after
// another: small things are dropped (levelling), the most striking thing grows (sharpening), and whatever is odd is
// bent toward what the listener already finds normal (assimilation).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace hs
{
constexpr int kTicks = 24;              // per beat: sixteenths and triplets both land on whole numbers
constexpr int kBar = kTicks * 4;
constexpr int kMaxNotes = 24;
constexpr int kMaxLen = kBar * 4;

// A small random generator that is part of the village, so the same village always lives the same life
struct Rng
{
    uint64_t s = 0x9e3779b97f4a7c15ull;
    void seed (uint64_t v) { s = v * 0x9e3779b97f4a7c15ull + 0x632be59bd9b4e019ull; if (s == 0) s = 1; for (int i = 0; i < 4; ++i) next(); }
    uint64_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
    float f() { return (float) ((next() >> 40) * (1.0 / 16777216.0)); }            // 0 up to, not including, 1
    float f (float a, float b) { return a + (b - a) * f(); }
    int i (int n) { return n <= 1 ? 0 : (int) ((next() >> 33) % (uint64_t) n); }    // 0..n-1
    bool chance (float p) { return f() < p; }
    float bell() { return f() + f() + f() - 1.5f; }                                 // around zero, seldom past 1
};

// ------------------------------------------------------------------ scales
constexpr int kScales = 10;
struct Scale { const char* name; int n; int step[7]; };
inline constexpr Scale kScale[kScales] = {
    { "Major", 7, { 0, 2, 4, 5, 7, 9, 11 } }, { "Minor", 7, { 0, 2, 3, 5, 7, 8, 10 } }, { "Dorian", 7, { 0, 2, 3, 5, 7, 9, 10 } }, { "Lydian", 7, { 0, 2, 4, 6, 7, 9, 11 } },
    { "Mixolydian", 7, { 0, 2, 4, 5, 7, 9, 10 } }, { "Harmonic minor", 7, { 0, 2, 3, 5, 7, 8, 11 } }, { "Phrygian", 7, { 0, 1, 3, 5, 7, 8, 10 } },
    { "Major pentatonic", 5, { 0, 2, 4, 7, 9 } }, { "Minor pentatonic", 5, { 0, 3, 5, 7, 10 } }, { "Hirajoshi", 5, { 0, 2, 3, 7, 8 } },
};
inline int floorDiv (int a, int b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }
inline int mod (int a, int b) { const int m = a % b; return m < 0 ? m + b : m; }
// semitones above the key note
inline int semis (int scale, int step) { const auto& s = kScale[scale]; return 12 * floorDiv (step, s.n) + s.step[mod (step, s.n)]; }
// the scale step nearest to so many semitones, and how far off it is (-1, 0 or 1: a note from outside the scale)
inline int stepFor (int scale, int semi, int& off)
{
    const int oct = floorDiv (semi, 12); int best = 0, dist = 99;
    for (int k = oct * kScale[scale].n - 1; k <= (oct + 1) * kScale[scale].n; ++k)
        if (const int d = std::abs (semis (scale, k) - semi); d < dist) { dist = d; best = k; }
    off = std::clamp (semi - semis (scale, best), -1, 1);
    return best;
}

// ------------------------------------------------------------------ syllables
constexpr int kVowels = 5, kConsonants = 8;
inline constexpr const char* kVowel[kVowels] = { "a", "e", "i", "o", "u" };
inline constexpr const char* kConsonant[kConsonants] = { "", "m", "n", "l", "w", "b", "d", "h" };

struct Note
{
    int16_t at = 0, len = kTicks;       // in ticks from the start of the song
    int8_t step = 0, off = 0;           // which step of the scale, and whether it leans outside it
    uint8_t vel = 90;                   // 1..127
    uint8_t vowel = 0, cons = 0;
    uint8_t pad = 0;
    int end() const { return at + len; }
};

// What the last listener did to it
enum Change : uint8_t { Same, Dropped, Moved, Narrowed, Widened, Straight, Dotted, Twice, Frill, Home, LostEnd, Tamed, Words, Swapped, Rested, kChanges };
inline constexpr const char* kChangeText[kChanges] = {
    "got it right", "left out a note", "got a note wrong", "smoothed out a jump", "made the big jump bigger", "straightened the rhythm", "gave it a skip",
    "says the end twice", "added a frill", "ends it at home now", "forgot how it ends", "sang the odd note in key", "misheard the words", "told it the wrong way round", "takes a breath in the middle"
};

struct Song
{
    uint32_t id = 0, parent = 0, root = 0;   // this telling, the one it was learned from, and the tune they all come from
    int16_t length = kBar;                    // whole beats
    int16_t pickup = 0;                       // where in the bar it starts
    uint8_t n = 0, generation = 0, change = Same, fromYou = 0;
    std::array<Note, kMaxNotes> note {};

    void sort() { std::stable_sort (note.begin(), note.begin() + n, [] (const Note& a, const Note& b) { return a.at < b.at; }); }
    void remove (int i) { for (int k = i; k + 1 < n; ++k) note[(size_t) k] = note[(size_t) k + 1]; if (n > 0) --n; }
    bool add (const Note& x) { if (n >= kMaxNotes) return false; note[n++] = x; return true; }
    // puts everything back inside its limits: in order, one note at a time, whole beats long
    void tidy()
    {
        n = (uint8_t) std::min ((int) n, kMaxNotes);
        sort();
        for (int i = n; --i >= 0;) if (note[(size_t) i].at < 0 || note[(size_t) i].at >= kMaxLen) remove (i);
        int last = 0;
        for (int i = 0; i < n; ++i)
        {
            auto& x = note[(size_t) i];
            if (i + 1 < n) { if (note[(size_t) i + 1].at <= x.at) { remove (i + 1); --i; continue; } x.len = (int16_t) std::min ((int) x.len, note[(size_t) i + 1].at - x.at); }
            x.len = (int16_t) std::clamp ((int) x.len, 2, kMaxLen - x.at);
            x.step = (int8_t) std::clamp ((int) x.step, -28, 28); x.off = (int8_t) std::clamp ((int) x.off, -1, 1);
            x.vel = (uint8_t) std::clamp ((int) x.vel, 1, 127); x.vowel %= kVowels; x.cons %= kConsonants;
            last = std::max (last, x.end());
        }
        length = (int16_t) std::clamp ((last + kTicks - 1) / kTicks * kTicks, kTicks, kMaxLen);
        pickup = (int16_t) mod (pickup, kBar);
        change = change < kChanges ? change : (uint8_t) Same;
    }
    int lowest() const { int v = 99; for (int i = 0; i < n; ++i) v = std::min (v, (int) note[(size_t) i].step); return n ? v : 0; }
    int highest() const { int v = -99; for (int i = 0; i < n; ++i) v = std::max (v, (int) note[(size_t) i].step); return n ? v : 0; }
    float middle() const { float s = 0, w = 0; for (int i = 0; i < n; ++i) { s += (float) note[(size_t) i].step * note[(size_t) i].len; w += note[(size_t) i].len; } return w > 0 ? s / w : 0.f; }
};

// how much of `a` you would still recognise in `b`, 0..1: the same step of the scale at the same moment, octaves aside,
// with something for being one step off
inline float likeness (const Song& a, const Song& b, int scale)
{
    if (a.n == 0 || b.n == 0) return 0;
    const int per = kScale[scale].n;
    float best = 0;
    for (int shift = -2; shift <= 2; ++shift)    // a tune told from another beat is still the tune
    {
        float hit = 0; int all = 0;
        int ia = 0, ib = 0;
        for (int t = 0; t < kMaxLen; t += 6)
        {
            auto at = [] (const Song& s, int& i, int when) { while (i + 1 < s.n && s.note[(size_t) i + 1].at <= when) ++i; const auto& x = s.note[(size_t) i]; return when >= x.at && when < x.end() ? (int) x.step : 99; };
            const int u = t - shift * kTicks;
            const int x = at (a, ia, t), y = u >= 0 ? at (b, ib, u) : 99;
            if (x == 99 && y == 99) continue;
            ++all;
            if (x == 99 || y == 99) continue;
            const int d = std::min (mod (x - y, per), mod (y - x, per));
            hit += d == 0 ? 1.f : d == 1 ? 0.35f : 0.f;
        }
        if (all > 0) best = std::max (best, hit / (float) all);
    }
    return best;
}

// ------------------------------------------------------------------ the listener
struct Ear
{
    float accurate = 0.6f;     // how well they remember
    float steady = 0.5f;       // likes things on the beat (1) or skipping (0)
    float bold = 0.5f;         // makes jumps bigger (1) or smaller (0)
    float ornate = 0.3f;       // adds frills
    uint8_t vowel = 0, cons = 1;   // the sounds that come easiest to them
};

inline int weakest (const Song& s, Rng& r)   // the note nobody would miss: short, off the beat, soft, not first or last
{
    int best = -1; float low = 1e9f;
    for (int i = 1; i + 1 < s.n; ++i)
    {
        const auto& x = s.note[(size_t) i];
        const float w = (float) x.len / kTicks + (x.at % kTicks == 0 ? 0.7f : x.at % (kTicks / 2) == 0 ? 0.3f : 0.f) + (float) x.vel / 127.f + r.f() * 0.6f;
        if (w < low) { low = w; best = i; }
    }
    return best;
}

inline int widestJump (const Song& s)   // the note after it
{
    int best = -1, wide = 1;
    for (int i = 1; i < s.n; ++i) if (const int d = std::abs (s.note[(size_t) i].step - s.note[(size_t) i - 1].step); d > wide) { wide = d; best = i; }
    return best;
}

inline bool bend (Song& s, int change, const Ear& ear, int scale, Rng& r)   // one mistake; false when it can't be made here
{
    const int per = kScale[scale].n;
    switch (change)
    {
        case Dropped:
        {
            if (s.n < 4) return false;
            const int i = weakest (s, r); if (i < 1) return false;
            auto& before = s.note[(size_t) i - 1];
            if (before.end() >= s.note[(size_t) i].at - 1) before.len = (int16_t) (s.note[(size_t) i].end() - before.at);   // the one before fills in
            s.remove (i); return true;
        }
        case Moved:
        {
            if (s.n < 2) return false;
            auto& x = s.note[(size_t) (1 + r.i (s.n - 1))];
            x.step = (int8_t) (x.step + (r.chance (0.5f) ? 1 : -1)); x.off = 0; return true;
        }
        case Narrowed:
        {
            const int i = widestJump (s); if (i < 0) return false;
            const int d = s.note[(size_t) i].step - s.note[(size_t) i - 1].step;
            s.note[(size_t) i].step = (int8_t) (s.note[(size_t) i].step - (d > 0 ? 1 : -1)); return true;
        }
        case Widened:
        {
            const int i = widestJump (s); if (i < 0) return false;
            const int d = s.note[(size_t) i].step - s.note[(size_t) i - 1].step;
            if (std::abs (d) > per) return false;
            s.note[(size_t) i].step = (int8_t) (s.note[(size_t) i].step + (d > 0 ? 1 : -1) * (1 + r.i (2)));
            s.note[(size_t) i].vel = (uint8_t) std::min (127, s.note[(size_t) i].vel + 12); return true;
        }
        case Straight:
            for (int tries = 0; tries < 8; ++tries)
            {
                const int i = r.i (s.n); auto& x = s.note[(size_t) i];
                const int to = (x.at + 6) / 12 * 12;
                if (to == x.at || to >= kMaxLen || (i > 0 && to <= s.note[(size_t) i - 1].at) || (i + 1 < s.n && to >= s.note[(size_t) i + 1].at)) continue;
                x.at = (int16_t) to; return true;
            }
            return false;
        case Dotted:
            for (int tries = 0; tries < 8; ++tries)
            {
                const int i = r.i (s.n - 1); auto& x = s.note[(size_t) i]; auto& y = s.note[(size_t) i + 1];
                if (s.n < 2 || x.len != y.len || x.len < 12 || x.len > 24 || y.at != x.end()) continue;
                const int more = x.len / 2 / 3 * 3; x.len = (int16_t) (x.len + more); y.at = (int16_t) (y.at + more); y.len = (int16_t) (y.len - more); return y.len >= 3;
            }
            return false;
        case Twice:
        {
            if (s.n < 3) return false;
            const int tail = std::min (2 + r.i (2), (int) s.n - 1), from = s.n - tail;
            const int start = s.note[(size_t) from].at / kTicks * kTicks, span = s.length - start;
            if (span < kTicks || s.length + span > kMaxLen || s.n + tail > kMaxNotes) return false;
            for (int i = 0; i < tail; ++i) { auto x = s.note[(size_t) (from + i)]; x.at = (int16_t) (x.at + span); s.add (x); }
            return true;
        }
        case Frill:
            for (int tries = 0; tries < 8; ++tries)
            {
                const int i = r.i (s.n); auto& x = s.note[(size_t) i];
                if (x.len < 18 || s.n + 2 > kMaxNotes) continue;
                auto a = x, b = x; const int bit = x.len >= 36 ? 6 : 3;
                a.at = (int16_t) (x.end() - 2 * bit); a.len = (int16_t) bit; a.step = (int8_t) (x.step + (r.chance (0.6f) ? 1 : -1)); a.off = 0; a.cons = 0; a.vel = (uint8_t) (x.vel * 3 / 4 + 1);
                b.at = (int16_t) (x.end() - bit); b.len = (int16_t) bit; b.cons = 0; b.vel = (uint8_t) (x.vel * 4 / 5 + 1);
                x.len = (int16_t) (x.len - 2 * bit);
                s.add (a); s.add (b); s.sort(); return true;
            }
            return false;
        case Home:
        {
            auto& x = s.note[(size_t) s.n - 1];
            if (mod (x.step, per) == 0) return false;
            const int d = mod (x.step, per); x.step = (int8_t) (d * 2 <= per ? x.step - d : x.step + per - d); x.off = 0;
            x.len = (int16_t) std::max ((int) x.len, kTicks); return true;
        }
        case LostEnd:
        {
            if (s.n < 5 || s.length <= 2 * kTicks) return false;
            const int cut = s.length * 3 / 4; int n = s.n;
            while (n > 3 && s.note[(size_t) n - 1].at >= cut) --n;
            if (n == s.n) return false;
            s.n = (uint8_t) n; return true;
        }
        case Tamed:
            for (int i = 0; i < s.n; ++i) if (s.note[(size_t) i].off != 0) { s.note[(size_t) i].off = 0; return true; }
            return false;
        case Words:
        {
            auto& x = s.note[(size_t) r.i (s.n)];
            const auto v = x.vowel, c = x.cons;
            if (r.chance (0.5f)) x.vowel = r.chance (0.6f) ? ear.vowel : (uint8_t) r.i (kVowels); else x.cons = r.chance (0.6f) ? ear.cons : (uint8_t) r.i (kConsonants);
            return x.vowel != v || x.cons != c;
        }
        case Swapped:
        {
            if (s.n < 4 || s.length < 2 * kTicks || s.length % (2 * kTicks) != 0) return false;
            const int half = s.length / 2;
            for (int i = 0; i < s.n; ++i) if (s.note[(size_t) i].at < half && s.note[(size_t) i].end() > half) return false;
            for (int i = 0; i < s.n; ++i) { auto& x = s.note[(size_t) i]; x.at = (int16_t) (x.at < half ? x.at + half : x.at - half); }
            return true;
        }
        case Rested:
            for (int tries = 0; tries < 6; ++tries)
            {
                auto& x = s.note[(size_t) r.i (s.n)];
                if (x.len < 12) continue;
                x.len = (int16_t) (x.len / 2); return true;
            }
            return false;
        default: return false;
    }
}

// What the listener ends up with. `memory` is the whole village's (0 = like a sieve, 1 = perfect).
inline Song retell (const Song& heard, const Ear& ear, float memory, int scale, Rng& r)
{
    Song s = heard;
    s.parent = heard.id; s.generation = (uint8_t) std::min (255, heard.generation + 1); s.change = Same;
    if (s.n == 0) return s;
    const float slip = (1.f - memory) * (1.6f - ear.accurate) * (0.5f + 0.08f * (float) s.n) * 1.9f;   // about how many mistakes
    int mistakes = (int) slip + (r.chance (slip - std::floor (slip)) ? 1 : 0);
    if (memory >= 0.999f) mistakes = 0;
    // what this listener tends to get wrong. A long song is more likely to lose something, a short one to gain
    const float big = std::clamp ((float) (s.n - 4) / 10.f, 0.f, 1.f);
    float w[kChanges] = {};
    w[Dropped] = 0.5f + 1.6f * big; w[Moved] = 1.f; w[Narrowed] = 1.1f * (1.f - ear.bold); w[Widened] = 1.1f * ear.bold; w[Straight] = 0.9f * ear.steady; w[Dotted] = 0.8f * (1.f - ear.steady);
    w[Twice] = 0.7f * (1.f - big); w[Frill] = 1.4f * ear.ornate * (1.f - 0.6f * big); w[Home] = 0.5f; w[LostEnd] = 0.7f * big; w[Tamed] = 1.5f; w[Words] = 1.2f; w[Swapped] = 0.15f; w[Rested] = 0.25f;
    for (int m = 0; m < mistakes; ++m)
        for (int tries = 0; tries < 6; ++tries)
        {
            float sum = 0; for (float x : w) sum += x;
            float at = r.f() * sum; int c = 1;
            for (; c < kChanges - 1; ++c) { at -= w[c]; if (at < 0) break; }
            Song before = s;
            if (! bend (s, c, ear, scale, r)) { s = before; continue; }
            s.tidy();
            if (s.n < 2 && before.n >= 2) { s = before; continue; }
            if (s.change == Same || s.change == Words) s.change = (uint8_t) c;   // the change worth telling
            break;
        }
    return s;
}

// A creature's own first little call, for before anybody has taught it anything
inline Song babble (const Ear& ear, int scale, Rng& r)
{
    Song s;
    static constexpr int lens[] = { 12, 12, 24, 24, 36, 48 };
    const int notes = 2 + r.i (4);
    int at = 0, step = r.chance (0.6f) ? 0 : kScale[scale].n == 5 ? 2 : r.chance (0.5f) ? 2 : 4;
    for (int i = 0; i < notes; ++i)
    {
        Note x; x.at = (int16_t) at; x.len = (int16_t) lens[r.i (6)]; x.step = (int8_t) step;
        x.vel = (uint8_t) (70 + r.i (40)); x.vowel = r.chance (0.7f) ? ear.vowel : (uint8_t) r.i (kVowels); x.cons = r.chance (0.6f) ? ear.cons : (uint8_t) r.i (kConsonants);
        s.add (x); at += x.len;
        step += r.chance (0.3f + 0.3f * ear.bold) ? (r.chance (0.5f) ? 3 : -2) : (r.chance (0.5f) ? 1 : -1);
        step = std::clamp (step, -3, 7);
    }
    s.pickup = (int16_t) (r.i (4) * kTicks);
    s.tidy();
    return s;
}
} // namespace hs
