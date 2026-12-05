# ZT702S build target (AT32F403A)

`pio run -e zt702s_firmware` builds OpenOSC for the ZOYI ZT702S. It is a **build target only**:
the image has never run on a ZT702S, nothing packages it (no `.OSC` or `.ZTK`), and no install path
is known yet. Do not copy it to a meter or write it over SWD.

Hardware notes and the stock firmware's layout are in [ZT702S.md](ZT702S.md) and
[ZT702S_FIRMWARE.md](ZT702S_FIRMWARE.md).

## What the target is

| | |
|---|---|
| MCU | Artery AT32F403A (Cortex-M4F, single-precision FPU), 240 MHz from the 8 MHz crystal (PLL x30, as stock) |
| Flash | Application at `0x08001000` (the stock bootloader keeps the 4 KiB below), ends before `0x080FF000` (the stock settings pages) |
| RAM | 224 KiB (EOPB0 set by the stock firmware). The top 256 bytes hold the reset record and the recovery request; the stack sits below them |
| Defines | `OPENOSC_BOARD=702`, `OPENOSC_MCU_AT32F403A` |
| Language | English only (the font pack has no room for the others) |

Every ZT702S difference is behind `OPENOSC_MCU_AT32F403A` or the `zt702s_firmware` source filter, so
the ZT703S and ZT706S images are unchanged.

## Files

- `config/boards/zt702s.json`: the board manifest (`"mcu": "at32f403a"`); `boards/zt702s.json` and
  `include/openosc/board/generated/zt702s.hpp` are generated from it.
- `include/openosc/board/zt702s.hpp`: pins (power key PE3 active low, power hold PD3, power rail PC14,
  charge status PC11) and capabilities.
- `vendor/at32/at32f403a.h`: register definitions written for this project from the reference manual
  (Artery's own headers are not GPL-compatible). `vendor/cmsis/core_cm4.h` is CMSIS 5.6.0.
- `ld/zt702s_application.ld`: the memory map. It refuses to link with less than 16 KiB of stack.
- `src/startup/at32/`: vectors (97 entries: the 16 core ones and IRQ 0 to 80) and `Reset_Handler`.
- `src/platform/at32/`: clocks, SysTick, interrupts, watchdog (WDT), power latch, backlight (TMR4 CH2
  on PD13), keys, meter UART (USART1, 9600 baud), and stand-ins. The SPI2 flash bus calls the Rust
  driver (below).
- `src/display/at32/panel.cpp`: the ST7789V on the XMC bus. `src/ui/at32/lvgl_display.cpp`: LVGL in
  partial mode, drawing 320 x 6 strips straight to the panel.
- `src/application/at32/bode_absent.cpp`: Bode refuses (no generator).

## Rust drivers

The rest of OpenOSC stays C++; new ZT702S drivers are written in Rust, in `rust/zt702s` (a `no_std`
crate with no dependencies). The first is SPI2 to the SPI flash (`src/spi2.rs`); the C++ `SpiBus`
keeps its interface and the storage admission rule and calls it.

- **Setup:** Rust from https://rustup.rs, then `rustup target add thumbv7em-none-eabihf`.
- **Build:** `pio run -e zt702s_firmware` runs cargo (`scripts/rust_drivers.py`) into
  `.pio/build/zt702s_firmware/rust` and links the library. Only the crate's own object is linked, so
  the C++ code keeps newlib's and libgcc's routines (cargo's archive also carries Rust's
  compiler_builtins, whose libm would otherwise take over `sin`, `pow` and the like). The SPI driver
  adds 256 bytes.
- **ABI:** `include/openosc/platform/at32/rust_drivers.h`, kept by hand; each declaration matches a
  `#[no_mangle] extern "C"` function. Rust calls back `openosc_board_service` and, on a panic,
  `openosc_rust_panic` (resets), both in `src/platform/at32/rust_support.cpp`.
- **Tests:** `cargo test` in `rust/zt702s` runs each driver's logic on the PC against a model of its
  peripheral (the logic is written against a small trait; the hardware is one implementation of it).

## Emulator

`python3 scripts/emulator.py --board 702` shows the ZT702S build's screens (its memory cuts, the 8K
record length) on the PC; add `--script KEYS --shot out.png` for a headless capture. It draws the real
views with synthetic readings; the ST7789V driver and the strip rendering are not in it.

