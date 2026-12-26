#include "PluginEditor.h"
#include "Eyes.h"
#include "BinaryData.h"

namespace
{
const juce::Colour LIME (0xffb6ff2e), PINK (0xffff4fb4), CYAN (0xff35e0e6), ORANGE (0xffff9a2e), PURPLE (0xff8a3ffc), LILAC (0xffa884ff), PALE (0xffeadcff);
const char* const modeNames[10] = { "BPM DOWN", "BPM UP", "TAPE STOP", "STUTTER", "REVERSE", "GATE", "FILTRO", "ESPA\xc3\x87O", "SCRATCH", "RISER" };
const juce::Colour modeCol[10] = { CYAN, ORANGE, PINK, LIME, LILAC, CYAN, ORANGE, LILAC, LIME, PINK };
const char* const knobId[6] = { "target", "tempo", "curve", "fx", "riser", "mix" };
const char* const knobName[6] = { "ALVO", "TEMPO", "CURVA", "FX", "RISER", "MIX" };
const float knobX[6] = { 92, 222, 352, 728, 858, 988 };
const juce::Colour knobCol[6] = { LIME, CYAN, ORANGE, LILAC, PINK, LIME };
constexpr float TAU = juce::MathConstants<float>::twoPi, CX = 540, CY = 286, GX = 906, GY = 288;
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
}

TimeWarpEditor::TimeWarpEditor (TimeWarpProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    plateOff = juce::ImageFileFormat::loadFrom (BinaryData::plate_off_jpg, (size_t) BinaryData::plate_off_jpgSize);
    plateOn = juce::ImageFileFormat::loadFrom (BinaryData::plate_on_jpg, (size_t) BinaryData::plate_on_jpgSize);
    anton = juce::Typeface::createSystemTypefaceFor (BinaryData::AntonRegular_ttf, (size_t) BinaryData::AntonRegular_ttfSize);
    lastDrops = proc.engine.uiDrops;
    loadDance (0);
    setOpaque (true);
    setResizable (false, false);          // tamanho unico: a janela nao estica
    setSize (fixedW, fixedH);
    lastMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (30);
}

TimeWarpEditor::~TimeWarpEditor()
{
    stopTimer();
    if (holding) { auto* w = par ("warp"); w->setValueNotifyingHost (0.0f); w->endChangeGesture(); }
}

void TimeWarpEditor::resized() { cacheOff = {}; cacheOn = {}; }

juce::Rectangle<int> TimeWarpEditor::area (float x, float y, float w, float h) const
{
    const float s = (float) getWidth() / W;
    return juce::Rectangle<float> (x * s, y * s, w * s, h * s).getSmallestIntegerContainer().expanded (1);
}

// os quadros ficam em JPEG na memoria e so o atual e aberto (plugin leve)
void TimeWarpEditor::loadDance (int f)
{
    if (f == danceFrame) return;
    danceFrame = f; auto* d = reinterpret_cast<const juce::uint8*> (BinaryData::anim_bin);
    const auto a = juce::ByteOrder::littleEndianInt (d + 4 + f * 4), b = juce::ByteOrder::littleEndianInt (d + 8 + f * 4);
    danceImg = juce::ImageFileFormat::loadFrom (d + a, (size_t) (b - a));
}

void TimeWarpEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes(); const float dt = juce::jlimit (0.0f, 0.1f, (float) ((now - lastMs) * 0.001)); lastMs = now;
    auto& e = proc.engine; const bool active = e.uiActive, play = proc.hostPlaying; const int m = proc.currentPreset() / 100;
    clock += dt; float r = e.uiRate; prog = e.uiProg;
    if (active && m == mtw::Scratch) r = juce::jmax (0.05f, 1 + 0.95f * std::sin (clock * 13));
    rate += (r - rate) * juce::jmin (1.0f, dt * 24); glow += ((active ? 1.0f : 0.0f) - glow) * juce::jmin (1.0f, dt * 10); drop = juce::jmax (0.0f, drop - dt * 1.3f);
    if (e.uiDrops != lastDrops) { lastDrops = e.uiDrops; drop = 1; dance = 54; }
    const bool move = play || active || drop > 0;
    if (move)
    {
        const float b = dt * (float) proc.hostBpm / 60 * rate * (active && m == mtw::Reverse ? -1.0f : 1.0f);
        dance = std::fmod (dance + b * 6 + 96, 96.0f); vinyl = std::fmod (vinyl + b * 1.5f, TAU);
        const float ph = (float) (proc.hostPpq - std::floor (proc.hostPpq.load())); beat = play ? std::pow (1 - ph, 3.0f) : 0;
    }
    else beat = 0;
    const int f = juce::jlimit (0, 95, (int) dance); loadDance (f);

    if (move || wasActive || first || glow > 0.01f)
    {
        repaint (area (22, 96, 336, 384)); repaint (area (355, 98, 396, 386)); repaint (area (752, 134, 310, 310)); repaint (area (430, 20, 470, 60));
    }
    juce::String s; s << proc.currentPreset() << (int) active << (int) (val ("warp") > 0.5f) << (int) val ("bypass") << (int) val ("auto");
    for (auto* id : knobId) s << juce::String (val (id), 3);
    if (s != lastState) { lastState = s; repaint(); }
    wasActive = active; first = false;
}

// ---------------------------------------------------------------- desenho
void TimeWarpEditor::text (juce::Graphics& g, const juce::String& s, float x, float y, float size, juce::Colour c, juce::Justification j, float maxW, float gl) const
{
    juce::Font f (juce::FontOptions (anton).withPointHeight (size));
    const float w = maxW > 0 ? maxW : 600.0f; auto r = juce::Rectangle<float> (w, size * 1.6f).withCentre ({ x, y - size * 0.01f });
    if (j.testFlags (juce::Justification::left)) r.setX (x);
    g.setFont (f);
    if (gl > 0) { g.setColour (c.withAlpha (0.10f * gl)); for (int i = 0; i < 8; ++i) g.drawFittedText (s, r.translated (2.2f * std::cos (i * TAU / 8), 2.2f * std::sin (i * TAU / 8)).toNearestInt(), j, 1, 0.6f); }
    g.setColour (c); g.drawFittedText (s, r.toNearestInt(), j, 1, 0.6f);
}

void TimeWarpEditor::light (juce::Graphics& g, float x, float y, float r, juce::Colour c, float a) const
{
    if (a <= 0.004f) return;
    juce::ColourGradient gr (c.withAlpha (juce::jmin (1.0f, a)), x, y, c.withAlpha (0.0f), x + r, y, true); gr.addColour (0.35, c.withAlpha (juce::jmin (1.0f, a) * 0.42f));
    g.setGradientFill (gr); g.fillEllipse (x - r, y - r, r * 2, r * 2);
}

void TimeWarpEditor::drawPlate (juce::Graphics& g, bool on) const { g.drawImage (on ? cacheOn : cacheOff, juce::Rectangle<float> (W, H)); }

void TimeWarpEditor::paint (juce::Graphics& g)
{
    const float s = (float) getWidth() / W, ps = juce::jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor() );
    const int cw = juce::jmin (1620, juce::roundToInt ((float) getWidth() * ps)), ch = juce::jmin (1140, juce::roundToInt ((float) getHeight() * ps));
    if (cacheOff.getWidth() != cw) { cacheOff = plateOff.rescaled (cw, ch, juce::Graphics::highResamplingQuality); cacheOn = plateOn.rescaled (cw, ch, juce::Graphics::highResamplingQuality); }
    g.drawImage (cacheOff, getLocalBounds().toFloat());
    const auto clip = g.getClipBounds(); g.addTransform (juce::AffineTransform::scale (s));
    if (clip.intersects (area (420, 14, 644, 72))) drawDisplay (g);
    if (clip.intersects (area (22, 96, 336, 384))) drawWindow (g);
    if (clip.intersects (area (355, 98, 396, 386))) drawPlatter (g);
    if (clip.intersects (area (752, 134, 310, 310))) drawGauge (g);
    if (clip.intersects (area (14, 484, 1052, 72))) drawPads (g);
    if (clip.intersects (area (14, 560, 1052, 190))) drawPanel (g);
}

