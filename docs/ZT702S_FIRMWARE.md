# ZT702S stock firmware walkthrough

How the ZT702S stock application (`ZOYI-702S-FW-V58`) works, read from its disassembly. The
hardware facts it rests on are in [ZT702S.md](ZT702S.md).

The code below is pseudo-C written from the instructions, with names chosen for readability; it is
not ZOYI's source. Addresses are where each function starts in the image (loaded at `0x08001000`).
Names marked *library* match ST's STM32F10x standard peripheral library or FatFs by behaviour and
argument layout.

To produce the full annotated listing (581 functions, about 38,000 instructions):

```sh
.venv/bin/python scripts/zt702s/annotate.py ZOYI-702S-FW-V58.bin -o ZOYI-702S-FW-V58.asm
```

Function names come from [`scripts/zt702s/names.txt`](../scripts/zt702s/names.txt); add to it as
more functions are identified.

## Image layout

| Address | Contents |
| --- | --- |
| `0x08001000` | Vector table (interrupts up to IRQ 45 used) |
| `0x0800117C`–`0x0801D000` | Code, about 112 KiB |
| `0x0801D524` | Module table (17 entries of 20 bytes) |
| `0x0801D000`–`0x0805C160` | Constant data: fonts, images, strings, tables, about 250 KiB |

## Start-up

```c
void Reset_Handler(void)            // 0x08001190, Keil start-up
{
    SystemInit();                   // 0x08003860
    __main();                       // 0x0800117C: set SP = 0x20030E10, copy and zero RAM, call main
}

void SystemInit(void)               // 0x08003860
{
    SCB->CPACR |= 0xF << 20;        // FPU on
    /* reset the clock tree to the internal oscillator */
    SetSysClock();                  // 0x08003768 -> 0x08003770: 8 MHz crystal, PLL x30, 240 MHz,
                                    //   APB1 and APB2 at /2
    SCB->VTOR = 0x08001000;
}

int main(void)                      // 0x08008C1C
{
    ensure_224k_sram();             // 0x08005AFC: if EOPB0 != 0, reprogram it to 0 (224 KiB SRAM)
    NVIC_PriorityGroupConfig(0x500);
    modules_init();                 // 0x08007924, below
    capture_start(0);               // 0x0800C6E4
    IWDG_WriteAccessCmd(0x5555);
    IWDG_SetPrescaler(5);           // /128
    IWDG_SetReload(...);
    IWDG_ReloadCounter();
    IWDG_Enable();
    for (;;) {
        scheduler_run_once();       // 0x0801A120
        IWDG_ReloadCounter();
    }
}
```

## Modules and scheduler

`modules_init` walks a table of 20-byte entries at `0x0801D524`: a name, an init function, a start
function, an unused word and a level (0–15). It calls every init function in level order, then
every start function in level order.

| Name | Level | Init | Start | What it does |
| --- | --- | --- | --- | --- |
| `gpio` | 2 | `0x08011914` | `0x08011918` | Clocks for GPIOA–E, backup domain, control pins |
| `adc` | 2 | `0x08009D88` | – | ADC3 on PA1 with DMA2 channel 5 |
| `lcd` | 3 | `0x08019B24` | `0x08012DE4` | Init: XMC bus and pins. Start: ST7789V command sequence |
| `grid` | 4 | `0x08011AA8` | `0x08010490` | Scope graticule (from its name) |
| `dac` | 5 | `0x0800C5D4` | `0x0800C5C4` | DAC channel 1 on PA4 |
| `gpio` | 5 | `0x08018EE4` | `0x08018E70` | Timers TMR1–5, TMR12, TMR13 |
| `exit` | 5 | `0x080110D8` | `0x080110CC` | External interrupt for the trigger (PB8) |
| `osc_ui` | 5 | `0x08019660` | `0x0800C568` | Scope screen (from its name) |
| `osc_param` | 5 | `0x08013D84` | `0x08013D80` | Settings: load from `0x080FF000`/`0x080FF800` |
| `osc_fft` | 5 | `0x08011170` | `0x0801116C` | FFT view (from its name) |
| `osc_key` | 6 | `0x08012468` | `0x080121BC` | Key handling (stores two handles; the scan is elsewhere) |
| `osc_menu` | 6 | `0x0801372C` | `0x08013728` | Menus (from its name) |
| `osc_thread` | 9 | – | `0x080180C4` | Registers the scope task `0x080181F4` |
| `led` | 10 | `0x08012FF4` | – | Empty in this build (init returns 0) |
| `osc_measure` | 10 | `0x08013698` | `0x08013684` | Measurements (from its name) |
| `thread` | 15 | `0x0801AA04` | `0x0801A9FA` | Scheduler set-up |
| `gpio` | 15 | `0x0801422C` | `0x0801404C` | Storage: SPI Flash and FAT (below) |

`scheduler_run_once` (`0x0801A120`) walks a linked list of tasks whose head is at `0x20000580`. Each
node is `{ next, function }`. It calls each function in turn. The scope task `0x080181F4` runs only
while the flag at `0x200001F8` is set; when the flag clears, the scheduler calls `0x08019948` once.

There is no RTOS and no SysTick. Time comes from TMR2, a free-running 1 MHz counter read by
`micros()` (`0x0801A9A6`), and from 100 Hz interrupts on TMR9 and TMR10.

## Scope capture

