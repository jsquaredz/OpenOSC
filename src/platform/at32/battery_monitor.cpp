// ZT702S battery: the charge-status input (PC11, inferred) only. The cell voltage's divider is not
// known: ADC3 on PA1 runs continuously in the stock firmware and may be it, or a keypad ladder
// (docs/ZT702S.md). Until that is measured the gauge reports no voltage.
#include "openosc/platform/battery_monitor.hpp"
#include "openosc/board/current.hpp"
#include "gpio.hpp"

namespace openosc {
bool BatteryMonitor::initialize() {
    at32::input(board::Current::ChargeStatus, board::Pull::None);
    ready_ = false;
    return true;
}
void BatteryMonitor::poll(uint32_t now) {
    if (int32_t(now - next_) < 0) return;
    next_ = now + 100;
    const auto pin = board::Current::ChargeStatus;
    // No external-power line is known: reported as absent, the charge status as read.
    gauge_.digital(false, at32::read(at32::port(pin.port), pin.number));
}
} // namespace openosc
