// ZT702S board bring-up: clocks, the power hold and the millisecond tick. Never run on hardware.
#include "openosc/platform/board.hpp"
#include "openosc/platform/clocks.hpp"
#include "openosc/platform/control_latch.hpp"
#include "openosc/platform/input.hpp"
#include "openosc/platform/input_service.hpp"
#include "openosc/platform/watchdog.hpp"
#include "gpio.hpp"

extern "C" {
uint32_t SystemCoreClock = 8000000U; // The HICK until ClockControl::configure.
volatile openosc::Diagnostics boot_diagnostics = {};
}
namespace openosc {
namespace {
volatile uint32_t ticks_ = 0;
void startTick() {
    SysTick->CTRL = 0;
    SysTick->LOAD = SystemCoreClock / 1000U - 1U;
    SysTick->VAL = 0;
    NVIC_SetPriority(SysTick_IRQn, 4);
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_ENABLE_Msk;
}
} // namespace
bool Board::initialize(bool) {
    boot_diagnostics.magic = 0x4f534342;
    boot_diagnostics.stage = 1;
    Watchdog::start();
    ResetDiagnostics::capture(true);
    for (unsigned n = 0; n < 8; ++n) { NVIC->ICER[n] = 0xffffffff; NVIC->ICPR[n] = 0xffffffff; }
    SysTick->CTRL = 0;
    CRM->apb2en |= CRM_APB2EN_IOMUX | CRM_APB2EN_GPIOA | CRM_APB2EN_GPIOB | CRM_APB2EN_GPIOC |
                   CRM_APB2EN_GPIOD | CRM_APB2EN_GPIOE;
    (void)CRM->apb2en;
    // JTAG off, SWD kept: PA15, PB3 and PB4 become GPIO (PA15 is an inferred key input). The SWD pins
    // PA13/PA14 stay with the debug port, the only recovery path (docs/ZT702S.md).
    IOMUX->remap = (IOMUX->remap & ~(7U << IOMUX_REMAP_SWJTAG_Pos)) | IOMUX_REMAP_SWJTAG_SWD_ONLY;
    ControlLatch::holdPowerAtBoot();
    __enable_irq();
    if (!ClockControl::configure(false)) { boot_diagnostics.error = 1; return false; }
    startTick();
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    boot_diagnostics.stage = 2;
    Keypad::initialize();
    return true;
}
void Board::configurePe10(bool) {} // A ZT703S/ZT706S control line; PE10 is an LCD data line here.
void Board::service() {
    Watchdog::service(ticks_, reinterpret_cast<uintptr_t>(__builtin_return_address(0)));
    ++boot_diagnostics.heartbeat;
}
uint32_t Board::milliseconds() { return ticks_; }
void Board::delay(uint32_t ms) {
    const auto start = milliseconds();
    while (milliseconds() - start < ms) service();
}
} // namespace openosc
extern "C" void SysTick_Handler() {
    const uint32_t now = openosc::ticks_ + 1;
    openosc::ticks_ = now;
    openosc::InputService::tick(now);
}
