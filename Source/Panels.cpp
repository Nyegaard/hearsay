#include "Panels.h"

namespace hsui
{
using namespace hs;

static void frame (juce::Graphics& g, juce::Rectangle<int> b, const juce::String& title, const juce::String& side = {})
{
    g.setColour (col::panel); g.fillRoundedRectangle (b.toFloat(), 9.f); g.setColour (col::line.withAlpha (0.7f)); g.drawRoundedRectangle (b.toFloat().reduced (0.5f), 9.f, 1.f);
    auto t = b.removeFromTop (22).reduced (10, 0); g.setFont (plain (11.f, true)); g.setColour (col::fire); g.drawText (title, t, juce::Justification::centredLeft);
    g.setFont (plain (11.f)); g.setColour (col::muted); g.drawText (side, t, juce::Justification::centredRight);
}

// ------------------------------------------------------------------ the tunes
juce::String TuneList::nameOf (const Tune& t, const Village& v)
{
    if (! t.fromYou) return juce::String (t.by) + "'s call";
    int n = 0, me = 0; for (auto& o : v.tune) if (o.root != 0 && o.fromYou) { ++n; if (o.root <= t.root) ++me; }
    return n > 1 ? "Your tune no. " + juce::String (me) : juce::String ("Your tune");
}

std::vector<const Tune*> TuneList::rows() const
{
    std::vector<const Tune*> r; for (auto& t : v.tune) if (t.root != 0) r.push_back (&t);
    std::stable_sort (r.begin(), r.end(), [] (const Tune* a, const Tune* b) { if (a->fromYou != b->fromYou) return a->fromYou; return a->singers != b->singers ? a->singers > b->singers : a->root < b->root; });
    return r;
}

void TuneList::paint (juce::Graphics& g)
{
    const auto r = rows(); int alive = 0; for (auto* t : r) alive += t->singers > 0;
    frame (g, getLocalBounds(), "SONGS IN THE AIR", juce::String (alive) + (alive == 1 ? " alive" : " alive"));
    if (r.empty()) { g.setColour (col::muted); g.setFont (written (14.f)); g.drawFittedText ("Silence. Play something, and somebody will pick it up.", getLocalBounds().reduced (16, 30), juce::Justification::centred, 3); return; }
    const int most = (getHeight() - 28) / 24;
    for (int i = 0; i < std::min (most, (int) r.size()); ++i)
    {
        const auto& t = *r[(size_t) i]; auto b = juce::Rectangle<int> (4, 24 + i * 24, getWidth() - 8, 23); const bool gone = t.singers == 0;
        if (picked == t.root || over == i) { g.setColour (col::panel2.brighter (picked == t.root ? 0.12f : 0.f)); g.fillRoundedRectangle (b.toFloat(), 5.f); }
        b.reduce (7, 0); const auto c = tuneColour (t.hue);
        g.setColour (gone ? c.withAlpha (0.3f) : c); g.fillEllipse (b.removeFromLeft (11).toFloat().withSizeKeepingCentre (9.f, 9.f)); b.removeFromLeft (6);
        g.setColour (gone ? col::muted.withAlpha (0.7f) : col::text); g.setFont (written (14.f, false)); g.drawFittedText (nameOf (t, v), b.removeFromLeft (128), juce::Justification::centredLeft, 1, 0.8f);
        g.setFont (plain (11.f)); g.setColour (gone ? col::muted.withAlpha (0.7f) : col::muted);
        g.drawText (gone ? juce::String ("forgotten") : juce::String (t.singers) + (t.singers == 1 ? " sings it" : " sing it"), b.removeFromRight (62), juce::Justification::centredRight);
        b.removeFromRight (8); if (! gone) { const float w = (float) b.getWidth() * juce::jlimit (0.04f, 1.f, (float) t.singers / (float) std::max (1, v.count())); g.setColour (c.withAlpha (0.16f)); g.fillRoundedRectangle (b.toFloat().withSizeKeepingCentre ((float) b.getWidth(), 6.f), 3.f); g.setColour (c.withAlpha (0.8f)); g.fillRoundedRectangle (b.toFloat().withSizeKeepingCentre ((float) b.getWidth(), 6.f).withWidth (w), 3.f); }
    }
}

void TuneList::mouseDown (const juce::MouseEvent& e) { const auto r = rows(); const int i = rowAt (e.y); const uint32_t p = juce::isPositiveAndBelow (i, (int) r.size()) ? r[(size_t) i]->root : 0; picked = picked == p ? 0 : p; if (onPick) onPick (picked); repaint(); }

juce::String TuneList::getTooltip()
{
    const auto r = rows(); if (! juce::isPositiveAndBelow (over, (int) r.size())) return {};
    const auto& t = *r[(size_t) over]; juce::String s = nameOf (t, v);
    s << ": " << (t.singers == 0 ? juce::String ("nobody remembers it any more") : juce::String (t.singers) + " of " + juce::String (v.count()) + " know it") << ", " << t.best << " at most. It has been changed " << t.deepest << (t.deepest == 1 ? " time" : " times") << " on its longest way.\nClick to see how it is sung now, and who knows it";
    return s;
}

// ------------------------------------------------------------------ the gossip
const News* NewsLog::newsAt (int row) const { const int k = v.newsCount - 1 - row; return row < 0 || k < 0 || row >= kNews || row >= (getHeight() - 28) / 18 ? nullptr : &v.news[(size_t) (k % kNews)]; }

void NewsLog::paint (juce::Graphics& g)
{
    frame (g, getLocalBounds(), "HEARSAY", "bar " + juce::String (v.now / kBar + 1));
    for (int i = 0; const auto* n = newsAt (i); ++i)
    {
        auto b = juce::Rectangle<int> (10, 24 + i * 18, getWidth() - 18, 17); const float fade = juce::jmax (0.45f, 1.f - 0.04f * (float) i);
        if (over == i && n->telling != 0) { g.setColour (col::panel2); g.fillRoundedRectangle (b.expanded (5, 0).toFloat(), 4.f); }
        juce::String who, what; bool song = true; const juce::String a (n->a), from (n->b);
        switch (n->what)
        {
            case NewsLearned: who = a; what = juce::String (n->change == Same ? "got it right, from " : "") + (n->change == Same ? from : juce::String (kChangeText[n->change < kChanges ? n->change : 0]) + (from == "you" ? ", from you" : " (" + from + ")")); break;
            case NewsBorn: who = a; what = "is born, child of " + from; break;
            case NewsDied: who = a; what = "is gone"; break;
            case NewsCame: who = a; what = "moves in, with a call of its own"; break;
            case NewsLeft: who = a; what = "walks away"; break;
            case NewsLost: who = n->number ? "Your tune" : a + "'s call"; what = "is forgotten"; break;
            case NewsYou: who = "You"; what = "sing. " + juce::String (n->number) + (n->number == 1 ? " picks it up" : " pick it up"); break;
            case NewsNobody: who = "You"; what = "sing, but nobody is near enough"; break;
            default: song = false; break;
        }
        if (! song) continue;
        g.setColour (tuneColour (n->hue).withAlpha (fade)); g.fillEllipse ((float) b.getX(), (float) b.getCentreY() - 3.f, 6.f, 6.f); b.removeFromLeft (12);
        juce::AttributedString t; t.setWordWrap (juce::AttributedString::none); t.setJustification (juce::Justification::centredLeft);
        t.append (who + " ", written (13.f, false), (n->what == NewsDied || n->what == NewsLost ? col::moon : col::text).withAlpha (fade)); t.append (what, plain (12.f), (n->what == NewsLearned && n->change == Same ? col::muted.brighter (0.2f) : col::muted).withAlpha (fade));
        juce::TextLayout l; l.createLayout (t, 1000.f); g.saveState(); g.reduceClipRegion (b); l.draw (g, b.toFloat().withWidth (1000.f)); g.restoreState();
    }
    if (v.newsCount == 0) { g.setColour (col::muted); g.setFont (written (14.f)); g.drawFittedText ("Nothing has happened yet.", getLocalBounds().reduced (16, 30), juce::Justification::centred, 2); }
}
void NewsLog::mouseDown (const juce::MouseEvent& e) { if (const auto* n = newsAt (rowAt (e.y))) if (n->telling != 0 && onTelling) onTelling (n->telling); }
juce::String NewsLog::getTooltip() { const auto* n = newsAt (over); return n != nullptr && n->telling != 0 ? "Click to hear it the way it was told then" : ""; }

// ------------------------------------------------------------------ a song, written out
void Strip::show (const Shown& s, const juce::String& t, const Song* before, float h) { it = s; title = t; compare = before != nullptr; if (before != nullptr) first = *before; hue = h; repaint(); }

void Strip::paint (juce::Graphics& g)
{
    frame (g, getLocalBounds(), title, ! it.any ? juce::String() : compare ? juce::String (juce::roundToInt (100.f * likeness (first, it.song, (int) proc.raw ("scale")))) + "% like the first" : juce::String());
    if (! it.any) { g.setColour (col::muted); g.setFont (written (14.f)); g.drawFittedText ("Play a few notes on your keyboard, or press Sing them something.", getLocalBounds().withTrimmedTop (20).reduced (14, 4), juce::Justification::centred, 2); return; }
    auto b = getLocalBounds().withTrimmedTop (22).reduced (10, 5).toFloat(); const auto words = b.removeFromBottom (14.f); const auto& s = it.song;
    const float beats = (float) std::max ((int) s.length, compare ? (int) first.length : 0) / kTicks, w = b.getWidth() / std::max (4.f, beats); const int lo = range[0], hi = range[1]; const float h = b.getHeight() / (float) (hi - lo + 1), th = juce::jlimit (4.f, 11.f, h * 0.95f);
    for (int k = 0; k <= (int) std::max (4.f, beats); ++k) { g.setColour (col::line.withAlpha (k % 4 == 0 ? 0.7f : 0.3f)); g.drawVerticalLine (juce::roundToInt (b.getX() + (float) k * w), b.getY(), b.getBottom()); }
    const auto c = tuneColour (hue); float px = -1, py = 0;
    for (int i = 0; i < s.n; ++i)
    {
        const auto& n = s.note[(size_t) i]; const float x = b.getX() + n.at * w / kTicks, len = n.len * w / kTicks, y = b.getBottom() - ((float) (n.step - lo) + 0.5f) * h;
        if (px >= 0 && x - px < 0.6f * w) { g.setColour (c.withAlpha (0.35f)); juce::Path p; p.startNewSubPath (px, py); p.cubicTo (px + 4, py, x - 4, y, x, y); g.strokePath (p, juce::PathStrokeType (1.5f)); }
        px = x + len; py = y;
        bool same = true; if (compare) { same = false; for (int k = 0; k < first.n; ++k) { const auto& o = first.note[(size_t) k]; if (std::abs (o.at - n.at) <= 2 && o.step == n.step && o.off == n.off) same = true; } }
        const bool lit = playing >= n.at && playing < n.end(); const auto r = juce::Rectangle<float> (x + 0.5f, y - th / 2, std::max (3.f, len - 1.5f), th);
        g.setColour ((lit ? juce::Colours::white : c.withAlpha (0.45f + 0.55f * n.vel / 127.f))); g.fillRoundedRectangle (r, th * 0.45f);
        if (! same) { g.setColour (juce::Colours::white.withAlpha (0.9f)); g.drawRoundedRectangle (r, th * 0.45f, 1.3f); }
        if (len > 11.f) { g.setColour (lit ? col::text : col::muted); g.setFont (written (12.f)); g.drawText (juce::String (kConsonant[n.cons]) + kVowel[n.vowel], juce::Rectangle<float> (x, words.getY(), std::max (24.f, len), 14.f), juce::Justification::centredLeft, false); }
    }
}
void Strip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragged || ! it.any || e.getDistanceFromDragStart() < 8) return;
    dragged = true; juce::DragAndDropContainer::performExternalDragDropOfFiles ({ proc.midiOf (it.song, fileName).getFullPathName() }, false, this);
}
void Strip::mouseUp (const juce::MouseEvent&) { if (! dragged && it.any) { proc.hear (it.song, it.kind, it.size); if (onHear) onHear(); } }

