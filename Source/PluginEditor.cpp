#include "PluginEditor.h"

using namespace hs;
using namespace hsui;

struct HearsayEditor::Help : juce::Component
{
    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::night.withAlpha (0.86f)); const auto b = getLocalBounds().withSizeKeepingCentre (720, 490); g.setColour (col::panel); g.fillRoundedRectangle (b.toFloat(), 14.f); g.setColour (col::fire.withAlpha (0.6f)); g.drawRoundedRectangle (b.toFloat(), 14.f, 1.2f);
        juce::AttributedString t; t.setLineSpacing (3.f); auto head = [&t] (const char* s) { t.append (juce::String (s) + "\n", written (18.f, false), col::fire); }; auto say = [&t] (const char* s) { t.append (juce::String (s) + "\n\n", plain (14.5f), col::text); };
        head ("Play them a tune, and leave them to it");
        say ("Wake them (or press play in your song), then play a short melody. When you pause, whoever sits near the fire has heard it. They sing it to each other, and every one of them remembers it a little wrong.");
        head ("Nobody composes anything");
        say ("Notes get forgotten, jumps get smoothed out, endings get repeated, words get misheard. The villagers grow old, have children and die, and so do songs. What you hear after fifty bars is what is left of what you played.");
        head ("What you can touch");
        say ("Click a villager to hear its song, drag it to move it, right-click to hush it or keep it for ever. Drag the fire: that is where you sit, and where you listen from. A villager on the far side of a river hears nothing from this side.");
        say ("Play a tune again and those who hear it get it right again. Hold three notes or more and they bend their songs to your chord.");
        head ("Getting the songs out");
        say ("Drag either song strip into your playlist as MIDI, or turn on MIDI out and let the village play your other instruments. With Same every time on, your song always starts from the moment you kept, so an export sounds like what you heard.");
        t.append ("Click anywhere to go back", written (13.f), col::muted); t.draw (g, b.reduced (34, 26).toFloat());
    }
    void mouseDown (const juce::MouseEvent&) override { setVisible (false); }
};

