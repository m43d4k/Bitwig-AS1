#pragma once

#include "PluginProcessor.h"

#include <optional>

class AS1Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AS1Editor(AS1Processor& processor);

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    void timerCallback() override { refresh(); }
    void refresh(bool forceProgramRefresh = false);
    void edit(as1::Action action, int value = 0);
    void commitProgram();

    AS1Processor& processor;
    juce::Label title, userLabel, factoryLabel, programLabel, delayLabel;
    std::array<juce::TextButton, as1::bankCount> bankButtons;
    juce::TextButton decrease { "-" }, increase { "+" };
    juce::TextEditor program;
    juce::ComboBox delay;
    std::optional<as1::State> displayedState;
    bool editingProgram = false;
};
