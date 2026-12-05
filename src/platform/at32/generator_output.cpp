// ZT702S: no signal generator. The interface the instrument layer drives (generator::Output) stays,
// so the shared code needs no board switch: settings are kept, and every start is refused.
#include "openosc/generator/output.hpp"

namespace openosc::generator {
Output::Output(PeripheralResources &resources) : resources_(resources), banks_(nullptr) {} // No tables: nothing is ever staged.
bool Output::readClock() { return false; }
bool Output::configure(const Settings &settings) { settings_ = settings; configured_ = true; status_ = DataStatus::Unsupported; return true; }
bool Output::replan(const Settings &settings) { return configure(settings); }
bool Output::halt() { enabled_ = false; return true; }
bool Output::apply() { return false; }
void Output::stopped(OutputFault fault) { ++faults_; fault_ = fault; }
bool Output::enable() { status_ = DataStatus::Unsupported; return false; }
ArbitraryBanks::Stage Output::beginArbitrary(const void *) { return ArbitraryBanks::Stage::Unsupported; }
Output::Commit Output::commitArbitrary(const void *owner, unsigned, ArbitrarySource) { banks_.abort(owner); return Commit::Refused; }
void Output::releaseStopped() {}
void Output::disable() { enabled_ = false; }
bool Output::startReference() { return false; }
void Output::stopReference() { referenceOn_ = false; }
void Output::reference(bool) { referenceOn_ = false; }
void Output::service() {}
} // namespace openosc::generator
