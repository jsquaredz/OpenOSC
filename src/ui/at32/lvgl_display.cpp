// ZT702S: LVGL in partial mode. Two 320 x 6 strips (7.5 KiB in all, against the STM32H7 boards' two
// 150 KiB framebuffers) are drawn in turn and written to the ST7789V's own memory over XMC. The CPU
// copies each strip for now; a DMA (memory to XMC) can overlap drawing and copying later. There is no
// full frame in RAM, so frame() is null and screenshots are refused.
#include "openosc/ui/lvgl_display.hpp"
#include "openosc/display/display.hpp"
#include "openosc/platform/board.hpp"
#include "openosc/platform/power.hpp"

namespace openosc {
namespace {
constexpr unsigned StripRows = 6;
alignas(4) uint16_t strips[2][Display::Width * StripRows];
} // namespace
bool LvglDisplay::showBootSplash(bool, boot_splash::Style) {
    // No splash image (its full-screen frame does not fit): the cleared panel and the product name.
    Display panel;
    if (!panel.initialize(false)) return false;
    panel.text(8, 8, "OPENOSC ZT702S", Display::Cyan);
    bootShownAt_ = Board::milliseconds();
    bootShowing_ = true;
    return true;
}
bool LvglDisplay::initialize() {
    lv_init();
    lv_tick_set_cb(Board::milliseconds);
    display_ = lv_display_create(Display::Width, Display::Height);
    if (!display_) return false;
    lv_display_set_user_data(display_, this);
    lv_display_set_color_format(display_, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display_, strips[0], strips[1], sizeof strips[0], LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display_, flush);
    front_ = nullptr;
    return true;
}
bool LvglDisplay::complete(uint32_t) { return true; }
void LvglDisplay::adopt(const void *) {}
void LvglDisplay::render() {
    if (bootShowing_) {
        if (Board::milliseconds() - bootShownAt_ < 950) return;
        bootShowing_ = false;
    }
    lv_timer_handler();
}
void LvglDisplay::resume() { PowerControl::backlight(true); }
void LvglDisplay::settle() {}
void LvglDisplay::enabled(bool enabled) {
    waking_ = false;
    PowerControl::backlight(enabled && display_);
}
void LvglDisplay::flush(lv_display_t* display, const lv_area_t* area, uint8_t* pixels) {
    auto& self = *static_cast<LvglDisplay*>(lv_display_get_user_data(display));
    const uint32_t width = uint32_t(area->x2 - area->x1 + 1), height = uint32_t(area->y2 - area->y1 + 1);
    Display::window(unsigned(area->x1), unsigned(area->y1), unsigned(area->x2), unsigned(area->y2));
    Display::pixels(reinterpret_cast<const uint16_t *>(pixels), width * height);
    if (lv_display_flush_is_last(display)) ++self.flushes_;
    lv_display_flush_ready(display);
}
void LvglDisplay::wait(lv_display_t*) {}
} // namespace openosc
