// ZT702S scope acquisition: NOT PORTED YET (port blocker 5, docs/ZT702S_PORT.md).
//
// The STM32H7 boards capture four interleaved lanes of a 16-bit GPIO port (TIM3-paced DMA1/DMA2
// streams, DMAMUX, MDMA history copies). The ZT702S has one external 8-bit ADC on PB0-PB7, clocked by
// TMR3 CH2 on PA7, copied byte by byte by DMA1 channel 2 into a ring, with the trigger comparator on
// PB8 (EXINT8) and TMR14 timing the post-trigger samples (docs/ZT702S.md, ZT702S_FIRMWARE.md). That
// driver is new code, written against the probe. Until then the classes the instrument layer drives
// are here with their interfaces intact: every start is refused as Unsupported and nothing touches
// a pin, a timer or a DMA channel, so the build links and the rest of the firmware runs without a scope.
#include "openosc/acquisition/capture.hpp"
#include "openosc/acquisition/pulse_counters.hpp"
#include <algorithm>

namespace openosc::scope {
CaptureDma *CaptureDma::active_ = nullptr;
TriggerGate *TriggerGate::active_ = nullptr;
PulseCounters *PulseCounters::active_ = nullptr;

// ---- External ADC clock (TMR3 CH2 on PA7 on the ZT702S) ----
void AdcClock::start(uint16_t, uint16_t, uint32_t, bool) { running_ = false; }
void AdcClock::stop() { running_ = false; }
void AdcClock::configure(uint16_t, uint16_t, uint32_t, bool) {}
uint32_t AdcClock::outputs(uint32_t timerHz, uint16_t prescaler, uint16_t period, bool) {
    return timerHz / ((uint32_t(prescaler) + 1U) * (period ? period : 1U));
}

// ---- Analog front end (PC4-PC9, PB10, PB11, PA3, PA6 relays and gains: roles not traced) ----
void AnalogFrontend::initialize() { initialized_ = true; }
bool AnalogFrontend::scope(const FrontendSettings &settings, int16_t triggerLevel) {
    previous_ = settings; previousLevel_ = triggerLevel;
    return false;
}
void AnalogFrontend::scopeMeterPower(bool enabled) { scopeMeterPowered_ = enabled; }
void AnalogFrontend::multimeterOff() {}
void AnalogFrontend::multimeter(uint16_t) {}

// ---- History copy: an STM32H7 MDMA feature; a single-lane ring needs none ----
void HistoryCopy::arm(const CaptureBuffer &buffer) { buffer_ = buffer; armed_ = false; }
bool HistoryCopy::finish(uint32_t (&served)[4]) { for (auto &s : served) s = 0; return false; }
bool HistoryCopy::stop() { armed_ = false; return true; }
uint32_t HistoryCopy::source(unsigned) const { return 0; }
uint32_t HistoryCopy::lead(unsigned, const volatile uint32_t &) const { return 0; }
uint32_t HistoryCopy::failed(uint32_t &error) { error = 0; return 0; }
void HistoryCopy::clearInterrupts() {}

// ---- Trigger gate (EXINT8 on PB8 and TMR14 on the ZT702S) ----
bool TriggerGate::prepare(const TriggerSettings &, Rational, uint32_t, uint32_t, uint32_t) { return false; }
void TriggerGate::configureLines() {}
void TriggerGate::releaseLines() { linesOwed_ = false; }
void TriggerGate::begin(TriggerSink &sink) { sink_ = &sink; }
void TriggerGate::stop() { phase_ = Phase::Idle; prepared_ = false; deadlineValid_ = false; }
void TriggerGate::delay(uint64_t) {}
bool TriggerGate::nextSpan() { return false; }
void TriggerGate::elapsed() {}
void TriggerGate::event(bool) {}
void TriggerGate::edge(uint32_t) {}
TriggerGate::Force TriggerGate::force() { return Force::Refused; }
bool TriggerGate::timedOut(uint32_t now) const { return deadlineValid_ && int32_t(now - deadline_) >= 0; }
void TriggerGate::exti0() {}
void TriggerGate::exti15() {}
void TriggerGate::timer() {}

// ---- Frequency counters (the ZT702S's counter inputs are not known) ----
bool PulseCounters::start() { return false; }
void PulseCounters::stop() {}
void PulseCounters::interrupt() {}
void PulseCounters::capture() {}
uint32_t PulseCounters::read(uint32_t (&counts)[2]) const { counts[0] = counts[1] = 0; return 0; }
void PulseCounters::filter(uint8_t) const {}
void PulseCounters::publish(unsigned) {}
void PulseCounters::invalidate(uint32_t) {}
void PulseCounters::service(uint32_t) {}
void PulseCounters::cycle(uint32_t) {}
void PulseCounters::enter(const CounterReading &, uint32_t) {}
void PulseCounters::serviceTimed(uint32_t) {}
void PulseCounters::leave(ReciprocalPolicy::Event, uint32_t) {}
void PulseCounters::timed(bool on) { timed_ = on; }

// ---- The capture itself ----
bool CaptureDma::quiesce(bool) { return true; }
void CaptureDma::abandon(DataStatus status) { status_ = status; }
bool CaptureDma::start(FrameMetadata metadata, const FrontendSettings &, const CaptureBuffer &, bool, int16_t,
                       const TriggerSettings *) {
    metadata_ = metadata;
    status_ = DataStatus::Unsupported;
    return false;
}
void CaptureDma::interrupt(unsigned) {}
bool CaptureDma::advanceSegment(unsigned, uint64_t) { return false; }
bool CaptureDma::stop(bool) { return true; }
bool CaptureDma::pauseTriggerWait() { return true; }
void CaptureDma::service(uint32_t) {}
void CaptureDma::traceLead() {}
void CaptureDma::historyFault() {}
void CaptureDma::mdma() {}
void CaptureDma::dma1Stream0() {}
void CaptureDma::dma1Stream1() {}
void CaptureDma::dma2Stream0() {}
void CaptureDma::dma2Stream1() {}
CaptureProgress CaptureDma::progress() const {
    CaptureProgress result;
    result.sequence = metadata_.sequence;
    result.status = status_;
    return result;
}
uint64_t CaptureDma::rollingAvailable() const { return 0; }
void CaptureDma::laneCounts(uint64_t (&lanes)[4], uint32_t *remaining) const {
    for (auto &l : lanes) l = 0;
    if (remaining) *remaining = 0;
}
uint64_t CaptureDma::triggerCursor() const { return 0; }
void CaptureDma::triggerArmed() {}
void CaptureDma::triggerEvent(bool) {}
void CaptureDma::freezeRecord() {}
bool CaptureDma::splitWindow(const uint64_t (&)[4], const uint32_t (&)[4]) { return false; }
uint32_t CaptureDma::autoWaitMs(uint32_t samples, Rational rate) { // As src/acquisition/trigger_capture.cpp.
    if (!rate.valid()) return 1000;
    const uint64_t ms=uint64_t(samples)*1000*rate.denominator/rate.numerator;
    return uint32_t(std::clamp<uint64_t>(ms,20,1000));
}
bool CaptureDma::force() { return false; }
void CaptureDma::publishTriggered() {}
} // namespace openosc::scope
