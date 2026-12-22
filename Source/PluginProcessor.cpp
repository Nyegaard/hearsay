#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace hs;

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    using Text = std::function<juce::String (float, int)>;
    auto add = [&l] (const char* id, const char* name, float lo, float hi, float def, float centre, Text text)
    {
        juce::NormalisableRange<float> r (lo, hi); if (centre > 0) r.setSkewForCentre (centre);
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def, juce::AudioParameterFloatAttributes().withStringFromValueFunction (std::move (text))));
    };
    auto pc = [&add] (const char* id, const char* name, float def) { add (id, name, 0, 1, def, 0, [] (float v, int) { return juce::String (juce::roundToInt (v * 100)) + "%"; }); };
    auto pick = [&l] (const char* id, const char* name, juce::StringArray items, int def) { l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def)); };
    auto flag = [&l] (const char* id, const char* name, bool def) { l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); };

    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "folk", 1 }, "Villagers", 1, kFolk, 12));
    pc ("memory", "Memory", 0.6f); pc ("talk", "Talkative", 0.5f); pc ("manners", "Manners", 0.6f); pc ("together", "Together", 0.5f); pc ("reach", "Hearing", 0.45f);
    add ("life", "Lifetime", 4, 260, 96, 60, [] (float v, int) { return v > 256 ? juce::String ("For ever") : juce::String (juce::roundToInt (v)) + " bars"; });
    pick ("speed", "Song speed", { "Half", "Normal", "Double" }, 1);
    flag ("river", "River", false);
    for (int k = 0; k < kKinds; ++k) { static const char* ids[] = { "who1", "who2", "who3", "who4", "who5", "who6" }; add (ids[k], (juce::String (kKindName[k]) + "s").toRawUTF8(), 0, 1, 1, 0, [] (float v, int) { return v <= 0.001f ? juce::String ("none") : juce::String (juce::roundToInt (v * 100)) + "%"; }); }
    pick ("key", "Key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
    juce::StringArray scales; for (auto& s : kScale) scales.add (s.name);
    pick ("scale", "Scale", scales, 1);
    pc ("obey", "Follow chords", 0.7f);
    pc ("breath", "Breath", 0.4f); pc ("vibrato", "Vibrato", 0.5f); pc ("glide", "Glide", 0.4f); pc ("bright", "Bright", 0.55f); pc ("human", "Unsteady", 0.4f);
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "octave", 1 }, "Octave", -2, 2, 0));
    pc ("space", "Space", 0.45f); pc ("valley", "Echo", 0.2f); pc ("width", "Width", 0.8f); pc ("night", "Night", 0.f); pc ("you", "Your voice", 0.7f); pc ("volume", "Volume", 0.8f);
    flag ("again", "Same every time", true);
    pick ("midiOut", "MIDI out", { "Off", "All together", "A channel per kind" }, 0);
    return l;
}

