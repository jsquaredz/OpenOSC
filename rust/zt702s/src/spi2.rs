//! SPI2 to the 16 MiB Puya PY25Q128HA (PB13 SCK, PB14 MISO, PB15 MOSI, PB12 chip select), mode 3,
//! as the stock firmware sets it. Polled byte by byte; DMA is a later step. The stock firmware
//! divides the 120 MHz APB1 clock by 2; this starts at /4 (30 MHz) until it is measured.
//!
//! The C++ `SpiBus` (src/platform/at32/spi_bus.cpp) keeps the storage admission rules and calls
//! `openosc_spi2_initialize` and `openosc_spi2_transaction`.

/// Spins a status flag may take before the transfer is abandoned (a stuck bus never hangs the UI).
pub const SPIN_LIMIT: u32 = 100_000;
/// Bytes between calls to the board's service routine (watchdog, input) during long transfers.
pub const SERVICE_EVERY: usize = 4096;

/// What a transaction needs from the peripheral: the hardware below, or a model in the tests.
pub trait Port {
    fn transmit_empty(&self) -> bool;
    fn receive_full(&self) -> bool;
    fn busy(&self) -> bool;
    fn send(&mut self, byte: u8);
    fn take(&mut self) -> u8;
    /// Chip select: true drives it low (selected).
    fn select(&mut self, selected: bool);
}

fn wait(mut ready: impl FnMut() -> bool) -> bool {
    for _ in 0..SPIN_LIMIT {
        if ready() {
            return true;
        }
    }
    false
}

fn exchange<P: Port>(port: &mut P, out: u8) -> Option<u8> {
    if !wait(|| port.transmit_empty()) {
        return None;
    }
    port.send(out);
    if !wait(|| port.receive_full()) {
        return None;
    }
    Some(port.take())
}

