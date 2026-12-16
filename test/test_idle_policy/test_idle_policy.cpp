// The backlight timeout's choices (GitHub #436) and the key that wakes it (GitHub #388).
#include "openosc/platform/idle_policy.hpp"
#include <initializer_list>
#include <unity.h>

using namespace openosc;

void setUp() {}
void tearDown() {}

void test_minutes_are_offered_and_time_out() {
    for (uint32_t seconds : {300u, 600u, 1800u}) {
        IdleSettings settings;
        settings.backlightSeconds = seconds;
        TEST_ASSERT_TRUE(settings.valid());
        IdlePolicy policy;
        policy.configure(settings, 1000);
        TEST_ASSERT_FALSE(policy.poll(1000 + seconds * 1000 - 1, false).dimmed);
        TEST_ASSERT_TRUE(policy.poll(1000 + seconds * 1000, false).dimmed);
    }
    IdleSettings other;
    other.backlightSeconds = 3600;
    TEST_ASSERT_FALSE(other.valid());
}

void test_saved_for_older_builds_as_their_longest() {
    TEST_ASSERT_EQUAL_UINT32(0, IdleSettings::savedBacklight(0));
    TEST_ASSERT_EQUAL_UINT32(60, IdleSettings::savedBacklight(60));
    TEST_ASSERT_EQUAL_UINT32(120, IdleSettings::savedBacklight(120));
    TEST_ASSERT_EQUAL_UINT32(120, IdleSettings::savedBacklight(1800));
}

// Dark or at a visible idle level, the key that wakes the backlight only wakes it.
void test_wake_key_only_wakes_at_any_idle_level() {
    for (uint32_t dim : IdleSettings::DimLevels) {
        IdleSettings settings;
        settings.dimPercent = dim;
        TEST_ASSERT_TRUE(settings.wakeTakesKey(true));
        TEST_ASSERT_FALSE(settings.wakeTakesKey(false));
    }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_minutes_are_offered_and_time_out);
    RUN_TEST(test_saved_for_older_builds_as_their_longest);
    RUN_TEST(test_wake_key_only_wakes_at_any_idle_level);
    return UNITY_END();
}
