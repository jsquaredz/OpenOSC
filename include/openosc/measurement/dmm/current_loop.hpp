#pragma once
#include "openosc/measurement/dmm/result.hpp"
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace openosc::dmm {
// 4-20 mA current-loop mode (GitHub #276): linear mapping of the standard 4-20 mA DC current span
// onto user-configurable low (4 mA) and high (20 mA) endpoints. Defaults to 0.0..100.0 (%), and
// setting low > high naturally supports inverse (20-4 mA) loops. Stored in tenths so the editor,
// JSON settings and SCPI share exact 0.1-step representation in four bytes.
struct CurrentLoopSettings {
    static constexpr double LowMa = 4.0, HighMa = 20.0;
    static constexpr double LowAmps = LowMa * 1e-3, HighAmps = HighMa * 1e-3;
    static constexpr double SpanAmps = HighAmps - LowAmps;
    static constexpr int16_t MinimumTenths = -30000, MaximumTenths = 30000; // -3000.0 .. +3000.0
    static constexpr int16_t DefaultLowTenths = 0, DefaultHighTenths = 1000; // 0.0 .. 100.0 (%)
    int16_t lowTenths = DefaultLowTenths;
    int16_t highTenths = DefaultHighTenths;

    constexpr double low() const { return lowTenths / 10.0; }
    constexpr double high() const { return highTenths / 10.0; }
    constexpr bool isDefaultPercent() const {
        return lowTenths == DefaultLowTenths && highTenths == DefaultHighTenths;
    }
    constexpr bool valid() const {
        return lowTenths >= MinimumTenths && lowTenths <= MaximumTenths &&
               highTenths >= MinimumTenths && highTenths <= MaximumTenths;
    }
    constexpr bool operator==(const CurrentLoopSettings &other) const {
        return lowTenths == other.lowTenths && highTenths == other.highTenths;
    }
    constexpr bool operator!=(const CurrentLoopSettings &other) const { return !(*this == other); }
};

// Range classification relative to the standard 4-20 mA span, distinct from meter hardware overload.
enum class LoopSpanState : uint8_t { Unknown, Below, InSpan, Above, Overload };

struct CurrentLoopReading {
    LoopSpanState state = LoopSpanState::Unknown;
    double currentMa = 0;
    double percent = 0; // Standard 4-20 mA percentage (can be < 0 or > 100 outside span).
    double mapped = 0;  // Linearly mapped value onto [settings.low(), settings.high()].
    bool valid() const {
        return state == LoopSpanState::Below || state == LoopSpanState::InSpan || state == LoopSpanState::Above;
    }
};

class CurrentLoop {
public:
    // Tolerance in mA so exact 4.000 mA and 20.000 mA classify as InSpan despite binary floating-point rounding.
    static constexpr double SpanEpsilonMa = 1e-6;
    static CurrentLoopReading evaluate(const Result &result, const CurrentLoopSettings &settings);
    // Formats the mapped value (1 decimal; "%" suffix for default 0..100%) and optional span tag
    // (LOW/HIGH, passed by caller so core measurement code stays independent of i18n).
    static bool formatMapped(const CurrentLoopReading &reading, const CurrentLoopSettings &settings,
                             const char *lowTag, const char *highTag, char *output, size_t capacity);
    // Formats the raw 4-20 mA percentage (e.g. "50.0%"), useful alongside a custom engineering mapping.
    static bool formatPercent(const CurrentLoopReading &reading, char *output, size_t capacity);
};
} // namespace openosc::dmm
