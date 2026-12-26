#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout TimeWarpProcessor::layout()
{
    APVTS::ParameterLayout l;
    const auto& v = mtw::variant (0);
    auto pct = [] (const char* id, const char* name, float def)
    {
        return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (0.0f, 1.0f), def,
            juce::AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float x, int) { return juce::String (juce::roundToInt (x * 100)); })
                .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue() / 100.0f; }));
    };
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "warp", 1 }, "WARP", false));
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "preset", 1 }, "Preset", 0, 999, 0,
        juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int i, int) { return juce::String (i + 1) + " " + presetName (i); })));
    l.add (pct ("target", "Alvo", v.target));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "tempo", 1 }, "Tempo", juce::StringArray { "1/4", "1/2", "1", "2", "3", "4", "6", "8", "12", "16" }, v.tempo));
    l.add (pct ("curve", "Curva", v.curve));
    l.add (pct ("fx", "FX", v.fx));
    l.add (pct ("riser", "Riser", v.riser));
    l.add (pct ("mix", "Mix", 1.0f));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "auto", 1 }, "Auto Drop", false));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

TimeWarpProcessor::TimeWarpProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MonsterTimeWarp", layout())
{
    auto r = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pWarp = r ("warp"); pAuto = r ("auto"); pBypass = r ("bypass"); pPreset = r ("preset"); pTarget = r ("target");
    pTempo = r ("tempo"); pCurve = r ("curve"); pFx = r ("fx"); pRiser = r ("riser"); pMix = r ("mix");
    startTimerHz (30);
}

juce::String TimeWarpProcessor::presetName (int i) { return juce::String::fromUTF8 (mtw::variant (i).name) + " " + juce::String::fromUTF8 (mtw::flavour (i).name); }

bool TimeWarpProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto o = b.getMainOutputChannelSet();
    return o == b.getMainInputChannelSet() && (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono());
}

void TimeWarpProcessor::prepareToPlay (double sr, int block)
{
    engine.prepare (sr);
    scratch.assign ((size_t) juce::jmax (block, 8192), 0.0f);
}

void TimeWarpProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int total = buf.getNumSamples();
    if (total == 0 || buf.getNumChannels() == 0 || scratch.empty()) return;

    mtw::Host h; h.bpm = hostBpm.load();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) h.bpm = *b;
            h.playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) h.ppq = *q; else h.playing = false;
        }
    if (! (h.bpm > 1.0)) h.bpm = 145.0;
    hostBpm = h.bpm; hostPpq = h.ppq; hostPlaying = h.playing;

    mtw::Knobs k;
    k.preset = juce::roundToInt (pPreset->load()); k.tempo = juce::roundToInt (pTempo->load());
    k.target = *pTarget; k.curve = *pCurve; k.fx = *pFx; k.riser = *pRiser; k.mix = *pMix;
    k.autoDrop = *pAuto > 0.5f; k.warp = *pWarp > 0.5f && *pBypass < 0.5f;

    float* l = buf.getWritePointer (0);
    const bool stereo = buf.getNumChannels() > 1;
    for (int done = 0; done < total;)
    {
        const int n = juce::jmin (total - done, (int) scratch.size());
        float* r = stereo ? buf.getWritePointer (1) + done : scratch.data();
        if (! stereo) std::copy (l + done, l + done + n, r);
        engine.process (l + done, r, n, k, h);
        h.ppq += n * h.bpm / (60.0 * getSampleRate());
        done += n;
    }
}

// roda na thread da interface: solta o WARP no fim do AUTO DROP e acompanha automacao de preset
void TimeWarpProcessor::timerCallback()
{
    if (engine.uiAutoDone.exchange (false))
        if (auto* p = apvts.getParameter ("warp"); p->getValue() > 0.5f) p->setValueNotifyingHost (0.0f);
    const int now = currentPreset();
    if (now != loaded.load()) loadPreset (now);
}

void TimeWarpProcessor::loadPreset (int i)
{
    i = juce::jlimit (0, 999, i); loaded = i;
    const auto& v = mtw::variant (i);
    auto set = [this] (const char* id, float x)
    {
        auto* p = apvts.getParameter (id); const float n = p->convertTo0to1 (x);
        if (std::abs (p->getValue() - n) > 1.0e-5f) { p->beginChangeGesture(); p->setValueNotifyingHost (n); p->endChangeGesture(); }
    };
    set ("preset", (float) i); set ("target", v.target); set ("tempo", (float) v.tempo); set ("curve", v.curve); set ("fx", v.fx); set ("riser", v.riser);
}

void TimeWarpProcessor::getStateInformation (juce::MemoryBlock& m)
{
    auto s = apvts.copyState();
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, m);
}

void TimeWarpProcessor::setStateInformation (const void* d, int n)
{
    if (auto xml = getXmlFromBinary (d, n))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto t = juce::ValueTree::fromXml (*xml);
            for (auto c : t)
            {
                if (c.getProperty ("id") == "preset") loaded = juce::roundToInt ((float) c.getProperty ("value"));
                if (c.getProperty ("id") == "warp") c.setProperty ("value", 0.0f, nullptr);
            }
            apvts.replaceState (t);
        }
}

juce::AudioProcessorEditor* TimeWarpProcessor::createEditor() { return new TimeWarpEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TimeWarpProcessor(); }
