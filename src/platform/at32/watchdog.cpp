// The ZT702S watchdog: Artery's WDT (the independent watchdog, clocked by the ~40 kHz LICK), on the
// same policy as the STM32H7 boards' IWDG (src/platform/watchdog.cpp, docs/WATCHDOG.md). The AT32 WDT
// has no window register, and the stock firmware leaves the window watchdog (WWDT) off.
#include "openosc/platform/watchdog.hpp"
#include "openosc/platform/board.hpp"
#include "openosc/platform/diagnostics.hpp"
#include "openosc/platform/reset_record.hpp"
#include "openosc/platform/system_reset.hpp"
#include "openosc/platform/mcu.hpp"

namespace openosc {
namespace {
WatchdogPolicy policy_;
uint32_t status_ = 0, fedAt_ = 0;
bool threadContext() { return !__get_IPSR() && !__get_PRIMASK() && !__get_BASEPRI(); }
bool updated() {
    for (uint32_t poll = 0; poll < Watchdog::UpdatePolls; ++poll)
        if (!(WDT->sts & (WDT_STS_DIVF | WDT_STS_RLDF))) return true;
    return false;
}
void record(ResetRecord::Cause cause, uint32_t pc, uint32_t detail) {
    auto &r = ResetRecord::retained();
    r.cause = uint32_t(cause); r.source = uint32_t(ResetRecord::Source::Application); r.pc = pc; r.lr = 0; r.excReturn = 0;
    r.cfsr = SCB->CFSR; r.hfsr = SCB->HFSR; r.detail = detail;
    ResetRecord::seal(r);
    __DSB();
}
} // namespace

void Watchdog::start() {
    status_ = 0;
    WDT->cmd = WDT_CMD_ENABLE; // Starts the WDT and the LICK; one the stock firmware started stays on.
    WDT->cmd = WDT_CMD_RELOAD;
    WDT->cmd = WDT_CMD_UNLOCK;
    WDT->div = PrescalerCode;
    WDT->rld = Reload;
    if (!updated()) {
        status_ = UpdateTimeout | Halted; boot_diagnostics.watchdog = status_;
        policy_.halt();
        if (!ResetRecord::valid(ResetRecord::retained())) record(ResetRecord::Cause::InitFailure, 0, StartFailure);
        SystemReset::now();
    }
    WDT->cmd = WDT_CMD_RELOAD;
    DEBUGMCU->ctrl |= DEBUG_CTRL_WDT_PAUSE; // Stopped while a debugger halts the core.
    status_ = Configured;
    fedAt_ = Board::milliseconds();
    policy_.begin(fedAt_);
    boot_diagnostics.watchdog = status_;
}
void Watchdog::service(uint32_t now, uintptr_t caller) {
    if (!threadContext()) return;
    if (policy_.feeds(now)) {
        if (now != fedAt_) { WDT->cmd = WDT_CMD_RELOAD; fedAt_ = now; }
        return;
    }
    if (status_ & (Stalled | Halted)) return;
    status_ |= Stalled; boot_diagnostics.watchdog = status_;
    record(ResetRecord::Cause::Stall, uint32_t(caller), policy_.sinceProgress(now));
}
void Watchdog::heartbeat() {
    if (!threadContext()) return;
    policy_.heartbeat(Board::milliseconds());
    if (status_ & Stalled) {
        status_ &= ~Stalled; boot_diagnostics.watchdog = status_;
        ResetRecord::retained().magic = 0;
    }
}
void Watchdog::progress() { if (threadContext()) policy_.progress(Board::milliseconds()); }
void Watchdog::expect(uint32_t ms) { if (threadContext()) policy_.expect(Board::milliseconds(), ms); }
[[noreturn]] static void halted(ResetRecord::Cause cause, uint32_t detail) {
    policy_.halt();
    status_ |= Watchdog::Halted; boot_diagnostics.watchdog = status_;
    record(cause, 0, detail);
    while (true) __NOP();
}
[[noreturn]] void Watchdog::fatal(uint32_t error) { halted(ResetRecord::Cause::InitFailure, error); }
[[noreturn]] void Watchdog::stackOverflow(uint32_t survivedWords) { halted(ResetRecord::Cause::StackOverflow, survivedWords); }
void Watchdog::terminalFeed() { WDT->cmd = WDT_CMD_RELOAD; }
uint32_t Watchdog::status() { return status_; }
const WatchdogPolicy &Watchdog::policy() { return policy_; }

void ResetDiagnostics::capture(bool consume) {
    boot_diagnostics.resetFlags = CRM->ctrlsts;
    auto &r = ResetRecord::retained();
    if (ResetRecord::valid(r)) {
        boot_diagnostics.lastCause = r.cause; boot_diagnostics.lastSource = r.source;
        boot_diagnostics.lastPc = r.pc; boot_diagnostics.lastLr = r.lr; boot_diagnostics.lastCfsr = r.cfsr;
        boot_diagnostics.lastHfsr = r.hfsr; boot_diagnostics.lastDetail = r.detail;
    }
    if (!consume) return;
    r.magic = 0;
    CRM->ctrlsts |= CRM_CTRLSTS_RSTFC;
    __DSB();
}
} // namespace openosc
