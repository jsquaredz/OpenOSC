// ZT702S storage bus: SPI2 (PB13 SCK, PB14 MISO, PB15 MOSI, PB12 chip select) to the 16 MiB Puya
// PY25Q128HA, mode 3 as the stock firmware sets it. Polled byte by byte for now (DMA is a later step).
// The stock firmware divides the 120 MHz APB1 by 2; this starts at /4 (30 MHz) until it is measured.
#include "openosc/storage/spi_bus.hpp"
#include "openosc/platform/board.hpp"
#include "openosc/storage/storage_admission.hpp"
#include "gpio.hpp"

namespace openosc {
namespace {
constexpr uint32_t ChipSelect = 1U << 12;
bool exchange(uint8_t out, uint8_t &in) {
    for (uint32_t wait = 0; !(SPI2->sts & SPI_STS_TDBE); ++wait) if (wait > 100000) return false;
    SPI2->dt = out;
    for (uint32_t wait = 0; !(SPI2->sts & SPI_STS_RDBF); ++wait) if (wait > 100000) return false;
    in = uint8_t(SPI2->dt);
    return true;
}
} // namespace
bool SpiBus::initialize() {
    CRM->apb1en |= CRM_APB1EN_SPI2;
    CRM->apb1rst |= CRM_APB1EN_SPI2;   // Same bit position in apb1rst.
    CRM->apb1rst &= ~CRM_APB1EN_SPI2;
    at32::write(GPIOB, ChipSelect, true);
    at32::configure(GPIOB, 12, GPIO_CFG_OUTPUT_PP_50MHZ);
    at32::configure(GPIOB, 13, GPIO_CFG_MUX_PP_50MHZ);
    at32::configure(GPIOB, 14, GPIO_CFG_INPUT_FLOATING);
    at32::configure(GPIOB, 15, GPIO_CFG_MUX_PP_50MHZ);
    SPI2->ctrl1 = SPI_CTRL1_MSTEN | SPI_CTRL1_CLKPOL | SPI_CTRL1_CLKPHA | (1U << SPI_CTRL1_MDIV_Pos) |
                  SPI_CTRL1_SWCSEN | SPI_CTRL1_SWCSIL;
    SPI2->ctrl1 |= SPI_CTRL1_SPIEN;
    return true;
}
bool SpiBus::transaction(const uint8_t* command, uint16_t commandSize,
                         const uint8_t* write, uint8_t* read, size_t size) {
    if (!command || !commandSize || (size && !write && !read) || (write && read)) return false;
    if (StorageAdmission::active() && !StorageAdmission::stuck()) return false;
    at32::write(GPIOB, ChipSelect, false);
    bool success = true;
    uint8_t ignored;
    for (uint16_t i = 0; success && i < commandSize; ++i) success = exchange(command[i], ignored);
    for (size_t i = 0; success && i < size; ++i) {
        if (write) success = exchange(write[i], ignored);
        else success = exchange(0xFF, read[i]);
        if ((i & 4095U) == 4095U) Board::service();
    }
    for (uint32_t wait = 0; SPI2->sts & SPI_STS_BF; ++wait) if (wait > 100000) { success = false; break; }
    at32::write(GPIOB, ChipSelect, true);
    return success;
}
} // namespace openosc
