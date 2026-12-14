// 4-20 mA current-loop mode (GitHub #276): linear mapping, out-of-span vs hardware OL
// classification, custom & inverse endpoints, formatting, and 0..100% bar/dial scaling.
#include "openosc/measurement/dmm/bar.hpp"
#include "openosc/measurement/dmm/current_loop.hpp"
#include "openosc/measurement/dmm/ranges.hpp"
#include "openosc/measurement/dmm/terminals.hpp"
#include <cstring>
#include <unity.h>

using namespace openosc;
using namespace openosc::dmm;

void setUp() {}
void tearDown() {}

namespace {
Result milliampsDc(double ma, DataStatus status = DataStatus::Ok) {
    Result r;
    r.kind = Kind::Dc;
    r.range = RangeMode::Auto;
    r.currentInput = true;
    r.decimals = 3;
    std::strcpy(r.unit, "mA");
    std::strcpy(r.rawUnit, "mA");
    r.primary = {ma * 1e-3, Quantity::Current, status};
    return r;
}
} // namespace

void test_default_percent_span() {
    const CurrentLoopSettings settings;
    TEST_ASSERT_TRUE(settings.valid());
    TEST_ASSERT_TRUE(settings.isDefaultPercent());

    const auto at4 = CurrentLoop::evaluate(milliampsDc(4.0), settings);
    TEST_ASSERT_EQUAL(int(LoopSpanState::InSpan), int(at4.state));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 0.0, at4.percent);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 0.0, at4.mapped);

    const auto at12 = CurrentLoop::evaluate(milliampsDc(12.0), settings);
    TEST_ASSERT_EQUAL(int(LoopSpanState::InSpan), int(at12.state));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 50.0, at12.percent);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 50.0, at12.mapped);

    const auto at20 = CurrentLoop::evaluate(milliampsDc(20.0), settings);
    TEST_ASSERT_EQUAL(int(LoopSpanState::InSpan), int(at20.state));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 100.0, at20.percent);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 100.0, at20.mapped);

    char text[32];
    TEST_ASSERT_TRUE(CurrentLoop::formatMapped(at12, settings, "LOW", "HIGH", text, sizeof text));
    TEST_ASSERT_EQUAL_STRING("50.0%", text);
}

void test_below_and_above_span_distinct_from_overload() {
    const CurrentLoopSettings settings;
    char text[32];

    const auto low = CurrentLoop::evaluate(milliampsDc(3.5), settings);
    TEST_ASSERT_EQUAL(int(LoopSpanState::Below), int(low.state));
    TEST_ASSERT_TRUE(low.valid());
    TEST_ASSERT_DOUBLE_WITHIN(1e-4, -3.125, low.percent);
    TEST_ASSERT_TRUE(CurrentLoop::formatMapped(low, settings, "LOW", "HIGH", text, sizeof text));
    TEST_ASSERT_EQUAL_STRING("-3.1% LOW", text);

    const auto high = CurrentLoop::evaluate(milliampsDc(21.0), settings);
    TEST_ASSERT_EQUAL(int(LoopSpanState::Above), int(high.state));
    TEST_ASSERT_TRUE(high.valid());
    TEST_ASSERT_DOUBLE_WITHIN(1e-4, 106.25, high.percent);
    TEST_ASSERT_TRUE(CurrentLoop::formatMapped(high, settings, "LOW", "HIGH", text, sizeof text));
    TEST_ASSERT_EQUAL_STRING("106.3% HIGH", text);

    const auto ol = CurrentLoop::evaluate(milliampsDc(0.0, DataStatus::Overload), settings);
    TEST_ASSERT_EQUAL(int(LoopSpanState::Overload), int(ol.state));
    TEST_ASSERT_FALSE(ol.valid());
    TEST_ASSERT_FALSE(CurrentLoop::formatMapped(ol, settings, "LOW", "HIGH", text, sizeof text));
}

