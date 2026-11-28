#include "PluginProcessor.h"
#include "PluginEditor.h"

AutoKeyProcessor::AutoKeyProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("DKC analysis"),
      params (*this, nullptr, "DKC_AUTOKEY", makeLayout())
{
    hold = params.getRawParameterValue ("hold");
}

AutoKeyProcessor::~AutoKeyProcessor() { stopThread (4000); }

juce::AudioProcessorValueTreeState::ParameterLayout AutoKeyProcessor::makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "hold", 1 }, "Hold", false));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "tempoMode", 1 }, "Tempo Range",
                                                              juce::StringArray { "Half", "Normal", "Double" }, 1));
    return layout;
}

void AutoKeyProcessor::prepareToPlay (double sampleRate, int)
{
    stopThread (4000);
    const int size = juce::jmax (65536, (int) (sampleRate * 10.0));
    fifoData.assign ((size_t) size, 0.0f);
    fifo.setTotalSize (size);
    fifo.reset();
    analyzer.prepare (sampleRate);
    startThread();
}

void AutoKeyProcessor::releaseResources() { stopThread (4000); }

bool AutoKeyProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == layouts.getMainInputChannelSet()
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

// Audio passes through untouched; a mono copy goes to the analysis thread
void AutoKeyProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = getTotalNumInputChannels(), samples = buffer.getNumSamples();
    for (int c = channels; c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, samples);

    float bpm = 0.0f;
    if (auto* head = getPlayHead())
        if (auto position = head->getPosition())
            if (auto value = position->getBpm())
                bpm = (float) *value;
    hostBpm = bpm;

    if (channels == 0 || samples == 0) return;
    level = buffer.getMagnitude (0, samples);

    const auto scope = fifo.write (juce::jmin (samples, fifo.getFreeSpace()));
    int source = 0;
    auto copy = [&] (int start, int count)
    {
        for (int i = 0; i < count; ++i, ++source)
        {
            float sum = 0.0f;
            for (int c = 0; c < channels; ++c) sum += buffer.getSample (c, source);
            fifoData[(size_t) (start + i)] = sum / (float) channels;
        }
    };
    copy (scope.startIndex1, scope.blockSize1);
    copy (scope.startIndex2, scope.blockSize2);
}

void AutoKeyProcessor::run()
{
    std::vector<float> chunk (2048);
    while (! threadShouldExit())
    {
        if (resetPending.exchange (false))
        {
            analyzer.reset();
            const juce::ScopedLock lock (resultLock);
            shared = {};
        }

        const int ready = juce::jmin (fifo.getNumReady(), (int) chunk.size());
        if (ready == 0) { wait (20); continue; }
        {
            const auto scope = fifo.read (ready);
            std::copy_n (fifoData.begin() + scope.startIndex1, scope.blockSize1, chunk.begin());
            std::copy_n (fifoData.begin() + scope.startIndex2, scope.blockSize2, chunk.begin() + scope.blockSize1);
        }
        if (hold->load() > 0.5f) continue;      // frozen: throw the audio away

        analyzer.process (chunk.data(), ready);
        const auto latest = analyzer.getResult();
        if (latest.key >= 0 || latest.bpm > 0.0f)
        {
            const juce::ScopedLock lock (resultLock);
            shared = latest;
        }
    }
}

dkc::Result AutoKeyProcessor::getResult() const
{
    const juce::ScopedLock lock (resultLock);
    return shared;
}

void AutoKeyProcessor::requestReset()
{
    resetPending = true;
    const juce::ScopedLock lock (resultLock);
    shared = {};
}

// The detected key and tempo are saved with the DAW project
void AutoKeyProcessor::getStateInformation (juce::MemoryBlock& data)
{
    auto state = params.copyState();
    const auto r = getResult();
    state.setProperty ("key", r.key, nullptr);
    state.setProperty ("minor", r.minor, nullptr);
    state.setProperty ("bpm", r.bpm, nullptr);
    state.setProperty ("tuning", r.tuningHz, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, data);
}

void AutoKeyProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        const auto state = juce::ValueTree::fromXml (*xml);
        if (! state.hasType (params.state.getType())) return;
        params.replaceState (state);
        const juce::ScopedLock lock (resultLock);
        shared = {};
        shared.key = juce::jlimit (-1, 11, (int) state.getProperty ("key", -1));
        shared.minor = (bool) state.getProperty ("minor", false);
        shared.bpm = (float) state.getProperty ("bpm", 0.0f);
        shared.tuningHz = (float) state.getProperty ("tuning", 440.0f);
    }
}

juce::AudioProcessorEditor* AutoKeyProcessor::createEditor() { return new AutoKeyEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AutoKeyProcessor(); }
