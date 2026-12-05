# ZT-702S read-only SWD scripts

Header on the meter: **S D G V**, presumably SWCLK, SWDIO, GND, VCC (from the order; check each with a meter first).

> **Flash read protection is on** on the ZT-702S (found in the boards/zt702s port). Expect `identify` to
> report protection ON; the flash dump will then not work. Stop there: never remove the protection,
> it mass-erases the chip, including the factory bootloader and the calibration.

| Probe pin | Meter |
|---|---|
| SWCLK | S |
| SWDIO | D |
| GND | G |
| VREF / target voltage (if the probe has one) | V |
| 3.3V / 5V power out | **leave disconnected** |

Run the meter on its own battery.

## Steps (Windows, PowerShell, from `scripts\zt702s\swd\`)
1. Install xPack OpenOCD 0.12+ and put `openocd.exe` on PATH (or pass `-OpenOcd`).
2. ST-Link: install ST's ST-Link USB driver. CMSIS-DAP: no driver needed.
3. `.\swd_read.ps1 -Mode identify -Probe stlink` (or `-Probe cmsis-dap`). Expect an AT32F403A/407 (Cortex-M4).
4. If it says **protection = NONE** and flash looks readable:
   `.\swd_read.ps1 -Mode dump -Probe stlink` (add `-SizeKB 1024` if the size reads n/a; `-SpimKB 16384` also tries the external flash window)
5. Output goes to `scripts\zt702s\captures\`.

## Safety
- Only memory **reads**. No reset, halt, erase, flash write or option-byte change.
- The script refuses to run if the cfg ever contains a write/erase/unlock command.
- If protection is ON: **stop**. Removing protection on STM32/GD32/AT32 mass-erases the chip, firmware included.
- If the identify step can't connect, try lowering `adapter speed` in the cfg to 200 and keep wires short.
