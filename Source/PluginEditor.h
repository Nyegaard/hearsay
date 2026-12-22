#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Panels.h"
#include "Scene.h"
#include "ScaledEditor.h"
#include "UserPresets.h"

class HearsayEditor : public juce::Component, private juce::Timer
{
public:
    explicit HearsayEditor (HearsayProcessor&);
    ~HearsayEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void step (double seconds);          // what the timer does; the tests call it themselves

    hsui::Scene& scene() { return *land; }
    hsui::TuneList& tunes() { return *tuneList; }
    hsui::NewsLog& news() { return *newsLog; }
    hsui::Strip& firstStrip() { return *before; }
    hsui::Strip& nowStrip() { return *after; }
    hsui::Lineage& family() { return *lineage; }
    const hs::Village& village() const { return *v; }
    juce::TextButton wake { "Wake them" }, sing { "Sing them something" }, fresh { "New village" }, keep { "Keep this moment" }, back { "Back to it" }, gather { "Gather" }, scatter { "Scatter" }, help { "?" };

private:
    struct Help;
    void timerCallback() override { step (1.0 / 30.0); }
    void choose();                       // which song the strips show
    void tellingPicked (uint32_t id);

    HearsayProcessor& proc;
    hsui::Look look;
    std::unique_ptr<hs::Village> v;
    std::unique_ptr<hsui::Scene> land;
    std::unique_ptr<hsui::TuneList> tuneList;
    std::unique_ptr<hsui::NewsLog> newsLog;
    std::unique_ptr<hsui::Strip> before, after;
    std::unique_ptr<hsui::Lineage> lineage;
    juce::OwnedArray<juce::Component> controls;
    std::vector<std::pair<juce::Component*, juce::Rectangle<int>>> places;
    struct Group { juce::String name; juce::Rectangle<int> area; };
    std::vector<Group> groups;
    juce::MidiKeyboardComponent keyboard;
    fam::PresetBox presetBox;
    std::unique_ptr<fam::PresetMenu> presetMenu;
    std::unique_ptr<Help> helpPage;
    uint32_t tune = 0, telling = 0, lastShown = 0, hearing = 0; juce::String lastBy; int lastNews = -1;
    juce::TooltipWindow tips { this, 600 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HearsayEditor)
};
