// ZT702S display: an ST7789V, 320 x 240 RGB565, on a 16-bit 8080 bus through XMC bank 1 (NE1). Its
// D/C line is address line A16: commands go to 0x6001FFFE, data to 0x60020000. The XMC timings and
// the command sequence are the stock firmware's (docs/ZT702S.md). Never run on hardware.
#include "openosc/display/display.hpp"
#include "openosc/platform/board.hpp"
#include "openosc/platform/power.hpp"
#include "openosc/platform/watchdog.hpp"
#include "openosc/font.hpp"
#include <initializer_list>
#include "../../platform/at32/gpio.hpp"

namespace openosc {
namespace {
volatile uint16_t &command() { return *reinterpret_cast<volatile uint16_t *>(0x6001FFFEUL); }
volatile uint16_t &data() { return *reinterpret_cast<volatile uint16_t *>(0x60020000UL); }
void write(uint8_t cmd, std::initializer_list<uint8_t> parameters = {}) {
    command() = cmd;
    for (auto p : parameters) data() = p;
}
// XMC: PD0, PD1, PD4 (NOE), PD5 (NWE), PD7 (NE1), PD8-PD10, PD11 (A16), PD14, PD15, PE7-PE15.
void busPins() {
    constexpr uint32_t PortD = (1U << 0) | (1U << 1) | (1U << 4) | (1U << 5) | (1U << 7) | (1U << 8) | (1U << 9) |
                               (1U << 10) | (1U << 11) | (1U << 14) | (1U << 15);
    constexpr uint32_t PortE = 0xFF80U;
    at32::configureMask(GPIOD, PortD, GPIO_CFG_MUX_PP_50MHZ);
    at32::configureMask(GPIOE, PortE, GPIO_CFG_MUX_PP_50MHZ);
}
} // namespace

bool Display::configure(uint32_t) {
    CRM->ahben |= CRM_AHBEN_XMC;
    (void)CRM->ahben;
    busPins();
    XMC_BANK1->bk1ctrl1 = 0x5011;   // SRAM, 16-bit, write enable, separate write timing.
    XMC_BANK1->bk1tmg1 = 0x0802;
    XMC_BANK1->bk1tmgwr1 = 0x0202;
    write(0x11);                    // Sleep out.
    Board::delay(120);
    write(0x36, {0x00});
    write(0x3A, {0x05});            // RGB565.
    write(0x21);                    // Inversion on.
    write(0xB2, {0x0C, 0x0C, 0x00, 0x33, 0x33});
    write(0xB7, {0x35});
    write(0xBB, {0x21});
    write(0xC0, {0x2C});
    write(0xC2, {0x01});
    write(0xC3, {0x0B});
    write(0xC4, {0x20});
    write(0xC6, {0x0F});
    write(0xD0, {0xA4, 0xA1});
    write(0xD6, {0xA1});
    // Gamma (E0/E1, 14 bytes each in the stock firmware) is left at the controller's default until
    // the stock tables are read from an SWD dump: the values in docs/ZT702S.md are not listed.
    write(0x29);                    // Display on.
    write(0x36, {0xB0});            // Landscape, as the stock firmware ends.
    return true;
}
void Display::window(unsigned x0, unsigned y0, unsigned x1, unsigned y1) {
    write(0x2A, {uint8_t(x0 >> 8), uint8_t(x0), uint8_t(x1 >> 8), uint8_t(x1)});
    write(0x2B, {uint8_t(y0 >> 8), uint8_t(y0), uint8_t(y1 >> 8), uint8_t(y1)});
    command() = 0x2C;
}
void Display::pixels(const uint16_t *source, uint32_t count) {
    auto &port = data();
    while (count--) port = *source++;
}
void Display::fill(uint16_t color, uint32_t count) {
    auto &port = data();
    while (count--) port = color;
}
bool Display::initialize(bool) {
    PowerControl::backlight(false);
    if (!configure(0)) return false;
    clear();
    PowerControl::backlight(true);
    return true;
}
bool Display::scanningBootBuffer(uint32_t) { return false; }
void Display::offerBootFrame() const {}
bool Display::takeBootFrame(boot_splash::Style *style) {
    if (style) *style = boot_splash::Style::Count;
    return false;
}
bool Display::restart(const void *) { return configure(0); }
void Display::clear(uint16_t color) {
    window(0, 0, Width - 1, Height - 1);
    for (unsigned row = 0; row < Height; ++row) {
        fill(color, Width);
        if (!(row & 15)) Board::service();
    }
}
void Display::rectangle(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t color) {
    if (x >= Width || y >= Height || !w || !h) return;
    if (w > Width - x) w = Width - x;
    if (h > Height - y) h = Height - y;
    window(x, y, x + w - 1, y + h - 1);
    fill(color, w * h);
}
void Display::text(unsigned x, unsigned y, const char* message, uint16_t color) {
    for (; *message && x < Width; ++message, x += 6) {
        char ch = *message;
        if (ch >= 'a' && ch <= 'z') ch -= 'a' - 'A';
        unsigned glyph = 0;
        while (font::Alphabet[glyph] && font::Alphabet[glyph] != ch) ++glyph;
        if (!font::Alphabet[glyph]) continue;
        for (unsigned col = 0; col < 5; ++col)
            for (unsigned row = 0; row < 7; ++row)
                if ((font::Glyphs[glyph][col] & (1U << row)) && x + col < Width && y + row < Height) {
                    window(x + col, y + row, x + col, y + row);
                    data() = color;
                }
    }
}
void Display::number(unsigned x, unsigned y, uint32_t value, unsigned digits, unsigned base, uint16_t color) {
    char buffer[11];
    if (base != 10 && base != 16) return;
    unsigned count = 0;
    do { unsigned digit = value % base; buffer[count++] = digit < 10 ? '0' + digit : 'A' + digit - 10; value /= base; }
    while (value && count < 10);
    while (count < digits && count < 10) buffer[count++] = '0';
    for (unsigned i = 0; i < count / 2; ++i) { char tmp = buffer[i]; buffer[i] = buffer[count-i-1]; buffer[count-i-1] = tmp; }
    buffer[count] = 0; text(x, y, buffer, color);
}
void Display::present() {} // Writes reach the panel at once.
void Display::progress(const char* stage, uint32_t done, uint32_t total) {
    rectangle(8, 166, 304, 48, Background);
    text(8, 168, stage, Cyan);
    rectangle(8, 184, 304, 10, Selected);
    const uint32_t percent = total ? uint64_t(done) * 100 / total : 0;
    rectangle(8, 184, percent > 100 ? 304 : percent * 304 / 100, 10, Green);
    number(8, 204, percent); text(30, 204, "/100");
    boot_diagnostics.progress = percent;
    Watchdog::progress();
    Board::service();
}
} // namespace openosc
