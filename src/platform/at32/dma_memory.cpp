// ZT702S: one SRAM bank, no data cache and no MPU regions: every buffer is DMA-coherent already.
#include "openosc/platform/dma_memory.hpp"

namespace openosc {
void DmaMemory::initialize() {}
} // namespace openosc
