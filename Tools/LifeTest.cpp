// Offline check of the village and its sound. Usage: LifeTest [folder for WAV files]
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/Engine.h"
#include <chrono>
using namespace hs;

static int fails = 0;
static void check (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); fails += ok ? 0 : 1; }
static const double sr = 48000;

static Song tuneOf (std::initializer_list<std::array<int, 3>> notes)   // at, length, step
{
    Song s; for (auto& n : notes) { Note x; x.at = (int16_t) n[0]; x.len = (int16_t) n[1]; x.step = (int8_t) n[2]; x.vowel = (uint8_t) (n[2] & 3); x.cons = 1; s.add (x); }
    s.tidy(); return s;
}
static const Song kTune = tuneOf ({ { 0, 24, 0 }, { 24, 12, 1 }, { 36, 12, 2 }, { 48, 36, 4 }, { 84, 12, 3 }, { 96, 24, 2 }, { 120, 24, 1 }, { 144, 48, 0 } });

static bool sane (const Song& s)
{
    int last = 0;
    for (int i = 0; i < s.n; ++i) { const auto& x = s.note[(size_t) i]; if (x.at < last || x.len < 2 || x.end() > kMaxLen || x.vowel >= kVowels || x.cons >= kConsonants) return false; last = x.end(); }
    return s.n <= kMaxNotes && s.length % kTicks == 0 && s.length >= kTicks && s.length <= kMaxLen && last <= s.length;
}

static void songs()
{
    std::printf ("-- songs\n");
    Rng r; r.seed (3); bool ok = true, never0 = true; int kinds[kChanges] {};
    for (int run = 0; run < 3000; ++run)
    {
        Ear e; e.accurate = r.f(); e.steady = r.f(); e.bold = r.f(); e.ornate = r.f();
        const int sc = r.i (kScales);
        Song s = run % 2 ? babble (e, sc, r) : kTune; if (run % 2 == 0) s.note[3].off = 1;
        ok = ok && sane (s);
        for (int g = 0; g < 40; ++g) { s = retell (s, e, r.f(), sc, r); ok = ok && sane (s); never0 = never0 && s.n >= 1; ++kinds[s.change]; }
    }
    check (ok, "120 000 retellings are all still songs"); check (never0, "none of them is empty");
    for (int k = 0; k < kChanges; ++k) if (kinds[k] == 0) check (false, juce::String ("never happened: ") + kChangeText[k]);
    Ear e; e.accurate = 0.6f;
    check (likeness (kTune, retell (kTune, e, 1.f, 0, r), 0) > 0.999f, "a perfect memory changes nothing");
    float after[4] {}; const float mem[4] = { 0.9f, 0.6f, 0.3f, 0.f };
    for (int m = 0; m < 4; ++m) for (int k = 0; k < 200; ++k) { Song s = kTune; for (int g = 0; g < 5; ++g) s = retell (s, e, mem[m], 0, r); after[m] += likeness (kTune, s, 0) / 200; }
    std::printf ("      like the first after five retellings: %.2f, %.2f, %.2f, %.2f (memory 90, 60, 30, 0%%)\n", after[0], after[1], after[2], after[3]);
    check (after[0] > after[1] && after[1] > after[2] && after[2] > after[3] && after[0] > 0.7f && after[3] > 0.1f, "the worse the memory, the further it drifts");
}

