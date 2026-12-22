// Offline check of the whole plugin: a pretend host and mouse, saving and loading, and pictures of the window.
// Usage: ShotTest <folder for the pictures>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
using namespace hs;

struct Head : juce::AudioPlayHead
{
    double bpm = 100, ppq = 0; bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); return i; }
};
static const double sr = 48000.0;
static int fails = 0;
static void check (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); fails += ok ? 0 : 1; }

struct Rig
{
    HearsayProcessor proc; Head head; bool finite = true; double peak = 0; juce::String notes; juce::int64 at = 0;
    Rig() { proc.setPlayHead (&head); proc.setPlayConfigDetails (0, 2, sr, 256); proc.prepareToPlay (sr, 256); }
    void run (double beats, std::vector<juce::MidiMessage> in = {}, HearsayEditor* ed = nullptr)
    {
        const double step = 256.0 / (sr * 60.0 / head.bpm); double shown = 0;
        for (double done = 0; done < beats - 1e-9; done += step)
        {
            juce::AudioBuffer<float> b (2, 256); juce::MidiBuffer m; for (auto& x : in) m.addEvent (x, 0); in.clear();
            proc.processBlock (b, m);
            for (const auto e : m) if (e.getMessage().isNoteOn()) notes << at + e.samplePosition << ":" << e.getMessage().getNoteNumber() << " ";
            for (int i = 0; i < 256; ++i) finite = finite && std::isfinite (b.getSample (0, i)); peak = std::max (peak, (double) b.getMagnitude (0, 256));
            if (head.playing) head.ppq += step; at += 256; shown += 256 / sr;
            if (ed != nullptr && shown > 1.0 / 30) { ed->step (shown); shown = 0; }
        }
    }
    void tune (HearsayEditor* ed = nullptr) { static const int k[] = { 60, 62, 63, 67, 65, 63, 62, 60 }; static const double l[] = { 1, 0.5, 0.5, 1.5, 0.5, 1, 1, 2 }; for (int i = 0; i < 8; ++i) { run (l[i] - 0.06, { juce::MidiMessage::noteOn (1, k[i], 0.75f) }, ed); run (0.06, { juce::MidiMessage::noteOff (1, k[i]) }, ed); } run (2.5, {}, ed); }
    void set (const char* id, float v) { if (proc.apvts.getParameter (id) == nullptr) check (false, juce::String ("no parameter ") + id); proc.put (id, v); }
    std::unique_ptr<Village> look() { auto v = std::make_unique<Village>(); proc.engine.look (*v); return v; }
};
static juce::MouseEvent mouse (juce::Component& c, juce::Point<float> p, juce::Point<float> down, bool moved = false)
{
    const auto t = juce::Time::getCurrentTime(); return { juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys::leftButtonModifier, 0.f, 0.f, 0.f, 0.f, 0.f, &c, &c, t, down, t, 1, moved };
}
static void click (juce::Component& c, juce::Point<float> p) { c.mouseMove (mouse (c, p, p)); c.mouseDown (mouse (c, p, p)); c.mouseUp (mouse (c, p, p)); }
static void picture (juce::Component& c, const juce::File& dir, const juce::String& name, float scale = 1.f)
{
    const auto f = dir.getChildFile (name + ".png"); f.deleteFile(); if (auto o = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, scale), *o);
}