HearsayEditor::HearsayEditor (HearsayProcessor& p) : proc (p), v (std::make_unique<Village>()), keyboard (p.keys, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&look); proc.engine.look (*v);
    land = std::make_unique<Scene> (proc, *v); tuneList = std::make_unique<TuneList> (*v); newsLog = std::make_unique<NewsLog> (*v);
    before = std::make_unique<Strip> (proc); after = std::make_unique<Strip> (proc); lineage = std::make_unique<Lineage> (*v);
    for (auto* c : std::initializer_list<juce::Component*> { land.get(), tuneList.get(), newsLog.get(), before.get(), after.get(), lineage.get(), &wake, &sing, &fresh, &keep, &back, &gather, &scatter, &help, &presetBox, &keyboard }) addAndMakeVisible (c);
    before->setTooltip ("The song as it was sung the first time. Click to hear it, drag it into your song as MIDI"); after->setTooltip ("The same song as it is sung now. White edges: not in the first one. Click to hear it, drag it into your song as MIDI");

    land->onPick = [this] (uint32_t id) { telling = 0; if (id != 0) { tune = 0; tuneList->picked = 0; } lastShown = 0; choose(); };
    tuneList->onPick = [this] (uint32_t root) { tune = root; telling = 0; land->picked = 0; lastShown = 0; choose(); };
    newsLog->onTelling = lineage->onTelling = [this] (uint32_t id) { tellingPicked (id); };
    before->onHear = [this] { hearing = before->shown().song.id; }; after->onHear = [this] { hearing = after->shown().song.id; };

    wake.setTooltip ("Let them live while your song stands still. When your song plays, they are always awake"); wake.onClick = [this] { proc.awake = ! proc.awake.load(); };
    sing.setTooltip ("No keyboard at hand? This sings them one of five short tunes"); sing.onClick = [this] { if (! proc.hostPlaying) proc.awake = true; proc.singThemSomething(); telling = 0; tune = 0; tuneList->picked = 0; land->picked = 0; };
    fresh.setTooltip ("Other people, with other calls. The last tune you played them comes along"); fresh.onClick = [this] { proc.newVillage(); telling = tune = 0; tuneList->picked = 0; land->picked = 0; };
    keep.setTooltip ("Remember the village exactly as it is now. With Same every time on, your song starts from here"); keep.onClick = [this] { proc.tell (Command::KeepMoment); };
    back.setTooltip ("Everybody back to the moment you kept"); back.onClick = [this] { proc.tell (Command::BackToMoment); };
    gather.setTooltip ("Come to the fire: close together, everybody hears everybody"); gather.onClick = [this] { proc.tell (Command::Gather); };
    scatter.setTooltip ("Spread out: small groups, each with their own version"); scatter.onClick = [this] { proc.tell (Command::Scatter); };
    help.setTooltip ("How it works"); help.onClick = [this] { helpPage->setVisible (true); helpPage->toFront (false); };

    keyboard.setAvailableRange (36, 96); keyboard.setScrollButtonsVisible (false); keyboard.setOctaveForMiddleC (5);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd9d5ca)); keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, col::panel); keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, col::fire.withAlpha (0.8f)); keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, col::fire.withAlpha (0.25f)); keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);

    // ---- the knobs, in four groups
    constexpr int top = 700, kw = 50, kh = 64; int x = 12;
    auto put = [this] (juce::Component* c, juce::Rectangle<int> r) { controls.add (c); addAndMakeVisible (c); places.push_back ({ c, r }); };
    auto knob = [&] (const char* id, const char* label, const char* tip) { put (new Knob (proc, id, label, tip), { x, top, kw, kh }); x += kw; };
    auto open = [&] (const char* name) { groups.push_back ({ name, { x, top - 20, 0, 0 } }); x += 8; };
    auto close = [&] { groups.back().area = groups.back().area.withRight (x + 6).withBottom (top + kh + 4); x += 14; };
    open ("THE VILLAGE"); knob ("folk", "Villagers", "How many the village has room for"); knob ("life", "Lifetime", "How long they live. At the top they never grow old"); knob ("reach", "Hearing", "How far a song carries. Low: small groups who drift apart");
    for (int k = 0; k < kKinds; ++k) { static const char* ids[] = { "who1", "who2", "who3", "who4", "who5", "who6" }; put (new Bar (proc, ids[k], k), { x + 2 + k * 34, top, 30, kh }); } x += kKinds * 34 + 4; close();
    open ("HOW THEY TALK"); knob ("memory", "Memory", "How well they remember. At the top songs never change; at the bottom nothing survives two tellings"); knob ("talk", "Talkative", "How often they sing"); knob ("manners", "Manners", "Low: everybody at once. High: one at a time, waiting their turn"); knob ("together", "Together", "Low: whenever they like. High: on the bar, joining in with each other and singing rounds"); knob ("obey", "Follow", "How much they bend their songs to a chord you hold"); close();
    open ("VOICES"); knob ("breath", "Breath", "Air in the voices"); knob ("vibrato", "Vibrato", "How much long notes tremble"); knob ("glide", "Glide", "How they slide from note to note"); knob ("bright", "Bright", "From across the water to right in your ear"); knob ("human", "Unsteady", "A little late, a little off, never twice the same"); close();
    const int second = x; juce::ignoreUnused (second);
    open ("THE PLACE"); knob ("space", "Space", "The size of the valley"); knob ("valley", "Echo", "The far side of the valley answers, in time with the song"); knob ("width", "Width", "How far apart they sound, left to right"); knob ("night", "Night", "Wind, and crickets that keep time"); knob ("you", "You", "How loud you are when you play to them"); close();

    // ---- one line of choices under them
    int cx = 12; constexpr int cy = 776;
    auto choice = [&] (const char* id, const char* label, const char* tip, int w) { put (new Choice (proc, id, label, tip), { cx, cy, w, 40 }); cx += w + 7; };
    choice ("key", "Key", "The note they call home", 52); choice ("scale", "Scale", "The steps their songs are made of. Change it, and every song they know follows", 118); choice ("speed", "Songs", "Their songs at half, normal or double speed", 74); choice ("midiOut", "MIDI out", "Let them play your other instruments: all on channel 1, or a channel for each kind (Hum 1, Sing 2, Whistle 3, Croak 4, Glass 5, Reed 6)", 118);
    put (new Knob (proc, "octave", "Octave", "Everybody higher or lower"), { cx, cy - 2, 44, 60 }); cx += 46; put (new Knob (proc, "volume", "Volume", "How loud it all is"), { cx, cy - 2, 44, 60 });
    put (new Switch (proc, "river", "River", "A river through the middle. Songs don't cross it: each side goes its own way. The villagers don't cross it either"), { 12, cy + 42, 96, 20 });
    put (new Switch (proc, "again", "Same every time", "On: whenever your song starts, the village starts from the moment you kept, so it does the same every time. Off: life goes on where it was"), { 112, cy + 42, 170, 20 });

    presetMenu = std::make_unique<fam::PresetMenu> (proc, presetBox, *this, "Hearsay", ".hearsay", proc.userVillage, fam::PresetMenu::Look { col::night, col::panel2, col::text, col::muted, col::fire }, [this] { telling = tune = 0; lastShown = 0; });
    presetBox.setTooltip ("Twelve villages, and your own. Your key and volume stay as they are");
    helpPage = std::make_unique<Help>(); addChildComponent (*helpPage);
    sendLookAndFeelChange();   // value boxes made before there was a look
    setSize (1220, 850); step (0.0); startTimerHz (30);
}

