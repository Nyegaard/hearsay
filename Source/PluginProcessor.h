#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"

struct VillagePreset
{
    const char* name; const char* about; uint64_t seed;
    std::vector<std::pair<const char*, float>> values;   // whatever isn't here is as it is in the first one
};

class HearsayProcessor : public juce::AudioProcessor
{
public:
    HearsayProcessor();
    static const std::vector<VillagePreset>& villages();

    void prepareToPlay (double sampleRate, int) override { sung.ensureSize (8192); engine.prepare (sampleRate); }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Hearsay"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 5.0; }
    int getNumPrograms() override { return (int) villages().size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, getNumPrograms()) ? villages()[(size_t) i].name : ""; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // the window's side
    float raw (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void put (const juce::String& id, float value) { if (auto* p = apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (value)); p->endChangeGesture(); } }
    bool tell (const hs::Command& c) { return engine.send (c); }
    void tell (hs::Command::What w, uint32_t id = 0, float x = 0, float y = 0) { hs::Command c; c.what = w; c.id = id; c.x = x; c.y = y; engine.send (c); }
    void newVillage();
    void singThemSomething();                 // for when there is no keyboard at hand
    void hear (const hs::Song&, int kind, float size = 0.5f);
    juce::File midiOf (const hs::Song&, const juce::String& name) const;
    hs::Params read() const;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keys;
    hs::Engine engine;
    std::atomic<bool> awake { false };        // living while the host stands still. Never saved
    std::atomic<bool> hostPlaying { false };
    std::atomic<double> bpm { 120.0 };
    juce::String userVillage;

private:
    juce::MidiBuffer sung;
    int program = 0, tunesSung = 0;
    juce::Random random;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HearsayProcessor)
};
