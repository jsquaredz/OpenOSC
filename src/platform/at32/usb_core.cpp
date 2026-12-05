// ZT702S: the application never starts the USB peripheral (no USB stack in this build).
#include "openosc/platform/usb_core.hpp"

namespace openosc {
void UsbCore::powerOff() {}
} // namespace openosc
