#pragma once

#include "ProgramChanger.h"
#include <juce_audio_processors/juce_audio_processors.h>

#include <mutex>
#include <vector>

class AS1Processor final : public juce::AudioProcessor
{
public:
    AS1Processor();

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void prepareToPlay(double sampleRate, int) override;
    void releaseResources() override;
    void reset() override;
    using AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override;

    void getStateInformation(juce::MemoryBlock& data) override;
    void setStateInformation(const void* data, int size) override;
    as1::State currentState() const;
    void edit(as1::Action action, int value = 0);

private:
    mutable std::mutex stateMutex;
    as1::State state;
    std::vector<as1::Command> pendingCommands;

    std::vector<as1::Command> blockCommands;
    as1::MidiOutput output;
};
