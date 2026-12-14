#include "openosc/ui/editors/meter_current_loop_properties.hpp"
#include "openosc/data/decimal.hpp"
#include <algorithm>
#include <cstdio>

namespace openosc::ui {
namespace {
void formatEndpoint(int16_t tenths, char *output, size_t capacity) {
    if (!output || !capacity) return;
    if (tenths % 10 == 0) {
        std::snprintf(output, capacity, "%d", int(tenths / 10));
        return;
    }
    if (!Decimal::fixed(tenths / 10.0, 1, output, capacity)) output[0] = 0;
}
} // namespace

void MeterCurrentLoopProperties::summary(const dmm::CurrentLoopSettings &settings, char *output, size_t capacity) {
    if (!output || !capacity) return;
    if (settings.isDefaultPercent()) {
        std::snprintf(output, capacity, "0..100%%");
        return;
    }
    char low[16], high[16];
    formatEndpoint(settings.lowTenths, low, sizeof low);
    formatEndpoint(settings.highTenths, high, sizeof high);
    std::snprintf(output, capacity, "%s..%s", low, high);
}

PropertyKind MeterCurrentLoopProperties::kind(unsigned row) const {
    return row == Reset ? PropertyKind::Action : PropertyKind::Number;
}

TextId MeterCurrentLoopProperties::nameId(unsigned row) const {
    static constexpr TextId names[] = {TextId::CurrentLoopLow, TextId::CurrentLoopHigh, TextId::CurrentLoopReset};
    static_assert(sizeof names / sizeof *names == Count);
    return row < Count ? names[row] : TextId::Count;
}

void MeterCurrentLoopProperties::value(unsigned row, char *output, size_t capacity) const {
    if (row == Low || row == High) {
        char numberText[16];
        if (Decimal::fixed(number(row) / 10.0, 1, numberText, sizeof numberText))
            std::snprintf(output, capacity, "%s%s", numberText, settings_.isDefaultPercent() ? "%" : "");
        else output[0] = 0;
    } else PropertyList::value(row, output, capacity);
}

int32_t MeterCurrentLoopProperties::number(unsigned row) const {
    return row == Low ? settings_.lowTenths : row == High ? settings_.highTenths : 0;
}

void MeterCurrentLoopProperties::setNumber(unsigned row, int32_t value) {
    const auto clamped = int16_t(std::clamp<int32_t>(value, dmm::CurrentLoopSettings::MinimumTenths,
                                                     dmm::CurrentLoopSettings::MaximumTenths));
    if (row == Low) settings_.lowTenths = clamped;
    else if (row == High) settings_.highTenths = clamped;
}
} // namespace openosc::ui
