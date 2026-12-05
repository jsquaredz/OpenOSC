// ZT702S meter link: USART1, 9600 8N1, TX PA9 and RX PA10, as the stock firmware sets it up on its
// multimeter path (docs/ZT702S.md). Received bytes go through the receive interrupt into the same
// queue as the STM32H7 boards' DMA ring. The stock frames (0xFF, 16 bytes, checksum) are not the
// DTM0660's, and the stock commands are not decoded: send() refuses until they are (port blocker 6).
#include "openosc/measurement/dmm/uart_dma.hpp"
#include "openosc/platform/board.hpp"
#include "openosc/platform/interrupts.hpp"
#include "gpio.hpp"

namespace openosc::dmm {
UartDma *UartDma::active_ = nullptr;
namespace {
constexpr uint32_t Baud = 9600;
constexpr uint32_t ReceiveInterrupt = 1U << 5;                    // RDBFIEN
constexpr uint32_t ErrorFlags = (1U << 3) | (1U << 2) | (1U << 1); // ROERR, NERR, FERR
}
bool UartDma::start() {
    if (lease_.valid()) return status_ == DataStatus::Ok;
    if (!resources_.acquire(PeripheralResources::DmmDma, lease_)) { status_ = DataStatus::Busy; return false; }
    CRM->apb2en |= CRM_APB2EN_USART1;
    (void)CRM->apb2en;
    at32::configure(GPIOA, 9, GPIO_CFG_MUX_PP_50MHZ);
    at32::configure(GPIOA, 10, GPIO_CFG_INPUT_FLOATING);
    USART1->ctrl1 = 0;
    USART1->ctrl3 = 0;
    USART1->baudr = (TimerClock::apb2() / 2U + Baud / 2U) / Baud; // PCLK2 = timer clock / 2.
    active_ = this;
    written_.store(0); read_.store(0);
    USART1->ctrl1 = USART_CTRL1_UEN | USART_CTRL1_REN | USART_CTRL1_TEN | ReceiveInterrupt;
    Interrupts::attach(USART1_IRQn, uartInterrupt, 6);
    status_ = DataStatus::Ok;
    txStatus_ = DataStatus::Unsupported;
    return true;
}
bool UartDma::stop() {
    if (!lease_.valid()) return true;
    Interrupts::detach(USART1_IRQn);
    USART1->ctrl1 = 0;
    __DSB();
    active_ = nullptr;
    lease_.release();
    status_ = txStatus_ = DataStatus::NoData;
    return true;
}
void UartDma::receive() {}
bool UartDma::read(uint8_t &byte) {
    const uint32_t read = read_.load(std::memory_order_relaxed);
    if (read == written_.load(std::memory_order_acquire)) return false;
    byte = queue_[read & 255];
    read_.store(read + 1, std::memory_order_release);
    return true;
}
bool UartDma::send(CommandGroup, uint32_t) { return false; } // The ZT702S meter's commands are unknown.
void UartDma::service(uint32_t) {}
void UartDma::interrupt() {
    const uint32_t status = USART1->sts;
    if (status & ErrorFlags) ++errors_;               // Cleared by the data read below.
    if (status & (USART_STS_RDBF | ErrorFlags)) {
        const uint8_t byte = uint8_t(USART1->dt);
        if (!(status & USART_STS_RDBF)) return;
        const uint32_t written = written_.load(std::memory_order_relaxed),
                       read = read_.load(std::memory_order_acquire);
        if (written - read >= sizeof queue_) { ++overflows_; return; }
        queue_[written & 255] = byte;
        written_.store(written + 1, std::memory_order_release);
    }
}
void UartDma::uartInterrupt() { if (active_) active_->interrupt(); }
void UartDma::dmaInterrupt() {}
} // namespace openosc::dmm
