#include "Look.h"

namespace hsui
{
juce::Font plain (float size, bool bold) { return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); }
juce::Font written (float size, bool italic)
{
    static const juce::String face = juce::Font::findAllTypefaceNames().contains ("Georgia") ? juce::String ("Georgia") : juce::Font::getDefaultSerifFontName();   // Linux seldom has it
    return juce::Font (juce::FontOptions (face, size, italic ? juce::Font::italic : juce::Font::plain));
}

Look::Look()
{
    setColour (juce::Slider::textBoxTextColourId, col::text); setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, col::muted); setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::PopupMenu::backgroundColourId, col::panel2); setColour (juce::PopupMenu::textColourId, col::text); setColour (juce::PopupMenu::headerTextColourId, col::fire);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::fire.withAlpha (0.25f)); setColour (juce::PopupMenu::highlightedTextColourId, col::text);
    setColour (juce::TextButton::buttonColourId, col::panel2); setColour (juce::TextButton::textColourOffId, col::text); setColour (juce::TextButton::textColourOnId, col::night); setColour (juce::TextButton::buttonOnColourId, col::fire);
    setColour (juce::TextEditor::backgroundColourId, col::panel2); setColour (juce::TextEditor::textColourId, col::text); setColour (juce::ToggleButton::textColourId, col::text);
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.f); const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, at = start + pos * (end - start); const auto c = b.getCentre();
    juce::Path back, on; back.addCentredArc (c.x, c.y, r - 2, r - 2, 0, start, end, true); on.addCentredArc (c.x, c.y, r - 2, r - 2, 0, start, at, true);
    g.setColour (col::line); g.strokePath (back, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setGradientFill (juce::ColourGradient (col::ember, c.x - r, c.y + r, col::fire, c.x + r, c.y - r, false)); g.strokePath (on, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (s.isMouseOverOrDragging() ? col::panel2.brighter (0.25f) : col::panel2); g.fillEllipse (c.x - r * 0.66f, c.y - r * 0.66f, r * 1.32f, r * 1.32f);
    g.setColour (col::text); g.drawLine ({ c.getPointOnCircumference (r * 0.25f, at), c.getPointOnCircumference (r * 0.6f, at) }, 2.f);
}

juce::Label* Look::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s); l->setFont (plain (11.5f)); l->setMinimumHorizontalScale (0.75f);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack); l->setColour (juce::Label::textColourId, col::text); l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}

void Look::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const auto b = juce::Rectangle<int> (x, y, w, h).toFloat().withSizeKeepingCentre (10.f, (float) h);
    g.setColour (s.isMouseOverOrDragging() ? col::line : col::panel2); g.fillRoundedRectangle (b, 5.f);
    const auto f = b.withTop (juce::jlimit (b.getY(), b.getBottom() - 4.f, pos)); g.setGradientFill (juce::ColourGradient (col::fire, 0, b.getY(), col::ember.darker (0.4f), 0, b.getBottom(), false)); if (s.getValue() > s.getMinimum() + 0.001) g.fillRoundedRectangle (f, 5.f);
}

void Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
{
    const auto b = juce::Rectangle<int> (0, 0, w, h).toFloat().reduced (0.5f);
    g.setColour (c.isMouseOver (true) ? col::panel2.brighter (0.1f) : col::panel2); g.fillRoundedRectangle (b, 6.f); g.setColour (col::line); g.drawRoundedRectangle (b, 6.f, 1.f);
    juce::Path p; p.addTriangle ((float) w - 15, (float) h * 0.42f, (float) w - 7, (float) h * 0.42f, (float) w - 11, (float) h * 0.62f); g.setColour (col::fire); g.fillPath (p);
}
void Look::positionComboBoxText (juce::ComboBox& c, juce::Label& l) { l.setBounds (4, 0, c.getWidth() - 20, c.getHeight()); l.setFont (getComboBoxFont (c)); }

void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& c, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (c.withMultipliedAlpha (b.isEnabled() ? 0.94f : 0.4f).brighter (down ? 0.3f : over ? 0.12f : 0.f)); g.fillRoundedRectangle (r, r.getHeight() * 0.42f);
    g.setColour (col::line.brighter (over ? 0.4f : 0.1f)); g.drawRoundedRectangle (r, r.getHeight() * 0.42f, 1.f);
}

