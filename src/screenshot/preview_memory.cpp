#include "openosc/screenshot/reader.hpp"

namespace openosc::screenshot {
#if defined(OPENOSC_MCU_AT32F403A)
// ZT702S: the panel keeps the picture and 150 KiB does not fit; screenshots and image previews refuse.
uint16_t *previewMemory() { return nullptr; }
#else
namespace {
alignas(32) uint16_t pixels[BitmapLayout::Width*BitmapLayout::Height]
    __attribute__((section(".image_preview")));
}
uint16_t *previewMemory() { return pixels; }
#endif
} // namespace openosc::screenshot