void TimeWarpEditor::drawDisplay (juce::Graphics& g)
{
    const int p = proc.currentPreset(), m = p / 100; const auto c = modeCol[m];
    if (drop > 0) text (g, "DROP!", 664, 50, 42, LIME, juce::Justification::centred, 330, 1);
    else if (proc.engine.uiActive)
    {
        const int n = juce::jmax (0, (int) std::ceil (mtw::tempoBeats[juce::roundToInt (val ("tempo"))] * (1 - prog) - 0.001f));
        text (g, prog >= 1 ? juce::String ("SOLTE PARA O DROP") : u8 (modeNames[m]) + "  DROP EM " + juce::String (n), 664, 40, 25, c, juce::Justification::centred, 340, 0.8f);
        for (int i = 0; i < 32; ++i) { g.setColour ((float) i < prog * 32 ? (i > 25 ? PINK : c) : juce::Colour (0xff2a2038)); g.fillRect (498 + (float) i * 10.4f, 59.0f, 8.0f, 8.0f); }
    }
    else { text (g, TimeWarpProcessor::presetName (p), 664, 40, 26, c, juce::Justification::centred, 340, 0.8f); text (g, u8 (modeNames[m]) + "   " + juce::String (p + 1).paddedLeft ('0', 4) + " / 1000", 664, 65, 14, juce::Colour (0xffcbb9ea)); }
    const bool by = val ("bypass") > 0.5f; const auto bc = by ? juce::Colour (0xffff3b3b) : LIME; light (g, 944, 49, 22, bc, 0.4f); g.setColour (bc); g.fillEllipse (938, 43, 12, 12); text (g, by ? "BYPASS" : "ATIVO", 1000, 50, 20, juce::Colour (0xffd9cdf0), juce::Justification::centred, 90);
}

void TimeWarpEditor::drawWindow (juce::Graphics& g)
{
    juce::Graphics::ScopedSaveState ss (g); juce::Path cl; cl.addRoundedRectangle (34, 108, 310, 360, 9); g.reduceClipRegion (cl);
    const bool active = proc.engine.uiActive; const int m = proc.currentPreset() / 100; const float up = active ? juce::jmax (0.0f, rate - 1) : 0;
    const float z = 1.015f + up * 0.02f + drop * 0.05f, w = 310 * z, h = 360 * z, ox = 34 - (w - 310) / 2 + std::sin (clock * 70) * up * 3, oy = 108 - (h - 360) / 2 + std::cos (clock * 61) * up * 2;
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality); g.drawImage (danceImg, juce::Rectangle<float> (ox, oy, w, h));
    light (g, ox + w / 2, oy + h * 0.93f, 140, active ? modeCol[m] : PURPLE, 0.06f + beat * 0.22f + glow * 0.14f);
    const auto* e = etEyes[juce::jlimit (0, 95, danceFrame)]; const auto ec = drop > 0 ? LIME : active ? modeCol[m] : juce::Colour (0xffc04bff); const float ea = drop > 0 ? 0.4f + drop * 0.5f : 0.12f + beat * 0.3f + glow * (0.35f + prog * 0.35f);
    if (e[0] >= 0) for (int j = 0; j < 4; j += 2) light (g, ox + e[j] * w, oy + e[j + 1] * h, 14 + glow * prog * 18 + drop * 20, ec, ea);
    if (drop > 0) { g.setColour (juce::Colour (0xffc8ff5a).withAlpha (drop * 0.16f)); g.fillRect (34, 108, 310, 360); }
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.8f), 0, 108, juce::Colours::transparentBlack, 0, 138, false)); g.fillRect (34, 108, 310, 30);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.65f), 34, 0, juce::Colours::transparentBlack, 55, 0, false)); g.fillRect (34, 108, 21, 360);
    juce::Path r; r.addTriangle (34, 108, 190, 108, 34, 400); r.startNewSubPath (214, 108); r.lineTo (246, 108); r.lineTo (60, 468); r.lineTo (34, 468); r.lineTo (34, 440); r.closeSubPath();
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), 34, 108, juce::Colours::white.withAlpha (0.0f), 240, 360, false)); g.fillPath (r);
}

