#pragma once
// Colours and the small controls. Night outside, firelight on whatever you can touch.
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostMenu.h"
#include "PluginProcessor.h"

namespace hsui
{
namespace col
{
    inline const juce::Colour night { 0xff0b0f1e }, dusk { 0xff1a2140 }, panel { 0xff121830 }, panel2 { 0xff1b2342 }, line { 0xff2b3560 };
    inline const juce::Colour text { 0xffeee8dc }, muted { 0xff929bbd }, fire { 0xffffb35c }, ember { 0xffff7a4a }, moon { 0xffcfe3f5 };
}
inline juce::Colour tuneColour (float hue, float light = 1.f) { return juce::Colour::fromHSV (hue, 0.55f, juce::jlimit (0.f, 1.f, 0.95f * light), 1.f); }
juce::Font plain (float size, bool bold = false);
juce::Font written (float size, bool italic = true);   // for names and what they say

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override { return 5; }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return plain (12.f); }
    juce::Font getPopupMenuFont() override { return plain (14.f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return plain (12.5f); }
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int, int) override;
private:
    static juce::TextLayout tip (const juce::String&, float width);
};

class Knob : public juce::Component
{
public:
    Knob (HearsayProcessor&, const char* id, const char* label, const char* tip);
    void resized() override { label.setBounds (-6, 0, getWidth() + 12, 14); slider.setBounds (0, 13, getWidth(), getHeight() - 13); }
private:
    fam::HostMenu<juce::Slider> slider; juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class Bar : public juce::Component   // a small upright slider: how many of one kind
{
public:
    Bar (HearsayProcessor&, const char* id, int kind);
    void resized() override { slider.setBounds (getLocalBounds().withTrimmedBottom (15)); }
    void paint (juce::Graphics&) override;
private:
    fam::HostMenu<juce::Slider> slider; int kind;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class Choice : public juce::Component
{
public:
    Choice (HearsayProcessor&, const char* id, const char* label, const char* tip);
    void resized() override { label.setBounds (0, 0, getWidth(), 14); box.setBounds (0, 16, getWidth(), 23); }
private:
    fam::HostMenu<juce::ComboBox> box; juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

class Switch : public juce::Component
{
public:
    Switch (HearsayProcessor&, const char* id, const char* words, const char* tip);
    void resized() override { button.setBounds (getLocalBounds()); }
private:
    fam::HostMenu<juce::ToggleButton> button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};
} // namespace hsui