static void life()
{
    std::printf ("-- the village\n");
    Rules r; auto v = std::make_unique<Village>(); v->found (11, r);
    check (v->count() == r.folk, "everybody moved in");
    auto w = std::make_unique<Village> (*v); int sounds = 0, open[kFolk] {}; bool balanced = true;
    auto live = [&] (Village& u, const Rules& q, int bars, bool count) { for (int t = 0; t < bars * kBar; ++t) u.tick (q, t % kBar, 0, [&] (const Act& a) { if (! count) return; if (a.what == Act::NoteOn) { ++sounds; balanced = balanced && open[a.who] == 0; open[a.who] = 1; } else open[a.who] = 0; }); };
    v->teach (kTune, r); w->teach (kTune, r);
    live (*v, r, 64, true); live (*w, r, 64, false);
    auto story = [] (const Village& u) { juce::String q; for (auto& c : u.folk) { q << c.name << juce::String (c.x, 5) << juce::String (c.y, 5) << c.songs; for (int i = 0; i < c.songs; ++i) for (int k = 0; k < c.song[(size_t) i].n; ++k) q << c.song[(size_t) i].note[(size_t) k].step << "," << c.song[(size_t) i].note[(size_t) k].at << " "; } return q << u.newsCount << " " << u.tellings; };
    check (story (*v) == story (*w), "the same village lives the same life twice");
    check (sounds > 200 && balanced, "it sang " + juce::String (sounds) + " notes in 64 bars, one at a time each");
    const auto* mine = [&]() -> const Tune* { for (auto& t : v->tune) if (t.fromYou) return &t; return nullptr; }();
    std::printf ("      your tune: %d sing it, %d at most, %d retellings deep; %d born, %d gone\n", mine->singers, mine->best, mine->deepest, v->births, v->deaths);
    check (mine != nullptr && mine->best >= 4 && mine->deepest >= 1, "your tune spread");
    for (int k = std::max (0, v->newsCount - 14); k < v->newsCount; ++k) { const auto& n = v->news[(size_t) (k % kNews)]; std::printf ("      bar %3d  %s %s %s: %s\n", (int) (n.at / kBar), n.a, n.what == NewsLearned ? "heard it from" : n.what == NewsBorn ? "born to" : n.what == NewsDied ? "died" : n.what == NewsLost ? "- song lost" : n.what == NewsCame ? "came" : "...", n.b, n.what == NewsLearned ? kChangeText[n.change] : ""); }

    // every kind of rule, for a long time
    Rng q; q.seed (5); bool fine = true; int least = 99, most = 0;
    for (int run = 0; run < 60; ++run)
    {
        Rules k; k.folk = 1 + q.i (kFolk); k.memory = q.f(); k.talk = q.f(); k.manners = q.f(); k.together = q.f(); k.reach = q.f(); k.life = q.chance (0.2f) ? 0.f : q.f (4, 60); k.scale = q.i (kScales); k.speed = q.i (3) == 0 ? 0.5f : q.i (2) ? 1.f : 2.f; k.river = q.chance (0.4f);
        for (auto& x : k.who) x = q.chance (0.3f) ? 0.f : q.f(); if (run == 7) k.who.fill (0);
        auto u = std::make_unique<Village>(); u->found (q.next(), k);
        for (int part = 0; part < 6; ++part)
        {
            u->teach (retell (kTune, Ear(), 0, k.scale, q), k); if (q.chance (0.3f)) k.folk = 1 + q.i (kFolk);
            live (*u, k, 40, false);
            for (auto& c : u->folk) if (c.alive()) { fine = fine && std::isfinite (c.x) && std::isfinite (c.y) && c.x > -0.1f && c.x < 1.1f && c.songs <= kRepertoire && std::strlen (c.name) > 1; for (int s = 0; s < c.songs; ++s) fine = fine && sane (c.song[(size_t) s]); }
            if (run != 7) { least = std::min (least, u->count() - std::min (0, k.folk)); } most = std::max (most, u->count());
        }
    }
    check (fine, "240 bars each under 60 sets of rules: nothing out of bounds"); check (most <= kFolk && least >= 0, "never too many (" + juce::String (least) + " to " + juce::String (most) + ")");

    // a river keeps two peoples apart
    Rules b; b.river = true; b.folk = 20; b.life = 0; b.memory = 0.4f; b.talk = 0.8f; b.reach = 0.9f; auto z = std::make_unique<Village>(); z->youX = 0.2f; z->found (21, b); z->teach (kTune, b); live (*z, b, 80, false);
    int left = 0, right = 0; for (auto& c : z->folk) if (c.alive()) for (int s = 0; s < c.songs; ++s) if (auto* t = z->tuneOf (c.song[(size_t) s].root); t && t->fromYou) (c.x < Village::riverAt (c.y) ? left : right)++;
    check (left >= 4 && right == 0, "nobody across the river knows your tune (" + juce::String (left) + " and " + juce::String (right) + ")");
}

