// ZT702S clocks: the 8 MHz crystal through the PLL x30 to 240 MHz, AHB /1, APB1 and APB2 /2
// (120 MHz each; their timers run at 240 MHz). The stock firmware's CRM_CFG is 0xB035E40A
// (docs/ZT702S.md); this is the same tree. One performance profile only.
#include "openosc/platform/clocks.hpp"
#include "openosc/platform/mcu.hpp"

namespace openosc {
namespace {
constexpr uint32_t PllMult30 = 29; // CRM encoding: factor - 1.
constexpr uint32_t Fields = (0xFU << 4) | (7U << CRM_CFG_APB1DIV_Pos) | (7U << CRM_CFG_APB2DIV_Pos) | CRM_CFG_PLLRCS |
                            CRM_CFG_PLLHEXTDIV | (0xFU << CRM_CFG_PLLMULT_L_Pos) | (3U << CRM_CFG_PLLMULT_H_Pos) |
                            CRM_CFG_PLLRANGE_GT72MHZ;
constexpr uint32_t Target = (4U << CRM_CFG_APB1DIV_Pos) | (4U << CRM_CFG_APB2DIV_Pos) | CRM_CFG_PLLRCS |
                            ((PllMult30 & 0xFU) << CRM_CFG_PLLMULT_L_Pos) | ((PllMult30 >> 4) << CRM_CFG_PLLMULT_H_Pos) |
                            CRM_CFG_PLLRANGE_GT72MHZ;
// Polled before SysTick runs: bounded by iterations (at most a few ms at the 8 MHz HICK).
template <typename Ready> bool waitFor(Ready ready) {
    for (uint32_t i = 0; i < 2000000; ++i)
        if (ready()) return true;
    return false;
}
} // namespace
bool ClockControl::configure(bool) {
    if ((CRM->cfg & CRM_CFG_SCLKSTS_Msk) == CRM_CFG_SCLKSTS_PLL && (CRM->cfg & Fields) == Target) {
        SystemCoreClock = 240000000U; // The loader left the same tree running.
        return true;
    }
    CRM->ctrl |= CRM_CTRL_HICKEN;
    if (!waitFor([] { return (CRM->ctrl & CRM_CTRL_HICKSTBL) != 0; })) return false;
    CRM->cfg &= ~CRM_CFG_SCLKSEL_Msk;
    if (!waitFor([] { return (CRM->cfg & CRM_CFG_SCLKSTS_Msk) == 0; })) return false;
    SystemCoreClock = 8000000U;
    CRM->ctrl &= ~CRM_CTRL_PLLEN;
    CRM->ctrl |= CRM_CTRL_HEXTEN;
    if (!waitFor([] { return (CRM->ctrl & CRM_CTRL_HEXTSTBL) != 0; })) return false;
    CRM->cfg = (CRM->cfg & ~Fields) | Target;
    CRM->ctrl |= CRM_CTRL_PLLEN;
    if (!waitFor([] { return (CRM->ctrl & CRM_CTRL_PLLSTBL) != 0; })) return false;
    // Artery's switch above 108 MHz: the automatic step mode ramps the system clock.
    CRM->misc3 |= CRM_MISC3_AUTO_STEP_Msk;
    CRM->cfg = (CRM->cfg & ~CRM_CFG_SCLKSEL_Msk) | CRM_CFG_SCLKSEL_PLL;
    const bool switched = waitFor([] { return (CRM->cfg & CRM_CFG_SCLKSTS_Msk) == CRM_CFG_SCLKSTS_PLL; });
    CRM->misc3 &= ~CRM_MISC3_AUTO_STEP_Msk;
    if (!switched) return false;
    SystemCoreClock = 240000000U;
    ++changes_;
    return true;
}
bool ClockControl::configureDisplayClock() { return true; } // The XMC bus runs from HCLK.
bool ClockControl::selectPerformance(uint32_t mode) { return mode == 0; }
uint32_t ClockControl::activeMode() { return 0; }
} // namespace openosc
