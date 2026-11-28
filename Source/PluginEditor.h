#pragma once
#include "PluginProcessor.h"

class DkcLook : public juce::LookAndFeel_V4
{
public:
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
};

// Everything is laid out on a fixed 800 x 520 canvas, then scaled to the window
class DkcPanel : public juce::Component, private juce::Timer
{
public:
    explicit DkcPanel (AutoKeyProcessor&);
    ~DkcPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void drawKey (juce::Graphics&, juce::Rectangle<float>);
    void drawTempo (juce::Graphics&, juce::Rectangle<float>);
    void drawNotes (juce::Graphics&, juce::Rectangle<float>);
    void drawCup (juce::Graphics&, juce::Rectangle<float>);
    float shownBpm() const;

    AutoKeyProcessor& processor;
    DkcLook look;
    juce::TextButton half { "1/2" }, normal { "x1" }, twice { "x2" },
                     holdButton { "HOLD" }, resetButton { "RESET" }, copyButton { "COPY" };
    std::unique_ptr<juce::ParameterAttachment> modeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> holdAttachment;
    int mode = 1, copiedTicks = 0;
    dkc::Result result;
    float meter = 0.0f, time = 0.0f;
};

class AutoKeyEditor : public juce::AudioProcessorEditor
{
public:
    explicit AutoKeyEditor (AutoKeyProcessor&);
    void resized() override;

private:
    DkcPanel panel;
};
