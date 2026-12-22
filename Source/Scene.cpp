#include "Scene.h"

namespace hsui
{
using namespace hs;
static float noise (float x) { const float s = std::sin (x * 12.9898f) * 43758.547f; return s - std::floor (s); }

Scene::Scene (HearsayProcessor& p, const Village& shown) : proc (p), v (shown) { lastNote.fill (-1); setMouseCursor (juce::MouseCursor::NormalCursor); }

void Scene::resized() { backdrop = {}; }

juce::Point<float> Scene::back (juce::Point<float> p) const
{
    const auto a = land(); const float y = (p.y - a.getY()) / a.getHeight();
    return { ((p.x - a.getX()) / a.getWidth() - 0.5f) / (0.86f + 0.14f * y) + 0.5f, y };
}

juce::Colour Scene::colourOf (const Creature& c) const
{
    int best = -1; float most = -1; if (c.singing >= 0 && c.singing < c.songs) best = c.singing; else for (int k = 0; k < c.songs; ++k) if (c.liking[(size_t) k] > most) { most = c.liking[(size_t) k]; best = k; }
    if (best >= 0) if (const auto* t = v.tuneOf (c.song[(size_t) best].root)) return tuneColour (t->hue);
    return juce::Colour (0xff8a90a8);
}

void Scene::step (double dt)
{
    now += dt; const float d = (float) dt;
    for (size_t i = 0; i < loud.size(); ++i) { const float l = proc.engine.visLoud[i].load(); loud[i] += (l - loud[i]) * (l > loud[i] ? 0.6f : 0.25f); mouth[i] += (proc.engine.visMouth[i].load() - mouth[i]) * 0.5f; }
    for (size_t i = 0; i < kFolk; ++i)
    {
        const auto& c = v.folk[i];
        if (lastId[i] != 0 && lastId[i] != c.id && lastAge[i] > 0.97f) souls.push_back ({ lastSeen[i].x, lastSeen[i].y, 0.f });
        if (! c.alive()) { lastId[i] = 0; drawnId[i] = 0; lastNote[i] = -1; continue; }
        if (drawnId[i] != c.id) { drawnId[i] = c.id; drawn[i] = { c.x, c.y }; lastNote[i] = -1; }
        const float k = dragging == c.id ? 0.6f : 0.12f; if (dragging != c.id) drawn[i] += (juce::Point<float> (c.x, c.y) - drawn[i]) * k;
        lastId[i] = c.id; lastSeen[i] = drawn[i]; lastAge[i] = c.age;
        const int note = c.singing >= 0 && c.sounding >= 0 ? c.singing * 100 + c.sounding : -1;
        if (note != lastNote[i] && note >= 0 && proc.engine.visAlive.load())
        {
            const auto& s = c.song[(size_t) c.singing]; const auto& n = s.note[(size_t) std::min ((int) kMaxNotes - 1, c.sounding)];
            const float hue = colourOf (c).getHue();
            if (rings.size() < 90) rings.push_back ({ drawn[i].x, drawn[i].y, 0.f, 0.35f + 0.65f * n.vel / 127.f, hue });
            const juce::String said = c.kind == Whistler ? juce::String ("*")   // drawn as a note: not every computer has a letter for it
                : c.kind == Croaker ? juce::String ("gr") + kVowel[n.vowel] : c.kind == Hummer ? juce::String ("mm") : c.kind == Chimer ? juce::String ("ting") : juce::String (kConsonant[n.cons]) + kVowel[n.vowel];
            if (words.size() < 60) words.push_back ({ drawn[i].x + 0.012f * (noise ((float) now) - 0.5f), drawn[i].y, 0.f, said, hue });
        }
        lastNote[i] = note;
    }
    for (auto& r : rings) r.age += d * 0.75f;
    for (auto& w : words) w.age += d * 0.8f;
    for (auto& s : souls) s.age += d * 0.22f;
    std::erase_if (rings, [] (const Ring& r) { return r.age >= 1.f; }); std::erase_if (words, [] (const Word& w) { return w.age >= 1.f; }); std::erase_if (souls, [] (const Soul& s) { return s.age >= 1.f; });
    repaint();
}

// ------------------------------------------------------------------ the picture
void Scene::paint (juce::Graphics& g)
{
    const float W = (float) getWidth(), H = (float) getHeight(); const auto a = land(); const bool river = proc.raw ("river") > 0.5f;
    if (backdrop.isNull() || backdropRiver != river)   // what doesn't move
    {
        backdropRiver = river; backdrop = juce::Image (juce::Image::RGB, getWidth(), getHeight(), true); juce::Graphics b (backdrop);
        b.setGradientFill (juce::ColourGradient (juce::Colour (0xff080b18), 0, 0, juce::Colour (0xff2a2f57), 0, H * 0.42f, false)); b.fillAll();
        for (int i = 0; i < 170; ++i) { const float x = noise ((float) i) * W, y = noise ((float) i + 300.f) * H * 0.36f, s = 0.6f + 1.3f * noise ((float) i + 700.f) * noise ((float) i + 70.f); b.setColour (col::moon.withAlpha (0.25f + 0.6f * noise ((float) i + 900.f))); b.fillEllipse (x, y, s, s); }
        const juce::Point<float> moon (W * 0.835f, H * 0.15f);
        b.setGradientFill (juce::ColourGradient (col::moon.withAlpha (0.28f), moon.x, moon.y, col::moon.withAlpha (0.f), moon.x + 130.f, moon.y, true)); b.fillEllipse (moon.x - 130, moon.y - 130, 260, 260);
        b.setColour (col::moon); b.fillEllipse (moon.x - 21, moon.y - 21, 42, 42); b.setColour (juce::Colour (0xffb9cfe6)); b.fillEllipse (moon.x - 9, moon.y - 11, 9, 9); b.fillEllipse (moon.x + 4, moon.y + 2, 6, 6); b.fillEllipse (moon.x - 6, moon.y + 7, 5, 5);
        for (int layer = 0; layer < 3; ++layer)
        {
            juce::Path p; const float base = H * (0.30f + 0.045f * (float) layer), tall = H * (0.15f - 0.035f * (float) layer); p.startNewSubPath (0, H);
            for (int x = 0; x <= getWidth() + 8; x += 8) { const float q = (float) x / W * (2.2f + (float) layer) + (float) layer * 3.7f; p.lineTo ((float) x, base - tall * (0.5f + 0.34f * std::sin (q * 2.1f) + 0.22f * std::sin (q * 5.3f + 1.f) + 0.05f * std::sin (q * 17.f))); }
            p.lineTo (W + 8, H); p.closeSubPath(); static const juce::uint32 cs[] = { 0xff232a4e, 0xff1a2243, 0xff131b36 }; b.setColour (juce::Colour (cs[layer])); b.fillPath (p);
        }
        juce::Path ground; ground.startNewSubPath (0, H); for (int x = 0; x <= getWidth() + 8; x += 8) ground.lineTo ((float) x, a.getY() - 12.f + 7.f * std::sin ((float) x * 0.006f) + 3.f * std::sin ((float) x * 0.021f)); ground.lineTo (W + 8, H); ground.closeSubPath();
        b.setGradientFill (juce::ColourGradient (juce::Colour (0xff18263a), 0, a.getY(), juce::Colour (0xff0d1a22), 0, H, false)); b.fillPath (ground);
        for (int i = 0; i < 420; ++i)   // grass
        {
            const float y = noise ((float) i + 41.f), x = noise ((float) i + 11.f); const auto q = spot (x * 1.1f - 0.05f, y * 1.12f - 0.03f); const float s = scaleAt (y) * (3.f + 5.f * noise ((float) i + 5.f)), lean = (noise ((float) i + 77.f) - 0.5f) * 5.f;
            b.setColour (juce::Colour (0xff2c4a4c).withAlpha (0.25f + 0.45f * y)); b.drawLine (q.x, q.y, q.x + lean, q.y - s, 1.f); b.drawLine (q.x + 2, q.y, q.x + 3 + lean * 0.4f, q.y - s * 0.7f, 1.f);
        }
        if (river)
        {
            juce::Path r; for (int k = 0; k <= 40; ++k) { const float y = -0.09f + 1.3f * (float) k / 40.f; const auto q = spot (Village::riverAt (y), y); const float w = 13.f + 26.f * std::max (0.f, y); if (k == 0) r.startNewSubPath (q.x - w, q.y); else r.lineTo (q.x - w, q.y); }
            for (int k = 40; k >= 0; --k) { const float y = -0.09f + 1.3f * (float) k / 40.f; const auto q = spot (Village::riverAt (y), y); const float w = 13.f + 26.f * std::max (0.f, y); r.lineTo (q.x + w, q.y); }
            r.closeSubPath(); b.setGradientFill (juce::ColourGradient (juce::Colour (0xff35518a), 0, a.getY(), juce::Colour (0xff1c3560), 0, H, false)); b.fillPath (r); b.setColour (col::moon.withAlpha (0.18f)); b.strokePath (r, juce::PathStrokeType (1.4f));
        }
    }
    g.drawImageAt (backdrop, 0, 0);
    for (int i = 0; i < 12; ++i)   // a few stars twinkle
        { const float k = (float) (i * 14); g.setColour (juce::Colours::white.withAlpha (0.5f * juce::jmax (0.f, std::sin ((float) now * (0.7f + noise (k)) + k)))); g.fillEllipse (noise (k) * W - 0.5f, noise (k + 300.f) * H * 0.36f - 0.5f, 2.3f, 2.3f); }
    if (river) for (int i = 0; i < 26; ++i)
    {
        const float y = std::fmod (noise ((float) i) + (float) now * 0.035f, 1.15f) - 0.08f; const auto q = spot (Village::riverAt (y), y); const float w = (8.f + 22.f * std::max (0.f, y)) * (noise ((float) i + 9.f) * 1.6f - 0.8f), l = 5.f + 9.f * y;
        g.setColour (col::moon.withAlpha (0.22f)); g.drawLine (q.x + w - l, q.y, q.x + w + l, q.y, 1.2f);
    }

    // the fire, where you are
    const auto you = spot (v.youX, v.youY); const float fs = scaleAt (v.youY), flick = 0.86f + 0.09f * std::sin ((float) now * 9.1f) + 0.05f * std::sin ((float) now * 23.f) + 2.f * loud[kYou];
    const float glow = 175.f * fs * flick; g.setGradientFill (juce::ColourGradient (col::fire.withAlpha (0.33f), you.x, you.y - 8, col::fire.withAlpha (0.f), you.x + glow, you.y - 8, true)); g.fillEllipse (you.x - glow, you.y - 8 - glow * 0.5f, glow * 2, glow);
    if (proc.engine.visListening.load()) for (int k = 0; k < 3; ++k) { const float r = std::fmod ((float) now * 0.6f + (float) k / 3.f, 1.f); g.setColour (col::fire.withAlpha (0.5f * (1.f - r))); g.drawEllipse (you.x - r * 190, you.y - r * 80, r * 380, r * 160, 1.5f); }

    for (const auto& r : rings)   // songs spreading over the ground
    {
        const auto q = spot (r.x, r.y); const float reach = proc.raw ("reach"), far = (0.12f + 1.9f * reach * reach + 0.25f * reach) / 1.9f * a.getWidth(), R = std::min (far, 340.f) * std::sqrt (r.age);
        g.setColour (tuneColour (r.hue).withAlpha (0.42f * r.power * (1.f - r.age) * (1.f - r.age))); g.drawEllipse (q.x - R, q.y - R * 0.36f, 2 * R, R * 0.72f, 1.5f + 1.5f * (1.f - r.age));
    }

    std::array<int, kFolk + 1> order {}; int n = 0; for (int i = 0; i < kFolk; ++i) if (v.folk[(size_t) i].alive()) order[(size_t) n++] = i; order[(size_t) n++] = kFolk;   // from the back to the front, the fire among them
    auto depth = [&] (int i) { return i == kFolk ? v.youY : drawn[(size_t) i].y; };
    std::sort (order.begin(), order.begin() + n, [&] (int p, int q) { return depth (p) < depth (q); });
    for (int k = 0; k < n; ++k)
    {
        const int i = order[(size_t) k]; if (i < kFolk) { drawFolk (g, v.folk[(size_t) i], i); continue; }
        g.setColour (juce::Colour (0xff4a3226)); g.drawLine (you.x - 15 * fs, you.y + 3 * fs, you.x + 13 * fs, you.y - 3 * fs, 5.f * fs); g.drawLine (you.x - 13 * fs, you.y - 3 * fs, you.x + 15 * fs, you.y + 3 * fs, 5.f * fs);
        for (int f = 0; f < 3; ++f)
        {
            const float w = (f == 0 ? 13.f : f == 1 ? 8.5f : 4.5f) * fs, h = (f == 0 ? 34.f : f == 1 ? 23.f : 12.f) * fs * flick, sway = 3.f * fs * std::sin ((float) now * (6.f + (float) f) + (float) f);
            juce::Path p; p.startNewSubPath (you.x - w, you.y - 2); p.quadraticTo (you.x - w * 1.1f, you.y - h * 0.5f, you.x + sway, you.y - h); p.quadraticTo (you.x + w * 1.1f, you.y - h * 0.45f, you.x + w, you.y - 2); p.quadraticTo (you.x, you.y + 5 * fs, you.x - w, you.y - 2);
            g.setColour (f == 0 ? col::ember.withAlpha (0.9f) : f == 1 ? col::fire : juce::Colour (0xfffff1c4)); g.fillPath (p);
        }
        for (int s = 0; s < 6; ++s) { const float t = std::fmod ((float) now * 0.45f + noise ((float) s) , 1.f); g.setColour (col::fire.withAlpha (0.8f * (1.f - t))); g.fillEllipse (you.x + 16 * fs * std::sin (t * 5.f + (float) s * 2.f), you.y - 20 * fs - 74 * fs * t, 2.f, 2.f); }
        g.setColour (col::fire.withAlpha (0.9f)); g.setFont (written (13.f)); g.drawText ("you", juce::Rectangle<float> (you.x - 30, you.y + 7 * fs, 60, 16), juce::Justification::centred);
    }
    for (const auto& w : words)
    {
        const auto q = spot (w.x, w.y); const float s = scaleAt (w.y), x = q.x + 20 * std::sin (w.age * 3.f + w.x * 40.f), y = q.y - 62 * s - 40 * w.age;
        g.setColour (tuneColour (w.hue).brighter (0.3f).withAlpha (std::min (1.f, 2.4f * (1.f - w.age))));
        if (w.text == "*") { g.fillEllipse (x - 4, y + 11, 6, 4.5f); g.drawLine (x + 1.4f, y + 13, x + 1.4f, y + 2, 1.3f); juce::Path flag; flag.startNewSubPath (x + 1.4f, y + 2); flag.quadraticTo (x + 2, y + 5, x + 5.5f, y + 8); g.strokePath (flag, juce::PathStrokeType (1.4f)); continue; }
        g.setFont (written (15.f * s)); g.drawText (w.text, juce::Rectangle<float> (x - 30, y, 60, 18), juce::Justification::centred);
    }
    for (const auto& s : souls) { const auto q = spot (s.x, s.y); const float y = q.y - 20 - s.age * (q.y - 10.f), x = q.x + 14 * std::sin (s.age * 9.f), al = std::min (1.f, 5.f * (1.f - s.age)); g.setGradientFill (juce::ColourGradient (col::moon.withAlpha (0.7f * al), x, y, col::moon.withAlpha (0.f), x + 24, y, true)); g.fillEllipse (x - 24, y - 24, 48, 48); g.setColour (juce::Colours::white.withAlpha (al)); g.fillEllipse (x - 2.5f, y - 2.5f, 5, 5); }
    if (! proc.engine.visAlive.load()) { g.setColour (col::night.withAlpha (0.30f)); g.fillRect (getLocalBounds()); }
}

void Scene::drawFolk (juce::Graphics& g, const Creature& c, int slot)
{
    const auto at2 = drawn[(size_t) slot]; const auto p = spot (at2.x, at2.y); const float id = (float) (c.id % 1000);
    const bool alive = proc.engine.visAlive.load(), sings = loud[(size_t) slot] > 0.004f; const float open = std::clamp (mouth[(size_t) slot] * 1.6f, 0.f, 1.f), level = std::min (1.f, loud[(size_t) slot] * 5.f);
    const float grown = c.young() ? 0.5f + 0.5f * c.age / 0.16f : 1.f, s = scaleAt (at2.y) * (0.72f + 0.55f * c.size) * grown;
    const float walk = std::hypot (c.wx - c.x, c.wy - c.y) > 0.012f && ! sings ? 1.f : 0.f, bob = sings ? 3.f * level * std::sin ((float) now * 11.f + id) : (walk > 0 ? std::abs (std::sin ((float) now * 8.f + id)) * 3.f : 1.2f * std::sin ((float) now * 1.7f + id)), y0 = p.y;
    bool lit = litTune == 0; for (int k = 0; k < c.songs; ++k) lit = lit || c.song[(size_t) k].root == litTune;
    const float fade = lit ? 1.f : 0.35f; auto skin = colourOf (c); if (c.old()) skin = skin.withMultipliedSaturation (1.f - 0.6f * std::min (1.f, (c.age - 0.8f) * 5.f)).brighter (0.25f);
    const auto dark = skin.darker (0.75f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (p.x - 17 * s, y0 - 4 * s, 34 * s, 9 * s);
    if (picked == c.id || hover == c.id) { g.setColour (col::fire.withAlpha (picked == c.id ? 0.9f : 0.45f)); g.drawEllipse (p.x - 23 * s, y0 - 7 * s, 46 * s, 15 * s, 1.6f); }
    if (level > 0.02f || c.spark > 0) { const float R = (34.f + 20.f * level) * s; g.setGradientFill (juce::ColourGradient (skin.withAlpha (0.42f * std::max (level, c.spark > 0 ? 0.6f : 0.f) * fade), p.x, y0 - 20 * s, skin.withAlpha (0.f), p.x + R, y0 - 20 * s, true)); g.fillEllipse (p.x - R, y0 - 20 * s - R, 2 * R, 2 * R); }

    const float squash = 1.f + 0.10f * level * std::sin ((float) now * 13.f + id); float eyeY = 0, eyeGap = 5.5f, eyeR = 3.6f, mouthY = 0; const float top = y0 - bob;
    juce::Path body; const float tilt = 0.05f * std::sin ((float) now * 0.9f + id);
    auto fill = [&] (float height) { g.setGradientFill (juce::ColourGradient (skin.brighter (0.25f).withMultipliedAlpha (fade), p.x - 8 * s, top - height * s, dark.withMultipliedAlpha (fade), p.x + 6 * s, top, false)); g.fillPath (body, juce::AffineTransform::rotation (tilt, p.x, y0)); };
    auto oval = [&] (float x, float y, float w, float h) { body.addEllipse (p.x + (x - w / 2) * s, top + (y - h / 2) * s, w * s, h * s); };
    switch (c.kind)
    {
        case Hummer: oval (0, -15, 33 / squash, 31 * squash); fill (31); eyeY = -18; mouthY = -9; break;
        case Singer:
            body.startNewSubPath (p.x - 13 * s, top); body.cubicTo (p.x - 17 * s, top - 20 * s, p.x - 11 * s, top - 42 * s * squash, p.x, top - 42 * s * squash); body.cubicTo (p.x + 11 * s, top - 42 * s * squash, p.x + 17 * s, top - 20 * s, p.x + 13 * s, top); body.quadraticTo (p.x, top + 5 * s, p.x - 13 * s, top); fill (42); eyeY = -29; mouthY = -17; break;
        case Whistler:
            g.setColour (dark.withMultipliedAlpha (fade)); g.drawLine (p.x - 4 * s, y0, p.x - 3 * s, top - 10 * s, 1.5f * s); g.drawLine (p.x + 4 * s, y0, p.x + 3 * s, top - 10 * s, 1.5f * s);
            oval (0, -20, 21, 23 * squash); body.addTriangle (p.x + 7 * s, top - 14 * s, p.x + 19 * s, top - 11 * s, p.x + 6 * s, top - 8 * s); fill (32);
            for (int k = -1; k <= 1; ++k) { g.setColour (skin.brighter (0.2f).withMultipliedAlpha (fade)); g.drawLine (p.x + (float) k * 2 * s, top - 30 * s, p.x + (float) k * 5 * s, top - (38 + 4 * level) * s, 1.6f * s); } eyeY = -23; eyeGap = 4; eyeR = 3; mouthY = -15; break;
        case Croaker:
            oval (0, -9, 44, 20); oval (-10, -20, 12, 12); oval (10, -20, 12, 12); fill (24); { const float R = (7.f + 13.f * open) * s; g.setColour (skin.brighter (0.55f).withAlpha (0.75f * fade)); g.fillEllipse (p.x - R, top - 5 * s - R * 0.45f, 2 * R, R * 1.25f); } eyeY = -21; eyeGap = 10; mouthY = -11; break;
        case Chimer:
            body.startNewSubPath (p.x - 17 * s, top - 15 * s); body.cubicTo (p.x - 16 * s, top - 42 * s * squash, p.x + 16 * s, top - 42 * s * squash, p.x + 17 * s, top - 15 * s); body.quadraticTo (p.x, top - 9 * s, p.x - 17 * s, top - 15 * s); body.addRoundedRectangle (p.x - 5 * s, top - 14 * s, 10 * s, 14 * s, 4 * s); fill (38);
            g.setColour (juce::Colours::white.withAlpha ((0.25f + 0.6f * level) * fade)); g.drawLine (p.x - 9 * s, top - 28 * s, p.x - 5 * s, top - 33 * s, 2.f * s); g.strokePath (body, juce::PathStrokeType (1.f), juce::AffineTransform::rotation (tilt, p.x, y0)); eyeY = -20; eyeGap = 5; eyeR = 2.8f; mouthY = -14.5f; break;
        default:
            body.startNewSubPath (p.x - 8 * s, top); body.cubicTo (p.x - 11 * s, top - 30 * s, p.x - 8 * s, top - 52 * s * squash, p.x, top - 52 * s * squash); body.cubicTo (p.x + 8 * s, top - 52 * s * squash, p.x + 11 * s, top - 30 * s, p.x + 8 * s, top); body.closeSubPath(); fill (52);
            { juce::Path nose; nose.startNewSubPath (p.x, top - 34 * s); nose.quadraticTo (p.x + 3 * s, top - 22 * s, p.x + (14 + 4 * open) * s, top - (18 + 8 * open) * s); g.setColour (skin.brighter (0.35f).withMultipliedAlpha (fade)); g.strokePath (nose, juce::PathStrokeType (4.5f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); } eyeY = -40; eyeGap = 4; eyeR = 3; mouthY = -15; break;
    }
    // eyes: they blink, look where they are going, and shut when they put feeling into it
    const float blinkAt = std::fmod ((float) now + noise (id) * 5.f, 3.1f + 2.f * noise (id + 3.f)); const bool shut = ! alive || c.hushed || blinkAt < 0.12f || (sings && c.ear.bold > 0.4f && level > 0.25f) || c.age > 0.985f;
    const float look = std::clamp ((c.wx - c.x) * 12.f, -1.f, 1.f);
    for (int e = -1; e <= 1; e += 2)
    {
        const float ex = p.x + (float) e * eyeGap * s, ey = top + eyeY * s, r = eyeR * s * (c.young() ? 1.35f : 1.f);
        if (shut) { juce::Path l; l.addCentredArc (ex, ey - r * 0.3f, r, r * 0.8f, 0, juce::MathConstants<float>::pi * 0.6f, juce::MathConstants<float>::pi * 1.4f, true); g.setColour (col::night.withMultipliedAlpha (fade)); g.strokePath (l, juce::PathStrokeType (1.3f * s)); }
        else { g.setColour (juce::Colours::white.withMultipliedAlpha (fade)); g.fillEllipse (ex - r, ey - r, 2 * r, 2 * r); const float q = r * 0.55f; g.setColour (col::night); g.fillEllipse (ex - q + look * r * 0.35f, ey - q + 0.4f * s, 2 * q, 2 * q); }
    }
    if (c.kind == Hummer) { juce::Path m; m.startNewSubPath (p.x - 4 * s, top + mouthY * s); m.quadraticTo (p.x, top + (mouthY + 2.f + 2.f * level) * s, p.x + 4 * s, top + mouthY * s); g.setColour (col::night.withAlpha (fade)); g.strokePath (m, juce::PathStrokeType (1.4f * s)); }
    else if (c.kind == Singer) { const float w = (2.6f + 3.2f * open) * s, h = (1.2f + 6.5f * open) * s; g.setColour (juce::Colour (0xff3a1526).withAlpha (fade)); g.fillEllipse (p.x - w, top + mouthY * s - h * 0.5f, 2 * w, h); }
    else if (c.kind == Chimer && open > 0.05f) { g.setColour (col::night.withAlpha (0.8f * fade)); g.fillEllipse (p.x - 1.6f * s, top + mouthY * s, 3.2f * s, 3.2f * s * open); }
    if (c.old()) { g.setColour (juce::Colours::white.withAlpha (0.75f * fade)); juce::Path b; b.startNewSubPath (p.x - 5 * s, top + (mouthY + 4) * s); b.quadraticTo (p.x, top + (mouthY + 16) * s, p.x + 5 * s, top + (mouthY + 4) * s); b.closeSubPath(); if (c.kind != Whistler && c.kind != Reed) g.fillPath (b); else { g.drawLine (p.x - 8 * s, top + (eyeY - 6) * s, p.x - 2 * s, top + (eyeY - 5) * s, 2 * s); g.drawLine (p.x + 8 * s, top + (eyeY - 6) * s, p.x + 2 * s, top + (eyeY - 5) * s, 2 * s); } }
    const float head = top + (c.kind == Reed ? -60.f : c.kind == Singer ? -50.f : c.kind == Croaker ? -34.f : -44.f) * s;
    if (c.spark > 0) { const float k = (float) c.spark / (kTicks * 2); g.setColour (juce::Colour (0xfffff1c4).withAlpha (std::min (1.f, 2 * k))); for (int r = 0; r < 5; ++r) { const float an = (float) r / 5.f * 6.283f + (float) now * 2.f, d1 = (4 + 9 * (1 - k)) * s; g.drawLine (p.x + d1 * std::cos (an), head - 6 * s + d1 * std::sin (an), p.x + (d1 + 5 * s) * std::cos (an), head - 6 * s + (d1 + 5 * s) * std::sin (an), 1.6f); } }
    if (c.hushed || ! alive) { g.setColour (col::muted.withAlpha (0.8f)); g.setFont (written (12.f * s + 2)); const float zz = std::fmod ((float) now * 0.4f + noise (id), 1.f); g.drawText ("z", juce::Rectangle<float> (p.x + 8 * s + 6 * zz, head - 14 * zz, 14, 16), juce::Justification::centred); }
    if (c.kept) { g.setColour (col::fire.withAlpha (fade)); g.drawEllipse (p.x - 10 * s, head - 2 * s, 20 * s, 6 * s, 1.7f); }
    if (picked == c.id || hover == c.id) { g.setColour (col::text); g.setFont (written (14.f)); g.drawText (c.name, juce::Rectangle<float> (p.x - 50, y0 + 5 * s, 100, 17), juce::Justification::centred); }
}

// ------------------------------------------------------------------ hands
const Creature* Scene::at (juce::Point<float> q) const
{
    const Creature* best = nullptr; float front = -1;
    for (int i = 0; i < kFolk; ++i)
    {
        const auto& c = v.folk[(size_t) i]; if (! c.alive()) continue;
        const auto p = spot (drawn[(size_t) i].x, drawn[(size_t) i].y); const float s = scaleAt (drawn[(size_t) i].y) * (0.72f + 0.55f * c.size) * (c.young() ? 0.75f : 1.f);
        if (std::abs (q.x - p.x) < 21 * s && q.y < p.y + 7 * s && q.y > p.y - 48 * s && drawn[(size_t) i].y > front) { front = drawn[(size_t) i].y; best = &c; }
    }
    return best;
}

void Scene::mouseMove (const juce::MouseEvent& e) { const auto* c = at (e.position); hover = c ? c->id : 0; const bool you = spot (v.youX, v.youY).getDistanceFrom (e.position) < 26; setMouseCursor (c || you ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }

void Scene::mouseDown (const juce::MouseEvent& e)
{
    moved = false; dragging = 0; draggingYou = false;
    const auto* c = at (e.position);
    if (c != nullptr && e.mods.isPopupMenu())
    {
        picked = c->id; if (onPick) onPick (picked);
        juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addSectionHeader (c->name);
        m.addItem (1, "Never grows old", true, c->kept); m.addItem (2, "Hush", true, c->hushed); m.addSeparator(); m.addItem (3, "Send away");
        m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<Scene> (this), id = c->id, kept = c->kept, hushed = c->hushed] (int r)
        { if (safe == nullptr) return; if (r == 1) safe->proc.tell (Command::Keep, id, kept ? 0.f : 1.f); if (r == 2) safe->proc.tell (Command::Hush, id, hushed ? 0.f : 1.f); if (r == 3) safe->proc.tell (Command::SendAway, id); });
        return;
    }
    if (c != nullptr) { dragging = c->id; picked = c->id; if (onPick) onPick (picked); }
    else if (spot (v.youX, v.youY).translated (0, -12).getDistanceFrom (e.position) < 28) draggingYou = true;
    else { picked = 0; if (onPick) onPick (0); }
}

void Scene::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 5 && ! moved) return;
    moved = true; const auto q = back (e.position); const float x = std::clamp (q.x, 0.03f, 0.97f), y = std::clamp (q.y, 0.06f, 0.94f);
    if (draggingYou) proc.tell (Command::MoveYou, 0, x, y);
    else if (dragging) { for (int i = 0; i < kFolk; ++i) if (v.folk[(size_t) i].id == dragging) drawn[(size_t) i] = { x, y }; proc.tell (Command::Move, dragging, x, y); }
}

