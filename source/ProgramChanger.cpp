#include "ProgramChanger.h"

namespace as1
{
namespace
{
constexpr auto stateMagic = std::to_array<unsigned char>({ 'A', 'S', '1', 0 });
constexpr unsigned char stateVersion = 2;

bool validDelay(int value)
{
    return std::find(delayValues.begin(), delayValues.end(), value) != delayValues.end();
}
} // namespace

Command apply(State& state, Action action, int value)
{
    switch (action)
    {
        case Action::bank:
            state.bank = std::clamp(value, 0, bankCount - 1);
            state.program = 1;
            break;
        case Action::program:
            state.program = std::clamp(value, 1, programCount);
            break;
        case Action::increase:
        case Action::decrease:
        {
            constexpr int selectionCount = bankCount * programCount;
            const int previous = state.bank * programCount + state.program - 1;
            const int step = action == Action::increase ? 1 : -1;
            const int next = (previous + step + selectionCount) % selectionCount;
            state.bank = next / programCount;
            state.program = next % programCount + 1;
            break;
        }
        case Action::delay:
            if (validDelay(value))
                state.delayMs = value;
            return { Send::delay, state };
    }

    return { Send::selection, state };
}

SavedState serialize(State state)
{
    return { stateMagic[0], stateMagic[1], stateMagic[2], stateMagic[3], stateVersion,
             static_cast<unsigned char>(state.bank), static_cast<unsigned char>(state.program),
             static_cast<unsigned char>(state.delayMs) };
}

std::optional<State> deserialize(std::span<const unsigned char> bytes)
{
    constexpr auto stateSize = SavedState {}.size();
    if (bytes.size() != stateSize && bytes.size() != stateSize + 1)
        return std::nullopt;

    const bool isCurrent = bytes[4] == stateVersion && bytes.size() == stateSize;
    // Version 1 stored the clock mode in one trailing byte.
    const bool isLegacy = bytes[4] == 1 && bytes.size() == stateSize + 1;
    if ((!isCurrent && !isLegacy) || !std::equal(stateMagic.begin(), stateMagic.end(), bytes.begin()))
        return std::nullopt;

    const State state { bytes[5], bytes[6], bytes[7] };
    if (state.bank >= bankCount || state.program < 1 || state.program > programCount
        || !validDelay(state.delayMs))
        return std::nullopt;

    return state;
}
} // namespace as1
