#pragma once
#include <cstddef>
#include <cstdint>
#if defined(OPENOSC_MCU_AT32F403A)
// ZT702S: SPI2 to the 16 MiB Puya PY25Q128HA, polled (src/platform/at32/spi_bus.cpp).
#else
#include "stm32h7xx_hal.h"
#ifdef OPENOSC_APPLICATION
#include "openosc/storage/spi_dma.hpp"
#endif
#endif

namespace openosc {
class SpiBus {
public:
    bool initialize();
    bool transaction(const uint8_t* command, uint16_t commandSize,
                     const uint8_t* write, uint8_t* read, size_t size);
private:
#if !defined(OPENOSC_MCU_AT32F403A)
    SPI_HandleTypeDef handle_{};
#ifdef OPENOSC_APPLICATION
    SpiDma dma_;
#endif
#endif
};
}

