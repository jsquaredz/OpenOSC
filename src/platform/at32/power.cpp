// ZT702S power: the LCD backlight is TMR4 CH2 on PD13 at 20 kHz (stock levels 30/50/80/100 %), and
// power-off follows the stock sequence (PC14 low, backlight off) before the soft-off loop of the STM32H7
// boards (src/platform/power.cpp). The power key, PE3, is active low here.
#include "openosc/platform/power.hpp"
#include "openosc/platform/watchdog.hpp"
#include "openosc/platform/board.hpp"
#include "openosc/platform/control_latch.hpp"
#include "openosc/platform/interrupts.hpp"
#include "openosc/platform/soft_off.hpp"
#include "openosc/platform/system_reset.hpp"
#include "openosc/board/current.hpp"
#include "gpio.hpp"

namespace openosc {
namespace {
constexpr uint32_t Period = 1000; // 20 MHz counter / 1000 = 20 kHz, the stock PWM rate.
constexpr unsigned BacklightPin = 13;
unsigned percent_ = 80;
uint32_t prescaler() { return TimerClock::apb1() / 20000000U - 1U; }
constexpr auto PowerKey = board::Current::PowerKey;
bool powerKeyHeld() {
    const bool level = at32::read(at32::port(PowerKey.pin.port), PowerKey.pin.number);
    return board::Current::PowerKeyActiveLow ? !level : level;
}
} // namespace
void PowerControl::brightness(unsigned percent) {
    percent_ = percent > 100 ? 100 : percent;
    TMR4->c2dt = percent_ * (Period / 100U);
}
void PowerControl::retime() {
    TMR4->div = prescaler();
    TMR4->swevt = TMR_SWEVT_OVFSWTR;
}
void PowerControl::backlight(bool enabled) {
    CRM->apb1en |= CRM_APB1EN_TMR4;
    (void)CRM->apb1en;
    IOMUX->remap |= IOMUX_REMAP_TMR4_FULL; // TMR4 CH1-CH4 on PD12-PD15, as the stock firmware.
    at32::configure(GPIOD, BacklightPin, GPIO_CFG_MUX_PP_50MHZ);
    TMR4->div = prescaler();
    TMR4->pr = Period - 1U;
    TMR4->cm1 = (TMR4->cm1 & 0x00FFU) | (6U << 12) | (1U << 11); // CH2: PWM mode A, buffered.
    TMR4->c2dt = enabled ? percent_ * (Period / 100U) : 0;
    TMR4->cctrl |= 1U << 4;                                       // CH2 output enable.
    TMR4->swevt = TMR_SWEVT_OVFSWTR;
    TMR4->ctrl1 = TMR_CTRL1_TMREN | TMR_CTRL1_PRBEN;
}
[[noreturn]] void PowerControl::powerOff() {
    backlight(false);
    ControlLatch::write(0);
    __disable_irq();
    at32::input(PowerKey.pin, PowerKey.pull);
    SysTick->CTRL = 0;
    SysTick->LOAD = SystemCoreClock / 1000 - 1;
    SysTick->VAL = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
    SoftOff off;
    while (true) {
        Watchdog::terminalFeed();
        if (!(SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk)) continue;
        if (off.tick(powerKeyHeld())) SystemReset::now();
    }
}
} // namespace openosc