/// Data phase of a transaction: bytes written, bytes read, or none.
pub enum Data<'a> {
    None,
    Write(&'a [u8]),
    Read(&'a mut [u8]),
}

/// One chip-select cycle: the command bytes, then the data phase. False on an empty command or a
/// flag that never came (the chip is deselected either way). `service` runs every SERVICE_EVERY
/// data bytes.
pub fn transaction<P: Port>(port: &mut P, command: &[u8], data: Data<'_>, mut service: impl FnMut()) -> bool {
    if command.is_empty() {
        return false;
    }
    port.select(true);
    let mut ok = command.iter().all(|&b| exchange(port, b).is_some());
    if ok {
        ok = match data {
            Data::None => true,
            Data::Write(bytes) => bytes.iter().enumerate().all(|(i, &b)| {
                let sent = exchange(port, b).is_some();
                if i % SERVICE_EVERY == SERVICE_EVERY - 1 {
                    service();
                }
                sent
            }),
            Data::Read(bytes) => {
                let mut all = true;
                for (i, slot) in bytes.iter_mut().enumerate() {
                    match exchange(port, 0xFF) {
                        Some(b) => *slot = b,
                        None => {
                            all = false;
                            break;
                        }
                    }
                    if i % SERVICE_EVERY == SERVICE_EVERY - 1 {
                        service();
                    }
                }
                all
            }
        };
    }
    if !wait(|| !port.busy()) {
        ok = false;
    }
    port.select(false);
    ok
}

/// The AT32F403A's SPI2 and its chip-select pin.
pub struct Spi2;

impl Spi2 {
    const CS: u32 = 1 << 12;

    pub fn initialize() {
        use crate::regs::{crm, gpio, spi};
        crm::APB1EN.modify(|v| v | crm::APB1_SPI2);
        crm::APB1RST.modify(|v| v | crm::APB1_SPI2);
        crm::APB1RST.modify(|v| v & !crm::APB1_SPI2);
        gpio::write(gpio::B, Self::CS, true);
        gpio::configure(gpio::B, 12, gpio::OUTPUT_PP_50MHZ);
        gpio::configure(gpio::B, 13, gpio::MUX_PP_50MHZ);
        gpio::configure(gpio::B, 14, gpio::INPUT_FLOATING);
        gpio::configure(gpio::B, 15, gpio::MUX_PP_50MHZ);
        let ctrl1 = spi::ctrl1(spi::SPI2);
        ctrl1.write(
            spi::CTRL1_MSTEN | spi::CTRL1_CLKPOL | spi::CTRL1_CLKPHA | (1 << spi::CTRL1_MDIV_POS)
                | spi::CTRL1_SWCSEN | spi::CTRL1_SWCSIL,
        );
        ctrl1.modify(|v| v | spi::CTRL1_SPIEN);
    }
}

impl Port for Spi2 {
    fn transmit_empty(&self) -> bool {
        crate::regs::spi::sts(crate::regs::spi::SPI2).read() & crate::regs::spi::STS_TDBE != 0
    }
    fn receive_full(&self) -> bool {
        crate::regs::spi::sts(crate::regs::spi::SPI2).read() & crate::regs::spi::STS_RDBF != 0
    }
    fn busy(&self) -> bool {
        crate::regs::spi::sts(crate::regs::spi::SPI2).read() & crate::regs::spi::STS_BF != 0
    }
    fn send(&mut self, byte: u8) {
        crate::regs::spi::dt(crate::regs::spi::SPI2).write(u32::from(byte));
    }
    fn take(&mut self) -> u8 {
        crate::regs::spi::dt(crate::regs::spi::SPI2).read() as u8
    }
    fn select(&mut self, selected: bool) {
        crate::regs::gpio::write(crate::regs::gpio::B, Self::CS, !selected);
    }
}

// The C ABI (include/openosc/platform/at32/rust_drivers.h).
#[cfg(target_os = "none")]
mod ffi {
    use super::{transaction, Data, Spi2};
    use core::slice;

    extern "C" {
        /// C++ Board::service(): the watchdog and input during long transfers.
        fn openosc_board_service();
    }

    #[no_mangle]
    pub extern "C" fn openosc_spi2_initialize() {
        Spi2::initialize();
    }

    /// `write` and `read` are exclusive; with `size` 0 both may be null.
    ///
    /// # Safety
    /// `command` points to `command_size` bytes; `write` or `read` to `size` bytes when not null.
    #[no_mangle]
    pub unsafe extern "C" fn openosc_spi2_transaction(
        command: *const u8, command_size: usize, write: *const u8, read: *mut u8, size: usize,
    ) -> bool {
        if command.is_null() || command_size == 0 || (!write.is_null() && !read.is_null()) {
            return false;
        }
        let data = if size == 0 {
            Data::None
        } else if !write.is_null() {
            Data::Write(slice::from_raw_parts(write, size))
        } else if !read.is_null() {
            Data::Read(slice::from_raw_parts_mut(read, size))
        } else {
            return false;
        };
        transaction(&mut Spi2, slice::from_raw_parts(command, command_size), data, || openosc_board_service())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::vec::Vec;

    /// A flash that echoes `0xA0 + n` for the nth byte it clocks, and logs what it was sent.
    #[derive(Default)]
    struct Model {
        selected: bool,
        sent: Vec<u8>,
        pending: Option<u8>,
        selects: Vec<bool>,
        stuck: bool,
        stuck_busy: bool,
    }
    impl Port for Model {
        fn transmit_empty(&self) -> bool { !self.stuck }
        fn receive_full(&self) -> bool { self.pending.is_some() }
        fn busy(&self) -> bool { self.stuck_busy }
        fn send(&mut self, byte: u8) {
            assert!(self.selected, "clocked while deselected");
            self.sent.push(byte);
            self.pending = Some(0xA0u8.wrapping_add(self.sent.len() as u8));
        }
        fn take(&mut self) -> u8 { self.pending.take().unwrap() }
        fn select(&mut self, selected: bool) { self.selected = selected; self.selects.push(selected); }
    }

    #[test]
    fn read_clocks_ff_after_the_command() {
        let mut m = Model::default();
        let mut out = [0u8; 3];
        assert!(transaction(&mut m, &[0x03, 0, 0, 0], Data::Read(&mut out), || {}));
        assert_eq!(m.sent, [0x03, 0, 0, 0, 0xFF, 0xFF, 0xFF]);
        assert_eq!(out, [0xA5, 0xA6, 0xA7]);
        assert_eq!(m.selects, [true, false]);
    }

    #[test]
    fn write_sends_the_data() {
        let mut m = Model::default();
        assert!(transaction(&mut m, &[0x02], Data::Write(&[1, 2]), || {}));
        assert_eq!(m.sent, [0x02, 1, 2]);
    }

    #[test]
    fn empty_command_is_refused_without_selecting() {
        let mut m = Model::default();
        assert!(!transaction(&mut m, &[], Data::None, || {}));
        assert!(m.selects.is_empty());
    }

    #[test]
    fn stuck_bus_fails_and_deselects() {
        let mut m = Model { stuck: true, ..Default::default() };
        assert!(!transaction(&mut m, &[0x9F], Data::None, || {}));
        assert_eq!(m.selects, [true, false]);
        let mut m = Model { stuck_busy: true, ..Default::default() };
        assert!(!transaction(&mut m, &[0x9F], Data::None, || {}));
        assert_eq!(m.selects, [true, false]);
    }

    #[test]
    fn long_reads_call_service() {
        let mut m = Model::default();
        let mut out = std::vec![0u8; SERVICE_EVERY * 2 + 1];
        let mut calls = 0;
        assert!(transaction(&mut m, &[0x03], Data::Read(&mut out), || calls += 1));
        assert_eq!(calls, 2);
    }
}
