// ZT702S power: no shift-register control word as on the ZT703S/ZT706S. PD3 is the first pin the
// stock firmware drives high (inferred power hold) and PC14 is high while it runs and low at power-off
// (inferred: switches part of the board). write(0) releases both; any other word holds them.
#include "openosc/platform/control_latch.hpp"
#include "openosc/board/current.hpp"
#include "gpio.hpp"

namespace openosc {
void ControlLatch::holdPowerAtBoot() {
    at32::output(board::Current::PowerHold, true);
    at32::output(board::Current::PowerRail, true);
}
void ControlLatch::write(uint16_t value) {
    // The stock power-off drives PC14 low and leaves PD3 alone: done the same way here.
    at32::write(at32::port(board::Current::PowerRail.port), board::Current::PowerRail.mask(), value != 0);
}
} // namespace openosc
