#pragma once
#include "openosc/board/capabilities.hpp"
#include "openosc/board/generated/zt702s.hpp"
#include "openosc/board/gpio.hpp"

namespace openosc::board {
// Never run on hardware: a build target only. Pins are from the stock firmware's register writes
// (docs/ZT702S.md); each role marked "inferred" there is still to be checked on the board.
struct Zt702s : Zt702sIdentity {
    // PE3, floating input. The stock firmware powers off after 5 consecutive low reads, so it is
    // active LOW here, unlike the ZT703S/ZT706S keys (inferred role).
    static constexpr InputPin PowerKey{{Port::E, 3}, Pull::None};
    static constexpr bool PowerKeyActiveLow = true;
    // PC11, read with the power key like the ZT703S's charge status (inferred).
    static constexpr Pin ChargeStatus{Port::C, 11};
    // PD3: the first pin the stock firmware drives high (inferred power hold). PC14: driven high at
    // start-up and low at power-off (inferred: switches part of the board).
    static constexpr Pin PowerHold{Port::D, 3};
    static constexpr Pin PowerRail{Port::C, 14};
    static constexpr bool Pe10LowInGenerator = false;
    // No signal generator on the ZT702S: GeneratorDriver::Dac names the interface only; the AT32
    // build links an output that refuses every start (src/platform/at32/generator_output.cpp).
    // The meter chip is not a DTM0660 (18-byte 0xFF frames on USART1); its count class is unknown,
    // 25000 is a placeholder until the frame is decoded.
    static constexpr Capabilities Features{GeneratorDriver::Dac, false, false, DmmCounts::Counts25000, false};
    // The ZT703S/ZT706S shift-register control word has no ZT702S counterpart (unused there).
    static constexpr uint16_t BootPowerControlWord = 0;
    static constexpr uint16_t GeneratorControlBits = 0;
};
} // namespace openosc::board
