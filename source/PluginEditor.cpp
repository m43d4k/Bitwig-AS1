#include "PluginEditor.h"

#include <charconv>

namespace
{
constexpr std::array bankLabels { "U1", "U2", "U3", "U4", "U5", "F1", "F2", "F3", "F4", "F5" };
constexpr std::array delayValues { 0, 5, 10 };
const juce::Colour background { 0xff1a1d22 };
const juce::Colour surface { 0xff30353e };
const juce::Colour text { 0xfff2f2f4 };
const juce::Colour selected { 0xffaad9c2 };
} // namespace

AS1Editor::AS1Editor(AS1Processor& owner) : AudioProcessorEditor(owner), processor(owner)
{
    const auto setupLabel = [this](juce::Label& label, const char* labelText, float size)
    {
        label.setText(labelText, juce::dontSendNotification);
        label.setFont(juce::Font(juce::FontOptions(size)));
        label.setColour(juce::Label::textColourId, text);
        label.setBorderSize({});
        addAndMakeVisible(label);
    };

    setupLabel(title, "TORAIZ AS-1", 22.0f);
    setupLabel(userLabel, "User", 13.0f);
    setupLabel(factoryLabel, "Factory", 13.0f);
    setupLabel(programLabel, "Program", 13.0f);
    setupLabel(delayLabel, "Delay", 13.0f);

    const auto setupButton = [this](juce::TextButton& button)
    {
        button.setColour(juce::TextButton::buttonColourId, surface);
        button.setColour(juce::TextButton::buttonOnColourId, selected);
        button.setColour(juce::TextButton::textColourOffId, text);
        button.setColour(juce::TextButton::textColourOnId, background);
        addAndMakeVisible(button);
    };

    for (int bank = 0; bank < as1::bankCount; ++bank)
    {
        auto& button = bankButtons[static_cast<std::size_t>(bank)];
        button.setButtonText(bankLabels[static_cast<std::size_t>(bank)]);
        button.onClick = [this, bank] { edit(as1::Action::bank, bank); };
        setupButton(button);
    }

    setupButton(decrease);
    decrease.setTitle("Previous program");
    decrease.onClick = [this] { edit(as1::Action::decrease); };
    setupButton(increase);
    increase.setTitle("Next program");
    increase.onClick = [this] { edit(as1::Action::increase); };

    program.setTitle("Program");
    program.setTooltip("Program number (1-99)");
    program.setInputRestrictions(9, "-0123456789");
    program.setJustification(juce::Justification::centred);
    program.setFont(juce::Font(juce::FontOptions(17.0f)));
    program.setSelectAllWhenFocused(true);
    program.setColour(juce::TextEditor::backgroundColourId, surface);
    program.setColour(juce::TextEditor::textColourId, text);
    program.setColour(juce::TextEditor::outlineColourId, surface);
    program.setColour(juce::TextEditor::focusedOutlineColourId, selected);
    program.onTextChange = [this] { editingProgram = true; };
    program.onReturnKey = [this] { commitProgram(); };
    program.onFocusLost = [this] { commitProgram(); };
    program.onEscapeKey = [this]
    {
        editingProgram = false;
        refresh();
    };
    addAndMakeVisible(program);

    delay.setTitle("Bank Select to Program Change delay");
    delay.setColour(juce::ComboBox::backgroundColourId, surface);
    delay.setColour(juce::ComboBox::textColourId, text);
    for (const int ms : delayValues)
        delay.addItem(juce::String(ms) + " ms", ms + 1);
    delay.onChange = [this] { edit(as1::Action::delay, delay.getSelectedId() - 1); };
    addAndMakeVisible(delay);

    setSize(350, 238);
    refresh();
    startTimerHz(20);
}

void AS1Editor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(background);
}

void AS1Editor::resized()
{
    auto area = getLocalBounds().reduced(18, 12);
    title.setBounds(area.removeFromTop(32));
    area.removeFromTop(8);

    const auto layoutBankRow = [&](juce::Label& label, std::size_t firstBank)
    {
        auto row = area.removeFromTop(28);
        label.setBounds(row.removeFromLeft(63));
        const int width = row.getWidth() / 5;
        for (std::size_t index = 0; index < 5; ++index)
            bankButtons[firstBank + index].setBounds(row.removeFromLeft(width).reduced(2, 0));
        area.removeFromTop(5);
    };

    layoutBankRow(userLabel, 0);
    layoutBankRow(factoryLabel, 5);
    area.removeFromTop(9);

    auto programRow = area.removeFromTop(34);
    programLabel.setBounds(programRow.removeFromLeft(63));
    decrease.setBounds(programRow.removeFromLeft(43).reduced(2, 0));
    program.setBounds(programRow.removeFromLeft(71).reduced(2, 0));
    increase.setBounds(programRow.removeFromLeft(43).reduced(2, 0));
    area.removeFromTop(12);

    auto delayRow = area.removeFromTop(31);
    delayLabel.setBounds(delayRow.removeFromLeft(63));
    delay.setBounds(delayRow.removeFromLeft(72).reduced(2, 0));

}

void AS1Editor::refresh()
{
    const auto state = processor.currentState();
    for (int bank = 0; bank < as1::bankCount; ++bank)
        bankButtons[static_cast<std::size_t>(bank)].setToggleState(bank == state.bank, juce::dontSendNotification);

    if (!editingProgram)
    {
        const juce::String value(state.program);
        if (program.getText() != value)
            program.setText(value, false);
    }

    delay.setSelectedId(state.delayMs + 1, juce::dontSendNotification);
}

void AS1Editor::edit(as1::Action action, int value)
{
    processor.edit(action, value);
    refresh();
}

void AS1Editor::commitProgram()
{
    if (!std::exchange(editingProgram, false))
        return;

    const auto value = program.getText().toStdString();
    int number = 0;
    const auto* end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, number);
    if (parsed.ec == std::errc() && parsed.ptr == end)
        edit(as1::Action::program, number);
    else
        refresh();
}
