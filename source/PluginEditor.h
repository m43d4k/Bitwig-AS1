#pragma once

#include "PluginProcessor.h"

class AS1Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AS1Editor(AS1Processor& processor);

    void paint(juce::Graphics& graphics) override;
    void resized() override;

private:
    void timerCallback() override { refresh(); }
    void refresh();
    void edit(as1::Action action, int value = 0);
    void commitProgram();

    AS1Processor& processor;
    juce::Label title, userLabel, factoryLabel, programLabel, delayLabel;
    std::array<juce::TextButton, as1::bankCount> bankButtons;
    juce::TextButton decrease { "-" }, increase { "+" };
    juce::TextEditor program;
    juce::ComboBox delay;
    bool editingProgram = false;
};
