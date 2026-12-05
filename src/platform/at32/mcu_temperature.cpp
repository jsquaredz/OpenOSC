// ZT702S: the AT32's internal temperature sensor (ADC1 channel 16) is not read yet.
#include "openosc/platform/mcu_temperature.hpp"

namespace openosc {
std::optional<int16_t> McuTemperature::captureStartup() { return std::nullopt; }
std::optional<int16_t> McuTemperature::poll(uint32_t, bool) { return std::nullopt; }
bool McuTemperature::stop() { return true; }
} // namespace openosc
