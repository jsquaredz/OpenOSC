#include "openosc/platform/interrupts.hpp"
#include "openosc/platform/mcu.hpp"

extern "C" uint32_t runtime_vectors[128];
extern "C" void Default_Handler();
namespace openosc {
bool Interrupts::attach(IRQn_Type irq, Handler handler, unsigned priority) {
    if (int(irq) < 0 || unsigned(irq) >= AT32_IRQ_COUNT || !handler) return false;
    NVIC_DisableIRQ(irq);
    runtime_vectors[16 + unsigned(irq)] = reinterpret_cast<uint32_t>(handler);
    __DSB(); __ISB();
    NVIC_SetPriority(irq, priority);
    NVIC_ClearPendingIRQ(irq);
    NVIC_EnableIRQ(irq);
    return true;
}
void Interrupts::detach(IRQn_Type irq) {
    if (int(irq) < 0 || unsigned(irq) >= AT32_IRQ_COUNT) return;
    NVIC_DisableIRQ(irq);
    NVIC_ClearPendingIRQ(irq);
    runtime_vectors[16 + unsigned(irq)] = reinterpret_cast<uint32_t>(Default_Handler);
    __DSB(); __ISB();
}
// APB1 and APB2 run at HCLK/2: their timers at twice that, the full HCLK (F1-style rule).
namespace {
uint32_t timerClock(unsigned divPos) {
    const uint32_t code = (CRM->cfg >> divPos) & 7U;
    if (!(code & 4U)) return SystemCoreClock;            // APB /1: timers at the APB clock.
    const uint32_t apb = SystemCoreClock >> ((code & 3U) + 1U);
    return apb * 2U;
}
}
uint32_t TimerClock::apb1() { return timerClock(CRM_CFG_APB1DIV_Pos); }
uint32_t TimerClock::apb2() { return timerClock(CRM_CFG_APB2DIV_Pos); }
} // namespace openosc