struct Sound { std::vector<float> L, R; juce::MidiBuffer notes; double seconds = 0; int on = 0, offs = 0; };
static Sound play (Engine& e, const Params& p, double secs, int block, bool host, std::vector<std::pair<double, juce::MidiMessage>> ev = {}, double bpm = 100, double from = 0, bool awake = true)
{
    Sound s; const int total = (int) (secs * sr); s.L.reserve ((size_t) total); s.R.reserve ((size_t) total); e.setParams (p);
    const auto t0 = std::chrono::steady_clock::now();
    for (int at = 0; at < total; at += block)
    {
        juce::AudioBuffer<float> a (2, block); juce::MidiBuffer in, out;
        for (auto& [t, m] : ev) if ((int) (t * sr) >= at && (int) (t * sr) < at + block) in.addEvent (m, (int) (t * sr) - at);
        Clock c; c.playing = host; c.bpm = bpm; c.ppq = from + at / sr * bpm / 60;
        e.process (a, in, out, c, awake);
        for (int i = 0; i < block; ++i) { s.L.push_back (a.getSample (0, i)); s.R.push_back (a.getSample (1, i)); }
        for (const auto m : out) { s.notes.addEvent (m.getMessage(), at + m.samplePosition); s.on += m.getMessage().isNoteOn(); s.offs += m.getMessage().isNoteOff(); }
    }
    s.seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    return s;
}
static double db (double x) { return 20 * std::log10 (x + 1e-12); }
static double rms (const std::vector<float>& x, double a, double b) { double s = 0; const size_t i0 = (size_t) (a * sr), i1 = std::min (x.size(), (size_t) (b * sr)); for (size_t i = i0; i < i1; ++i) s += x[i] * x[i]; return std::sqrt (s / std::max<size_t> (1, i1 - i0)); }
static void save (const juce::String& dir, const juce::String& name, const Sound& s)
{
    if (dir.isEmpty()) return;
    const auto f = juce::File::getCurrentWorkingDirectory().getChildFile (dir).getChildFile (name + ".wav"); f.getParentDirectory().createDirectory(); f.deleteFile();
    juce::WavAudioFormat w; std::unique_ptr<juce::AudioFormatWriter> o (w.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0)); const float* ch[2] = { s.L.data(), s.R.data() }; if (o) o->writeFromFloatArrays (ch, 2, (int) s.L.size());
}
static double click (const std::vector<float>& x, double a, double b)
{
    std::vector<double> e; const size_t w = (size_t) (0.001 * sr);
    for (size_t i = (size_t) (a * sr) + 2; i + w < std::min (x.size(), (size_t) (b * sr)); i += w) { double s = 0; for (size_t k = i; k < i + w; ++k) s = std::max (s, (double) std::abs (x[k] - 2 * x[k - 1] + x[k - 2])); e.push_back (s); }
    double worst = 0; for (size_t i = 20; i + 20 < e.size(); ++i) { double near = 1e-5; for (size_t k = i - 20; k <= i + 20; ++k) if (k + 1 < i || k > i + 1) near = std::max (near, e[k]); worst = std::max (worst, e[i] / near); }
    return db (worst);
}
static std::vector<std::pair<double, juce::MidiMessage>> melody (double at, double beat)
{
    std::vector<std::pair<double, juce::MidiMessage>> v; static const int midi[] = { 60, 62, 63, 67, 65, 63, 62, 60 };
    for (int i = 0; i < kTune.n; ++i) { const auto& n = kTune.note[(size_t) i]; v.push_back ({ at + n.at * beat / kTicks, juce::MidiMessage::noteOn (1, midi[i], 0.7f) }); v.push_back ({ at + (n.end() - 1) * beat / kTicks, juce::MidiMessage::noteOff (1, midi[i]) }); }
    return v;
}