const std::vector<VillagePreset>& HearsayProcessor::villages()
{
    static const std::vector<VillagePreset> v = {
        { "The Village", "A bit of everything", 7, {} },
        { "Choir Practice", "They remember well and come in together", 12, { { "memory", 0.92f }, { "together", 0.95f }, { "manners", 0.95f }, { "who3", 0.f }, { "who4", 0.4f }, { "who5", 0.f }, { "who6", 0.2f }, { "folk", 16.f }, { "space", 0.65f }, { "human", 0.3f } } },
        { "Two Banks", "A river runs through it: in time, each side sings its own way", 23, { { "river", 1.f }, { "folk", 20.f }, { "memory", 0.45f }, { "reach", 0.6f }, { "life", 64.f }, { "width", 1.f }, { "manners", 0.7f } } },
        { "Frog Pond", "Low, wet and sociable", 31, { { "who1", 0.3f }, { "who2", 0.f }, { "who3", 0.15f }, { "who4", 1.f }, { "who5", 0.25f }, { "who6", 0.f }, { "talk", 0.8f }, { "manners", 0.75f }, { "folk", 14.f }, { "scale", 8.f }, { "night", 0.35f }, { "space", 0.35f }, { "valley", 0.35f } } },
        { "Monks in the Fog", "Humming, slowly, all at once", 44, { { "who1", 1.f }, { "who2", 0.25f }, { "who3", 0.f }, { "who4", 0.2f }, { "who5", 0.f }, { "who6", 0.f }, { "speed", 0.f }, { "together", 1.f }, { "memory", 0.8f }, { "space", 0.85f }, { "scale", 2.f }, { "octave", -1.f }, { "folk", 12.f }, { "breath", 0.6f }, { "glide", 0.7f } } },
        { "Dawn", "Whistlers, all of them with something to say", 52, { { "who1", 0.f }, { "who2", 0.1f }, { "who3", 1.f }, { "who4", 0.f }, { "who5", 0.35f }, { "who6", 0.f }, { "speed", 2.f }, { "talk", 0.85f }, { "manners", 0.25f }, { "together", 0.15f }, { "folk", 18.f }, { "scale", 7.f }, { "valley", 0.4f }, { "space", 0.55f }, { "life", 40.f } } },
        { "Glass Garden", "Small bells that copy each other", 61, { { "who1", 0.f }, { "who2", 0.f }, { "who3", 0.15f }, { "who4", 0.f }, { "who5", 1.f }, { "who6", 0.f }, { "talk", 0.7f }, { "manners", 0.5f }, { "scale", 9.f }, { "space", 0.75f }, { "valley", 0.5f }, { "folk", 14.f }, { "together", 0.45f } } },
        { "Bad Telephone", "Nobody remembers anything, and they don't live long", 73, { { "memory", 0.08f }, { "life", 14.f }, { "talk", 0.9f }, { "folk", 16.f }, { "reach", 0.4f }, { "manners", 0.5f } } },
        { "Reeds by the Water", "Nasal, winding, a round now and then", 85, { { "who1", 0.35f }, { "who2", 0.1f }, { "who3", 0.f }, { "who4", 0.15f }, { "who5", 0.f }, { "who6", 1.f }, { "scale", 6.f }, { "glide", 0.75f }, { "vibrato", 0.7f }, { "together", 0.7f }, { "manners", 0.85f }, { "folk", 9.f }, { "space", 0.55f } } },
        { "Family of Four", "Few, close, and they don't grow old", 97, { { "folk", 4.f }, { "life", 260.f }, { "memory", 0.75f }, { "together", 0.75f }, { "manners", 0.8f }, { "reach", 0.8f }, { "space", 0.35f }, { "talk", 0.6f } } },
        { "The Last One", "One creature with nobody to sing to. Except you", 104, { { "folk", 1.f }, { "life", 260.f }, { "who1", 0.f }, { "who3", 0.f }, { "who4", 0.f }, { "who5", 0.f }, { "who6", 0.f }, { "space", 0.8f }, { "valley", 0.6f }, { "night", 0.25f }, { "talk", 0.4f }, { "memory", 0.8f }, { "reach", 1.f } } },
        { "Market Day", "Everybody, at once, about everything", 118, { { "folk", 24.f }, { "manners", 0.f }, { "talk", 1.f }, { "together", 0.25f }, { "reach", 0.35f }, { "memory", 0.5f }, { "space", 0.3f } } },
    };
    return v;
}

HearsayProcessor::HearsayProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)), apvts (*this, nullptr, "HEARSAY", layout())
{
    if (wrapperType == wrapperType_Standalone) awake = true;   // there is no song to wait for
}

void HearsayProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumPrograms())) return;
    program = i; userVillage.clear();
    const auto& v = villages()[(size_t) i];
    for (auto* base : getParameters())
    {
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (base); if (p == nullptr) continue;
        const auto id = p->getParameterID();
        if (id == "key" || id == "volume" || id == "again" || id == "midiOut" || id == "you") continue;   // these belong to your song
        float to = p->getDefaultValue();
        for (auto& [name, x] : v.values) if (id == name) to = p->convertTo0to1 (x);
        if (std::abs (p->getValue() - to) > 1e-6f) p->setValueNotifyingHost (to);
    }
    Command c; c.what = Command::Found; c.seed = v.seed; c.x = 1; tell (c);
}

void HearsayProcessor::newVillage() { Command c; c.what = Command::Found; c.seed = (uint64_t) random.nextInt64(); c.x = 1; tell (c); }

void HearsayProcessor::hear (const Song& s, int kind, float size) { Command c; c.what = Command::Hear; c.song = s; c.kind = kind; c.x = size; tell (c); }