## Not done yet

- **Capture.** The external 8-bit ADC (PB0-PB7, DMA1 channel 2, TMR3 clock, trigger on PB8) has no
  driver: `src/platform/at32/acquisition_pending.cpp` keeps the instrument layer's interfaces and
  refuses every capture.
- **Keys.** Only the power key is mapped (to Relative). The other keys' pins are unknown: boot
  records the levels of 12 candidate pins in `boot_diagnostics.keys` bits 16 to 27 for an SWD read.
- **Battery voltage.** Only the charge-status pin is read.
- **Front end.** Range, coupling and gain outputs are unknown.
- **Panel gamma.** The stock gamma tables are not known; the controller's defaults are used.
- **Install path.** Nothing packages the image; see blocker 2 in ZT702S.md.

## Memory

The first link needed about 1.05 MB of RAM and 1.16 MB of Flash. It now fits:

| | Used | Limit |
|---|---|---|
| Flash | 1,000,376 bytes | 1,040,384 (96%) |
| Static RAM | 211,436 bytes | 229,120, leaving 17 KiB of stack |

### Where the RAM goes

| Buffer | Size |
|---|---|
| LVGL heap | 44 KiB |
| Capture arena (4 x 8 KiB) | 32 KiB |
| Scope plot (traces, X-Y, averages) | 26 KiB |
| `DataAccess` (calibration, meter, recorders) | 24 KiB |
| JSON and theme workspace | 26 KiB |
| Trial area (AutoSetup, zero calibration, gzip) | 16 KiB |
| Decoder job and results | 9 KiB |
| LVGL strips (2 x 320 x 6) | 7.5 KiB |
| FFT | 7 KiB |

### What was cut or shrunk on the ZT702S

| Feature | On the ZT703S | On the ZT702S | Saves |
|---|---|---|---|
| Framebuffers | Two 150 KiB frames | None: LVGL draws strips into the panel's own memory | 300 KiB |
| Screenshots, image preview, SCPI screen capture | 150 KiB snapshot buffer | Refused ("SCREENSHOT CANCELLED") | 150 KiB |
| Capture arena / record length | 512 KiB, records up to 512K points | 32 KiB, records of 8K, 16K or 32K points; Roll window 4K points | 480 KiB |
| Persistence and graded (density) traces | On | Off (the option is ignored) | 75 KiB |
| Glow | On | Off | 12.5 KiB |
| Idle-time column cache | On | Off (each frame is reduced when drawn) | 15 KiB |
| FFT length | 2048 points | 512 points (257 bins for a 320-pixel plot) | 21 KiB |
| Decoder results | 512 events, 4 KiB data per record | 64 events, 512 bytes | 29 KiB |
| Bode | Yes | "Not available" (no generator) | 6 KiB RAM |
| Wireless companion and its SCPI path | Yes | Not polled (no ESP32-C3 on the board) | With the faces below, 121 KiB Flash |
| USB (SCPI, mass storage) | Yes | None (the stock application has no USB) | Flash |
| DMM reading faces | IBM, Mono, Segment | IBM only (the others show IBM digits) | See above |
| Languages | 7 | English | Flash |
| LVGL heap | 60 KiB | 44 KiB (the native UI review peaked at 42 KiB) | 16 KiB |

### Open choices

- **Record length.** The stock firmware's capture ring is 64 KiB. Getting it back costs 32 KiB of RAM
  that must come from elsewhere: dropping the decoders (about 9 KiB RAM, 51 KiB Flash), the FFT
  (7 KiB), or the JSON theme files (part of the 26 KiB workspace). The AT32 capture driver also sets
  the arena's final shape: the H7 four-lane layout does not match a single DMA ring.
- **Stack.** 17 KiB is a guess. The STM32H7 build reserves 48 KiB. Measure it on hardware (fill
  pattern) before trusting it.
- **LVGL heap.** 44 KiB is 2 KiB above the measured peak. Check `lv_mem_monitor` on the device.
- **Strip height.** Six rows is what fit. Taller strips draw faster; each row is 1.25 KiB for the two strips.