static void sound (const juce::String& dir)
{
    std::printf ("-- the sound\n");
    for (int k = 0; k < kKinds; ++k)   // each throat alone, through its range
    {
        Voice v; v.prepare (sr); v.r.seed (9); Creature c; c.kind = (uint8_t) k; c.age = 0.4f; v.body (c); Tone t; Sound s; double lo = 99, hi = -99; bool fine = true;
        const double mid = Engine::centreOf (k, 0.5f);
        for (int i = 0; i < 8; ++i)
        {
            Note n; n.vowel = (uint8_t) (i % 5); n.cons = (uint8_t) (i % 8); v.noteOn (std::round (mid) + std::array<int, 8> { -7, -3, 0, 4, 7, 9, 5, 0 }[(size_t) i], 0.7f, n, i == 0, t);
            std::vector<float> part; for (int q = 0; q < (int) (0.6 * sr); ++q) { if (q == (int) (0.5 * sr)) v.noteOff(); const float y = v.process (t, 0); fine = fine && std::isfinite (y); part.push_back (y); }
            const double l = db (rms (part, 0.1, 0.45)); lo = std::min (lo, l); hi = std::max (hi, l); s.L.insert (s.L.end(), part.begin(), part.end());
        }
        s.R = s.L; save (dir, juce::String ("voice ") + kKindName[k], s);
        const double ck = click (s.L, 0.05, 4.7);
        std::printf ("      %-9s loudest %.1f, softest %.1f dB, clicks %.1f dB\n", kKindName[k], hi, lo, ck);
        check (fine && hi < -12 && lo > -23 && hi - lo < 8 && (ck < 6 || k == Croaker), juce::String (kKindName[k]) + " is about as loud as the others and doesn't click");
    }
    // in tune: a sung note has its pitch
    for (int k : { 0, 1, 2, 5 })
    {
        Voice v; v.prepare (sr); Creature c; c.kind = (uint8_t) k; v.body (c); Tone t; t.vibrato = 0; t.human = 0; const int note = (int) Engine::centreOf (k, 0.5f); v.noteOn (note, 0.7f, Note(), true, t);
        std::vector<float> x; for (int q = 0; q < (int) sr; ++q) x.push_back (v.process (t, 0));
        const double hz = 440 * std::exp2 ((note - 69) / 12.0); double best = 0, at = 0;
        for (double cents = -60; cents <= 60; cents += 2) { double re = 0, im = 0; const double w = kTwoPi * hz * std::exp2 (cents / 1200) / sr; for (size_t i = (size_t) (0.4 * sr); i < x.size(); ++i) { const double h = 0.5 - 0.5 * std::cos (kTwoPi * (i - 0.4 * sr) / (0.6 * sr)); re += h * x[i] * std::cos (w * i); im += h * x[i] * std::sin (w * i); } if (const double m = re * re + im * im; m > best) { best = m; at = cents; } }
        check (std::abs (at) <= 4, juce::String (kKindName[k]) + " sings in tune (" + juce::String (at, 0) + " cents)");
    }
    Params p; p.rules.life = 40; p.midiOut = 2;
    {
        auto e = std::make_unique<Engine>(); auto s = play (*e, p, 60, 256, true, melody (1.2, 0.6)); save (dir, "village", s);
        double pk = 0; bool fine = true; for (size_t i = 0; i < s.L.size(); ++i) { pk = std::max ({ pk, (double) std::abs (s.L[i]), (double) std::abs (s.R[i]) }); fine = fine && std::isfinite (s.L[i]); }
        std::printf ("      a minute: %.1f dB, peak %.1f dB, %.1f%% of a core, clicks %.1f dB, %d notes out\n", db (rms (s.L, 5, 60)), db (pk), 100 * s.seconds / 60, click (s.L, 1, 59), s.on);
        check (fine && pk <= 1.0 && pk > 0.05, "a minute of life sounds, and stays under full level");
        Village v; e->look (v); bool got = false; for (auto& t : v.tune) got = got || (t.fromYou && t.first.n == 8 && likeness (t.first, kTune, 1) > 0.98f); check (got, "it heard the tune you played, note for note");
        auto after = play (*e, p, 4, 256, false, {}, 100, 0, false); check (rms (after.L, 3.5, 4) < 0.001, "it falls silent when the song stops"); check (s.on + after.on == s.offs + after.offs, "no note is left hanging in the MIDI out");
        auto again = play (*e, p, 20, 256, true); auto again2 = play (*e, p, 3, 256, false, {}, 100, 0, false); auto third = play (*e, p, 20, 512, true);
        auto list = [] (const Sound& q) { juce::String t; for (const auto m : q.notes) if (m.getMessage().isNoteOn()) t << m.samplePosition / 48 << ":" << m.getMessage().getNoteNumber() << " "; return t; };
        check (list (again) == list (third) && again.on > 5, "every time the song starts, the same life begins, whatever the block size");
    }
    {   // a chord to sing along to
        Params q = p; q.rules.obey = 1; q.rules.life = 0; auto e = std::make_unique<Engine>(); std::vector<std::pair<double, juce::MidiMessage>> ch; for (int n : { 53, 56, 60 }) ch.push_back ({ 0.5, juce::MidiMessage::noteOn (1, n, 0.7f) });
        auto s = play (*e, q, 40, 256, true, ch); int in = 0, all = 0; for (const auto m : s.notes) if (m.getMessage().isNoteOn() && m.samplePosition > sr) { ++all; const int pc = m.getMessage().getNoteNumber() % 12; in += pc == 5 || pc == 8 || pc == 0; }
        std::printf ("      with F minor held: %d of %d notes are in the chord\n", in, all); check (in > all * 0.6, "they bend to the chord you hold");
        Village v; e->look (v); bool mine = false; for (auto& t : v.tune) mine = mine || t.fromYou; check (! mine, "and don't mistake it for a tune");
    }
    {   // everybody at once
        Params q; q.rules.folk = 24; q.rules.talk = 1; q.rules.manners = 0; q.rules.together = 1; q.rules.life = 0; q.space = 1; q.valley = 1; q.night = 1; auto e = std::make_unique<Engine>(); e->setParams (q); Command c; c.what = Command::Found; c.seed = 4; e->send (c);
        auto s = play (*e, q, 30, 128, false, melody (0.5, 0.5)); double pk = 0; for (float x : s.L) pk = std::max (pk, (double) std::abs (x)); save (dir, "everybody", s);
        std::printf ("      everybody at once: %.1f dB, peak %.1f dB, %.1f%% of a core\n", db (rms (s.L, 5, 30)), db (pk), 100 * s.seconds / 30); check (pk <= 1 && s.seconds < 24, "twenty-four voices fit");
    }
}

int main (int argc, char** argv)
{
    songs(); life(); sound (argc > 1 ? argv[1] : "");
    std::printf (fails ? "%d checks FAILED\n" : "all checks passed\n", fails);
    return fails ? 1 : 0;
}