void HearsayProcessor::singThemSomething()
{
    // at, length (ticks), step of the scale: short tunes with something in them worth getting wrong
    static const std::vector<std::vector<std::array<int, 3>>> tunes = {
        { { 0, 24, 0 }, { 24, 12, 1 }, { 36, 12, 2 }, { 48, 36, 4 }, { 84, 12, 3 }, { 96, 24, 2 }, { 120, 24, 1 }, { 144, 48, 0 } },
        { { 0, 36, 4 }, { 36, 12, 5 }, { 48, 24, 4 }, { 72, 24, 2 }, { 96, 36, 1 }, { 132, 12, 2 }, { 144, 48, 0 } },
        { { 0, 12, 0 }, { 12, 12, 2 }, { 24, 24, 4 }, { 48, 12, 7 }, { 60, 36, 4 }, { 96, 12, 5 }, { 108, 12, 4 }, { 120, 24, 2 }, { 144, 40, 1 } },
        { { 0, 24, 2 }, { 24, 24, 2 }, { 48, 24, 3 }, { 72, 24, 4 }, { 96, 48, 0 }, { 144, 24, -1 }, { 168, 24, 0 } },
        { { 0, 18, 7 }, { 18, 6, 6 }, { 24, 24, 4 }, { 48, 18, 5 }, { 66, 6, 4 }, { 72, 24, 2 }, { 96, 24, 3 }, { 120, 24, 1 }, { 144, 48, 0 } },
    };
    const auto& t = tunes[(size_t) (tunesSung++ % (int) tunes.size())];
    Song s;
    for (auto& n : t) { Note x; x.at = (int16_t) n[0]; x.len = (int16_t) n[1]; x.step = (int8_t) n[2]; x.vel = n[0] % kTicks == 0 ? 100 : 80; x.vowel = (uint8_t) random.nextInt (kVowels); x.cons = (uint8_t) random.nextInt (kConsonants); s.add (x); }
    s.tidy();
    hear (s, Singer);
    Command c; c.what = Command::Teach; c.song = s; tell (c);
}

juce::File HearsayProcessor::midiOf (const Song& s, const juce::String& name) const
{
    juce::MidiMessageSequence q; const int scale = (int) raw ("scale"), key = (int) raw ("key"); constexpr int per = 40;   // 960 to the beat
    const int base = 60 + (key > 6 ? key - 12 : key);
    for (int i = 0; i < s.n; ++i)
    {
        const auto& n = s.note[(size_t) i]; const int m = juce::jlimit (0, 127, base + semis (scale, n.step) + n.off);
        auto on = juce::MidiMessage::noteOn (1, m, (juce::uint8) n.vel), off = juce::MidiMessage::noteOff (1, m);
        on.setTimeStamp (n.at * per); off.setTimeStamp (n.end() * per); q.addEvent (on); q.addEvent (off);
    }
    q.updateMatchedPairs();
    auto end = juce::MidiMessage::endOfTrack(); end.setTimeStamp (s.length * per); q.addEvent (end);
    juce::MidiFile f; f.setTicksPerQuarterNote (kTicks * per); f.addTrack (q);
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Hearsay"); dir.createDirectory();
    const auto file = dir.getChildFile (juce::File::createLegalFileName (name) + ".mid"); file.deleteFile();
    if (auto o = file.createOutputStream()) f.writeTo (*o);
    return file;
}

Params HearsayProcessor::read() const
{
    Params p; auto& r = p.rules;
    r.folk = (int) raw ("folk"); r.memory = raw ("memory"); r.talk = raw ("talk"); r.manners = raw ("manners"); r.together = raw ("together"); r.reach = raw ("reach");
    r.life = raw ("life") > 256 ? 0.f : raw ("life"); r.scale = (int) raw ("scale"); r.obey = raw ("obey"); r.river = raw ("river") > 0.5f;
    r.speed = raw ("speed") < 0.5f ? 0.5f : raw ("speed") > 1.5f ? 2.f : 1.f;
    r.who = { raw ("who1"), raw ("who2"), raw ("who3"), raw ("who4"), raw ("who5"), raw ("who6") };
    p.tone = { raw ("breath"), raw ("vibrato"), raw ("glide"), raw ("bright"), raw ("human") };
    p.key = (int) raw ("key"); p.octave = (int) raw ("octave"); p.space = raw ("space"); p.valley = raw ("valley"); p.width = raw ("width"); p.night = raw ("night");
    p.you = raw ("you"); p.volume = raw ("volume"); p.again = raw ("again") > 0.5f; p.midiOut = (int) raw ("midiOut");
    return p;
}

void HearsayProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    audio.clear();
    if (audio.getNumChannels() == 0 || audio.getNumSamples() == 0) return;
    keys.processNextMidiBuffer (midi, 0, audio.getNumSamples(), true);
    Clock c; c.ppq = 0; c.bpm = bpm.load();
    if (auto* h = getPlayHead())
        if (const auto pos = h->getPosition())
        {
            if (const auto b = pos->getBpm()) c.bpm = *b;
            if (const auto q = pos->getPpqPosition()) { c.ppq = *q; c.playing = pos->getIsPlaying(); }
        }
    bpm = c.bpm; hostPlaying = c.playing;
    engine.setParams (read());
    sung.clear();
    engine.process (audio, midi, sung, c, awake.load() && ! isNonRealtime());
    midi.swapWith (sung);
}

// ------------------------------------------------------------------ saving a village
static constexpr int kShape = 1;   // goes up when the layout of Village changes

static juce::String pack (const Village& v)
{
    juce::MemoryOutputStream raw;
    { juce::GZIPCompressorOutputStream z (raw, 6); z.write (&v, sizeof (Village)); }
    return raw.getMemoryBlock().toBase64Encoding();
}
static uint32_t sum (const Village& v) { const auto* b = reinterpret_cast<const uint8_t*> (&v); uint32_t h = 2166136261u; for (size_t i = 0; i < sizeof (Village); ++i) h = (h ^ b[i]) * 16777619u; return h; }
static bool unpack (const juce::String& text, juce::String check, Village& v)
{
    juce::MemoryBlock b; if (text.isEmpty() || ! b.fromBase64Encoding (text)) return false;
    juce::MemoryInputStream in (b, false); juce::GZIPDecompressorInputStream z (in);
    auto w = std::make_unique<Village>(); juce::HeapBlock<char> bytes (sizeof (Village)); size_t got = 0;
    while (got < sizeof (Village)) { const int n = z.read (bytes + got, (int) (sizeof (Village) - got)); if (n <= 0) break; got += (size_t) n; }
    if (got != sizeof (Village)) return false;
    std::memcpy (w.get(), bytes, sizeof (Village));
    if (juce::String ((juce::int64) sum (*w)) != check) return false;   // damaged: a new village is better than half a one
    v = *w; v.repair();
    return true;
}

void HearsayProcessor::getStateInformation (juce::MemoryBlock& out)
{
    auto now = std::make_unique<Village>(), kept = std::make_unique<Village>();
    engine.look (*now, kept.get());
    auto x = apvts.copyState().createXml(); if (x == nullptr) return;
    x->setAttribute ("program", program); x->setAttribute ("userVillage", userVillage);
    x->setAttribute ("shape", kShape); x->setAttribute ("bytes", (int) sizeof (Village));
    x->setAttribute ("village", pack (*now)); x->setAttribute ("villageSum", juce::String ((juce::int64) sum (*now)));
    x->setAttribute ("moment", pack (*kept)); x->setAttribute ("momentSum", juce::String ((juce::int64) sum (*kept)));
    copyXmlToBinary (*x, out);
}

void HearsayProcessor::setStateInformation (const void* data, int size)
{
    const auto x = getXmlFromBinary (data, size);
    if (x == nullptr || ! x->hasTagName (apvts.state.getType())) return;
    apvts.replaceState (juce::ValueTree::fromXml (*x));
    program = juce::jlimit (0, getNumPrograms() - 1, x->getIntAttribute ("program")); userVillage = x->getStringAttribute ("userVillage");
    auto now = std::make_unique<Village>(), kept = std::make_unique<Village>();
    const bool fits = x->getIntAttribute ("shape") == kShape && x->getIntAttribute ("bytes") == (int) sizeof (Village);
    if (fits && unpack (x->getStringAttribute ("village"), x->getStringAttribute ("villageSum"), *now))
    {
        if (! unpack (x->getStringAttribute ("moment"), x->getStringAttribute ("momentSum"), *kept)) *kept = *now;
        engine.restore (*now, *kept);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HearsayProcessor(); }
juce::AudioProcessorEditor* HearsayProcessor::createEditor() { return new fam::ScaledEditor<HearsayEditor> (*this, "Hearsay"); }
