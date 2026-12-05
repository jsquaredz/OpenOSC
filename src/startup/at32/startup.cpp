// ZT702S (AT32F403A) start-up: the image runs in place from Flash at 0x08001000, where the stock
// bootloader starts it. Not run on hardware yet.
#include "openosc/platform/board.hpp"
#include "openosc/platform/reset_record.hpp"
#include "openosc/platform/system_reset.hpp"
extern "C" {
extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;
void Reset_Handler();
void Bootstrap_Fault();
void Default_Handler();
void HardFault_Handler();
void SysTick_Handler();
int main();
void __libc_init_array();
void _init() {}
constexpr unsigned VectorCount = 16 + AT32_IRQ_COUNT;
// VTOR needs the table's size rounded up to a power of two as its alignment: 97 words -> 512 bytes.
__attribute__((section(".runtime_vectors"), aligned(512))) uint32_t runtime_vectors[128];
extern const uint32_t vectors[VectorCount];
// Every handler of image_vectors, taken only before Reset_Handler switches VTOR: a reset request; the
// watchdog ends it if the request does not.
__attribute__((noinline, noreturn, used)) void Bootstrap_Fault() {
    __DSB();
    SCB->AIRCR = (0x5FAUL << SCB_AIRCR_VECTKEY_Pos) | (SCB->AIRCR & SCB_AIRCR_PRIGROUP_Msk) | SCB_AIRCR_SYSRESETREQ_Msk;
    __DSB();
    for (;;) {}
}
// The stock firmware leaves EOPB0 at the 224 KiB SRAM setting (it rewrites it at every boot if not:
// docs/ZT702S.md). This image never writes option bytes; its stack starts above 96 KiB like the
// stock one, so it depends on that setting the same way.
__attribute__((noinline, optimize("no-tree-loop-distribute-patterns")))
void Reset_Handler() {
    __disable_irq();
    SCB->CPACR |= 0x00f00000; // CP10, CP11: the FPU.
    __DSB(); __ISB();
    auto* sourceData = &_sidata;
    for (auto* p = &_sdata; p < &_edata; ++p) *p = *sourceData++;
    for (auto* p = &_sbss; p < &_ebss; ++p) *p = 0;
    for (unsigned i = 0; i < sizeof runtime_vectors / sizeof *runtime_vectors; ++i)
        runtime_vectors[i] = i < VectorCount ? vectors[i] : 0;
    SCB->VTOR = reinterpret_cast<uint32_t>(runtime_vectors);
    __DSB(); __ISB();
    __libc_init_array();
    main();
    for (;;) {}
}
namespace {
using openosc::ResetRecord;
__attribute__((always_inline)) inline void record(ResetRecord::Cause cause, uint32_t pc, uint32_t stackedLr,
                                                  uint32_t excReturn, uint32_t detail) {
    volatile ResetRecord &r = ResetRecord::retained();
    r.cause = uint32_t(cause);
    r.source = uint32_t(ResetRecord::Source::Application);
    r.pc = pc; r.lr = stackedLr; r.excReturn = excReturn;
    r.cfsr = SCB->CFSR; r.hfsr = SCB->HFSR; r.detail = detail;
    ResetRecord::seal(r);
}
} // namespace
void Default_Handler() {
    const uint32_t vector = SCB->ICSR & 0x1ff;
    openosc::boot_diagnostics.error = 0x10000000 | vector;
    record(ResetRecord::Cause::Interrupt, 0, 0, 0, vector);
    openosc::SystemReset::now();
}
__attribute__((used)) void fault_capture(uint32_t* frame, uint32_t lr) {
    const bool readable = openosc::ExceptionFrame::readable(reinterpret_cast<uintptr_t>(frame));
    const uint32_t pc = readable ? frame[6] : 0, stackedLr = readable ? frame[5] : 0;
    openosc::boot_diagnostics.stage = 0xdead;
    openosc::boot_diagnostics.faultPc = pc;
    openosc::boot_diagnostics.faultLr = lr;
    openosc::boot_diagnostics.faultCfsr = SCB->CFSR;
    record(ResetRecord::Cause::Fault, pc, stackedLr, lr, readable ? 0 : 1);
    openosc::SystemReset::now();
}
__attribute__((naked)) void HardFault_Handler() {
    __asm volatile("tst lr, #4\n ite eq\n mrseq r0, msp\n mrsne r0, psp\n mov r1, lr\n b fault_capture");
}
}