void TimeWarpEditor::drawPlatter (juce::Graphics& g)
{
    const auto rc = rate > 1.03f ? ORANGE : rate < 0.97f ? CYAN : PURPLE; const float a = 0.3f + beat * 0.3f + glow * 0.4f;
    for (int i = 0; i < 4; ++i) { g.setColour (rc.withAlpha (a * (i == 3 ? 0.9f : 0.12f))); const float t = i == 3 ? 4.0f : 18.0f - (float) i * 4; g.drawEllipse (CX - 177, CY - 177, 354, 354, t); }
    { juce::Graphics::ScopedSaveState ss (g); juce::Path c; c.addEllipse (CX - 173.5f, CY - 173.5f, 347, 347); c.addEllipse (692, 100, 60, 60); c.addRectangle (699, 150, 22, 115); c.setUsingNonZeroWinding (true); g.reduceClipRegion (c); drawPlate (g, false); }
    // marcas do aro
    for (int i = 0; i < 48; ++i)
    {
        const float q = vinyl + (float) i / 48 * TAU, x = CX + std::cos (q) * 166, y = CY + std::sin (q) * 166;
        if ((std::abs (x - 706) < 9 && y < 268) || std::hypot (x - 699, y - 268) < 9) continue;
        g.setColour (juce::Colour (0xff4a4554)); g.fillEllipse (x - 3, y - 3, 6, 6); g.setColour (juce::Colour (0xff8d8798)); g.fillEllipse (x - 1.4f, y - 1.2f, 4, 4);
    }
    // selo do disco
    { juce::Graphics::ScopedSaveState ss (g); g.addTransform (juce::AffineTransform::rotation (vinyl).translated (CX, CY));
      const auto mc = modeCol[proc.currentPreset() / 100]; g.setColour (juce::Colour (0xff7a2ad6)); g.fillEllipse (-50, -50, 100, 100); g.setColour (mc);
      for (int i = 0; i < 2; ++i) { juce::Path w; w.addPieSegment (-50, -50, 100, 100, 1.8f + (float) i * TAU / 2, 2.85f + (float) i * TAU / 2, 0); g.fillPath (w); }
      g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (-49, -49, 98, 98, 1.5f); g.drawEllipse (-33, -33, 66, 66, 1.5f);
      g.setColour (juce::Colour (0xfff4eefc)); g.fillEllipse (-20, -20, 40, 40); g.setColour (juce::Colour (0xffff3fa8)); g.fillEllipse (-12, -12, 24, 24);
      const juce::String t = u8 ("MONSTER SOUND BR \xe2\x80\xa2 "); g.setFont (juce::Font (juce::FontOptions (anton).withPointHeight (10))); g.setColour (juce::Colours::white);
      for (int i = 0; i < t.length(); ++i) { juce::Graphics::ScopedSaveState s2 (g); g.addTransform (juce::AffineTransform::rotation ((float) i / (float) t.length() * TAU)); g.drawText (t.substring (i, i + 1), juce::Rectangle<float> (-10, -49, 20, 16), juce::Justification::centred, false); }
      g.setColour (juce::Colours::white.withAlpha (0.16f)); for (int i = 0; i < 26; ++i) { const float q = (float) i * 2.4f, r = 62 + (float) ((i * 37) % 90); g.fillRect (std::cos (q) * r, std::sin (q) * r, i % 5 ? 1.2f : 5.0f, 0.9f); } }
    juce::ColourGradient gr (juce::Colours::white.withAlpha (0.24f), CX - 40, CY - 45, juce::Colours::black.withAlpha (0.4f), CX + 35, CY + 45, false); gr.addColour (0.45, juce::Colours::transparentWhite); g.setGradientFill (gr); g.fillEllipse (CX - 50, CY - 50, 100, 100);
    { juce::Graphics::ScopedSaveState ss (g); juce::Path c; c.addEllipse (CX - 7, CY - 7, 14, 14); g.reduceClipRegion (c); drawPlate (g, false); }
}

