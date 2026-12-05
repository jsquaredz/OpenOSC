// ZT702S: no ESP32-C3 companion. On the STM32H7 boards it talks over the SWD pins; the ZT702S keeps
// SWD as its only recovery path, so the link never opens here.
#include "openosc/companion/uart.hpp"

namespace openosc::companion {
bool Uart::open() { return false; }
bool Uart::probeOwnsClock() const { return false; }
bool Uart::debugAllowed() { return true; }
void Uart::close() {}
void Uart::wake(bool) {}
bool Uart::supports(unsigned) const { return false; }
bool Uart::speed(unsigned) { return false; }
unsigned Uart::capacity() { return 0; }
unsigned Uart::capacityAt(unsigned) { return 0; }
bool Uart::begin() { return false; }
uint8_t *Uart::area(unsigned) { return nullptr; }
bool Uart::send(unsigned, bool) { return false; }
void Uart::cancel() {}
Uart::Result Uart::poll(Frame &) { return Result::Idle; }
void Uart::yieldBus() {}
void Uart::collect() {}
void Uart::stopHardware() {}
void Uart::finish(Result result) { result_ = result; }
void Uart::receive() {}
void Uart::transmitted() {}
uint32_t Uart::clockHz() const { return 0; }
void Uart::applyClock() {}
} // namespace openosc::companion
