// ZT702S storage bus: SPI2 to the 16 MiB Puya PY25Q128HA. The driver is Rust
// (rust/zt702s/src/spi2.rs); this keeps the C++ interface and the storage admission rule.
#include "openosc/storage/spi_bus.hpp"
#include "openosc/platform/at32/rust_drivers.h"
#include "openosc/storage/storage_admission.hpp"

namespace openosc {
bool SpiBus::initialize() {
    openosc_spi2_initialize();
    return true;
}
bool SpiBus::transaction(const uint8_t* command, uint16_t commandSize,
                         const uint8_t* write, uint8_t* read, size_t size) {
    if (!command || !commandSize || (size && !write && !read) || (write && read)) return false;
    if (StorageAdmission::active() && !StorageAdmission::stuck()) return false;
    return openosc_spi2_transaction(command, commandSize, write, read, size);
}
} // namespace openosc