// ------------------------------------------------------------------ from mouth to mouth
void Lineage::show (const Song& s)
{
    now = s.id; chain.clear(); broken = false; uint32_t at = s.id;
    for (int guard = 0; at != 0 && guard < 64; ++guard) { const auto* t = v.tellingOf (at); if (t == nullptr) { broken = true; break; } chain.push_back (at); if (t->song.parent == at) break; at = t->song.parent; }
    std::reverse (chain.begin(), chain.end());
    constexpr size_t most = 14; if (chain.size() > most) { chain.erase (chain.begin() + 1, chain.end() - (int) (most - 1)); broken = true; }
    repaint();
}

int Lineage::beadAt (int x) const { for (int i = 0; i < (int) chain.size(); ++i) if (std::abs ((float) x - (22.f + (float) i * step())) < std::min (30.f, step() * 0.5f)) return i; return -1; }

void Lineage::paint (juce::Graphics& g)
{
    if (chain.empty()) return;
    const float y = 13.f, st = step(); g.setColour (col::line.brighter (0.2f)); g.drawLine (22, y, 22 + st * (float) (chain.size() - 1), y, 2.f);
    if (broken) { g.setColour (col::muted); g.setFont (plain (13.f)); g.drawText ("...", juce::Rectangle<float> (22 + st * 0.5f - 10, y - 14, 20, 12), juce::Justification::centred); }
    for (int i = 0; i < (int) chain.size(); ++i)
    {
        const auto* t = v.tellingOf (chain[(size_t) i]); if (t == nullptr) continue;
        const auto* tune = v.tuneOf (t->song.root); const float x = 22 + (float) i * st, r = chain[(size_t) i] == now ? 7.f : over == i ? 6.5f : 5.f; const auto c = tune != nullptr ? tuneColour (tune->hue) : col::muted;
        g.setColour (col::night); g.fillEllipse (x - r - 2, y - r - 2, 2 * r + 4, 2 * r + 4); g.setColour (c); g.fillEllipse (x - r, y - r, 2 * r, 2 * r); if (chain[(size_t) i] == now) { g.setColour (juce::Colours::white); g.drawEllipse (x - r, y - r, 2 * r, 2 * r, 1.5f); }
        const auto b = juce::Rectangle<float> (i == 0 ? 2.f : x - st * 0.5f + 1, y + 8, i == 0 ? std::max (44.f, st * 0.5f + 18.f) : st - 2, 14); g.setColour (col::text); g.setFont (written (12.5f, false)); g.drawFittedText (t->by, b.toNearestInt(), i == 0 ? juce::Justification::centredLeft : juce::Justification::centred, 1, 0.7f);
        if (i > 0 && st > 84) { g.setColour (col::muted); g.setFont (plain (10.5f)); g.drawFittedText (kChangeText[t->song.change], b.translated (0, 13).toNearestInt(), juce::Justification::centred, 1, 0.75f); }
    }
}
void Lineage::mouseDown (const juce::MouseEvent& e) { const int b = beadAt (e.x); if (b >= 0 && onTelling) onTelling (chain[(size_t) b]); }
juce::String Lineage::getTooltip()
{
    if (! juce::isPositiveAndBelow (over, (int) chain.size())) return {};
    const auto* t = v.tellingOf (chain[(size_t) over]); if (t == nullptr) return {};
    return over == 0 && t->song.parent == 0 ? juce::String ("How it began, from ") + t->by + ".\nClick to hear it" : juce::String (t->by) + " heard it from " + t->from + ": " + kChangeText[t->song.change] + ".\nClick to hear it";
}
} // namespace hsui
