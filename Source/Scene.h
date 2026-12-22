#pragma once
// The valley at night: where they all live, and where you sit.
#include "Look.h"

namespace hsui
{
class Scene : public juce::Component, public juce::TooltipClient
{
public:
    Scene (HearsayProcessor&, const hs::Village& shown);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = 0; }
    juce::String getTooltip() override;
    void step (double seconds);              // the window's timer
    std::function<void (uint32_t)> onPick;   // a creature was clicked
    uint32_t picked = 0;
    uint32_t litTune = 0;                    // only those who know this tune are lit (0 = all)
    juce::Point<float> spot (float x, float y) const { const auto a = land(); return { a.getX() + (0.5f + (x - 0.5f) * (0.86f + 0.14f * y)) * a.getWidth(), a.getY() + y * a.getHeight() }; }
    static juce::String about (const hs::Creature&, const hs::Village&);

private:
    juce::Rectangle<float> land() const { return getLocalBounds().toFloat().withTrimmedTop (getHeight() * 0.36f).withTrimmedBottom (26.f).reduced (24.f, 0.f); }
    juce::Point<float> back (juce::Point<float>) const;
    const hs::Creature* at (juce::Point<float>) const;
    void drawFolk (juce::Graphics&, const hs::Creature&, int slot);
    float scaleAt (float y) const { return (0.62f + 0.52f * y) * 1.12f; }
    juce::Colour colourOf (const hs::Creature&) const;

    HearsayProcessor& proc;
    const hs::Village& v;
    juce::Image backdrop; bool backdropRiver = false;
    double now = 0;
    uint32_t hover = 0, dragging = 0; bool draggingYou = false, moved = false;
    std::array<float, hs::kVoices> loud {}, mouth {};
    std::array<juce::Point<float>, hs::kFolk> drawn {}; std::array<uint32_t, hs::kFolk> drawnId {};   // where each one is shown: they glide there
    struct Ring { float x, y, age, power, hue; };
    std::vector<Ring> rings;
    struct Word { float x, y, age; juce::String text; float hue; };
    std::vector<Word> words;
    std::array<int, hs::kFolk> lastNote {};
    struct Soul { float x, y, age; };        // somebody just died: a light goes up
    std::vector<Soul> souls;
    std::array<juce::Point<float>, hs::kFolk> lastSeen {}; std::array<uint32_t, hs::kFolk> lastId {}; std::array<float, hs::kFolk> lastAge {};
    float chirp = 0;
};
} // namespace hsui
