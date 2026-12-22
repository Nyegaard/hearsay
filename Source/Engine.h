#pragma once
// Puts the village in the song: keeps time, listens to what you play, gives every creature its voice and its place.
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include "Voice.h"

namespace hs
{
constexpr int kYou = kFolk, kMemory = kFolk + 1, kVoices = kFolk + 2;   // your own voice, and one for hearing old tellings again

struct Params
{
    Rules rules;
    Tone tone;
    int key = 0, octave = 0;
    float space = 0.45f, valley = 0.2f, width = 0.8f, night = 0.f, you = 0.7f, volume = 0.8f;
    bool again = true;          // every time the song starts, the village starts from the moment you kept
    int midiOut = 0;            // 0 off, 1 all on one channel, 2 a channel for each kind
};

struct Command
{
    enum What : uint8_t { None, Move, Hush, Keep, SendAway, MoveYou, Found, KeepMoment, BackToMoment, Teach, Hear, StopHearing, Gather, Scatter } what = None;
    uint32_t id = 0; float x = 0, y = 0; uint64_t seed = 0; int kind = 0; Song song;
};

struct Clock { bool playing = false; double ppq = 0, bpm = 120; };

class Engine
{
public:
    Engine();
    void prepare (double sampleRate);
    void setParams (const Params& np) { p = np; }
    void process (juce::AudioBuffer<float>&, juce::MidiBuffer& in, juce::MidiBuffer& out, const Clock&, bool awake);

    // from the window's thread
    bool send (const Command&);
    void look (Village& now, Village* kept = nullptr) const { const juce::SpinLock::ScopedLockType l (lock); now = shown; if (kept != nullptr) *kept = shownMoment; }
    void restore (const Village& now, const Village& moment);

    std::array<std::atomic<float>, kVoices> visLoud {}, visMouth {}, visPitch {};
    std::atomic<int> visSinging { 0 }, visChord { 0 }, visBarTick { 0 }, visHearing { -1 };   // visHearing: ticks into the telling being played back
    std::atomic<bool> visAlive { false }, visListening { false };
    std::atomic<int> visCaught { 0 };        // notes of yours it has heard so far
    static double centreOf (int kind, float size);
    // the MIDI note a step is for this throat; the whole song stays in one octave
    int noteFor (int kind, float size, int step, int off, float middle) const;

private:
    struct Due { long long at = 0; bool on = false, first = false, gone = false; int midi = 60; float vel = 0.7f; Note note; };
    struct Throat
    {
        Voice voice;
        std::array<Due, 24> due {}; int head = 0, count = 0;
        int late = 0;                    // how far behind the beat this one sings, samples
        int out = -1, outChannel = 1;    // the MIDI note it has sent
        float gL = 0, gR = 0, send = 0, lp = 0, lpc = 1, tL = 0, tR = 0, tSend = 0, tLpc = 1;
        bool placed = false;
        void push (const Due& d) { if (count < (int) due.size()) due[(size_t) ((head + count++) % (int) due.size())] = d; }
    };
    void tick (bool alive, int barTick, bool hearing);
    void perform (const Act&, int who, float size, int kind);
    void command (const Command&);
    void midi (const juce::MidiMessage&, int offset);
    void place (int who, float x, float y);
    void silence (bool atOnce);
    void endPhrase();
    void sendOut (Throat&, int midi, float vel, int channel, int offset);
    void stopOut (Throat&, int offset);
    int tonic() const { return 60 + (p.key > 6 ? p.key - 12 : p.key); }

    Params p;
    double sr = 48000;
    Village village, moment;
    std::array<Throat, kVoices> throat;
    Rng ear;                               // for what isn't part of the village's life: syllables of yours, lateness
    long long clock = 0;                   // samples
    double free = 0, tickFrac = 0;         // beats while the host stands still
    long long lastTick = 0; bool ticking = false;
    bool wasPlaying = false, touched = false;
    double lastPpq = 0;
    // listening to you
    std::array<bool, 128> held {}; std::array<int, 128> order {}; int presses = 0, heldCount = 0, chordHeld = 0, chord = 0, chordQuiet = 0;
    Song caught; int caughtStart = 0, caughtNote = -1, quiet = 0, caughtTick = 0; bool catching = false;
    int64_t ticks = 0; int barNow = 0;
    int youNote = -1;
    // hearing a telling again
    Song heard; int heardAt = -1, heardNext = 0, heardKind = Singer; bool heardSounding = false;
    juce::MidiBuffer* outBuf = nullptr; int offsetNow = 0;
    // the place
    Hall hall; LowCut cutL, cutR;
    DelayLine echoL, echoR; double echoA = 0, echoB = 0; float eL = 0, eR = 0;
    float windA = 0, windB = 0, windC = 0, windF = 0.02f, windTo = 0.02f; double cricket[3] {}; float cricketEnv[3] {}; float nightS = 0;
    float glue = 0, limit = 1, vol = 0, bendTo = 0, bendNow = 0;
    // shared with the window
    mutable juce::SpinLock lock;
    Village shown, shownMoment, coming, comingMoment;
    std::atomic<bool> arriving { false };
    int untilShow = 0; bool momentChanged = true;
    juce::AbstractFifo fifo { 64 };
    std::array<Command, 64> queue;
};
} // namespace hs
