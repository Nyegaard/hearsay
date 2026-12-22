#include "Engine.h"

namespace hs
{
Engine::Engine()
{
    Rules r; r.scale = 1;
    village.found (7, r); moment = shown = shownMoment = village;
    prepare (48000);
}

void Engine::prepare (double sampleRate)
{
    sr = sampleRate;
    for (size_t i = 0; i < throat.size(); ++i) { auto& t = throat[i]; t.voice.prepare (sr); t.voice.r.seed (100 + i); t.count = t.head = 0; t.placed = false; t.gL = t.gR = t.send = 0; }
    hall.prepare (sr); cutL.set (180, sr); cutR.set (180, sr); cutL.reset(); cutR.reset();
    echoL.prepare ((int) (3.2 * sr)); echoR.prepare ((int) (3.2 * sr)); echoA = echoB = 0; eL = eR = 0;
    glue = 0; limit = 1; vol = 0; ticking = false; wasPlaying = false; untilShow = 0;
    heldCount = chordHeld = 0; held.fill (false); catching = false; youNote = -1; heardAt = -1;
}

double Engine::centreOf (int kind, float size)
{
    static constexpr double mid[kKinds] = { 52, 63, 84, 41, 80, 58 }, spread[kKinds] = { 12, 20, 16, 10, 16, 16 };
    return mid[kind] + spread[kind] * (0.5 - size);
}

int Engine::noteFor (int kind, float size, int step, int off, float middle) const
{
    const int sc = p.rules.scale, base = tonic();
    const double want = centreOf (kind, size) + 12 * p.octave, is = base + semis (sc, (int) std::lround (middle));
    return std::clamp (base + semis (sc, step) + off + 12 * (int) std::lround ((want - is) / 12.0), 12, 115);
}

// ------------------------------------------------------------------ the window's side
bool Engine::send (const Command& c)
{
    int a, n, b, m; fifo.prepareToWrite (1, a, n, b, m);
    if (n + m < 1) return false;
    queue[(size_t) (n ? a : b)] = c; fifo.finishedWrite (1);
    return true;
}

void Engine::restore (const Village& now, const Village& keptMoment)
{
    const juce::SpinLock::ScopedLockType l (lock);
    coming = shown = now; comingMoment = shownMoment = keptMoment;
    arriving = true;
}

void Engine::command (const Command& c)
{
    Creature* who = nullptr; int at = -1;
    if (c.id) for (int i = 0; i < kFolk; ++i) if (village.folk[(size_t) i].id == c.id) { who = &village.folk[(size_t) i]; at = i; }
    if (! wasPlaying && c.what != Command::Hear && c.what != Command::StopHearing) touched = true;
    switch (c.what)
    {
        case Command::Move: if (who) { who->x = who->wx = std::clamp (c.x, 0.03f, 0.97f); who->y = who->wy = std::clamp (c.y, 0.06f, 0.94f); } break;
        case Command::Hush: if (who) { who->hushed = c.x > 0.5f; } break;
        case Command::Keep: if (who) { who->kept = c.x > 0.5f; } break;
        case Command::SendAway: if (who && ! who->leaving) { who->leaving = true; who->wx = who->x < 0.5f ? -0.06f : 1.06f; who->wy = who->y; } break;
        case Command::MoveYou: village.youX = std::clamp (c.x, 0.03f, 0.97f); village.youY = std::clamp (c.y, 0.06f, 0.94f); break;
        case Command::Found:
        {
            Song yours; int64_t latest = -1;   // the tune you taught them last comes along
            if (c.x > 0.5f) for (auto& t : village.tune) if (t.fromYou && t.root != 0 && t.born > latest) { latest = t.born; yours = t.first; }
            silence (false); village.found (c.seed, p.rules);
            if (yours.n > 0) village.teach (yours, p.rules);
            moment = village; momentChanged = true; break;
        }
        case Command::KeepMoment: moment = village; momentChanged = true; break;
        case Command::BackToMoment: silence (false); village = moment; village.repair(); break;
        case Command::Teach: village.teach (c.song, p.rules); break;
        case Command::Hear:
            heard = c.song; heard.tidy(); heardAt = 0; heardNext = 0; heardKind = std::clamp (c.kind, 0, kKinds - 1);
            { Creature b; b.kind = (uint8_t) heardKind; b.size = c.x; b.age = 0.4f; b.breath = 0.3f; throat[kMemory].voice.body (b); throat[kMemory].late = 0; }
            break;
        case Command::StopHearing: heardAt = -1; if (heardSounding) { Due d; d.at = clock; throat[kMemory].push (d); heardSounding = false; } break;
        case Command::Gather: case Command::Scatter:
        {
            int n = 0; const int all = village.count();
            for (auto& f : village.folk)
            {
                if (! f.alive() || f.leaving) continue;
                if (c.what == Command::Gather) { const double a = kTwoPi * n / std::max (1, all) + 0.4; const float far = 0.14f + 0.05f * (float) (n % 3); f.wx = std::clamp (village.youX + far * (float) std::cos (a) * 0.9f, 0.04f, 0.96f); f.wy = std::clamp (village.youY + far * 1.2f * (float) std::sin (a), 0.1f, 0.92f); }
                else { const float a = std::fmod (0.5f + (float) n * 0.7548777f, 1.f), b = std::fmod (0.5f + (float) n * 0.5698403f, 1.f); f.wx = 0.05f + 0.9f * a; f.wy = 0.12f + 0.78f * b; }
                ++n;
            }
            break;
        }
        default: break;
    }
    juce::ignoreUnused (at);
}

// ------------------------------------------------------------------ MIDI in: your song
void Engine::endPhrase()
{
    if (! catching) return;
    catching = false; visListening = false;
    if (caughtNote >= 0) { auto& x = caught.note[(size_t) caughtNote]; x.len = (int16_t) std::clamp (caughtTick - caughtStart - x.at, 3, kMaxLen - x.at); caughtNote = -1; }
    // onto the nearest sixteenth or triplet: nobody could retell it otherwise
    for (int i = 0; i < caught.n; ++i)
    {
        auto& x = caught.note[(size_t) i];
        auto snap = [] (int t) { const int a = (t + 3) / 6 * 6, b = (t + 4) / 8 * 8; return std::abs (a - t) <= std::abs (b - t) ? a : b; };
        const int from = snap (x.at), to = std::max (from + 4, snap (x.end()));
        x.at = (int16_t) from; x.len = (int16_t) (to - from);
    }
    caught.tidy();
    if (caught.n > 0) { village.teach (caught, p.rules); if (! wasPlaying) touched = true; }
}

void Engine::midi (const juce::MidiMessage& m, int offset)
{
    if (m.isPitchWheel()) { bendTo = (float) (m.getPitchWheelValue() - 8192) / 8192.f * 2.f; return; }
    if (m.isAllNotesOff() || m.isAllSoundOff()) { held.fill (false); heldCount = 0; chordHeld = 0; if (youNote >= 0) { throat[kYou].voice.noteOff(); youNote = -1; } endPhrase(); return; }
    if (! m.isNoteOnOrOff()) return;
    const int note = m.getNoteNumber();
    auto chordNow = [this] { int c = 0; for (int k = 0; k < 128; ++k) if (held[(size_t) k]) c |= 1 << mod (k - p.key, 12); return c; };
    if (m.isNoteOn())
    {
        if (! held[(size_t) note]) ++heldCount;
        held[(size_t) note] = true; order[(size_t) note] = ++presses;
        if (heldCount >= 3)   // three at once is a chord: something to sing along to, not something to learn
        {
            chord = chordNow(); chordHeld = 1; visChord = chord;
            if (catching && caughtTick - caughtStart < kTicks / 2 + (caught.n > 0 ? caught.note[(size_t) caught.n - 1].at : 0) && caught.n <= 3) { catching = false; caughtNote = -1; visListening = false; }
            if (youNote >= 0) { throat[kYou].voice.noteOff(); youNote = -1; }
            return;
        }
        if (! catching)
        {
            catching = true; caught = Song(); caughtStart = caughtTick; caughtNote = -1; quiet = 0;
            caught.pickup = (int16_t) mod ((barNow + 3) / 6 * 6, kBar); visListening = true;
        }
        if (caughtNote >= 0) { auto& x = caught.note[(size_t) caughtNote]; x.len = (int16_t) std::max (3, caughtTick - caughtStart - x.at); }
        Note n; int off = 0;
        n.step = (int8_t) std::clamp (stepFor (p.rules.scale, note - tonic(), off), -28, 28); n.off = (int8_t) off;
        n.at = (int16_t) (caughtTick - caughtStart); n.len = 6; n.vel = (uint8_t) std::max (1, (int) m.getVelocity());
        n.vowel = (uint8_t) ear.i (kVowels); n.cons = (uint8_t) ear.i (kConsonants);
        if (n.at < kMaxLen && caught.add (n)) caughtNote = caught.n - 1; else { endPhrase(); return; }
        visCaught = caught.n;
        if (p.you > 0.001f) { throat[kYou].voice.you(); throat[kYou].voice.noteOn (note, m.getFloatVelocity(), n, youNote < 0, p.tone); }
        youNote = note;
    }
    else
    {
        if (held[(size_t) note]) { held[(size_t) note] = false; --heldCount; }
        if (heldCount == 0) chordHeld = 0;
        if (note == youNote)
        {
            throat[kYou].voice.noteOff(); youNote = -1;
            if (catching && caughtNote >= 0) { auto& x = caught.note[(size_t) caughtNote]; x.len = (int16_t) std::max (3, caughtTick - caughtStart - x.at); caughtNote = -1; }
        }
    }
    juce::ignoreUnused (offset);
}

// ------------------------------------------------------------------ MIDI out: their songs
void Engine::stopOut (Throat& t, int offset)
{
    if (t.out < 0) return;
    if (outBuf != nullptr) outBuf->addEvent (juce::MidiMessage::noteOff (t.outChannel, t.out), offset);
    t.out = -1;
}

void Engine::sendOut (Throat& t, int midiNote, float vel, int channel, int offset)
{
    stopOut (t, offset);
    if (p.midiOut == 0 || outBuf == nullptr) return;
    t.out = midiNote; t.outChannel = channel;
    outBuf->addEvent (juce::MidiMessage::noteOn (channel, midiNote, juce::jlimit (0.01f, 1.f, vel)), offset);
}

// ------------------------------------------------------------------ time
void Engine::silence (bool atOnce)
{
    for (int i = 0; i < kFolk; ++i) { auto& t = throat[(size_t) i]; t.count = 0; t.voice.noteOff(); if (atOnce) t.voice.kill(); stopOut (t, offsetNow); }
}

void Engine::perform (const Act& a, int who, float size, int kind)
{
    auto& t = throat[(size_t) who];
    if (a.first && who < kFolk) { t.voice.body (village.folk[(size_t) who]); t.late = (int) (sr * 0.045 * p.tone.human * ear.f() * ear.f()); }
    Due d; d.at = clock + t.late;
    if (a.what == Act::NoteOn) { d.on = true; d.first = a.first; d.midi = noteFor (kind, size, a.step, a.note.off, a.middle); d.vel = a.vel / 127.f; d.note = a.note; }
    else d.gone = a.what == Act::Gone;
    t.push (d);
}

void Engine::tick (bool alive, int barTick, bool)
{
    ++ticks; ++caughtTick; barNow = barTick;
    if (catching)
    {
        quiet = youNote >= 0 ? 0 : quiet + 1;
        if (quiet > kTicks * 3 / 2 || caughtTick - caughtStart >= kMaxLen) endPhrase();
    }
    if (chordHeld != 0) chordQuiet = 0; else if (chord != 0 && ++chordQuiet > kBar * 2) chord = 0;   // they remember it a little while
    visChord = chord;
    if (alive)
    {
        if (! wasPlaying) touched = true;
        if (p.rules.river) { const float m = Village::riverAt (village.youY); if (std::abs (village.youX - m) < 0.09f) village.youX += village.youX <= m ? -0.002f : 0.002f; }   // the fire is on a bank, not in the water
        std::array<float, kFolk> size {};
        for (size_t i = 0; i < kFolk; ++i) size[i] = village.folk[i].size - 0.35f * std::clamp (1.f - village.folk[i].age / 0.16f, 0.f, 1.f);   // the young sing higher
        village.tick (p.rules, barTick, chord, [&] (const Act& a) { perform (a, a.who, size[a.who], a.kind); });
    }
    if (heardAt >= 0)
    {
        auto& t = throat[kMemory];
        if (heardSounding && heardNext > 0 && heardAt >= heard.note[(size_t) heardNext - 1].end()) { Due d; d.at = clock; t.push (d); heardSounding = false; }
        if (heardNext < heard.n && heardAt >= heard.note[(size_t) heardNext].at)
        {
            Act a {}; a.what = Act::NoteOn; a.note = heard.note[(size_t) heardNext]; a.step = a.note.step; a.vel = a.note.vel; a.first = heardNext == 0; a.middle = heard.middle();
            perform (a, kMemory, 0.5f, heardKind); heardSounding = true; ++heardNext;
        }
        visHearing = heardAt;
        if (++heardAt > heard.length && ! heardSounding) heardAt = -1;
    }
    else visHearing = -1;
}

void Engine::place (int who, float x, float y)
{
    auto& t = throat[(size_t) who];
    const float dx = (x - village.youX) * 1.9f, dy = y - village.youY, d = std::sqrt (dx * dx + dy * dy);
    const float near = 1.f / (1.f + 1.5f * d), pan = std::clamp (dx * 1.15f * p.width, -0.92f, 0.92f), ang = (pan + 1.f) * (float) kPi / 4.f;
    t.tL = near * std::cos (ang) * 1.2f; t.tR = near * std::sin (ang) * 1.2f;
    t.tSend = (0.25f + 0.75f * std::min (1.f, d)) * near * 1.3f;
    t.tLpc = (float) (1.0 - std::exp (-kTwoPi * std::min (0.45 * sr, 15000.0 * std::exp (-1.25 * d) + 700.0) / sr));
    if (! t.placed) { t.placed = true; t.gL = t.tL; t.gR = t.tR; t.send = t.tSend; t.lpc = t.tLpc; }
}

// ------------------------------------------------------------------ sound
void Engine::process (juce::AudioBuffer<float>& audio, juce::MidiBuffer& in, juce::MidiBuffer& out, const Clock& host, bool awake)
{
    juce::ScopedNoDenormals quietly;
    const int n = audio.getNumSamples();
    float* L = audio.getWritePointer (0); float* R = audio.getNumChannels() > 1 ? audio.getWritePointer (1) : nullptr;
    outBuf = &out; offsetNow = 0;
    if (arriving.load())
    {
        const juce::SpinLock::ScopedTryLockType l (lock);
        if (l.isLocked()) { silence (false); village = coming; moment = comingMoment; village.repair(); moment.repair(); arriving = false; touched = false; momentChanged = true; }
    }
    if (host.playing && ! wasPlaying)   // the song starts
    {
        if (p.again) { if (touched) moment = village; else { silence (false); village = moment; village.repair(); } momentChanged = true; }
        for (size_t i = 0; i < throat.size(); ++i) throat[i].voice.r.seed (100 + i);
        ear.seed (5); touched = false; ticking = false;
    }
    if (! host.playing && wasPlaying)   // and stops
    {
        silence (false); endPhrase(); ticking = false; chord = 0; free = host.ppq;
        if (p.again) { village = moment; village.repair(); touched = false; } else village.repair();
    }
    wasPlaying = host.playing;
    for (int left = fifo.getNumReady(); left > 0; --left)
    {
        int a, k, b, m; fifo.prepareToRead (1, a, k, b, m);
        const Command c = queue[(size_t) (k ? a : b)]; fifo.finishedRead (1);
        command (c);
    }

    const double bpm = std::clamp (host.bpm > 0 ? host.bpm : 120.0, 20.0, 400.0), perSample = bpm / 60.0 / sr;
    const bool alive = host.playing || awake;
    if (! alive && visAlive.load()) { silence (false); village.repair(); }
    visAlive = alive;
    double beat = host.playing ? host.ppq : free;
    if (! ticking || (host.playing && std::abs (host.ppq - lastPpq) > 0.02)) { ticking = true; lastTick = (long long) std::floor (beat * kTicks + 1e-6) - 1; }

    for (int i = 0; i < kFolk; ++i) { const auto& c = village.folk[(size_t) i]; if (c.alive()) place (i, c.x, c.y); else throat[(size_t) i].placed = false; }
    place (kYou, village.youX, village.youY); place (kMemory, village.youX, village.youY);
    auto it = in.begin(); const auto last = in.end();
    const float smooth = (float) (1.0 - std::exp (-1.0 / (0.03 * sr)));
    const float youGain = p.you * p.you * 1.3f;
    const double aim = std::clamp (0.75 / bpm * 60.0, 0.12, 1.5) * sr, bim = std::clamp (1.0 / bpm * 60.0, 0.15, 1.5) * sr;
    if (echoA <= 0) { echoA = aim; echoB = bim; }
    const float glueUp = (float) (1.0 - std::exp (-1.0 / (0.02 * sr))), glueDown = (float) (1.0 - std::exp (-1.0 / (0.25 * sr))), limBack = (float) (1.0 - std::exp (-1.0 / (0.12 * sr)));

    for (int i = 0; i < n; ++i)
    {
        offsetNow = i;
        while (it != last && (*it).samplePosition <= i) { midi ((*it).getMessage(), i); ++it; }
        const long long t = (long long) std::floor (beat * kTicks + 1e-6);
        if (t != lastTick)
        {
            const long long steps = std::clamp (t - lastTick, 1ll, 4ll);
            for (long long k = steps; --k >= 0;) tick (alive, (int) (((t - k) % kBar + kBar) % kBar), false);
            lastTick = t;
        }
        beat += perSample;

        float dryL = 0, dryR = 0, wet = 0, wetR = 0;
        bendNow += (bendTo - bendNow) * 0.002f;
        for (int v = 0; v < kVoices; ++v)
        {
            auto& th = throat[(size_t) v];
            while (th.count > 0 && th.due[(size_t) th.head].at <= clock)
            {
                const Due d = th.due[(size_t) th.head]; th.head = (th.head + 1) % (int) th.due.size(); --th.count;
                if (d.on)
                {
                    th.voice.noteOn (d.midi, d.vel, d.note, d.first, p.tone);
                    if (v < kFolk) { const int kind = village.folk[(size_t) v].kind; sendOut (th, d.midi, d.vel, p.midiOut == 2 ? 1 + kind : 1, i); visPitch[(size_t) v] = (float) d.midi; }
                }
                else { th.voice.noteOff(); stopOut (th, i); }
            }
            if (! th.voice.active()) continue;
            const float y = th.voice.process (p.tone, v == kYou ? bendNow : 0.0) * (v == kYou ? youGain : v == kMemory ? 0.9f : 1.f);
            th.gL += (th.tL - th.gL) * smooth; th.gR += (th.tR - th.gR) * smooth; th.send += (th.tSend - th.send) * smooth; th.lpc += (th.tLpc - th.lpc) * smooth;
            th.lp += (y - th.lp) * th.lpc;
            dryL += th.lp * th.gL; dryR += th.lp * th.gR;
            const float s = th.lp * th.send; wet += s * (0.5f + 0.5f * th.gL / (th.gL + th.gR + 1e-6f)); wetR += s * (0.5f + 0.5f * th.gR / (th.gL + th.gR + 1e-6f));
        }
        // the far side of the valley answers
        echoA += (aim - echoA) * 0.00004; echoB += (bim - echoB) * 0.00004;
        const float backL = echoL.read (echoA), backR = echoR.read (echoB);
        eL += (backL - eL) * 0.22f; eR += (backR - eR) * 0.22f;
        const float val = p.valley * p.valley;
        echoL.write (wet + eR * 0.42f); echoR.write (wetR + eL * 0.42f);
        // the hall
        float hL, hR; const float sp = p.space * p.space * 1.1f;
        hall.process (cutL.process (wet * 0.55f + eL * val * 0.5f), cutR.process (wetR * 0.55f + eR * val * 0.5f), hL, hR);
        float l = dryL * (1.f - 0.35f * p.space) + hL * sp + eL * val * 0.9f, r = dryR * (1.f - 0.35f * p.space) + hR * sp + eR * val * 0.9f;
        // the night: wind, and three crickets that keep time
        nightS += (p.night - nightS) * smooth;
        if (nightS > 0.001f)
        {
            const float w = ear.f() * 2.f - 1.f;
            if ((clock & 63) == 0) { if (ear.chance (0.002f)) windTo = ear.f (0.006f, 0.05f); windF += (windTo - windF) * 0.0006f; }
            windA += (w - windA) * windF; windB += (windA - windB) * windF; windC += (w - windC) * windF * 0.8f;
            float c = 0;
            for (int k = 0; k < 3; ++k)
            {
                const double at = beat * (k == 0 ? 4.0 : k == 1 ? 6.0 : 8.0) + k * 0.37, f = at - std::floor (at); const bool on = std::fmod (std::floor (at), k == 0 ? 8.0 : k == 1 ? 6.0 : 16.0) < (k == 2 ? 3 : 2) && f < 0.5;
                cricketEnv[k] += ((on ? 1.f : 0.f) - cricketEnv[k]) * 0.004f;
                cricket[k] += (4100.0 + 430.0 * k) / sr; cricket[k] -= std::floor (cricket[k]);
                c += cricketEnv[k] * (float) std::sin (kTwoPi * cricket[k]) * (k == 1 ? 0.7f : 1.f);
                l += c * 0.004f * nightS * (k == 0 ? 1.f : 0.4f); r += c * 0.004f * nightS * (k == 2 ? 1.f : 0.5f);
            }
            l += windB * 0.75f * nightS; r += (0.7f * windB + 0.3f * windC * 0.4f) * 0.75f * nightS;
        }
        // held together, and never too loud
        const float e = l * l + r * r; glue += (e - glue) * (e > glue ? glueUp : glueDown);
        const float over = std::sqrt (glue) * 2.6f, g = over > 1.f ? std::pow (over, -0.6f) : 1.f;
        vol += (p.volume * p.volume * 1.45f - vol) * smooth;
        l *= g * vol; r *= g * vol;
        const float peak = std::max (std::abs (l), std::abs (r)); limit += (1.f - limit) * limBack; if (peak * limit > 0.95f) limit = 0.95f / peak;
        L[i] = l * limit; if (R != nullptr) R[i] = r * limit;
        ++clock;
    }
    if (host.playing) lastPpq = beat; else free = beat;
    for (int c = 2; c < audio.getNumChannels(); ++c) audio.clear (c, 0, n);

    int singing = 0;
    for (int v = 0; v < kVoices; ++v) { const auto& th = throat[(size_t) v]; const bool on = th.voice.active(); visLoud[(size_t) v] = on ? th.voice.loudness() : 0.f; visMouth[(size_t) v] = on ? th.voice.mouthOpen() : 0.f; singing += on && v < kFolk; }
    visSinging = singing; visBarTick = barNow;
    untilShow -= n;
    if (untilShow <= 0 && ! arriving.load())
    {
        const juce::SpinLock::ScopedTryLockType tl (lock);
        if (tl.isLocked() && ! arriving.load()) { shown = village; if (momentChanged) { shownMoment = moment; momentChanged = false; } untilShow = (int) (sr / 40.0); }
    }
    outBuf = nullptr;
}
} // namespace hs
