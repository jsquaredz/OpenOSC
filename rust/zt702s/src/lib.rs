//! ZT702S (Artery AT32F403A) drivers for OpenOSC, written in Rust and called from the C++
//! firmware through a C ABI (`include/openosc/platform/at32/rust_drivers.h`).
//!
//! The rest of OpenOSC stays C++; this library holds the new, board-specific drivers. Each driver
//! keeps its logic apart from its registers (a small trait), so `cargo test` runs it on the host
//! against a model of the peripheral.
#![cfg_attr(target_os = "none", no_std)]

pub mod regs;
pub mod spi2;

#[cfg(target_os = "none")]
mod runtime {
    extern "C" {
        /// C++ (src/platform/at32/rust_support.cpp): records the panic and resets.
        fn openosc_rust_panic() -> !;
    }
    #[panic_handler]
    fn panic(_info: &core::panic::PanicInfo) -> ! {
        unsafe { openosc_rust_panic() }
    }
}
