#pragma once
// The village: who lives there, who knows which song, and who hears whom.
// Everything in here is plain data of a fixed size and moves on in ticks (24 to the beat), never by the clock on the
// wall. Copying it is saving it, and the same village given the same songs lives exactly the same life twice.
#include "Song.h"
#include <cstring>
#include <string>
#include <type_traits>

namespace hs
{
constexpr int kFolk = 24;        // at most this many alive
constexpr int kRepertoire = 3;   // songs one creature can hold in its head
constexpr int kTunes = 12;       // tunes the village keeps track of
constexpr int kTellings = 160;   // the memory of the village: who sang it how
constexpr int kNews = 32;

enum Kind : uint8_t { Hummer, Singer, Whistler, Croaker, Chimer, Reed, kKinds };
inline constexpr const char* kKindName[kKinds] = { "Hummer", "Singer", "Whistler", "Croaker", "Chimer", "Reed" };
inline constexpr const char* kKindAbout[kKinds] = { "hums with its mouth shut", "sings words", "whistles", "croaks the low notes", "rings like glass", "plays its own nose" };

struct Rules   // the knobs that decide how they live
{
    int folk = 12;              // how many the village has room for
    float memory = 0.6f;        // how well they remember what they hear
    float talk = 0.5f;          // how often they sing
    float manners = 0.6f;       // 0 everybody at once, 1 one at a time
    float together = 0.5f;      // 0 whenever they like, 1 on the bar and joining in
    float reach = 0.45f;        // how far a song carries
    float life = 96.f;          // bars; 0 = they don't grow old
    int scale = 1;
    float obey = 0.7f;          // how much they bend to a chord being held
    float speed = 1.f;          // their songs at half, normal or double time
    bool river = false;
    std::array<float, kKinds> who { { 1, 1, 1, 1, 1, 1 } };   // who moves in, and who doesn't
};

struct Creature
{
    uint32_t id = 0;             // 0: nobody here
    char name[12] {};
    uint8_t kind = Singer;
    bool kept = false, hushed = false, leaving = false, joined = false;
    float x = 0.5f, y = 0.5f, wx = 0.5f, wy = 0.5f;   // where it stands, and where it is walking to (0..1 both ways)
    float age = 0;               // 0 born, 1 gone
    float span = 1;              // its own lifetime beside the others'
    float size = 0.5f;           // 0 small and high, 1 big and low
    float breath = 0.3f, wobble = 0.4f, slide = 0.4f, boldness = 0.5f, curiosity = 0.5f;
    Ear ear;
    std::array<Song, kRepertoire> song {};
    std::array<float, kRepertoire> liking {};
    uint8_t songs = 0;
    uint32_t mother = 0, father = 0;
    // right now
    float urge = 0;
    int singing = -1;            // which of its songs
    int sungFor = 0;             // ticks into it (negative: waiting to come in)
    int next = 0;                // the note coming up
    int sounding = -1;           // the note sounding, and when it ends
    int endsAt = 0;
    int transpose = 0;           // whole octaves, plus a third when it joins in
    int rest = 0;                // ticks before it wants to sing again
    int spark = 0;               // just learned something (ticks left to show it)
    int eager = -1;              // the song it has just learned and can't wait to try
    bool alive() const { return id != 0; }
    bool young() const { return age < 0.16f; }
    bool old() const { return age > 0.8f; }
};

struct Tune   // where a song in the village came from
{
    uint32_t root = 0;
    Song first;
    bool fromYou = false, lost = false;
    char by[12] {};
    float hue = 0;               // the colour of everybody who sings it
    int singers = 0;             // how many know it now
    int best = 0;                // the most there ever were
    int deepest = 0;             // the most retellings between it and the first
    int64_t born = 0, died = 0;
};

struct Telling { Song song; char by[12] {}; char from[12] {}; uint8_t kind = 0; };

enum NewsKind : uint8_t { NewsNone, NewsLearned, NewsBorn, NewsDied, NewsCame, NewsLeft, NewsLost, NewsYou, NewsNobody, NewsForgot };
struct News { uint8_t what = NewsNone, change = 0; char a[12] {}, b[12] {}; float hue = 0; uint32_t telling = 0; int64_t at = 0; int number = 0; };

struct Act   // what the voices should do now
{
    enum What : uint8_t { NoteOn, NoteOff, Gone } what;
    uint8_t who; uint8_t kind, vel; Note note; int step; float middle; float hold;   // middle: of the whole song, in steps. hold: ticks
    bool first;
};

struct Village
{
    Rng rng;
    uint32_t ids = 1;
    int64_t now = 0;                 // ticks lived
    std::array<Creature, kFolk> folk {};
    std::array<Tune, kTunes> tune {};
    std::array<Telling, kTellings> telling {};
    int tellings = 0;                // ever; the newest is at (tellings - 1) % kTellings
    std::array<News, kNews> news {};
    int newsCount = 0;
    float youX = 0.5f, youY = 0.72f; // where you sit, by the fire
    int untilBirth = 0;
    int hueAt = 0;
    int deaths = 0, births = 0;

