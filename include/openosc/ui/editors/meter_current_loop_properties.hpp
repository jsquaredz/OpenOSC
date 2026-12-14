#pragma once
#include "openosc/measurement/dmm/current_loop.hpp"
#include "openosc/ui/editors/property_list.hpp"

namespace openosc::ui {
// Measurement > 4-20 mA loop (GitHub #276, dmm::CurrentLoopSettings): the low (4 mA) and high
// (20 mA) span endpoints in 0.1 steps (Left/Right 0.1, Up/Down 1.0), plus a one-press reset back
// to the default 0..100% view. Allowing low > high supports inverse (20-4 mA) loops naturally.
class MeterCurrentLoopProperties final : public PropertyList {
public:
    enum Row { Low, High, Reset, Count };
    explicit MeterCurrentLoopProperties(const dmm::CurrentLoopSettings &settings = {}) : settings_(settings) {}
    const dmm::CurrentLoopSettings &settings() const { return settings_; }
    void reset() { settings_ = dmm::CurrentLoopSettings{}; }
    static void summary(const dmm::CurrentLoopSettings &settings, char *output, size_t capacity);
    const char *title() const override { return tr(TextId::CurrentLoopTitle); }
    const char *notice() const override { return tr(TextId::CurrentLoopNotice); }
    unsigned count() const override { return Count; }
    PropertyKind kind(unsigned row) const override;
    TextId nameId(unsigned row) const override;
    void value(unsigned row, char *output, size_t capacity) const override;
    // Tenths: Left/Right 0.1, Up/Down 1.0, clamped to CurrentLoopSettings' limits, never wrapped.
    void adjust(unsigned row, int steps) override { setNumber(row, number(row) + steps); }
    int coarseStep(unsigned) const override { return 10; }
    int32_t number(unsigned row) const override;
    void setNumber(unsigned row, int32_t value) override;

private:
    dmm::CurrentLoopSettings settings_;
};
} // namespace openosc::ui