void TimeWarpEditor::drawGauge (juce::Graphics& g)
{
    const float bpm = (float) proc.hostBpm * rate; const bool active = proc.engine.uiActive;
    for (int i = 0; i <= 6; ++i) { const float q = 2.45f + (float) i / 6 * 4.52f; text (g, juce::String (i * 50), GX + std::cos (q) * 82, GY + std::sin (q) * 82, 17, juce::Colour (0xffe9dffb), juce::Justification::centred, 60); }
    text (g, "BPM", GX, GY + 38, 14, juce::Colour (0xff8f7fb0), juce::Justification::centred, 60);
    const float na = 2.45f + juce::jlimit (0.0f, 1.0f, bpm / 300) * 4.52f + std::sin (clock * 50) * glow * 0.01f; juce::Path n; n.startNewSubPath (-26, -5); n.lineTo (116, -1.2f); n.lineTo (116, 1.2f); n.lineTo (-26, 5); n.closeSubPath();
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillPath (n, juce::AffineTransform::rotation (na).translated (GX + 5, GY + 7)); g.setColour (juce::Colour (0xffff2f97).withAlpha (0.18f)); g.strokePath (n, juce::PathStrokeType (6), juce::AffineTransform::rotation (na).translated (GX, GY)); g.setColour (juce::Colour (0xffff4aa5)); g.fillPath (n, juce::AffineTransform::rotation (na).translated (GX, GY));
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillEllipse (GX - 17, GY - 12, 34, 34); juce::ColourGradient k (juce::Colours::white, GX - 5, GY - 6, juce::Colour (0xff2c2735), GX + 13, GY + 9, true); k.addColour (0.4, juce::Colour (0xffaaa3b8)); g.setGradientFill (k); g.fillEllipse (GX - 16, GY - 16, 32, 32);
    text (g, juce::String (bpm, 1), GX, GY + 83, 33, active ? juce::Colour (0xffff5fb8) : LIME, juce::Justification::centred, 112, 0.9f);
    juce::Graphics::ScopedSaveState ss (g); juce::Path c; c.addEllipse (GX - 133, GY - 133, 266, 266); g.reduceClipRegion (c); juce::Path v; v.addEllipse (-130, -84, 260, 168); g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.2f), GX - 40, GY - 135, juce::Colours::white.withAlpha (0.01f), GX, GY, false)); g.fillPath (v, juce::AffineTransform::rotation (-0.35f).translated (GX - 30, GY - 78));
}

void TimeWarpEditor::drawPads (juce::Graphics& g)
{
    const int m = proc.currentPreset() / 100;
    for (int i = 0; i < 10; ++i)
    {
        const float x = 20 + (float) i * 104.4f; const bool on = i == m;
        if (on) { light (g, x + 49, 520, 92, modeCol[i], 0.3f); juce::Graphics::ScopedSaveState ss (g); juce::Path c; c.addRoundedRectangle (x + 2, 493, 94, 54, 10); g.reduceClipRegion (c); drawPlate (g, true); }
        text (g, u8 (modeNames[i]), x + 49, 521, 17, on ? juce::Colour (0xff12071f) : juce::Colour (0xffcdbfe6), juce::Justification::centred, 86);
    }
}