HearsayEditor::~HearsayEditor() { stopTimer(); proc.keys.allNotesOff (0); setLookAndFeel (nullptr); }

void HearsayEditor::resized()
{
    auto top = getLocalBounds().removeFromTop (48).reduced (12, 10); help.setBounds (top.removeFromRight (28)); top.removeFromRight (8);
    auto left = [&top] (juce::Component& c, int w) { c.setBounds (top.removeFromLeft (w)); top.removeFromLeft (6); };
    top.removeFromLeft (142); left (presetBox, 176); top.removeFromLeft (6); left (wake, 104); left (sing, 158); top.removeFromLeft (10); left (fresh, 98); left (keep, 132); left (back, 86); top.removeFromLeft (10); left (gather, 72); left (scatter, 72);
    land->setBounds (12, 50, 872, 474); tuneList->setBounds (892, 50, 316, 220); newsLog->setBounds (892, 276, 316, 248);
    before->setBounds (12, 530, 594, 96); after->setBounds (614, 530, 594, 96); lineage->setBounds (12, 629, 1196, 48);
    for (auto& [c, r] : places) c->setBounds (r);
    keyboard.setBounds (500, 782, 708, 58); keyboard.setKeyWidth (708.f / 36.f); helpPage->setBounds (getLocalBounds());
}

void HearsayEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (col::night.brighter (0.03f), 0, 0, juce::Colour (0xff0d1226), 0, (float) getHeight(), false)); g.fillAll();
    g.setColour (col::text); g.setFont (written (28.f)); g.drawText ("Hearsay", 14, 6, 130, 36, juce::Justification::centredLeft);
    for (auto& r : groups) { g.setColour (col::panel); g.fillRoundedRectangle (r.area.toFloat(), 9.f); g.setColour (col::line.withAlpha (0.6f)); g.drawRoundedRectangle (r.area.toFloat().reduced (0.5f), 9.f, 1.f); g.setColour (col::fire); g.setFont (plain (10.5f, true)); g.drawText (r.name, r.area.getX() + 10, r.area.getY() + 3, 160, 14, juce::Justification::centredLeft); }
}

void HearsayEditor::tellingPicked (uint32_t id)
{
    const auto* t = v->tellingOf (id); if (t == nullptr) return;
    telling = id; tune = 0; tuneList->picked = 0; land->picked = 0; lastShown = 0; hearing = id; proc.hear (t->song, t->kind < kKinds ? t->kind : (int) Singer); choose();
}

