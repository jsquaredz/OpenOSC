// Measurement > 4-20 mA loop (ui::MeterCurrentLoopProperties, GitHub #276): rows, stepping,
// clamping, inverse endpoints, reset, summary text, and settings.json round-trip.
#include "openosc/ui/editors/meter_current_loop_properties.hpp"
#include "openosc/i18n/text.hpp"
#include "openosc/settings/preferences_json.hpp"
#include <cstring>
#include <string>
#include <unity.h>

using namespace openosc;
using ui::MeterCurrentLoopProperties;
using Row = MeterCurrentLoopProperties::Row;

void setUp() { i18n::select(0); }
void tearDown() {}

namespace {
std::string text(const MeterCurrentLoopProperties &list, unsigned row) {
    char output[48];
    list.value(row, output, sizeof output);
    return output;
}
} // namespace

void test_rows_and_defaults() {
    const MeterCurrentLoopProperties list;
    TEST_ASSERT_EQUAL_UINT(3, list.count());
    TEST_ASSERT_EQUAL(int(ui::PropertyKind::Number), int(list.kind(Row::Low)));
    TEST_ASSERT_EQUAL(int(ui::PropertyKind::Number), int(list.kind(Row::High)));
    TEST_ASSERT_EQUAL(int(ui::PropertyKind::Action), int(list.kind(Row::Reset)));
    TEST_ASSERT_EQUAL(int(TextId::CurrentLoopLow), int(list.nameId(Row::Low)));
    TEST_ASSERT_EQUAL(int(TextId::CurrentLoopHigh), int(list.nameId(Row::High)));
    TEST_ASSERT_EQUAL(int(TextId::CurrentLoopReset), int(list.nameId(Row::Reset)));
    TEST_ASSERT_EQUAL_STRING("0.0%", text(list, Row::Low).c_str());
    TEST_ASSERT_EQUAL_STRING("100.0%", text(list, Row::High).c_str());
    char summary[32];
    MeterCurrentLoopProperties::summary(list.settings(), summary, sizeof summary);
    TEST_ASSERT_EQUAL_STRING("0..100%", summary);
}

void test_stepping_clamping_and_inverse() {
    MeterCurrentLoopProperties list;
    TEST_ASSERT_EQUAL_INT(10, list.coarseStep(Row::Low));
    list.setNumber(Row::Low, -400);  // -40.0
    list.adjust(Row::High, 500);     // 150.0
    TEST_ASSERT_EQUAL_INT16(-400, list.settings().lowTenths);
    TEST_ASSERT_EQUAL_INT16(1500, list.settings().highTenths);
    TEST_ASSERT_EQUAL_STRING("-40.0", text(list, Row::Low).c_str());
    TEST_ASSERT_EQUAL_STRING("150.0", text(list, Row::High).c_str());

    char summary[32];
    MeterCurrentLoopProperties::summary(list.settings(), summary, sizeof summary);
    TEST_ASSERT_EQUAL_STRING("-40..150", summary);

    // Clamping at limits.
    list.setNumber(Row::Low, -99999);
    TEST_ASSERT_EQUAL_INT16(dmm::CurrentLoopSettings::MinimumTenths, list.settings().lowTenths);
    list.setNumber(Row::High, 99999);
    TEST_ASSERT_EQUAL_INT16(dmm::CurrentLoopSettings::MaximumTenths, list.settings().highTenths);

    // Inverse loop allowed (low > high), then reset restores 0..100%.
    list.setNumber(Row::Low, 165);
    list.setNumber(Row::High, 0);
    MeterCurrentLoopProperties::summary(list.settings(), summary, sizeof summary);
    TEST_ASSERT_EQUAL_STRING("16.5..0", summary);

    list.reset();
    TEST_ASSERT_TRUE(list.settings().isDefaultPercent());
    TEST_ASSERT_EQUAL_STRING("0.0%", text(list, Row::Low).c_str());
    TEST_ASSERT_EQUAL_STRING("100.0%", text(list, Row::High).c_str());
}

void test_preferences_json_round_trip() {
    Preferences prefs;
    char json[PreferencesJson::MaxBytes + 1];

    // Defaults omit "current_loop".
    const size_t defaultBytes = PreferencesJson::encode(prefs, json, sizeof json);
    TEST_ASSERT_GREATER_THAN_UINT(0, defaultBytes);
    TEST_ASSERT_NULL(std::strstr(json, "\"current_loop\""));

    // Custom endpoints round-trip cleanly.
    prefs.meter.currentLoop = {-400, 165};
    prefs.meterFunction = unsigned(dmm::Function::CurrentLoop);
    const size_t customBytes = PreferencesJson::encode(prefs, json, sizeof json);
    TEST_ASSERT_GREATER_THAN_UINT(0, customBytes);
    TEST_ASSERT_NOT_NULL(std::strstr(json, "\"current_loop\""));
    TEST_ASSERT_NOT_NULL(std::strstr(json, "\"current_loop\""));

    Preferences parsed;
    TEST_ASSERT_TRUE(PreferencesJson::parse(json, customBytes, parsed));
    TEST_ASSERT_EQUAL_INT16(-400, parsed.meter.currentLoop.lowTenths);
    TEST_ASSERT_EQUAL_INT16(165, parsed.meter.currentLoop.highTenths);
    TEST_ASSERT_EQUAL_UINT32(unsigned(dmm::Function::CurrentLoop), parsed.meterFunction);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_rows_and_defaults);
    RUN_TEST(test_stepping_clamping_and_inverse);
    RUN_TEST(test_preferences_json_round_trip);
    return UNITY_END();
}
