.syntax unified
.cpu cortex-m4
.thumb
/* ZT702S (AT32F403A/407): two tables of the same 97 entries (16 core, IRQ 0..80). The Cortex-M4
   reserved entries 7..10 and 13 are 0 in both.
   - image_vectors (.isr_vector, the image's first bytes at 0x08001000): what the stock bootloader
     hands over. Every handler is Bootstrap_Fault until Reset_Handler installs the runtime table.
   - vectors (.rodata): the handlers Reset_Handler copies to runtime_vectors (Interrupts::attach
     replaces entries there). */
.macro core_reserved
.word 0, 0, 0, 0
.endm

.section .isr_vector,"a",%progbits
.global image_vectors
image_vectors:
.word _estack
.word Reset_Handler
.rept 5                 /* NMI, HardFault, MemManage, BusFault, UsageFault */
.word Bootstrap_Fault
.endr
core_reserved           /* 7..10 */
.word Bootstrap_Fault   /* SVCall */
.word Bootstrap_Fault   /* DebugMonitor */
.word 0                 /* 13 */
.rept 83                /* PendSV, SysTick, IRQ 0..80 */
.word Bootstrap_Fault
.endr

.section .rodata.vectors,"a",%progbits
.balign 4
.global vectors
vectors:
.word _estack
.word Reset_Handler
.word Default_Handler   /* NMI */
.rept 4                 /* HardFault, MemManage, BusFault, UsageFault */
.word HardFault_Handler
.endr
core_reserved           /* 7..10 */
.word Default_Handler   /* SVCall */
.word Default_Handler   /* DebugMonitor */
.word 0                 /* 13 */
.word Default_Handler   /* PendSV */
.word SysTick_Handler
.rept 81                /* IRQ 0..80 */
.word Default_Handler
.endr
