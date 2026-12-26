#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

class TimeWarpProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    TimeWarpProcessor();
    ~TimeWarpProcessor() override { stopTimer(); }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Monster Time Warp"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    void loadPreset (int index);
    int currentPreset() const { return juce::roundToInt (apvts.getRawParameterValue ("preset")->load()); }
    static juce::String presetName (int index);

    juce::AudioProcessorValueTreeState apvts;
    mtw::Engine engine;
    std::atomic<double> hostBpm { 145.0 }, hostPpq { 0.0 };
    std::atomic<bool> hostPlaying { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void timerCallback() override;
    std::atomic<int> loaded { 0 };
    std::vector<float> scratch;
    std::atomic<float> *pWarp, *pAuto, *pBypass, *pPreset, *pTarget, *pTempo, *pCurve, *pFx, *pRiser, *pMix;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimeWarpProcessor)
};
