//! AT32F403A registers the Rust drivers use (the same values as vendor/at32/at32f403a.h).
use core::ptr::{read_volatile, write_volatile};

/// A 32-bit memory-mapped register.
#[derive(Clone, Copy)]
pub struct Reg(pub usize);

impl Reg {
    #[inline(always)]
    pub fn read(self) -> u32 {
        // SAFETY: the address is a peripheral register of this MCU (the constants below).
        unsafe { read_volatile(self.0 as *const u32) }
    }
    #[inline(always)]
    pub fn write(self, value: u32) {
        // SAFETY: as for read.
        unsafe { write_volatile(self.0 as *mut u32, value) }
    }
    #[inline(always)]
    pub fn modify(self, f: impl FnOnce(u32) -> u32) {
        self.write(f(self.read()))
    }
}

pub const APB1: usize = 0x4000_0000;
pub const APB2: usize = 0x4001_0000;

pub mod crm {
    use super::Reg;
    const BASE: usize = 0x4002_1000;
    pub const APB1RST: Reg = Reg(BASE + 0x10);
    pub const APB2EN: Reg = Reg(BASE + 0x18);
    pub const APB1EN: Reg = Reg(BASE + 0x1C);
    pub const APB1_SPI2: u32 = 1 << 14;
    pub const APB2_GPIOB: u32 = 1 << 3;
}

pub mod gpio {
    use super::{Reg, APB2};
    pub const B: usize = APB2 + 0x0C00;
    pub const fn cfglr(port: usize) -> Reg { Reg(port) }
    pub const fn cfghr(port: usize) -> Reg { Reg(port + 0x04) }
    pub const fn scr(port: usize) -> Reg { Reg(port + 0x10) }
    pub const INPUT_FLOATING: u32 = 0x4;
    pub const OUTPUT_PP_50MHZ: u32 = 0x3;
    pub const MUX_PP_50MHZ: u32 = 0xB;

    /// One pin's 4-bit configuration field (F1 style). Not atomic: set-up code only.
    pub fn configure(port: usize, pin: u32, cfg: u32) {
        let reg = if pin < 8 { cfglr(port) } else { cfghr(port) };
        let shift = (pin & 7) * 4;
        reg.modify(|v| (v & !(0xF << shift)) | (cfg << shift));
    }
    /// Drive the pins in `mask` high or low (set/clear register: atomic).
    pub fn write(port: usize, mask: u32, high: bool) {
        scr(port).write(if high { mask } else { mask << 16 });
    }
}

pub mod spi {
    use super::{Reg, APB1};
    pub const SPI2: usize = APB1 + 0x3800;
    pub const fn ctrl1(base: usize) -> Reg { Reg(base) }
    pub const fn sts(base: usize) -> Reg { Reg(base + 0x08) }
    pub const fn dt(base: usize) -> Reg { Reg(base + 0x0C) }
    pub const CTRL1_CLKPHA: u32 = 1 << 0;
    pub const CTRL1_CLKPOL: u32 = 1 << 1;
    pub const CTRL1_MSTEN: u32 = 1 << 2;
    pub const CTRL1_MDIV_POS: u32 = 3;
    pub const CTRL1_SPIEN: u32 = 1 << 6;
    pub const CTRL1_SWCSIL: u32 = 1 << 8;
    pub const CTRL1_SWCSEN: u32 = 1 << 9;
    pub const STS_RDBF: u32 = 1 << 0;
    pub const STS_TDBE: u32 = 1 << 1;
    pub const STS_BF: u32 = 1 << 7;
}