void Look::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const float h = (float) b.getHeight(), y = h * 0.5f - 7.f; const bool on = b.getToggleState();
    g.setColour (on ? col::fire.withAlpha (0.9f) : over ? col::line.brighter (0.2f) : col::line); g.fillRoundedRectangle (1.f, y, 25.f, 14.f, 7.f);
    g.setColour (on ? col::night : col::muted); g.fillEllipse (on ? 14.f : 3.f, y + 2.f, 10.f, 10.f);
    g.setColour (col::text); g.setFont (plain (12.f)); g.drawFittedText (b.getButtonText(), 31, 0, b.getWidth() - 31, b.getHeight(), juce::Justification::centredLeft, 2, 0.9f);
}

juce::TextLayout Look::tip (const juce::String& t, float w)
{
    juce::AttributedString a; a.setWordWrap (juce::AttributedString::byWord); a.append (t, plain (13.f), col::text); juce::TextLayout l; l.createLayout (a, w); return l;
}
juce::Rectangle<int> Look::getTooltipBounds (const juce::String& t, juce::Point<int> at, juce::Rectangle<int> area)
{
    const auto l = tip (t, 330.f); const int w = (int) l.getWidth() + 22, h = (int) l.getHeight() + 14;
    return juce::Rectangle<int> (at.x > area.getCentreX() ? at.x - w - 12 : at.x + 18, at.y > area.getCentreY() ? at.y - h - 6 : at.y + 12, w, h).constrainedWithin (area);
}
void Look::drawTooltip (juce::Graphics& g, const juce::String& t, int w, int h)
{
    const auto b = juce::Rectangle<int> (w, h).toFloat(); g.setColour (col::panel2); g.fillRect (b); g.setColour (col::fire.withAlpha (0.5f)); g.drawRect (b, 1.f); tip (t, 330.f).draw (g, b.reduced (10.f, 6.f));
}

// ------------------------------------------------------------------ controls
Knob::Knob (HearsayProcessor& p, const char* id, const char* text, const char* t)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 14); slider.setTooltip (t);
    label.setText (text, juce::dontSendNotification); label.setFont (plain (11.f)); label.setJustificationType (juce::Justification::centred); label.setInterceptsMouseClicks (false, false);
    label.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (slider); addAndMakeVisible (label);
    slider.hostParam = p.apvts.getParameter (id); att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id, slider);
}

Bar::Bar (HearsayProcessor& p, const char* id, int k) : kind (k)
{
    slider.setSliderStyle (juce::Slider::LinearVertical); slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setTooltip (juce::String (hs::kKindName[k]) + ": " + hs::kKindAbout[k] + ". Higher: more of the newcomers are of this kind. At the bottom, those who live here walk off");
    addAndMakeVisible (slider); slider.hostParam = p.apvts.getParameter (id); att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id, slider);
}
void Bar::paint (juce::Graphics& g)
{
    static const char* words[] = { "Hum", "Sing", "Whistle", "Croak", "Glass", "Reed" };
    g.setColour (col::muted); g.setFont (plain (10.5f)); g.drawFittedText (words[kind], getLocalBounds().removeFromBottom (14).expanded (3, 0), juce::Justification::centred, 1, 0.8f);
}

Choice::Choice (HearsayProcessor& p, const char* id, const char* text, const char* t)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (id))) box.addItemList (c->choices, 1);
    box.setTooltip (t); label.setText (text, juce::dontSendNotification); label.setFont (plain (11.f)); label.setJustificationType (juce::Justification::centredLeft); label.setBorderSize ({ 0, 2, 0, 0 });
    addAndMakeVisible (box); addAndMakeVisible (label); box.hostParam = p.apvts.getParameter (id); att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, id, box);
}

Switch::Switch (HearsayProcessor& p, const char* id, const char* words, const char* t)
{
    button.setButtonText (words); button.setTooltip (t); addAndMakeVisible (button);
    button.hostParam = p.apvts.getParameter (id); att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, id, button);
}
} // namespace hsui
