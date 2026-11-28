#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Analyzer.h"

class AutoKeyProcessor : public juce::AudioProcessor, private juce::Thread
{
public:
    AutoKeyProcessor();
    ~AutoKeyProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                    { return true; }
    const juce::String getName() const override        { return "DKC Lab: Auto Key"; }
    bool acceptsMidi() const override                  { return false; }
    bool producesMidi() const override                 { return false; }
    double getTailLengthSeconds() const override       { return 0.0; }
    int getNumPrograms() override                      { return 1; }
    int getCurrentProgram() override                   { return 0; }
    void setCurrentProgram (int) override              {}
    const juce::String getProgramName (int) override   { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    dkc::Result getResult() const;
    void requestReset();

    std::atomic<float> level { 0.0f };    // input peak for the meter
    std::atomic<float> hostBpm { 0.0f };  // 0 if the host does not report one
    juce::AudioProcessorValueTreeState params;

private:
    void run() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout();

    juce::AbstractFifo fifo { 1 };
    std::vector<float> fifoData;
    dkc::Analyzer analyzer;
    std::atomic<bool> resetPending { false };
    std::atomic<float>* hold = nullptr;
    mutable juce::CriticalSection resultLock;
    dkc::Result shared;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoKeyProcessor)
};