void test_custom_and_inverse_endpoints() {
    // Temperature transmitter: -40.0 to 100.0
    const CurrentLoopSettings temp{-400, 1000};
    TEST_ASSERT_TRUE(temp.valid());
    TEST_ASSERT_FALSE(temp.isDefaultPercent());
    const auto mid = CurrentLoop::evaluate(milliampsDc(12.0), temp);
    TEST_ASSERT_EQUAL(int(LoopSpanState::InSpan), int(mid.state));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 50.0, mid.percent);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 30.0, mid.mapped);

    char mapped[32], pct[32];
    TEST_ASSERT_TRUE(CurrentLoop::formatMapped(mid, temp, "LOW", "HIGH", mapped, sizeof mapped));
    TEST_ASSERT_EQUAL_STRING("30.0", mapped);
    TEST_ASSERT_TRUE(CurrentLoop::formatPercent(mid, pct, sizeof pct));
    TEST_ASSERT_EQUAL_STRING("50.0%", pct);

    // Inverse loop (20-4 mA): 4 mA -> 16.0, 20 mA -> 0.0
    const CurrentLoopSettings inverse{160, 0};
    TEST_ASSERT_TRUE(inverse.valid());
    const auto at8 = CurrentLoop::evaluate(milliampsDc(8.0), inverse);
    TEST_ASSERT_EQUAL(int(LoopSpanState::InSpan), int(at8.state));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 25.0, at8.percent);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 12.0, at8.mapped);
    TEST_ASSERT_TRUE(CurrentLoop::formatMapped(at8, inverse, "LOW", "HIGH", mapped, sizeof mapped));
    TEST_ASSERT_EQUAL_STRING("12.0", mapped);
}

void test_rejects_non_ma_dc_and_peer_relative() {
    const CurrentLoopSettings settings;

    auto ac = milliampsDc(12.0);
    ac.kind = Kind::Ac;
    TEST_ASSERT_EQUAL(int(LoopSpanState::Unknown), int(CurrentLoop::evaluate(ac, settings).state));

    auto rel = milliampsDc(12.0);
    rel.peerRelative = true;
    TEST_ASSERT_EQUAL(int(LoopSpanState::Unknown), int(CurrentLoop::evaluate(rel, settings).state));

    Result volts;
    volts.kind = Kind::Dc;
    std::strcpy(volts.unit, "V");
    volts.primary = {12.0, Quantity::Voltage, DataStatus::Ok};
    TEST_ASSERT_EQUAL(int(LoopSpanState::Unknown), int(CurrentLoop::evaluate(volts, settings).state));
}

void test_bar_scale_and_function_metadata() {
    TEST_ASSERT_TRUE(Ranges::selectable(Function::CurrentLoop));
    TEST_ASSERT_EQUAL(int(CommandGroup::Milliamps), int(Functions::group(Function::CurrentLoop)));
    TEST_ASSERT_EQUAL_STRING("COM+mA", Terminals::forFunction(Function::CurrentLoop));

    const auto mid = milliampsDc(12.0);
    const auto barMid = BarReading::from(mid, DataStatus::Ok, nullptr, nullptr, true);
    TEST_ASSERT_TRUE(barMid.scale == CurrentLoopScale);
    TEST_ASSERT_EQUAL_INT(500, barMid.counts);
    TEST_ASSERT_EQUAL_UINT(1, barMid.decimals(mid));
    TEST_ASSERT_EQUAL_STRING("%", barMid.unit(mid));

    // Below 4 mA clamps to 0%, above 20 mA clamps to 100% on the bar/dial.
    const auto barLow = BarReading::from(milliampsDc(2.0), DataStatus::Ok, nullptr, nullptr, true);
    TEST_ASSERT_EQUAL_INT(0, barLow.counts);
    const auto barHigh = BarReading::from(milliampsDc(22.0), DataStatus::Ok, nullptr, nullptr, true);
    TEST_ASSERT_EQUAL_INT(1000, barHigh.counts);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_default_percent_span);
    RUN_TEST(test_below_and_above_span_distinct_from_overload);
    RUN_TEST(test_custom_and_inverse_endpoints);
    RUN_TEST(test_rejects_non_ma_dc_and_peer_relative);
    RUN_TEST(test_bar_scale_and_function_metadata);
    return UNITY_END();
}
