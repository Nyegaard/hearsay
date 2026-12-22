#pragma once
// A resizable window. The editor is still laid out at one fixed design size; this wrapper
// scales it as a whole (drag the bottom-right corner, or right-click an empty spot for 75-200%).
// The size is remembered per plugin, in the user's settings folder so new ones open at the same size.
#include <juce_audio_processors/juce_audio_processors.h>

namespace fam
{
template <class Inner>
class ScaledEditor : public juce::AudioProcessorEditor
{
public:
    template <class Proc>
    ScaledEditor (Proc& p, const juce::String& pluginName)
        : AudioProcessorEditor (&p), inner (p), settings (options (pluginName))
    {
        baseW = inner.getWidth(); baseH = inner.getHeight();
        addAndMakeVisible (inner);
        inner.addMouseListener (this, false);   // only clicks on the editor's own background, not on its controls
        setResizable (true, true);
        setResizeLimits (baseW / 2, baseH / 2, baseW * 3, baseH * 3);
        getConstrainer()->setFixedAspectRatio ((double) baseW / (double) baseH);
        const double s = juce::jlimit (0.5, 3.0, settings.getDoubleValue ("scale", 1.0));
        setSize (juce::roundToInt (baseW * s), juce::roundToInt (baseH * s));
        ready = true;
    }

    void resized() override
    {
        const double s = (double) getWidth() / (double) baseW;
        inner.setTransform (juce::AffineTransform::scale ((float) s));
        if (ready) settings.setValue ("scale", s);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != &inner || ! e.mods.isPopupMenu()) return;
        juce::PopupMenu m;
        m.setLookAndFeel (&inner.getLookAndFeel());
        m.addSectionHeader ("Window size");
        const double cur = 100.0 * getWidth() / baseW;
        for (int pct : { 75, 100, 125, 150, 175, 200 })
            m.addItem (pct, juce::String (pct) + "%", true, std::abs (cur - pct) < 1.0);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<ScaledEditor> (this)] (int pct)
        {
            if (pct > 0 && safe != nullptr)
                safe->setSize (juce::roundToInt (safe->baseW * pct / 100.0), juce::roundToInt (safe->baseH * pct / 100.0));
        });
    }

private:
    static juce::PropertiesFile::Options options (const juce::String& name)
    {
        juce::PropertiesFile::Options o;
        o.applicationName = name;
        o.folderName = "Hearsay";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        o.millisecondsBeforeSaving = 800;
        return o;
    }

    Inner inner;
    juce::PropertiesFile settings;
    int baseW = 1, baseH = 1;
    bool ready = false;
};
} // namespace fam
