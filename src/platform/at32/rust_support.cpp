// What the ZT702S's Rust drivers (rust/zt702s) call back into: the board's service routine during
// long transfers, and the panic handler. `used`: LTO must keep them although only the Rust library
// refers to them.
#include "openosc/platform/at32/rust_drivers.h"
#include "openosc/platform/board.hpp"
#include "openosc/platform/system_reset.hpp"

extern "C" __attribute__((used)) void openosc_board_service(void) { openosc::Board::service(); }

// A Rust panic is a firmware bug: reset, as for a fault. (The reset record has no Rust reason yet.)
extern "C" __attribute__((used, noreturn)) void openosc_rust_panic(void) { openosc::SystemReset::now(); }
