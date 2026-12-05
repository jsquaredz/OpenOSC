/* ZT702S application (AT32F403A/407 xG, EOPB0 = 224 KiB SRAM). Not run on hardware yet.
   Flash: the stock bootloader keeps 0x08000000..0x08000FFF and the stock settings (and maybe the
   calibration) keep the last two 2 KiB pages, 0x080FF000..0x080FFFFF (docs/ZT702S.md): the
   application lies between, from 0x08001000 to __openosc_flash_end (config/boards/zt702s.json).
   RAM: one 224 KiB bank. Its last 256 bytes are the retained block (ResetRecord, RecoveryRequest),
   as DTCM's on the STM32H7 boards; the stack ends below it. */
ENTRY(Reset_Handler)
MEMORY {
    FLASH (rx) : ORIGIN = 0x08001000, LENGTH = __openosc_flash_end - 0x08001000
    RAM (rw) : ORIGIN = 0x20000000, LENGTH = 0x37F00
}
_estack = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS {
    .isr_vector : { KEEP(*(.isr_vector)) } > FLASH
    .text : {
        _stext = .;
        *(.text*) *(.rodata*)
        . = ALIGN(4); KEEP(*(.init)) KEEP(*(.fini))
        __preinit_array_start = .; KEEP(*(.preinit_array*)) __preinit_array_end = .;
        __init_array_start = .; KEEP(*(.init_array*)) __init_array_end = .;
        __fini_array_start = .; KEEP(*(.fini_array*)) __fini_array_end = .;
        . = ALIGN(4); _etext = .;
    } > FLASH
    .ARM.extab : { *(.ARM.extab*) } > FLASH
    .ARM.exidx : { __exidx_start = .; *(.ARM.exidx*) __exidx_end = .; } > FLASH
    /* The runtime vector table first: 97 entries, so VTOR needs 512-byte alignment. */
    .runtime_vectors (NOLOAD) : { KEEP(*(.runtime_vectors)) } > RAM
    .data : {
        . = ALIGN(4); _sdata = .;
        *(.data*)
        KEEP(*(.dma_data))   /* no separate DMA region on the AT32: every SRAM byte is DMA-reachable */
        . = ALIGN(4); _edata = .;
    } > RAM AT> FLASH
    _sidata = LOADADDR(.data);
    /* Zeroed at reset: .bss and the workspaces the STM32H7 boards keep in ITCM. */
    .bss (NOLOAD) : {
        . = ALIGN(8); _sbss = .;
        *(.bss*) *(COMMON)
        KEEP(*(.decode_workspace)) KEEP(*(.usb_trace)) KEEP(*(.scope_glow))
        KEEP(*(.bode)) KEEP(*(.scpi_measure)) KEEP(*(.dmm_log))
        . = ALIGN(8); _ebss = .;
    } > RAM
    /* Not zeroed: buffers their owners fill before use. */
    .noinit (NOLOAD) : {
        . = ALIGN(32); _snoinit = .;
        KEEP(*(.framebuffer)) KEEP(*(.dma .dma.*)) KEEP(*(.scope_plot)) KEEP(*(.lvgl_heap))
        KEEP(*(.image_preview)) KEEP(*(.capture_trial)) KEEP(*(.capture_arena)) KEEP(*(.capture_nodes))
        KEEP(*(.acquisition)) KEEP(*(.generator)) KEEP(*(.settings_workspace))
        . = ALIGN(8); _enoinit = .;
    } > RAM
    . = ALIGN(8); _end = .; PROVIDE(end = .);
    /DISCARD/ : { *(.comment) *(.note*) }
    ASSERT(ADDR(.runtime_vectors) == ORIGIN(RAM) && SIZEOF(.runtime_vectors) == 512, "Runtime vectors must open SRAM")
    ASSERT(_end + 16384 <= _estack, "ZT702S application leaves less than 16 KiB stack")
    ASSERT(LOADADDR(.data) + SIZEOF(.data) <= __openosc_flash_end, "Application exceeds the Flash below the stock settings pages")
}
