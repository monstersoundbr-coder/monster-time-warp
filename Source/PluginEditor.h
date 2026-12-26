#pragma once
#include "PluginProcessor.h"

class TimeWarpEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TimeWarpEditor (TimeWarpProcessor&);
    ~TimeWarpEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    static constexpr float W = 1080.0f, H = 760.0f;
    static constexpr int fixedW = 810, fixedH = 570;   // tamanho da janela
    TimeWarpProcessor& proc;
    juce::Image plateOff, plateOn, cacheOff, cacheOn, danceImg;
    juce::Typeface::Ptr anton;
    int danceFrame = -1, shownFrame = -1, dragKnob = -1, lastDrops = 0;
    bool holding = false, wasActive = false, first = true;
    float dragStart = 0, rate = 1, vinyl = 0, dance = 0, drop = 0, glow = 0, beat = 0, clock = 0, prog = 0;
    double lastMs = 0; juce::String lastState;

    void timerCallback() override;
    float val (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    juce::RangedAudioParameter* par (const char* id) const { return proc.apvts.getParameter (id); }
    juce::Rectangle<int> area (float x, float y, float w, float h) const;
    juce::Point<float> toDesign (const juce::MouseEvent& e) const { return e.position * (W / (float) getWidth()); }
    int knobAt (juce::Point<float>) const;
    void loadDance (int frame);
    void presetMenu();

    void text (juce::Graphics&, const juce::String&, float x, float y, float size, juce::Colour, juce::Justification = juce::Justification::centred, float maxW = 0, float glowAmt = 0) const;
    void light (juce::Graphics&, float x, float y, float r, juce::Colour, float alpha) const;
    void drawPlate (juce::Graphics&, bool on) const;
    void drawDisplay (juce::Graphics&); void drawWindow (juce::Graphics&); void drawPlatter (juce::Graphics&); void drawGauge (juce::Graphics&); void drawPads (juce::Graphics&); void drawPanel (juce::Graphics&);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimeWarpEditor)
};
