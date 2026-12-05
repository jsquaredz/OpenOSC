// ZT702S: FrameStore's memory-to-memory copy (Roll snapshots) on DMA2 channel 1 in memory-to-memory
// mode, halfword to halfword, one span of LinearCopyPlan at a time (src/acquisition/store.cpp holds
// the STM32H7 version on DMA2 stream 2). The flags it keeps are this channel's FDTF and DTERRF.
#include "openosc/acquisition/store.hpp"
#include "openosc/platform/board.hpp"
#include "openosc/platform/interrupts.hpp"

namespace openosc::scope {
namespace {
constexpr unsigned CopyChannel = 1;
constexpr uint32_t Flags = DMA_STS_GF(CopyChannel) | DMA_STS_FDTF(CopyChannel) | DMA_STS_HDTF(CopyChannel) | DMA_STS_DTERRF(CopyChannel);
DMA_Channel_TypeDef &channel() { return DMA2->channel[CopyChannel - 1]; }
} // namespace
bool FrameStore::prepare(uint32_t now) {
    if (!resources_.acquire(1U << 10, peripheral_)) return false;
    if (!mailbox_.begin()) { peripheral_.release(); return false; }
    hasFrame_ = false;
    flags_ = 0;
    active_ = this;
    CRM->ahben |= CRM_AHBEN_DMA2;
    (void)CRM->ahben;
    channel().ctrl = 0;
    DMA2->clr = Flags;
    channel().ctrl = DMA_CTRL_M2M | DMA_CTRL_PINCM | DMA_CTRL_MINCM | (1U << DMA_CTRL_PWIDTH_Pos) |
                     (1U << DMA_CTRL_MWIDTH_Pos) | (1U << DMA_CTRL_CHPL_Pos) | DMA_CTRL_FDTIEN | DMA_CTRL_DTERRIEN;
    Interrupts::attach(DMA2_Channel1_IRQn, interrupt);
    copying_ = true;
    deadline_ = now + 100;
    status_ = DataStatus::Busy;
    return true;
}
void FrameStore::interrupt() {
    const uint32_t sts = DMA2->sts & Flags;
    DMA2->clr = Flags;
    channel().ctrl &= ~DMA_CTRL_CHEN; // A channel ends its count disabled only in software.
    if (!active_) return;
    const uint32_t flags = ((sts & DMA_STS_DTERRF(CopyChannel)) ? (1U << 3) : 0U) | ((sts & DMA_STS_FDTF(CopyChannel)) ? (1U << 1) : 0U);
    if (flags & (1U << 3)) { active_->flags_ |= flags; return; }
    if ((flags & (1U << 1)) && active_->startLinear()) return;
    active_->flags_ |= flags;
}
bool FrameStore::halt() {
    Interrupts::detach(DMA2_Channel1_IRQn);
    channel().ctrl &= ~DMA_CTRL_CHEN;
    DMA2->clr = Flags;
    __DMB();
    active_ = nullptr;
    peripheral_.release();
    copying_ = false;
    return true;
}
bool FrameStore::startLinear() {
    LinearCopyPlan::Span span;
    if (!linearPlan_.next(span)) return false;
    channel().ctrl &= ~DMA_CTRL_CHEN;
    channel().paddr = reinterpret_cast<uintptr_t>(copySource_.bank(0) + span.source);
    channel().maddr = reinterpret_cast<uintptr_t>(AcquisitionArena::rollSnapshot() + span.destination);
    channel().dtcnt = span.count;
    __DMB();
    channel().ctrl |= DMA_CTRL_CHEN;
    return true;
}
} // namespace openosc::scope
