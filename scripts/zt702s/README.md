# ZT702S firmware analysis tools

Tools used to map the ZT702S hardware from its stock firmware. The findings are in
[`docs/ZT702S.md`](../../docs/ZT702S.md). These tools only read a firmware image on your computer;
none of them talk to a device.

The stock firmware is ZOYI's copyrighted code. Download it yourself and keep it out of this
repository, decrypted or not.

## Setup

```sh
python3 -m venv .venv
.venv/bin/pip install -r scripts/zt702s/requirements.txt
```

## Steps

1. Download `ZOYI-702S-FW-V58.ZTK` from the ZT-702S entry on Zotek's product downloads page
   (<https://zotektools.com/?support%2F=>) and decrypt it:

   ```sh
   python3 scripts/bin_to_ztk.py --unpack --model 702S ZOYI-702S-FW-V58.ZTK -o ZOYI-702S-FW-V58.bin
   ```

2. Run the start-up code in the emulator and log every peripheral access (about 80 million
   instructions, a few minutes):

   ```sh
   .venv/bin/python scripts/zt702s/emulate_startup.py ZOYI-702S-FW-V58.bin -o startup.log
   ```

3. Summarise the log: clocks, pin modes (pull-ups and pull-downs from the pin writes), pin changes in
   order, final register values per peripheral, and the LCD command stream:

   ```sh
   .venv/bin/python scripts/zt702s/decode_startup.py startup.log
   ```

4. Read code the emulator does not reach, for example the USART1 set-up:

   ```sh
   .venv/bin/python scripts/zt702s/disassemble.py ZOYI-702S-FW-V58.bin --refs 40013800
   .venv/bin/python scripts/zt702s/disassemble.py ZOYI-702S-FW-V58.bin 0801ab48 --count 40
   ```

5. Write an annotated listing of the whole application, one function at a time, with peripheral
   registers, strings and known functions named:

   ```sh
   .venv/bin/python scripts/zt702s/annotate.py ZOYI-702S-FW-V58.bin -o ZOYI-702S-FW-V58.asm
   .venv/bin/python scripts/zt702s/annotate.py ZOYI-702S-FW-V58.bin -o main.asm --only 08008c1c
   ```

   Names come from `names.txt` (address, name, comment). Add a line there when you identify a
   function, and the next listing uses it. What the firmware does, function by function, is in
   [`docs/ZT702S_FIRMWARE.md`](../../docs/ZT702S_FIRMWARE.md).

The image runs from `0x08001000`, the default `--base` of all the tools. The listing is derived
from ZOYI's code, so keep it out of the repository like the firmware itself.

## Limits

- Interrupts are not simulated, so code that waits for an interrupt (the multimeter link, the
  trigger, key handling) is not reached.
- Peripheral reads come from a small model (RCC ready flags, GPIO inputs high, then all-set,
  all-clear and random values for other status polls). The firmware may take paths it would not take
  on a real unit, for example rewriting its settings page.
- `annotate.py` tracks base registers in straight lines through each function, so a name after a
  branch target can be wrong. Check anything important against the instructions.
- Register values written by the firmware are reliable. What a pin or timer is connected to on the
  board is an inference until it is checked there.
