#pragma once
#include <cstdint>
#if defined(OPENOSC_MCU_AT32F403A)
#include "openosc/platform/mcu.hpp"
#else
#include "stm32h7xx_hal.h"
#endif
#include "openosc/platform/diagnostics.hpp"
namespace openosc {
class Board {
public:
    static bool initialize(bool keepBootDisplay = false);
    static void configurePe10(bool generatorMode);
    static void service();
    static uint32_t milliseconds();
    static void delay(uint32_t ms);
};
}