void Scene::mouseUp (const juce::MouseEvent&)
{
    if (dragging && ! moved)   // a click: what do you sing?
        for (auto& c : v.folk) if (c.id == dragging && c.songs > 0)
        {
            int best = 0; for (int k = 1; k < c.songs; ++k) if (c.liking[(size_t) k] > c.liking[(size_t) best]) best = k;
            if (c.singing < 0) proc.hear (c.song[(size_t) best], c.kind, c.size);
        }
    dragging = 0; draggingYou = false;
}

juce::String Scene::about (const Creature& c, const Village& v)
{
    juce::String t (c.name); t << (c.young() ? ", a young " : c.old() ? ", an old " : ", a ") << juce::String (kKindName[c.kind]).toLowerCase() << ": " << kKindAbout[c.kind] << ".\n";
    t << (c.ear.accurate > 0.7f ? "Remembers well" : c.ear.accurate < 0.35f ? "Forgets easily" : "Remembers so-so") << (c.ear.bold > 0.65f ? ", likes a big jump" : c.ear.bold < 0.35f ? ", smooths things over" : "") << (c.ear.ornate > 0.6f ? ", can't leave a long note alone" : "") << (c.ear.steady < 0.3f ? ", sings with a skip" : "") << (c.curiosity > 0.75f ? ", picks up everything" : c.curiosity < 0.35f ? ", sticks to its own" : "") << ".\n";
    if (c.songs == 0) t << "Knows no songs yet.";
    else { t << "Sings "; for (int k = 0; k < c.songs; ++k) { const auto* tune = v.tuneOf (c.song[(size_t) k].root); t << (k == 0 ? "" : k + 1 == c.songs ? " and " : ", ") << (tune == nullptr ? juce::String ("something of its own") : tune->fromYou ? juce::String ("your tune") : juce::String (tune->by) == c.name ? juce::String ("its own call") : juce::String (tune->by) + "'s call"); } t << "."; }
    return t;
}

juce::String Scene::getTooltip()
{
    const auto q = getMouseXYRelative().toFloat();
    if (const auto* c = at (q)) return about (*c, v) + "\nClick to hear it, drag to move it, right-click for more";
    if (spot (v.youX, v.youY).translated (0, -12).getDistanceFrom (q) < 28) return "You, by the fire. Whoever sits near hears what you play. Drag to sit somewhere else: it is also where you listen from";
    return {};
}
} // namespace hsui
