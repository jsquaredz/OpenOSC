// ZT702S: no Bode (frequency response). The board has no signal generator to drive a sweep, and the
// session (BodeSession, about 6 KiB) does not fit its 224 KiB of SRAM. Analyze -> Bode says
// "Not available"; SCPI BODE:* refuses. Replaces application/bode.cpp in env:zt702s_firmware.
#include "openosc/application/controller.hpp"
#include "openosc/application/menu_rows.hpp"
#include "openosc/application/scpi_backend.hpp"
#include "openosc/i18n/text.hpp"

namespace openosc {
bool ApplicationController::bodeRunning() const { return false; }
bool ApplicationController::bodeOwns() const { return false; }
bool ApplicationController::bodeRestoring() const { return false; }
void ApplicationController::openBode(uint32_t now) { view_.notify(Tooltip::Unavailable, tr(TextId::NotAvailable), now); }
void ApplicationController::showBode(bool) {}
void ApplicationController::finishBode(uint32_t, Tooltip, const char *) {}
void ApplicationController::startBodeSweep(uint32_t) {}
void ApplicationController::saveBodeCsv(uint32_t) {}
void ApplicationController::bodeKeys(const KeyEvents &, uint32_t, uint32_t) {}
void ApplicationController::serviceBode(uint32_t) {}
int16_t ApplicationController::remoteBodeSetup(const char *, const MenuRequest &, uint32_t) { return -221; }
int16_t ApplicationController::remoteBodeAction(const char *, const MenuRequest &, uint32_t) { return -221; }
scpi::BodeReading InstrumentBackend::bodeReading() const { return {}; }
} // namespace openosc
