#include "ProgramChanger.h"

#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <string_view>
#include <vector>

using namespace as1;

namespace
{
struct Output
{
    MidiMessage message;
    int offset;
    bool operator==(const Output&) const = default;
};

void check(bool passed, std::string_view name)
{
    if (!passed)
    {
        std::cerr << "Failed: " << name << '\n';
        std::exit(EXIT_FAILURE);
    }
}

struct Fixture
{
    std::vector<Output> process(int samples, std::initializer_list<Command> commands = {})
    {
        std::vector<Output> result;
        sender.process(commands, samples, [&](MidiMessage message, int offset)
        {
            result.push_back({ message, offset });
        });
        return result;
    }

    MidiOutput sender { 48000 };
};

constexpr MidiMessage cc(unsigned char controller, unsigned char value)
{
    return {{ 0xb0, controller, value }, 3};
}

constexpr MidiMessage pc(unsigned char value)
{
    return {{ 0xc0, value, 0 }, 2};
}

void programSelection()
{
    State state;
    Fixture fixture;
    check(fixture.process(128).empty(), "new instance displays defaults without sending");
    for (int bank = 0; bank < bankCount; ++bank)
    {
        state.program = 47;
        auto selection = apply(state, Action::bank, bank);
        check(state.bank == bank && state.program == 1, "bank selection resets program");
        check(fixture.process(128, { selection }) == std::vector<Output> {
            { cc(32, static_cast<unsigned char>(bank)), 0 }, { pc(0), 0 }
        }, "each bank sends its CC value before Program Change");

        auto highProgram = apply(state, Action::program, 110);
        check(state.bank == bank && state.program == 99, "program clamps at upper bound");
        check(fixture.process(128, { highProgram }) == std::vector<Output> {
            { cc(32, static_cast<unsigned char>(bank)), 0 }, { pc(98), 0 }
        }, "P99 sends PC 98");
        auto next = apply(state, Action::increase);
        check(state.bank == (bank + 1) % bankCount && state.program == 1, "forward bank boundary");
        check(fixture.process(128, { next }) == std::vector<Output> {
            { cc(32, static_cast<unsigned char>((bank + 1) % bankCount)), 0 }, { pc(0), 0 }
        }, "next bank sends P1");
        auto previous = apply(state, Action::decrease);
        check(state.bank == bank && state.program == 99, "reverse bank boundary");
        check(fixture.process(128, { previous }) == std::vector<Output> {
            { cc(32, static_cast<unsigned char>(bank)), 0 }, { pc(98), 0 }
        }, "previous bank sends P99");

        auto lowProgram = apply(state, Action::program, -10);
        check(state.bank == bank && state.program == 1, "program clamps at lower bound");
        check(fixture.process(128, { lowProgram }) == std::vector<Output> {
            { cc(32, static_cast<unsigned char>(bank)), 0 }, { pc(0), 0 }
        }, "P1 sends PC 0");
    }
}

void combinedSelection()
{
    for (const int delay : { 0, 5, 10 })
    {
        Fixture fixture;
        State state { 0, 98, delay };
        const auto first = apply(state, Action::increase);
        const auto second = apply(state, Action::increase);
        const auto last = apply(state, Action::increase);
        check(fixture.process(512, { first, second, last }) == std::vector<Output> {
            { cc(32, 1), 0 }, { pc(1), delay * 48 }
        }, "same-block UI selections send only the final Bank and Program");
    }

    Fixture fixture;
    State state { 0, 98, 5 };
    fixture.process(128, { apply(state, Action::increase) });
    const auto first = apply(state, Action::increase);
    const auto noDelay = apply(state, Action::delay, 0);
    const auto last = apply(state, Action::increase);
    check(fixture.process(128, { first, noDelay, last }) == std::vector<Output> {
        { cc(32, 1), 0 }, { pc(1), 0 }
    }, "an earlier UI selection cancels any old pending program before Delay is changed");

    const auto delayed = apply(state, Action::delay, 5);
    const auto intermediate = apply(state, Action::increase);
    const auto final = apply(state, Action::increase);
    const auto longerDelay = apply(state, Action::delay, 10);
    check(fixture.process(512, { delayed, intermediate, final, longerDelay }) == std::vector<Output> {
        { cc(32, 1), 0 }, { pc(3), 480 }
    }, "a Delay change after the last selection reschedules its pending Program Change");
}

void delayedOutput()
{
    Fixture fixture;
    State state { 4, 99, 5 };
    check(fixture.process(128, { { Send::selection, state } }) == std::vector<Output> {
        { cc(32, 4), 0 }
    }, "CC is immediate and PC waits across processing blocks");
    check(fixture.process(128) == std::vector<Output> { { pc(98), 112 } }, "5 ms at 48 kHz");

    state.delayMs = 10;
    fixture.process(128, { { Send::selection, state } });
    check(fixture.process(128, { apply(state, Action::bank, 5) }) == std::vector<Output> {
        { cc(32, 5), 0 }
    }, "latest bank sent immediately");
    check(fixture.process(352).empty(), "obsolete PC is dropped and its replacement waits 10 ms");
    check(fixture.process(128) == std::vector<Output> { { pc(0), 0 } }, "replacement at block boundary");

    state.program = 44;
    fixture.process(128, { { Send::selection, state } });
    check(fixture.process(128, { apply(state, Action::delay, 5) }).empty(), "Delay does not resend CC");
    check(fixture.process(128) == std::vector<Output> { { pc(43), 112 } }, "Delay restarts wait");

    fixture.process(128, { { Send::selection, state } });
    check(fixture.process(128, { apply(state, Action::delay, 0) }) == std::vector<Output> {
        { pc(43), 0 }
    }, "0 ms flushes the pending PC only");
    check(fixture.process(128, { apply(state, Action::delay, 10) }).empty(), "Delay alone is silent");

    fixture.process(32, { { Send::selection, state } });
    fixture.sender.reset();
    check(fixture.process(512).empty(), "reset drops the delayed PC");
}

void savedState()
{
    const State saved { 9, 99, 5 };
    auto bytes = serialize(saved);
    check(deserialize(bytes) == saved, "Bank, Program and Delay survive serialization");
    check(!deserialize(std::span(bytes).first(bytes.size() - 1)), "truncated state is rejected");
    bytes.back() = 2;
    check(!deserialize(bytes), "invalid Delay in saved state is rejected");

    const std::array<unsigned char, 9> legacy { 'A', 'S', '1', 0, 1, 5, 44, 10, 1 };
    const auto restored = deserialize(legacy);
    check(restored == State { 5, 44, 10 }, "old state preserves Bank, Program and Delay");

    Fixture fixture;
    fixture.process(128, { { Send::selection, { 0, 99, 5 } } });
    check(fixture.process(512, { { Send::restore, *restored } }) == std::vector<Output> {
        { cc(32, 5), 0 }, { pc(43), 480 }
    }, "restore replaces pending PC and sends only Bank Select and Program Change");
    check(fixture.process(512).empty(), "restore does not repeat on later blocks");

    check(fixture.process(128, { { Send::restore, { 1, 43, 0 } } }) == std::vector<Output> {
        { cc(32, 1), 0 }, { pc(42), 0 }
    }, "0 ms restore sends Bank Select before Program Change in the same block");

    State edited { 1, 43, 0 };
    const auto first = apply(edited, Action::increase);
    const auto last = apply(edited, Action::increase);
    check(fixture.process(128, { { Send::restore, { 1, 43, 0 } }, first, last }) == std::vector<Output> {
        { cc(32, 1), 0 }, { pc(42), 0 }, { cc(32, 1), 0 }, { pc(44), 0 }
    }, "state restoration is separate from same-block UI selection");
}
} // namespace

int main()
{
    programSelection();
    combinedSelection();
    delayedOutput();
    savedState();
}
