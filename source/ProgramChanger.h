#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <span>
#include <utility>

namespace as1
{
inline constexpr int bankCount = 10;
inline constexpr int programCount = 99;
inline constexpr std::array delayValues { 0, 5, 10 };

struct State
{
    int bank = 0;
    int program = 1;
    int delayMs = 0;
    bool operator==(const State&) const = default;
};

enum class Action { bank, program, increase, decrease, delay };
enum class Send { selection, delay, restore };

struct Command
{
    Send send;
    State state;
};

Command apply(State& state, Action action, int value = 0);

struct MidiMessage
{
    std::array<unsigned char, 3> bytes;
    int size;
    bool operator==(const MidiMessage&) const = default;
};

class MidiOutput
{
public:
    explicit MidiOutput(double sampleRateHz = 48000.0) : sampleRate(sampleRateHz) {}

    void prepare(double sampleRateHz)
    {
        sampleRate = sampleRateHz;
        reset();
    }

    void reset() { pending.reset(); }

    template <typename Emit>
    void process(std::span<const Command> commands, int blockSamples, Emit emit)
    {
        if (blockSamples <= 0)
            return;

        const auto lastSelection = std::find_if(commands.rbegin(), commands.rend(), [](const Command& command)
        {
            return command.send == Send::selection;
        });

        for (const auto& command : commands)
        {
            switch (command.send)
            {
                case Send::selection:
                    if (&command != &*lastSelection)
                    {
                        // Superseded UI selections still cancel a previously scheduled program.
                        reset();
                        break;
                    }
                    [[fallthrough]];
                case Send::restore:
                    select(command.state, emit);
                    break;
                case Send::delay:
                    if (pending)
                        scheduleProgram(pending->program, command.state.delayMs, emit);
                    break;
            }
        }

        if (pending && pending->samplesRemaining < blockSamples)
        {
            emit(programChange(pending->program), pending->samplesRemaining);
            pending.reset();
        }
        else if (pending)
        {
            pending->samplesRemaining -= blockSamples;
        }
    }

private:
    struct PendingProgram
    {
        int program;
        int samplesRemaining;
    };

    static MidiMessage controlChange(int controller, int value)
    {
        return {{ 0xb0, static_cast<unsigned char>(controller), static_cast<unsigned char>(value) }, 3};
    }

    static MidiMessage programChange(int program)
    {
        return {{ 0xc0, static_cast<unsigned char>(program - 1), 0 }, 2};
    }

    template <typename Emit>
    void scheduleProgram(int program, int delayMs, Emit& emit)
    {
        const auto samples = static_cast<int>(std::lround(delayMs * sampleRate / 1000.0));
        if (samples > 0)
            pending = PendingProgram { program, samples };
        else
        {
            pending.reset();
            emit(programChange(program), 0);
        }
    }

    template <typename Emit>
    void select(State state, Emit& emit)
    {
        emit(controlChange(32, state.bank), 0);
        scheduleProgram(state.program, state.delayMs, emit);
    }

    double sampleRate;
    std::optional<PendingProgram> pending;
};

using SavedState = std::array<unsigned char, 8>;
SavedState serialize(State state);
std::optional<State> deserialize(std::span<const unsigned char> bytes);
} // namespace as1