    void found (uint64_t seed, const Rules&);          // a new village
    // one tick on. `barTick`: where in the bar the song is (0..95). `chord`: pitch classes held, relative to the key, 0 = none.
    template <typename Out> void tick (const Rules&, int barTick, int chord, Out&& out);
    void teach (Song, const Rules&);                    // you sang something: whoever is near enough hears it
    void remove (int i, NewsKind why);
    bool canHear (float ax, float ay, float bx, float by, float reach, const Rules&) const;
    int count() const { int n = 0; for (auto& c : folk) n += c.alive(); return n; }
    Tune* tuneOf (uint32_t root) { for (auto& t : tune) if (t.root == root && root != 0) return &t; return nullptr; }
    const Tune* tuneOf (uint32_t root) const { return const_cast<Village*> (this)->tuneOf (root); }
    const Telling* tellingOf (uint32_t id) const { for (int k = std::max (0, tellings - kTellings); k < tellings; ++k) if (telling[(size_t) (k % kTellings)].song.id == id) return &telling[(size_t) (k % kTellings)]; return nullptr; }
    static float riverAt (float y) { return 0.5f + 0.07f * std::sin (y * 5.2f + 0.7f) + 0.03f * std::sin (y * 11.f); }
    void repair();                                      // after loading: nothing out of bounds, nobody mid-note

private:
    int settle (int kind, float x, float y, const Creature* a, const Creature* b, const Rules&);
    bool learn (int who, const Song& heard, const char* from, bool sure, const Rules&);
    void write (const News& n) { news[(size_t) (newsCount++ % kNews)] = n; if (newsCount > 1000000000) newsCount = kNews; }
    void enlist (Song& s, const char* by, bool you);
    void census();
    void begin (int who, int which, int wait, int extra, const Rules&);
    void keepOff (Creature& c, const Rules& r) const    // nobody stands in the fire, or in the water
    {
        const float fx = (c.x - youX) * 1.9f, fy = (c.y - youY) * 1.4f, near = std::hypot (fx, fy);
        if (near < 0.15f) { const float px = near > 0.001f ? fx / near : 1.f, py = near > 0.001f ? fy / near : 0.f; c.x += px * 0.0016f; c.wx += px * 0.0016f; c.y += py * 0.0016f; c.wy += py * 0.0016f; }
        if (r.river) { const float m = riverAt (c.y); if (std::abs (c.x - m) < 0.055f) { const float s = c.x < m ? -0.0012f : 0.0012f; c.x += s; c.wx += s; } }
        c.x = std::clamp (c.x, -0.06f, 1.06f); c.y = std::clamp (c.y, 0.05f, 0.95f);
    }
    int crowd (int who, const Rules&) const;            // how many songs it can hear going on
    int pickKind (const Rules&);
    static void copyName (char* to, const char* from) { int i = 0; for (; i < 11 && from[i] != 0; ++i) to[i] = from[i]; for (; i < 12; ++i) to[i] = 0; }
};
static_assert (std::is_trivially_copyable_v<Village>, "copying a village must be saving it");

inline void makeName (char* out, const Ear& e, int kind, Rng& r)
{
    static constexpr const char* first[] = { "M", "N", "L", "W", "B", "D", "H", "T", "O", "Y", "S", "P" };
    static constexpr const char* mids[] = { "mm", "ll", "n", "l", "w", "b", "d", "r", "nn", "k" };
    std::string s;   // short, so it never leaves the stack
    const char* f = first[(size_t) ((e.cons * 3 + r.i (5)) % 12)];
    s += f;
    auto vowel = [&] { return kVowel[r.chance (0.6f) ? e.vowel : r.i (kVowels)]; };
    if (f[0] != 'O') s += vowel();
    s += mids[(size_t) r.i (10)]; s += vowel();
    if (kind == Croaker) s += "g"; else if (r.chance (0.25f)) s += r.chance (0.5f) ? "n" : "m";
    for (size_t i = 0; i < 12; ++i) out[i] = i < s.size() && i < 11 ? s[i] : (char) 0;
}

inline bool Village::canHear (float ax, float ay, float bx, float by, float reach, const Rules& r) const
{
    if (r.river && (ax < riverAt (ay)) != (bx < riverAt (by))) return false;
    const float dx = (ax - bx) * 1.9f, dy = ay - by;    // the land is wider than it is deep
    const float far = 0.12f + 1.9f * reach * reach + 0.25f * reach;
    return dx * dx + dy * dy < far * far;
}

inline int Village::pickKind (const Rules& r)
{
    float sum = 0; for (float w : r.who) sum += w;
    if (sum <= 0.001f) return -1;
    float at = rng.f() * sum;
    for (int k = 0; k < kKinds; ++k) { at -= r.who[(size_t) k]; if (at < 0 && r.who[(size_t) k] > 0) return k; }
    for (int k = 0; k < kKinds; ++k) if (r.who[(size_t) k] > 0) return k;
    return -1;
}

inline int Village::settle (int kind, float x, float y, const Creature* a, const Creature* b, const Rules&)
{
    int slot = -1;
    for (int i = 0; i < kFolk && slot < 0; ++i) if (! folk[(size_t) i].alive()) slot = i;
    if (slot < 0) return -1;
    const Creature mum = a != nullptr ? *a : Creature(), dad = b != nullptr ? *b : Creature();   // copies: the slot may move under them
    Creature c;
    c.id = ids++; c.kind = (uint8_t) kind;
    auto mix = [&] (float Creature::* f, float lo, float hi) { c.*f = a ? std::clamp ((rng.chance (0.5f) ? mum : dad).*f + 0.12f * rng.bell(), lo, hi) : rng.f (lo, hi); };
    mix (&Creature::size, 0.05f, 0.95f); mix (&Creature::breath, 0.05f, 0.9f); mix (&Creature::wobble, 0.05f, 0.95f); mix (&Creature::slide, 0.05f, 0.95f);
    mix (&Creature::boldness, 0.1f, 1.f); mix (&Creature::curiosity, 0.15f, 1.f);
    auto mixE = [&] (float Ear::* f, float lo, float hi) { c.ear.*f = a ? std::clamp ((rng.chance (0.5f) ? mum : dad).ear.*f + 0.12f * rng.bell(), lo, hi) : rng.f (lo, hi); };
    mixE (&Ear::accurate, 0.1f, 1.f); mixE (&Ear::steady, 0.f, 1.f); mixE (&Ear::bold, 0.f, 1.f); mixE (&Ear::ornate, 0.f, 0.9f);
    c.ear.vowel = a && rng.chance (0.75f) ? (rng.chance (0.5f) ? mum : dad).ear.vowel : (uint8_t) rng.i (kVowels);
    c.ear.cons = a && rng.chance (0.75f) ? (rng.chance (0.5f) ? mum : dad).ear.cons : (uint8_t) rng.i (kConsonants);
    c.span = rng.f (0.75f, 1.3f);
    c.age = a ? 0.f : rng.f (0.1f, 0.6f);
    c.x = c.wx = std::clamp (x, 0.03f, 0.97f); c.y = c.wy = std::clamp (y, 0.05f, 0.95f);
    if (a) { c.mother = mum.id; c.father = dad.id; }
    c.rest = kTicks * (2 + rng.i (12)); c.urge = rng.f();
    makeName (c.name, c.ear, kind, rng);
    for (int tries = 0; tries < 6; ++tries)   // no two of the same name at once
    {
        bool taken = false; for (auto& o : folk) taken = taken || (o.alive() && std::strcmp (o.name, c.name) == 0);
        if (! taken) break;
        makeName (c.name, c.ear, kind, rng);
    }
    folk[(size_t) slot] = c;
    return slot;
}

inline void Village::enlist (Song& s, const char* by, bool you)   // a tune nobody has heard before
{
    s.id = ids++; s.root = s.id; s.parent = 0; s.generation = 0; s.change = Same; s.fromYou = you;
    int slot = 0; int64_t oldest = INT64_MAX;
    for (int i = 0; i < kTunes; ++i)   // an empty place, else the one lost longest ago, else the least sung
    {
        const auto& t = tune[(size_t) i];
        const int64_t rank = t.root == 0 ? INT64_MIN : t.lost ? t.died : INT64_MAX / 2 + (int64_t) t.singers * 1000000000ll + t.born / 1000 + (t.fromYou ? 500000000000ll : 0);
        if (rank < oldest) { oldest = rank; slot = i; }
    }
    auto& t = tune[(size_t) slot];
    if (t.root != 0)   // whoever still sang the tune that lost its place no longer does
        for (auto& c : folk) for (int k = c.songs; --k >= 0;) if (c.song[(size_t) k].root == t.root && c.singing < 0)
            { for (int m = k; m + 1 < c.songs; ++m) { c.song[(size_t) m] = c.song[(size_t) m + 1]; c.liking[(size_t) m] = c.liking[(size_t) m + 1]; } --c.songs; }
    t = {};
    t.root = s.root; t.first = s; t.fromYou = you; t.born = now; copyName (t.by, by);
    // your tunes are the warm colours, theirs the cold ones; neighbours in time are well apart
    const float turn = std::fmod ((float) hueAt++ * 0.618f, 1.f);
    t.hue = you ? std::fmod (0.97f + 0.17f * turn, 1.f) : 0.33f + 0.5f * turn;
    auto& w = telling[(size_t) (tellings++ % kTellings)];
    w = {}; w.song = s; copyName (w.by, by); w.kind = 255;
}

inline void Village::census()
{
    for (auto& t : tune)
    {
        if (t.root == 0) continue;
        int n = 0;
        for (auto& c : folk) if (c.alive()) for (int k = 0; k < c.songs; ++k) if (c.song[(size_t) k].root == t.root) { ++n; t.deepest = std::max (t.deepest, (int) c.song[(size_t) k].generation); break; }
        t.best = std::max (t.best, n);
        if (n == 0 && t.singers > 0 && ! t.lost)
        {
            t.lost = true; t.died = now;
            News w; w.what = NewsLost; w.hue = t.hue; w.telling = t.root; w.at = now; w.number = t.fromYou; copyName (w.a, t.by);
            if (t.best > 1 || t.fromYou) write (w);
        }
        else if (n > 0) t.lost = false;
        t.singers = n;
    }
}

inline bool Village::learn (int who, const Song& heard, const char* from, bool sure, const Rules& r)
{
    auto& c = folk[(size_t) who];
    if (heard.n == 0 || tuneOf (heard.root) == nullptr) return false;
    int mine = -1;
    for (int k = 0; k < c.songs; ++k) if (c.song[(size_t) k].root == heard.root) mine = k;
    if (mine >= 0 && c.singing == mine) return false;               // busy singing it
    if (mine >= 0 && c.song[(size_t) mine].id == heard.id) return false;   // exactly what it already sings
    Song s = retell (heard, c.ear, std::clamp (r.memory + (c.young() ? 0.1f : 0.f) - (c.old() ? 0.12f : 0.f), 0.f, 1.f), r.scale, rng);
    s.id = s.change == Same ? heard.id : ids++;
    if (s.change == Same) { s.parent = heard.parent; s.generation = heard.generation; }   // word for word: the same telling
    if (mine < 0)
    {
        if (c.songs < kRepertoire) mine = c.songs++;
        else
        {
            float least = 1e9f;
            for (int k = 0; k < c.songs; ++k) if (k != c.singing && c.liking[(size_t) k] < least) { least = c.liking[(size_t) k]; mine = k; }
            if (mine < 0) return false;
            if (! sure && rng.f() * 1.3f < least) return false;     // likes its own songs too well
        }
        c.liking[(size_t) mine] = rng.f (0.5f, 1.f) + (sure ? 0.6f : 0.f);
    }
    else c.liking[(size_t) mine] = std::min (1.6f, c.liking[(size_t) mine] + 0.15f);
    c.song[(size_t) mine] = s;
    c.eager = mine;
    c.spark = kTicks * 2;
    c.rest = std::min (c.rest, kTicks * (2 + rng.i (6)));           // can't wait to try it
    c.urge = std::max (c.urge, 0.6f);
    if (s.id != heard.id)
    {
        auto& w = telling[(size_t) (tellings++ % kTellings)];
        w = {}; w.song = s; copyName (w.by, c.name); copyName (w.from, from); w.kind = c.kind;
    }
    if (const auto* t = tuneOf (s.root))
    {
        News w; w.what = NewsLearned; w.change = s.change; copyName (w.a, c.name); copyName (w.b, from); w.hue = t->hue; w.telling = s.id; w.at = now;
        write (w);
    }
    return true;
}

inline void Village::found (uint64_t seed, const Rules& r)
{
    const float yx = youX, yy = youY;
    *this = Village(); youX = yx; youY = yy;
    rng.seed (seed);
    const int n = std::clamp (r.folk, 1, kFolk);
    for (int i = 0; i < n; ++i)
    {
        const int kind = pickKind (r); if (kind < 0) break;
        float x = 0.5f, y = 0.5f, best = -1;
        for (int tries = 0; tries < 8; ++tries)   // some room between them
        {
            const float px = rng.f (0.06f, 0.94f), py = rng.f (0.12f, 0.9f); float near = 9;
            for (auto& o : folk) if (o.alive()) near = std::min (near, std::hypot ((o.x - px) * 1.9f, o.y - py));
            near = std::min (near, 1.5f * std::hypot ((youX - px) * 1.9f, youY - py));
            if (near > best) { best = near; x = px; y = py; }
        }
        const int k = settle (kind, x, y, nullptr, nullptr, r);
        if (k >= 0 && (i < 3 || rng.chance (0.45f)))   // a few come with a call of their own; the others will pick one up
        {
            auto& c = folk[(size_t) k];
            Song s = babble (c.ear, r.scale, rng); enlist (s, c.name, false);
            c.song[0] = s; c.liking[0] = rng.f (0.3f, 0.7f); c.songs = 1;
        }
    }
    untilBirth = kBar * 4;
    census();
}

inline void Village::remove (int i, NewsKind why)
{
    auto& c = folk[(size_t) i];
    if (! c.alive()) return;
    if (why != NewsNone) { News w; w.what = why; copyName (w.a, c.name); w.at = now; if (c.songs) if (const auto* t = tuneOf (c.song[0].root)) w.hue = t->hue; write (w); }
    c = Creature();
    ++deaths;
    census();
}

inline void Village::teach (Song s, const Rules& r)
{
    s.tidy();
    if (s.n == 0) return;
    uint32_t known = 0;     // singing it again isn't a new tune
    for (auto& t : tune) if (t.root != 0 && t.fromYou && ! t.lost && t.first.n == s.n && likeness (t.first, s, r.scale) > 0.93f) known = t.root;
    if (known) { s.id = s.root = known; s.fromYou = 1; }
    else enlist (s, "You", true);
    int heard = 0;
    std::array<int, kFolk> order {}; int m = 0;
    for (int i = 0; i < kFolk; ++i) if (folk[(size_t) i].alive() && ! folk[(size_t) i].leaving) order[(size_t) m++] = i;
    auto far = [this] (int i) { return std::hypot ((folk[(size_t) i].x - youX) * 1.9f, folk[(size_t) i].y - youY); };
    for (int a = 1; a < m; ++a) for (int b = a; b > 0 && far (order[(size_t) b]) < far (order[(size_t) b - 1]); --b) std::swap (order[(size_t) b], order[(size_t) b - 1]);
    for (int k = 0; k < m; ++k)
    {
        auto& c = folk[(size_t) order[(size_t) k]];
        if (! canHear (youX, youY, c.x, c.y, std::max (r.reach, 0.3f), r)) continue;
        if (heard > 0 && ! rng.chance (0.35f + 0.5f * c.curiosity)) continue;   // somebody always listens
        bool exact = false; for (int j = 0; j < c.songs; ++j) if (c.song[(size_t) j].id == s.id) { exact = true; c.liking[(size_t) j] = std::min (1.8f, c.liking[(size_t) j] + 0.2f); }
        if (exact) { ++heard; continue; }
        // a song you repeat gets put right in the heads of those who hear it
        heard += learn (order[(size_t) k], s, "you", true, r) ? 1 : 0;
    }
    News w; w.what = heard ? NewsYou : NewsNobody; w.number = heard; w.at = now; w.telling = s.id; if (const auto* t = tuneOf (s.root)) w.hue = t->hue;
    write (w);
    census();
}

inline int Village::crowd (int who, const Rules& r) const
{
    int n = 0; const auto& c = folk[(size_t) who];
    for (int i = 0; i < kFolk; ++i)
    {
        const auto& o = folk[(size_t) i];
        if (i != who && o.alive() && o.singing >= 0 && ! o.joined && canHear (o.x, o.y, c.x, c.y, r.reach, r)) ++n;   // a choir counts as one
    }
    return n;
}

inline void Village::begin (int who, int which, int wait, int extra, const Rules&)
{
    auto& c = folk[(size_t) who];
    c.singing = which; c.sungFor = -wait; c.next = 0; c.sounding = -1; c.transpose = extra; c.urge = 0;
    c.liking[(size_t) which] = std::max (0.1f, c.liking[(size_t) which] * 0.97f);
}

template <typename Out>
void Village::tick (const Rules& r, int barTick, int chord, Out&& out)
{
    ++now;
    const int half = r.speed < 0.75f ? 2 : 1, twice = r.speed > 1.5f ? 2 : 1;   // a song's ticks against the village's
    // ---- singing
    for (int i = 0; i < kFolk; ++i)
    {
        auto& c = folk[(size_t) i];
        if (! c.alive()) continue;
        if (c.spark > 0) --c.spark;
        if (c.singing < 0) continue;
        const Song& s = c.song[(size_t) c.singing];
        const int t = c.sungFor >= 0 ? c.sungFor * twice / half : -1;
        if (c.sounding >= 0 && t >= c.endsAt) { Act a {}; a.what = Act::NoteOff; a.who = (uint8_t) i; a.kind = c.kind; out (a); c.sounding = -1; }
        if (t >= 0 && c.next < s.n && t >= s.note[(size_t) c.next].at)
        {
            const Note& x = s.note[(size_t) c.next];
            int step = x.step + c.transpose;
            Note y = x;
            if (chord != 0 && (x.at % kTicks == 0 || x.len >= kTicks) && rng.chance (r.obey))   // bends to the chord being held
            {
                auto in = [&] (int st) { return (chord >> mod (semis (r.scale, st), 12)) & 1; };
                for (int d = 0; d < 4; ++d) { if (in (step + d)) { step += d; y.off = 0; break; } if (in (step - d)) { step -= d; y.off = 0; break; } }
            }
            Act a {}; a.what = Act::NoteOn; a.who = (uint8_t) i; a.kind = c.kind; a.note = y; a.step = step; a.first = c.next == 0; a.middle = s.middle();
            a.vel = (uint8_t) std::clamp ((int) (x.vel * (0.8f + 0.35f * c.boldness)), 1, 127); a.hold = (float) x.len * (float) half / (float) twice;
            out (a);
            c.sounding = c.next; c.endsAt = x.end(); ++c.next;
        }
        ++c.sungFor;
        if (t >= s.length && c.sounding < 0)   // done: now the others have heard all of it
        {
            const Song sung = s; const bool wasJoined = c.joined;
            c.singing = -1; c.joined = false;
            c.rest = (int) ((float) kTicks * (2.f + 26.f * (1.f - r.talk) * (1.f - r.talk)) * rng.f (0.6f, 1.5f));
            for (int o = 0; o < kFolk && ! wasJoined; ++o)
            {
                auto& l = folk[(size_t) o];
                if (o == i || ! l.alive() || l.leaving || l.hushed || ! canHear (c.x, c.y, l.x, l.y, r.reach, r)) continue;
                bool knows = false; for (int k = 0; k < l.songs; ++k) knows = knows || l.song[(size_t) k].root == sung.root;
                const float charm = 0.5f + 0.5f * c.boldness + (c.old() ? 0.2f : 0.f);
                const float p = (knows ? 0.07f : 0.42f) * l.curiosity * charm * (l.young() ? 2.f : 1.f) * (l.songs == 0 ? 2.5f : 1.f) * (sung.fromYou ? 1.35f : 1.f);
                if (rng.chance (std::min (0.95f, p))) learn (o, sung, c.name, false, r);
                else if (knows) l.urge += 0.25f;    // it's catching
            }
            census();
        }
    }
    // ---- who sings next
    const int quantum = r.together > 0.8f ? kBar : r.together > 0.35f ? kTicks : r.together > 0.12f ? kTicks / 2 : kTicks / 4;
    for (int i = 0; i < kFolk; ++i)
    {
        auto& c = folk[(size_t) i];
        if (! c.alive() || c.singing >= 0 || c.hushed || c.songs == 0) continue;
        if (c.rest > 0) { --c.rest; continue; }
        c.urge += (0.15f + 0.85f * c.boldness) * (0.12f + 1.9f * r.talk * r.talk) / (float) (kTicks * 5) * (c.old() ? 0.7f : 1.f);
        if (c.urge < 1.f) continue;
        if (r.manners > 0.01f && crowd (i, r) > (int) ((1.f - r.manners) * 7.f)) { c.urge = 0.98f; continue; }   // waits for its turn
        float sum = 0; for (int k = 0; k < c.songs; ++k) sum += c.liking[(size_t) k];
        float at = rng.f() * sum; int which = 0;
        if (c.eager >= 0 && c.eager < c.songs) which = c.eager;
        else for (int k = 0; k < c.songs; ++k) { at -= c.liking[(size_t) k]; which = k; if (at < 0) break; }
        const Song& s = c.song[(size_t) which];
        const int want = quantum == kBar ? s.pickup : s.pickup % quantum;
        if (mod (barTick - want, quantum) != 0) continue;
        c.eager = -1;
        const uint32_t root = s.root;
        begin (i, which, 0, 0, r);
        c.joined = false;
        // friends who know the tune come in with it, each with its own way of telling it
        if (r.together > 0.05f)
            for (int o = 0; o < kFolk; ++o)
            {
                auto& f = folk[(size_t) o];
                if (o == i || ! f.alive() || f.singing >= 0 || f.hushed || f.leaving || f.rest > kTicks * 4 || ! canHear (c.x, c.y, f.x, f.y, r.reach, r)) continue;
                for (int k = 0; k < f.songs; ++k)
                    if (f.song[(size_t) k].root == root)
                    {
                        if (! rng.chance (r.together * r.together * 0.9f)) break;
                        const float how = rng.f();
                        const int wait = how < 0.55f ? 0 : how < 0.7f ? kBar : how < 0.8f ? kBar / 2 : 0;     // with it, or a round
                        const int extra = how > 0.88f ? (kScale[r.scale].n == 7 ? 2 : 1) : 0;                  // or a third above
                        begin (o, k, wait * half / twice, extra, r); f.joined = true;
                        break;
                    }
            }
    }
    // ---- walking about, growing up, growing old
    if (now % 6 == 0)
    {
        const float pace = 6.f * 0.0006f;
        for (int i = 0; i < kFolk; ++i)
        {
            auto& c = folk[(size_t) i];
            if (! c.alive()) continue;
            if (c.singing < 0 && rng.chance (c.leaving ? 0.f : 0.006f))   // off to see somebody, or just somewhere
            {
                const int o = rng.i (kFolk); const auto& f = folk[(size_t) o];
                bool kin = false;
                if (f.alive() && o != i) for (int k = 0; k < c.songs; ++k) for (int m = 0; m < f.songs; ++m) kin = kin || c.song[(size_t) k].root == f.song[(size_t) m].root;
                if (kin || (f.alive() && o != i && rng.chance (0.3f))) { c.wx = f.x + rng.f (-0.09f, 0.09f); c.wy = f.y + rng.f (-0.12f, 0.12f); }
                else { c.wx = c.x + rng.f (-0.18f, 0.18f); c.wy = c.y + rng.f (-0.25f, 0.25f); }
                c.wx = std::clamp (c.wx, 0.04f, 0.96f); c.wy = std::clamp (c.wy, 0.1f, 0.92f);
            }
            if (! c.leaving) keepOff (c, r);
            const float dx = c.wx - c.x, dy = c.wy - c.y, d = std::hypot (dx * 1.9f, dy);
            if (d > 0.004f && (c.singing < 0 || c.leaving))
            {
                const float go = std::min (1.f, pace * (c.leaving ? 3.f : 1.f) / d); float nx = c.x + dx * go, ny = c.y + dy * go;
                for (int o = 0; o < kFolk; ++o)   // not through each other
                {
                    const auto& f = folk[(size_t) o]; if (o == i || ! f.alive()) continue;
                    const float ex = (nx - f.x) * 1.9f, ey = ny - f.y, e = std::hypot (ex, ey);
                    if (e < 0.07f && e > 1e-4f) { nx += ex / e * (0.07f - e) * 0.3f / 1.9f; ny += ey / e * (0.07f - e) * 0.3f; }
                }
                if (r.river && ! c.leaving && (nx < riverAt (ny)) != (c.x < riverAt (c.y))) { c.wx = c.x; c.wy = c.y; }   // can't swim
                else { c.x = std::clamp (nx, -0.06f, 1.06f); c.y = std::clamp (ny, 0.05f, 0.95f); }
            }
            if (c.leaving && (c.x < -0.03f || c.x > 1.03f)) { Act a {}; a.what = Act::Gone; a.who = (uint8_t) i; out (a); remove (i, NewsLeft); continue; }
            if (r.who[c.kind] <= 0.001f && ! c.kept && ! c.leaving && rng.chance (0.02f)) { c.leaving = true; c.wx = c.x < 0.5f ? -0.06f : 1.06f; c.wy = c.y; }
            if (r.life > 0 && ! c.kept)
            {
                c.age += 6.f / ((float) kBar * r.life * c.span);
                if (c.age >= 1.f && c.singing < 0 && ! c.leaving) { Act a {}; a.what = Act::Gone; a.who = (uint8_t) i; out (a); remove (i, NewsDied); }
            }
            else if (c.age < 0.2f) c.age += 6.f / ((float) kBar * 24.f);   // they still grow up
        }
        // ---- new ones, or fewer
        const int n = count(), room = std::clamp (r.folk, 1, kFolk);
        int going = 0; for (auto& c : folk) going += c.alive() && c.leaving;
        if (n - going > room && rng.chance (0.12f))
        {
            int out2 = -1, seen = 0;
            for (int i = 0; i < kFolk; ++i) { const auto& c = folk[(size_t) i]; if (c.alive() && ! c.kept && ! c.leaving && rng.i (++seen) == 0) out2 = i; }
            if (out2 >= 0) { auto& c = folk[(size_t) out2]; c.leaving = true; c.wx = c.x < 0.5f ? -0.06f : 1.06f; c.wy = c.y; }
        }
        untilBirth -= 6;
        if (n < room && untilBirth <= 0)
        {
            const float hurry = (float) (room - n) / (float) room;
            untilBirth = (int) (kBar * (hurry > 0.4f ? 0.5f : 2.f + (r.life > 0 ? r.life : 96.f) / (float) room * 0.5f) * rng.f (0.5f, 1.2f));
            int a = -1, b = -1; float close = 1e9f;
            for (int k = 0; k < 24; ++k)   // two grown ones standing near each other
            {
                const int p = rng.i (kFolk), q = rng.i (kFolk); const auto& P = folk[(size_t) p]; const auto& Q = folk[(size_t) q];
                if (p == q || ! P.alive() || ! Q.alive() || P.young() || Q.young() || P.leaving || Q.leaving || r.who[P.kind] <= 0 || r.who[Q.kind] <= 0) continue;
                if (r.river && (P.x < riverAt (P.y)) != (Q.x < riverAt (Q.y))) continue;
                const float d = std::hypot ((P.x - Q.x) * 1.9f, P.y - Q.y) + rng.f (0.f, 0.2f);
                if (d < close) { close = d; a = p; b = q; }
            }
            News w; w.at = now;
            if (a >= 0 && rng.chance (0.85f))
            {
                const auto A = folk[(size_t) a], B = folk[(size_t) b];
                const int k = settle (rng.chance (0.5f) ? A.kind : B.kind, (A.x + B.x) * 0.5f + rng.f (-0.03f, 0.03f), (A.y + B.y) * 0.5f + 0.05f, &A, &B, r);
                if (k >= 0) { ++births; w.what = NewsBorn; copyName (w.a, folk[(size_t) k].name); copyName (w.b, A.name); if (A.songs) if (const auto* t = tuneOf (A.song[0].root)) w.hue = t->hue; write (w); }
            }
            else if (const int kind = pickKind (r); kind >= 0)   // a stranger, with a song from somewhere else
            {
                const bool left = rng.chance (0.5f); const float y = rng.f (0.2f, 0.85f);
                const int k = settle (kind, left ? 0.03f : 0.97f, y, nullptr, nullptr, r);
                if (k >= 0)
                {
                    auto& c = folk[(size_t) k]; c.wx = left ? rng.f (0.1f, 0.4f) : rng.f (0.6f, 0.9f);
                    Song s = babble (c.ear, r.scale, rng); enlist (s, c.name, false);
                    c.song[0] = s; c.liking[0] = 0.6f; c.songs = 1;
                    w.what = NewsCame; copyName (w.a, c.name); if (const auto* t = tuneOf (s.root)) w.hue = t->hue; write (w);
                }
            }
            census();
        }
    }
}

inline void Village::repair()
{
    auto num = [] (float& v, float lo, float hi, float d) { if (! (v >= lo && v <= hi)) v = d; };
    for (auto& c : folk)
    {
        c.name[11] = 0; if (c.kind >= kKinds) c.kind = Singer;
        num (c.x, -0.06f, 1.06f, 0.5f); num (c.y, 0.f, 1.f, 0.5f); num (c.wx, -0.06f, 1.06f, c.x); num (c.wy, 0.f, 1.f, c.y);
        num (c.age, 0.f, 2.f, 0.3f); num (c.span, 0.3f, 3.f, 1.f); num (c.urge, 0.f, 2.f, 0.f);
        for (float* v : { &c.size, &c.breath, &c.wobble, &c.slide, &c.boldness, &c.curiosity, &c.ear.accurate, &c.ear.steady, &c.ear.bold, &c.ear.ornate }) num (*v, 0.f, 1.f, 0.5f);
        c.ear.vowel %= kVowels; c.ear.cons %= kConsonants;
        c.songs = (uint8_t) std::min ((int) c.songs, kRepertoire);
        for (auto& l : c.liking) num (l, 0.f, 2.f, 0.5f);
        for (auto& s : c.song) s.tidy();
        c.singing = c.sounding = -1; c.joined = false; c.next = 0; c.sungFor = 0; c.endsAt = 0; c.transpose = 0;
        c.rest = std::clamp (c.rest, 0, kBar * 16); c.spark = std::clamp (c.spark, 0, kTicks * 2); c.eager = -1;
    }
    for (auto& t : tune) { t.first.tidy(); t.by[11] = 0; num (t.hue, 0.f, 1.f, 0.5f); }
    for (auto& t : telling) { t.song.tidy(); t.by[11] = 0; t.from[11] = 0; }
    for (auto& n : news) { n.a[11] = 0; n.b[11] = 0; num (n.hue, 0.f, 1.f, 0.5f); if (n.change >= kChanges) n.change = 0; }
    num (youX, 0.f, 1.f, 0.5f); num (youY, 0.f, 1.f, 0.72f);
    tellings = std::clamp (tellings, 0, 1 << 30); newsCount = std::clamp (newsCount, 0, 1 << 30); untilBirth = std::clamp (untilBirth, 0, kBar * 500);
    hueAt = std::clamp (hueAt, 0, 1 << 20);
    if (rng.s == 0) rng.seed (1);
}
} // namespace hs