```c
// DMA1 channel 2: GPIOB input register (PB0-PB7, the external 8-bit ADC) -> 64 KiB ring at
// 0x20000590, byte-wide, circular, paced by TMR3 (which also clocks the ADC on PA7).

void EXINT9_5_IRQHandler(void)      // 0x080025F0: trigger comparator on PB8
{
    if (EXTI_GetITStatus(LINE8)) {
        if (!single_shot_mode)
            trigger_index = 0xFFFF - DMA1->C2DTCNT;   // where the trigger fell in the ring
        trigger_irq_enable(0);                       // 0x0801113C: one trigger per frame
        auto_counter = 0xF0;
        trigger_time = micros();
        trigger_period = trigger_time - last_trigger_time;
        if (!single_shot_mode)
            post_trigger_timer_start(post_trigger_time);  // 0x08016790: TMR14 one-shot
        ...
    }
    EXTI_ClearITPendingBit(LINE8);
}

void TMR8_TRG_HALL_TMR14_IRQHandler(void)  // 0x08003954: post-trigger time is up
{
    TMR14 off;
    capture_stop();                          // 0x0800C84C: DMA channels and TMR14 off
    end_index = 0xFFFF - DMA1->C2DTCNT;
    frame_ready = 1;                         // 0x20000104, picked up by the scope task
}

void DMA1_Channel2_IRQHandler(void)          // 0x080020A0: half and full transfer
{
    if (roll_mode) {
        // copy 200 samples from the half just filled into the roll buffer at 0x2002058E/0x20020656
    } else if (no trigger yet) {
        // Auto trigger: count buffer wraps; after a limit that depends on the timebase
        // (state+0xAE), force a frame: trigger_index = 0xFDA7, capture_stop(), frame_ready = 1
    }
}
```

## Multimeter link

```c
void usart1_init(void)              // 0x0801AB48
{
    // USART1 9600 8N1 on PA9 (TX) / PA10 (RX)
    // RX by DMA1 channel 5 into 0x20020728 (512 bytes), idle-line interrupt, NVIC IRQ 37
}

void USART1_IRQHandler(void)        // 0x08003D34
{
    if (USART_GetITStatus(USART1, USART_IT_IDLE)) {
        (void)USART1->DT;           // clears the idle flag
        DMA1 channel 5 off;
        dmm_parse_frame(rx_buffer, 0);   // 0x0800C9D4
        DMA1 channel 5 count = 0x200, on;
    }
}

int dmm_parse_frame(const uint8_t *f, int)   // 0x0800C9D4
{
    if (f[0] != 0xFF) return -1;
    uint16_t sum = f[0];
    for (int i = 1; i <= 16; i++) {
        sum += f[i];
        if (i != 16) sum = (sum & 0xFF) + (sum >> 8);   // end-around carry
    }
    if (f[17] != (sum & 0xFF)) return -2;
    // copy the frame into the meter state at 0x2002D568, then decode it
    ...
}
```

`usart1_write` (`0x08019A70`) sends commands to the meter chip byte by byte.

## Storage

```c
int storage_start(void)             // 0x0801404C
{
    spi_flash_init();               // 0x0801A354: SPI2 on PB13-PB15, CS PB12
    id = spi_flash_read_id();       // 0x0801A498: JEDEC ID
    sectors = by capacity byte (0x13-0x17);
    if (f_mount(&fs, "0:", 1) != FR_OK) {
        f_mkfs("0:", ...);
        f_mount(&fs, "0:", 1);
    }
    f_mkdir("0:firmware");
    f_mkdir("0:pic");
    f_setlabel("0:DISK");
}
```

## Power and board

- `power_and_charge_poll` (`0x080058CC`) reads PE3 (power key) and PC11, and acts when the combined
  state changes. PC11 is the charge-status input on the ZT703S, so it is probably the same here.
- `power_key_check` (`0x0800A354`) counts consecutive low readings of PE3. At 5 it disables
  interrupts, saves the state to the settings page at `0x080FF800` (`settings_save`, `0x08015340`),
  drives PC14 low, turns the backlight off and loops forever. It does not touch PD3, so how power is
  finally cut (the power circuit, or the watchdog resetting a unit whose key is released) is open.
- `backlight_set` (`0x08015AF4`) sets the LCD backlight through TMR4 channel 2 on PD13: levels 0–3
  give 30%, 50%, 80% and 100% duty at 20 kHz; any other value turns it off.
- `read_board_straps` (`0x08015F54`) reads PC1–PC3 with pull-downs once and sets a hardware-variant
  flag at state offset `0xB4`.
- The main state structure is at `0x2002D2A4`.

## LCD

`lcd_write_cmd` (`0x080033C0`) and `lcd_write_data` (`0x080033CC`) are single 16-bit stores to
`0x6001FFFE` and `0x60020000`. Drawing functions set a window with `2A`/`2B` and write pixels with
`2C`, often one pixel at a time.

## Not found yet

- Where the 12 pulled-up button inputs are read. Not through `GPIO_ReadInputDataBit`, a direct
  input-register load or bit-band. Candidates: a port/pin table built in RAM at run time, or the
  ADC3 channel on PA1 as a resistor-ladder keypad.
- The meaning of the 16 data bytes in a multimeter frame, and the commands sent to the meter chip.
- What sets the timebase: TMR3's prescaler and period are changed by `0x080167EC` and `0x0801117C`.
