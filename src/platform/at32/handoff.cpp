// ZT702S: no OpenOSC Recovery to hand over to. A restart request is a reset; the stock bootloader
// then starts the application again, or its update mode when F1 is held (docs/ZT702S.md).
#include "openosc/platform/handoff.hpp"
#include "openosc/platform/system_reset.hpp"

namespace openosc {
[[noreturn]] void Handoff::jump(uint32_t) { SystemReset::now(); }
} // namespace openosc
