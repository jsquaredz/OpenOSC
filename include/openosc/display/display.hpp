#pragma once
#include <cstdint>
#include "openosc/display/boot_splash.hpp"
namespace openosc {
class Display {
public:
    static constexpr unsigned Width = 320, Height = 240;
#if defined(OPENOSC_MCU_AT32F403A)
    // ZT702S: the ST7789V keeps the picture in its own memory; there is no framebuffer to scan.
    // window() then pixels() write a rectangle of it over the 16-bit XMC bus (src/display/at32/panel.cpp).
    static constexpr uint32_t FrameAddress = 0;
    static void window(unsigned x0, unsigned y0, unsigned x1, unsigned y1);
    static void pixels(const uint16_t *data, uint32_t count);
    static void fill(uint16_t color, uint32_t count);
#else
    static constexpr uint32_t FrameAddress = 0x24000000;
#endif
    static constexpr uint16_t Background = 0x0841, White = 0xffff,
        Cyan = 0x07ff, Green = 0x07e0, Red = 0xf800, Selected = 0x21cd;
    bool initialize(bool bootLogo = false);
    static bool scanningBootBuffer(uint32_t frame = FrameAddress);
    // One-use handoff from the second stage to the application.
    void offerBootFrame() const;
    static bool takeBootFrame(boot_splash::Style *style = nullptr);
    void clear(uint16_t color = Background);
    void rectangle(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t color);
    void text(unsigned x, unsigned y, const char* text, uint16_t color = White);
    void number(unsigned x, unsigned y, uint32_t value, unsigned digits = 0,
                unsigned base = 10, uint16_t color = White);
    void progress(const char* stage, uint32_t done, uint32_t total);
    void present();
    // A stalled controller: reset (its memory reads stop) and set up again scanning `frame`.
    static bool restart(const void *frame);
private:
    static bool configure(uint32_t frame);
    boot_splash::Style bootStyle_ = boot_splash::Style::Count;
};
}

