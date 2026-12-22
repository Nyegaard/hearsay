#pragma once
// Everything about the songs themselves: which are alive, how they are told now, and who changed what.
#include "Look.h"

namespace hsui
{
struct Shown   // the song being looked at
{
    hs::Song song; juce::String by; int kind = hs::Singer; float size = 0.5f; bool any = false;
};

class TuneList : public juce::Component, public juce::TooltipClient
{
public:
    explicit TuneList (const hs::Village& shown) : v (shown) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override { const int r = rowAt (e.y); if (r != over) { over = r; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
    juce::String getTooltip() override;
    std::function<void (uint32_t)> onPick;
    uint32_t picked = 0;
    static juce::String nameOf (const hs::Tune&, const hs::Village&);
private:
    int rowAt (int y) const { return y < 24 ? -1 : (y - 24) / 24; }
    std::vector<const hs::Tune*> rows() const;
    const hs::Village& v; int over = -1;
};

class NewsLog : public juce::Component, public juce::TooltipClient
{
public:
    explicit NewsLog (const hs::Village& shown) : v (shown) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override { const int r = rowAt (e.y); if (r != over) { over = r; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
    juce::String getTooltip() override;
    std::function<void (uint32_t)> onTelling;
private:
    int rowAt (int y) const { return y < 24 ? -1 : (y - 24) / 18; }
    const hs::News* newsAt (int row) const;
    const hs::Village& v; int over = -1;
};

class Strip : public juce::Component, public juce::SettableTooltipClient   // one telling of a song, written out
{
public:
    explicit Strip (HearsayProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { dragged = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void show (const Shown&, const juce::String& title, const hs::Song* before, float hue);
    int playing = -1;            // ticks into it, or -1
    std::function<void()> onHear;
    std::array<int, 2> range { 0, 7 };   // both strips are drawn over the same steps
    const Shown& shown() const { return it; }
    juce::String fileName;
private:
    HearsayProcessor& proc; Shown it; hs::Song first; bool compare = false, dragged = false; juce::String title; float hue = 0.5f;
};

class Lineage : public juce::Component, public juce::TooltipClient   // from mouth to mouth
{
public:
    explicit Lineage (const hs::Village& shown) : v (shown) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override { const int b = beadAt (e.x); if (b != over) { over = b; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
    juce::String getTooltip() override;
    void show (const hs::Song&);
    std::function<void (uint32_t)> onTelling;
    const std::vector<uint32_t>& beads() const { return chain; }
private:
    int beadAt (int x) const;
    float step() const { return chain.size() < 2 ? 120.f : std::min (150.f, ((float) getWidth() - 110.f) / (float) (chain.size() - 1)); }
    const hs::Village& v; std::vector<uint32_t> chain; bool broken = false; int over = -1; uint32_t now = 0;
};
} // namespace hsui