void HearsayEditor::choose()
{
    Shown s; const Tune* t = nullptr;
    auto from = [&s] (const Creature& c, int k) { s.song = c.song[(size_t) k]; s.by = c.name; s.kind = c.kind; s.size = c.size; s.any = true; };
    if (telling != 0) { if (const auto* x = v->tellingOf (telling)) { s.song = x->song; s.by = x->by; s.kind = x->kind < kKinds ? x->kind : (int) Singer; s.any = true; } else telling = 0; }
    if (! s.any && land->picked != 0)
        for (auto& c : v->folk) if (c.id == land->picked && c.songs > 0) { int best = c.singing >= 0 && c.singing < c.songs ? c.singing : 0; if (c.singing < 0) for (int k = 1; k < c.songs; ++k) if (c.liking[(size_t) k] > c.liking[(size_t) best]) best = k; from (c, best); }
    if (! s.any)
    {
        const Tune* want = tune != 0 ? v->tuneOf (tune) : nullptr;
        if (want == nullptr) for (auto& o : v->tune) if (o.root != 0 && (want == nullptr || (o.fromYou != want->fromYou ? o.fromYou && o.singers > 0 : o.fromYou ? o.root > want->root : o.singers > want->singers))) want = &o;
        if (want != nullptr)
        {   // the way it is sung now: whoever is singing it, or else the one furthest from the start
            int deep = -1; for (auto& c : v->folk) if (c.alive()) for (int k = 0; k < c.songs; ++k) if (c.song[(size_t) k].root == want->root) { const int d = c.song[(size_t) k].generation + (c.singing == k ? 100 : 0) + (lastShown == c.song[(size_t) k].id && lastBy == c.name ? 50 : 0); if (d > deep) { deep = d; from (c, k); } }
            if (! s.any) { s.song = want->first; s.by = want->by; s.any = true; }
        }
    }
    if (s.any) t = v->tuneOf (s.song.root);
    if (s.any && t == nullptr) { telling = 0; s.any = false; }
    if (s.any && s.song.id == lastShown && s.by == lastBy) return;
    lastShown = s.any ? s.song.id : 0; lastBy = s.by;
    if (! s.any) { before->show ({}, "THE FIRST TIME", nullptr, 0.1f); after->show ({}, "NOW", nullptr, 0.1f); lineage->show ({}); return; }
    Shown f; f.song = t->first; f.by = t->by; f.any = true;
    for (auto& c : v->folk) if (f.by == c.name) f.kind = c.kind;
    const std::array<int, 2> r { std::min ({ s.song.lowest(), t->first.lowest(), std::max (s.song.highest(), t->first.highest()) - 6 }), std::max (s.song.highest(), t->first.highest()) };
    before->range = after->range = r; before->fileName = TuneList::nameOf (*t, *v); after->fileName = TuneList::nameOf (*t, *v) + ", as " + s.by + " sings it";
    const bool again = s.song.id == t->first.id;
    before->show (f, t->fromYou ? "WHAT YOU SANG" : "WHAT " + juce::String (t->by).toUpperCase() + " SANG FIRST", nullptr, t->hue);
    after->show (s, again && t->fromYou && s.by == "You" ? juce::String ("NOBODY SINGS IT NOW") : "WHAT " + s.by.toUpperCase() + " SINGS NOW", &t->first, t->hue);
    lineage->show (s.song);
}

void HearsayEditor::step (double seconds)
{
    proc.engine.look (*v);
    land->litTune = tune; land->step (seconds); choose();
    if (lastNews != v->newsCount) lastNews = v->newsCount;
    tuneList->repaint(); newsLog->repaint();
    const bool playing = proc.hostPlaying.load(), awake = proc.awake.load();
    wake.setButtonText (playing ? "Awake" : awake ? "Let them sleep" : "Wake them"); wake.setToggleState (playing || awake, juce::dontSendNotification); wake.setEnabled (! playing);
    const int at = proc.engine.visHearing.load(); for (auto* s : { before.get(), after.get() }) { const int k = at >= 0 && s->shown().any && hearing == s->shown().song.id ? at : -1; if (k != s->playing) { s->playing = k; s->repaint(); } }
    if (presetMenu) presetMenu->sync();
}
