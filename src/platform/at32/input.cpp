// ZT702S keys. Only the power key (PE3, active low) is placed. The stock firmware pulls up 12 more
// inputs (PA5, PA15, PB9, PC12, PC13, PD2, PD6, PE0, PE1, PE4, PE5, PE6) that are probably the keys,
// but where it reads them is not found, and ADC3 on PA1 could be a resistor-ladder keypad instead
// (docs/ZT702S.md). Until each key is traced on the board they are configured and recorded raw
// (boot_diagnostics.keys bits 16-27, for a debugger) but mapped to nothing.
#include "openosc/platform/input.hpp"
#include "openosc/platform/board.hpp"
#include "openosc/board/current.hpp"
#include "gpio.hpp"

namespace openosc {
namespace {
struct Candidate { board::Port port; uint8_t pin; };
constexpr Candidate Candidates[] = {
    {board::Port::A, 5}, {board::Port::A, 15}, {board::Port::B, 9}, {board::Port::C, 12},
    {board::Port::C, 13}, {board::Port::D, 2}, {board::Port::D, 6}, {board::Port::E, 0},
    {board::Port::E, 1}, {board::Port::E, 4}, {board::Port::E, 5}, {board::Port::E, 6},
};
constexpr auto PowerKey = board::Current::PowerKey;
} // namespace
void Keypad::initialize() {
    for (const auto &c : Candidates) at32::input({c.port, c.pin}, board::Pull::Up);
    at32::input(PowerKey.pin, PowerKey.pull);
}
uint32_t Keypad::read() {
    uint32_t raw = 0;
    for (unsigned i = 0; i < sizeof Candidates / sizeof *Candidates; ++i)
        if (!at32::read(at32::port(Candidates[i].port), Candidates[i].pin)) raw |= 1U << (16 + i);
    const bool level = at32::read(at32::port(PowerKey.pin.port), PowerKey.pin.number);
    const bool power = board::Current::PowerKeyActiveLow ? !level : level;
    const uint32_t value = power ? uint32_t(Relative) : 0U; // The power key's role on the other boards.
    boot_diagnostics.keys = value | raw;
    return value;
}
uint32_t Keypad::pressed() {
    static uint32_t candidate = 0xffffffff, stable = 0xffffffff, since = 0;
    uint32_t value = read(), now = Board::milliseconds();
    if (value != candidate) { candidate = value; since = now; }
    if (candidate != stable && now - since >= 25) {
        uint32_t result = candidate & ~stable; stable = candidate; return result;
    }
    return 0;
}
} // namespace openosc