void TimeWarpEditor::drawPanel (juce::Graphics& g)
{
    const int m = proc.currentPreset() / 100;
    for (int i = 0; i < 6; ++i)
    {
        const float x = knobX[i], y = 648, v = par (knobId[i])->getValue(); text (g, knobName[i], x, 578, 17, juce::Colour (0xffe4d8f7), juce::Justification::centred, 100);
        for (int j = 0; j <= 20; ++j) { const float q = 2.36f + (float) j / 20 * 4.71f, lx = x + std::cos (q) * 51, ly = y + std::sin (q) * 51; const bool on = (float) j / 20 <= v + 0.01f; if (on) light (g, lx, ly, 9, knobCol[i], 0.4f); g.setColour (on ? knobCol[i] : juce::Colour (0xff0b0810)); g.fillEllipse (lx - 2.1f, ly - 2.1f, 4.2f, 4.2f); }
        const float q = 2.36f + v * 4.71f; juce::Path l; l.startNewSubPath (x + std::cos (q) * 13, y + std::sin (q) * 13); l.lineTo (x + std::cos (q) * 27, y + std::sin (q) * 27); g.setColour (juce::Colours::black.withAlpha (0.6f)); g.strokePath (l, juce::PathStrokeType (7, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); g.setColour (knobCol[i]); g.strokePath (l, juce::PathStrokeType (4, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::String t; const int pc = juce::roundToInt (v * 100);
        if (i == 0) t = m == mtw::BpmUp ? "+" + juce::String (juce::roundToInt (v * 150)) + "%" : m == mtw::BpmDown ? "-" + juce::String (juce::roundToInt (juce::jmin (0.96f, v) * 100)) + "%" : juce::String (pc) + "%";
        else if (i == 1) t = par ("tempo")->getCurrentValueAsText() + " COMP"; else if (i == 2) t = v < 0.33f ? "LINEAR" : v < 0.66f ? "SUAVE" : "BRUTA"; else t = i == 4 && pc < 1 ? juce::String ("OFF") : juce::String (pc) + "%";
        text (g, t, x, 721, 17, knobCol[i], juce::Justification::centred, 94, 0.6f);
    }
    const bool on = val ("warp") > 0.5f || proc.engine.uiActive;
    light (g, 540, 648, on ? 170.0f : 130.0f, on ? LIME : PINK, on ? 0.3f : 0.12f);
    { juce::Graphics::ScopedSaveState ss (g); juce::Path c; c.addRoundedRectangle (424, 586, 232, 124, 40); g.reduceClipRegion (c); drawPlate (g, on); }
    text (g, "WARP", 540, on ? 653.0f : 650.0f, 54, juce::Colours::black.withAlpha (on ? 0.0f : 0.5f)); text (g, "WARP", 540, on ? 651.0f : 647.0f, 54, on ? juce::Colour (0xff1c2a00) : juce::Colours::white);
    const bool au = val ("auto") > 0.5f; const auto ac = au ? LIME : juce::Colour (0xff3a3048); if (au) light (g, 452, 729, 16, LIME, 0.5f); g.setColour (ac); g.fillEllipse (447, 724, 10, 10); g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (447, 724, 10, 10, 1.2f);
    text (g, au ? "AUTO DROP LIGADO" : "SEGURE E SOLTE NO DROP", 548, 729, 14, au ? LIME : juce::Colour (0xffcbb9ea), juce::Justification::centred, 180);
}

// ---------------------------------------------------------------- mouse
int TimeWarpEditor::knobAt (juce::Point<float> p) const { if (p.y > 562 && p.y < 742) for (int i = 0; i < 6; ++i) if (std::abs (p.x - knobX[i]) < 60) return i; return -1; }

void TimeWarpEditor::mouseMove (const juce::MouseEvent& e)
{
    const auto p = toDesign (e); const bool hand = (p.y < 90 && p.x > 420) || (p.y > 488 && p.y < 552) || (p.y > 584 && p.x > 420 && p.x < 660);
    setMouseCursor (hand ? juce::MouseCursor::PointingHandCursor : knobAt (p) >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
}

void TimeWarpEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = toDesign (e); auto toggle = [this] (const char* id) { auto* q = par (id); q->beginChangeGesture(); q->setValueNotifyingHost (q->getValue() > 0.5f ? 0.0f : 1.0f); q->endChangeGesture(); };
    if (p.y < 90)
    {
        if (p.x > 430 && p.x < 486) proc.loadPreset ((proc.currentPreset() + 999) % 1000);
        else if (p.x > 842 && p.x < 900) proc.loadPreset ((proc.currentPreset() + 1) % 1000);
        else if (p.x >= 486 && p.x <= 842) presetMenu();
        else if (p.x > 915) toggle ("bypass");
        return;
    }
    if (p.y > 488 && p.y < 552) { const int i = juce::jlimit (0, 9, (int) ((p.x - 20) / 104.4f)); proc.loadPreset (i * 100 + proc.currentPreset() % 100); return; }
    if (p.x > 420 && p.x < 660 && p.y > 584 && p.y < 714)
    {
        auto* w = par ("warp"); holding = val ("auto") < 0.5f; w->beginChangeGesture(); w->setValueNotifyingHost (1.0f); if (! holding) w->endChangeGesture(); return;
    }
    if (p.x > 420 && p.x < 660 && p.y >= 714 && p.y < 744) { toggle ("auto"); return; }
    dragKnob = knobAt (p); if (dragKnob >= 0) { auto* q = par (knobId[dragKnob]); dragStart = q->getValue(); q->beginChangeGesture(); }
}

void TimeWarpEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragKnob < 0) return;
    par (knobId[dragKnob])->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 700.0f : 160.0f)));
}

void TimeWarpEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragKnob >= 0) par (knobId[dragKnob])->endChangeGesture();
    dragKnob = -1;
    if (holding) { holding = false; auto* w = par ("warp"); w->setValueNotifyingHost (0.0f); w->endChangeGesture(); }
}

void TimeWarpEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int i = knobAt (toDesign (e)); if (i < 0) return;
    const auto& v = mtw::variant (proc.currentPreset()); const float d[6] = { v.target, (float) v.tempo, v.curve, v.fx, v.riser, 1.0f }; auto* q = par (knobId[i]); q->setValueNotifyingHost (q->convertTo0to1 (d[i]));
}

void TimeWarpEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const auto p = toDesign (e); const int i = knobAt (p); const float dir = w.deltaY > 0 ? 1.0f : w.deltaY < 0 ? -1.0f : 0.0f; if (dir == 0) return;
    if (p.y < 90 && p.x > 420 && p.x < 906) { proc.loadPreset ((proc.currentPreset() + (dir > 0 ? 999 : 1)) % 1000); return; }
    if (i >= 0 && dragKnob < 0) { auto* q = par (knobId[i]); q->beginChangeGesture(); q->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, q->getValue() + dir * (i == 1 ? 1.0f / 9 : 0.03f))); q->endChangeGesture(); }
}

void TimeWarpEditor::presetMenu()
{
    juce::PopupMenu m; const int cur = proc.currentPreset(); m.addItem (2000, u8 ("Efeito aleat\xc3\xb3rio")); m.addSeparator();
    for (int a = 0; a < 10; ++a)
    {
        juce::PopupMenu c;
        for (int b = 0; b < 10; ++b) { juce::PopupMenu v; for (int f = 0; f < 10; ++f) { const int i = a * 100 + b * 10 + f; v.addItem (i + 1, TimeWarpProcessor::presetName (i), true, i == cur); } c.addSubMenu (u8 (mtw::variant (a * 100 + b * 10).name), v, true, nullptr, cur / 10 == a * 10 + b); }
        m.addSubMenu (u8 (modeNames[a]), c, true, nullptr, cur / 100 == a);
    }
    auto safe = juce::Component::SafePointer<TimeWarpEditor> (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (area (486, 20, 356, 58))), [safe] (int r) { if (safe == nullptr || r == 0) return; safe->proc.loadPreset (r == 2000 ? juce::Random::getSystemRandom().nextInt (1000) : r - 1); });
}
