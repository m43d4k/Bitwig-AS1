#include "PluginProcessor.h"
#include "PluginEditor.h"

AS1Processor::AS1Processor() : AudioProcessor(BusesProperties())
{
    pendingCommands.reserve(16);
    blockCommands.reserve(16);
}

void AS1Processor::prepareToPlay(double sampleRate, int)
{
    output.prepare(sampleRate);
}

void AS1Processor::releaseResources()
{
    reset();
}

void AS1Processor::reset()
{
    output.reset();
}

void AS1Processor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    const int blockSamples = audio.getNumSamples();
    if (blockSamples == 0)
        return;

    // UI edits and state restoration can take place on another thread.
    // Swap buffers when ready so the processing thread never waits for them.
    {
        const std::unique_lock lock(stateMutex, std::try_to_lock);
        if (lock.owns_lock())
            pendingCommands.swap(blockCommands);
    }

    output.process(blockCommands, blockSamples, [&](as1::MidiMessage message, int offset)
    {
        midi.addEvent(message.bytes.data(), message.size, offset);
    });
    blockCommands.clear();
}

as1::State AS1Processor::currentState() const
{
    const std::scoped_lock lock(stateMutex);
    return state;
}

void AS1Processor::edit(as1::Action action, int value)
{
    bool changed;
    {
        const std::scoped_lock lock(stateMutex);
        auto next = state;
        pendingCommands.push_back(as1::apply(next, action, value));
        changed = state != next;
        state = next;
    }

    if (changed)
        updateHostDisplay(ChangeDetails {}.withNonParameterStateChanged(true));
}

void AS1Processor::getStateInformation(juce::MemoryBlock& data)
{
    const auto saved = as1::serialize(currentState());
    data.replaceAll(saved.data(), saved.size());
}

void AS1Processor::setStateInformation(const void* data, int size)
{
    if (data == nullptr || size <= 0)
        return;

    const auto restored = as1::deserialize({
        static_cast<const unsigned char*>(data), static_cast<std::size_t>(size)
    });
    if (!restored)
        return;

    const std::scoped_lock lock(stateMutex);
    pendingCommands.clear();
    pendingCommands.push_back({ as1::Send::restore, *restored });
    state = *restored;
}

juce::AudioProcessorEditor* AS1Processor::createEditor()
{
    return new AS1Editor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AS1Processor;
}
