// The C ABI of the ZT702S's Rust drivers (rust/zt702s, built by scripts/rust_drivers.py). Kept by
// hand: each declaration matches a #[no_mangle] extern "C" function there.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// SPI2 to the SPI flash (rust/zt702s/src/spi2.rs): mode 3, PB12 chip select.
void openosc_spi2_initialize(void);
// One chip-select cycle: command_size command bytes, then size bytes from write or into read (at
// most one of them; both null when size is 0). False on a bad argument or a stuck bus.
bool openosc_spi2_transaction(const uint8_t *command, size_t command_size, const uint8_t *write,
                              uint8_t *read, size_t size);

// Called by the Rust side; defined in C++ (src/platform/at32/rust_support.cpp).
void openosc_board_service(void);
__attribute__((noreturn)) void openosc_rust_panic(void);

#ifdef __cplusplus
}
#endif
