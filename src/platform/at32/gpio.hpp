#pragma once
// ZT702S (AT32F403A) pin helpers: the F1-style 4-bit configuration fields (cfglr/cfghr), and set and
// clear through scr. Register-level, no vendor library.
#include "openosc/board/gpio.hpp"
#include "openosc/platform/mcu.hpp"

namespace openosc::at32 {
inline GPIO_TypeDef *port(board::Port p) {
    switch (p) {
    case board::Port::A: return GPIOA;
    case board::Port::B: return GPIOB;
    case board::Port::C: return GPIOC;
    case board::Port::D: return GPIOD;
    default: return GPIOE;
    }
}
// cfg: one of GPIO_CFG_* (vendor/at32/at32f403a.h). Not atomic: set-up code only.
inline void configure(GPIO_TypeDef *gpio, unsigned pin, uint32_t cfg) {
    volatile uint32_t &reg = pin < 8 ? gpio->cfglr : gpio->cfghr;
    const unsigned shift = (pin & 7U) * 4U;
    reg = (reg & ~(0xFU << shift)) | (cfg << shift);
}
inline void configureMask(GPIO_TypeDef *gpio, uint32_t pins, uint32_t cfg) {
    for (unsigned pin = 0; pin < 16; ++pin)
        if (pins & (1U << pin)) configure(gpio, pin, cfg);
}
inline void write(GPIO_TypeDef *gpio, uint32_t pins, bool high) { gpio->scr = high ? pins : pins << 16; }
inline bool read(GPIO_TypeDef *gpio, unsigned pin) { return gpio->idt & (1U << pin); }
inline void input(board::Pin pin, board::Pull pull) {
    GPIO_TypeDef *gpio = port(pin.port);
    if (pull == board::Pull::None) { configure(gpio, pin.number, GPIO_CFG_INPUT_FLOATING); return; }
    write(gpio, pin.mask(), pull == board::Pull::Up); // odt selects the pull direction.
    configure(gpio, pin.number, GPIO_CFG_INPUT_PULL);
}
inline void output(board::Pin pin, bool high) {
    GPIO_TypeDef *gpio = port(pin.port);
    write(gpio, pin.mask(), high);
    configure(gpio, pin.number, GPIO_CFG_OUTPUT_PP_50MHZ);
}
} // namespace openosc::at32
