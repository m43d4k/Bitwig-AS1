#include "PluginEditor.h"

#include <charconv>
#include <utility>

namespace
{
constexpr std::array bankLabels { "U1", "U2", "U3", "U4", "U5", "F1", "F2", "F3", "F4", "F5" };
constexpr int banksPerColumn = as1::bankCount / 2;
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
        label.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(label);
    };

    setupLabel(title, "TORAIZ AS-1", 17.0f);
    setupLabel(userLabel, "User", 11.0f);
    setupLabel(factoryLabel, "Factory", 11.0f);
    setupLabel(programLabel, "Program", 12.0f);
    setupLabel(delayLabel, "Delay", 11.0f);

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
    program.setFont(juce::Font(juce::FontOptions(24.0f)));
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
        refresh(true);
    };
    addAndMakeVisible(program);

    delay.setTitle("Bank Select to Program Change delay");
    delay.setColour(juce::ComboBox::backgroundColourId, surface);
    delay.setColour(juce::ComboBox::textColourId, text);
    for (const int ms : as1::delayValues)
        delay.addItem(juce::String(ms) + " ms", ms + 1);
    delay.onChange = [this] { edit(as1::Action::delay, delay.getSelectedId() - 1); };
    addAndMakeVisible(delay);

    setSize(192, 242);
    refresh();
    startTimerHz(20);
}

void AS1Editor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(background);
}

void AS1Editor::resized()
{
    constexpr int bankWidth = 40;
    constexpr int bankHeight = 20;
    constexpr int rowGap = 3;
    constexpr int bankColumnGap = 4;
    constexpr int sectionGap = 8;
    constexpr int bankHeaderHeight = 16;

    auto area = getLocalBounds().reduced(12, 10);
    title.setBounds(area.removeFromTop(22));
    area.removeFromTop(4);
    programLabel.setBounds(area.removeFromTop(15));
    area.removeFromTop(rowGap);
    program.setBounds(area.removeFromTop(38));
    area.removeFromTop(sectionGap);

    auto banks = area.removeFromLeft(2 * bankWidth + bankColumnGap);
    area.removeFromLeft(sectionGap);

    auto headings = banks.removeFromTop(bankHeaderHeight);
    userLabel.setBounds(headings.removeFromLeft(bankWidth));
    factoryLabel.setBounds(headings.withTrimmedLeft(bankColumnGap));
    banks.removeFromTop(rowGap);

    for (std::size_t index = 0; index < banksPerColumn; ++index)
    {
        auto row = banks.removeFromTop(bankHeight);
        bankButtons[index].setBounds(row.removeFromLeft(bankWidth));
        bankButtons[index + banksPerColumn].setBounds(row.withTrimmedLeft(bankColumnGap));
        banks.removeFromTop(rowGap);
    }

    area.removeFromTop(bankHeaderHeight + rowGap);
    increase.setBounds(area.removeFromTop(32));
    area.removeFromTop(4);
    decrease.setBounds(area.removeFromTop(32));
    area.removeFromTop(4);
    delayLabel.setBounds(area.removeFromTop(16));
    delay.setBounds(area.removeFromTop(24));
}

void AS1Editor::refresh(bool forceProgramRefresh)
{
    const auto state = processor.currentState();
    const bool stateChanged = displayedState != state;
    if (!stateChanged && !forceProgramRefresh)
        return;

    if (stateChanged)
    {
        for (int bank = 0; bank < as1::bankCount; ++bank)
            bankButtons[static_cast<std::size_t>(bank)].setToggleState(bank == state.bank, juce::dontSendNotification);

        delay.setSelectedId(state.delayMs + 1, juce::dontSendNotification);
        displayedState = state;
    }

    if (!editingProgram)
    {
        const juce::String value(state.program);
        if (program.getText() != value)
            program.setText(value, false);
    }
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
        processor.edit(as1::Action::program, number);
    refresh(true);
}