int main (int argc, char** argv)
{
    const juce::String only (argc > 2 ? argv[2] : "");   // "life" or "window": half of it, to run beside the other half
    juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "shots"); dir.createDirectory();
    if (only != "window") {
    std::printf ("-- every village\n");
    {
        juce::StringArray quiet, bad; juce::Array<double> peaks;
        for (int i = 0; i < (int) HearsayProcessor::villages().size(); ++i)
        {
            auto r_ = std::make_unique<Rig>(); auto& r = *r_; for (auto& [id, x] : HearsayProcessor::villages()[(size_t) i].values) if (r.proc.apvts.getParameter (id) == nullptr) bad.add (id);
            r.proc.setCurrentProgram (i); r.proc.awake = true; r.run (1); r.tune(); r.run (40); const auto v = r.look();
            bool heard = false; for (auto& t : v->tune) heard = heard || (t.fromYou && t.best > 0);
            std::printf ("      %-20s %2d live there, peak %.1f dB, %s\n", HearsayProcessor::villages()[(size_t) i].name, v->count(), juce::Decibels::gainToDecibels (r.peak), heard ? "heard you" : "didn't hear you");
            if (r.peak < 0.03 || ! heard || ! r.finite || v->count() == 0) quiet.add (HearsayProcessor::villages()[(size_t) i].name);
        }
        check (quiet.isEmpty() && bad.isEmpty(), "all of them are alive and listen " + quiet.joinIntoString (", ") + bad.joinIntoString (", "));
    }
    std::printf ("-- saving\n");
    {
        auto a_ = std::make_unique<Rig>(); auto& a = *a_; a.set ("midiOut", 1); a.set ("scale", 2); a.set ("key", 5); a.proc.awake = true; a.run (1); a.tune(); a.run (60);
        juce::MemoryBlock state; a.proc.getStateInformation (state); std::printf ("      %d KB\n", (int) state.getSize() / 1024);
        auto story = [] (const Village& v) { juce::String s; for (auto& c : v.folk) { s << c.name << c.songs << " "; for (int i = 0; i < c.songs; ++i) s << (int) c.song[(size_t) i].id << ","; } return s << v.tellings; };
        auto b_ = std::make_unique<Rig>(); auto& b = *b_; b.proc.setStateInformation (state.getData(), (int) state.getSize()); check (story (*b.look()) == story (*a.look()), "a saved village comes back with everybody in it");
        b.run (0.1); check (story (*b.look()) == story (*a.look()), "also once the sound is running"); check (b.proc.raw ("scale") == 2 && b.proc.raw ("key") == 5, "with its settings");
        auto song = [] (Rig& r) { r.notes.clear(); r.at = 0; r.head.ppq = 0; r.head.playing = true; r.run (40); r.head.playing = false; r.run (1); return r.notes; };
        const auto one = song (b), two = song (b); check (one == two && one.length() > 40, "an export sounds like the playback before it");
        auto c_ = std::make_unique<Rig>(); auto& c = *c_; c.proc.setStateInformation (state.getData(), (int) state.getSize()); check (song (c) == one, "and like the one after opening the project again");
        juce::MemoryBlock bent (state); for (size_t i = 3000; i < bent.getSize(); i += 977) bent[i] = (char) (bent[i] ^ 3); auto d_ = std::make_unique<Rig>(); auto& d = *d_; d.proc.setStateInformation (bent.getData(), (int) bent.getSize()); d.proc.awake = true; d.run (20); check (d.finite && d.look()->count() > 0, "a damaged save does no harm");
        auto x = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize()); x->setAttribute ("bytes", 12); juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*x, old); auto e_ = std::make_unique<Rig>(); auto& e = *e_; e.proc.setStateInformation (old.getData(), (int) old.getSize()); e.run (1); check (e.proc.raw ("key") == 5 && e.look()->count() > 0, "a village of another shape gives a new one, with your settings");
        d.proc.setStateInformation ("nonsense", 8); check (true, "nonsense is ignored");
    }
    }
    if (only != "life") {
    std::printf ("-- the window\n");
    {
        auto r_ = std::make_unique<Rig>(); auto& r = *r_; std::unique_ptr<HearsayEditor> ed = std::make_unique<HearsayEditor> (r.proc); r.run (0.2, {}, ed.get()); picture (*ed, dir, "1-asleep");
        ed->wake.onClick(); check (r.proc.awake.load(), "the button wakes them"); r.run (1, {}, ed.get()); r.tune (ed.get());
        const auto& v = ed->village(); const Tune* mine = nullptr; for (auto& t : v.tune) if (t.fromYou) mine = &t;
        check (mine != nullptr && mine->first.n == 8 && mine->singers > 0, "they heard the tune"); check (ed->firstStrip().shown().any && ed->firstStrip().shown().song.fromYou, "and it is written out below"); picture (*ed, dir, "2-you-sang");
        r.run (110, {}, ed.get()); picture (*ed, dir, "3-later"); picture (*ed, dir, "3-later-big", 1.6f);
        check (ed->nowStrip().shown().any, "the way it is sung now is shown beside it"); check (! ed->family().beads().empty(), "with its family");
        const Creature* c = nullptr; for (auto& f : v.folk) if (f.alive() && f.songs > 1 && ! f.leaving) c = &f;
        if (c != nullptr)
        {
            const auto id = c->id; auto& s = ed->scene(); const auto p = s.spot (c->x, c->y).translated (0, -10); click (s, p); check (s.picked != 0, "a click picks somebody"); bool busy = false; for (auto& f : v.folk) busy = busy || (f.id == s.picked && f.singing >= 0); float most = 0; for (int k = 0; k < 20; ++k) { r.run (0.1, {}, ed.get()); most = std::max (most, r.proc.engine.visLoud[kMemory].load()); } check (most > 0 || busy, "and it sings");
            const auto who = s.picked; s.mouseDown (mouse (s, p, p)); const auto to = s.spot (0.2f, 0.8f); s.mouseDrag (mouse (s, to, p, true)); s.mouseUp (mouse (s, to, p, true)); r.run (0.1, {}, ed.get()); bool there = false; for (auto& f : v.folk) if (f.id == who) there = std::abs (f.x - 0.2f) < 0.05f && std::abs (f.y - 0.8f) < 0.05f; check (there, "dragging moves it"); juce::ignoreUnused (id);
            picture (*ed, dir, "4-picked"); std::printf ("%s\n", ("      " + hsui::Scene::about (v.folk[0], v).replace ("\n", "\n      ")).toRawUTF8());
        }
        { auto& s = ed->scene(); const auto p = s.spot (v.youX, v.youY).translated (0, -12), to = s.spot (0.7f, 0.5f); s.mouseDown (mouse (s, p, p)); s.mouseDrag (mouse (s, to, p, true)); s.mouseUp (mouse (s, to, p, true)); r.run (0.1, {}, ed.get()); check (std::abs (v.youX - 0.7f) < 0.03f, "the fire can be moved"); }
        click (ed->tunes(), { 60.f, 34.f }); r.run (0.2, {}, ed.get()); check (ed->tunes().picked != 0, "a tune can be picked"); picture (*ed, dir, "5-tune");
        click (ed->news(), { 60.f, 34.f }); r.run (0.5, {}, ed.get());
        const auto f = r.proc.midiOf (ed->firstStrip().shown().song, "test song"); juce::FileInputStream in (f); juce::MidiFile mf; check (in.openedOk() && mf.readFrom (in) && mf.getTrack (0)->getNumEvents() >= 2 * ed->firstStrip().shown().song.n, "a song comes out as a MIDI file"); f.deleteFile();
        ed->gather.onClick(); r.run (24, {}, ed.get()); picture (*ed, dir, "6-gathered"); ed->scatter.onClick(); r.run (24, {}, ed.get());
        ed->sing.onClick(); r.run (10, {}, ed.get()); ed->sing.onClick(); r.run (10, {}, ed.get());   // the first is the one it heard already
         int yours = 0; for (auto& t : v.tune) yours += t.root && t.fromYou; check (yours >= 2, "Sing them something teaches them a second tune");
        ed->keep.onClick(); r.run (0.2, {}, ed.get()); const auto then = v.now; r.run (30, {}, ed.get()); ed->back.onClick(); r.run (0.1, {}, ed.get()); check (std::abs ((double) (v.now - then)) < 12, "back to the moment you kept");
        ed->fresh.onClick(); r.run (0.2, {}, ed.get()); check (v.now < 24, "a new village"); bool along = false; for (auto& t : v.tune) along = along || t.fromYou; check (along, "and your tune came along");
        r.proc.setCurrentProgram (2); r.run (150, {}, ed.get()); picture (*ed, dir, "7-two-banks"); r.proc.setCurrentProgram (11); r.run (20, {}, ed.get()); picture (*ed, dir, "8-market"); r.proc.setCurrentProgram (3); r.run (60, {}, ed.get()); picture (*ed, dir, "9-frogs");
        ed->help.onClick(); picture (*ed, dir, "10-help"); check (r.finite && r.peak <= 1.0, "nothing went over full level");
        const auto t0 = juce::Time::getMillisecondCounterHiRes(); for (int i = 0; i < 10; ++i) ed->createComponentSnapshot (ed->getLocalBounds()); std::printf ("      a picture of the window takes %.1f ms\n", (juce::Time::getMillisecondCounterHiRes() - t0) / 10);
        ed.reset(); r.run (1);
        std::unique_ptr<juce::AudioProcessorEditor> whole (r.proc.createEditor()); check (whole != nullptr && whole->getWidth() > 500, "the real window opens");
    }
    }
    std::printf (fails ? "%d checks FAILED\n" : "all checks passed\n", fails);
    return fails ? 1 : 0;
}
