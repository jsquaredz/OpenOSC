#include "openosc/measurement/dmm/current_loop.hpp"
#include "openosc/data/decimal.hpp"
#include "openosc/measurement/dmm/function.hpp"
#include <cmath>
#include <cstdio>

namespace openosc::dmm {
namespace {
double cleanZero(double value) { return std::fabs(value) < 0.05 ? 0.0 : value; }
} // namespace

CurrentLoopReading CurrentLoop::evaluate(const Result &result, const CurrentLoopSettings &settings) {
    CurrentLoopReading out;
    if (!settings.valid() || result.peerRelative) return out;
    const auto fn = Functions::identify(result);
    if (fn != Function::MilliampsDc && fn != Function::CurrentLoop) return out;
    if (result.primary.status == DataStatus::Overload) {
        out.state = LoopSpanState::Overload;
        return out;
    }
    if (!result.primary.valid()) return out;
    const double ma = result.primary.si * 1000.0;
    const double fraction = (ma - CurrentLoopSettings::LowMa) / (CurrentLoopSettings::HighMa - CurrentLoopSettings::LowMa);
    out.currentMa = ma;
    out.percent = fraction * 100.0;
    out.mapped = settings.low() + fraction * (settings.high() - settings.low());
    if (ma < CurrentLoopSettings::LowMa - SpanEpsilonMa) out.state = LoopSpanState::Below;
    else if (ma > CurrentLoopSettings::HighMa + SpanEpsilonMa) out.state = LoopSpanState::Above;
    else out.state = LoopSpanState::InSpan;
    return out;
}

bool CurrentLoop::formatMapped(const CurrentLoopReading &reading, const CurrentLoopSettings &settings,
                               const char *lowTag, const char *highTag, char *output, size_t capacity) {
    if (!output || !capacity) return false;
    output[0] = 0;
    if (!reading.valid()) return false;
    char number[24];
    if (!Decimal::fixed(cleanZero(reading.mapped), 1, number, sizeof number)) return false;
    const char *unit = settings.isDefaultPercent() ? "%" : "";
    const char *tag = reading.state == LoopSpanState::Below ? lowTag
                    : reading.state == LoopSpanState::Above ? highTag : nullptr;
    const int written = tag && *tag
        ? std::snprintf(output, capacity, "%s%s %s", number, unit, tag)
        : std::snprintf(output, capacity, "%s%s", number, unit);
    if (written < 0 || size_t(written) >= capacity) { output[0] = 0; return false; }
    return true;
}

bool CurrentLoop::formatPercent(const CurrentLoopReading &reading, char *output, size_t capacity) {
    if (!output || !capacity) return false;
    output[0] = 0;
    if (!reading.valid()) return false;
    char number[24];
    if (!Decimal::fixed(cleanZero(reading.percent), 1, number, sizeof number)) return false;
    const int written = std::snprintf(output, capacity, "%s%%", number);
    if (written < 0 || size_t(written) >= capacity) { output[0] = 0; return false; }
    return true;
}
} // namespace openosc::dmm
