# Contributing to OpenOSC

Thank you for your interest in OpenOSC. Bug reports, hardware test results, documentation fixes and
code are all welcome.

This project follows the [Code of Conduct](CODE_OF_CONDUCT.md). By taking part, you agree to it.

## Where to go

| You want to | Use |
| --- | --- |
| Ask a question or get help with installation | [Discussions](https://github.com/bve/OpenOSC/discussions) |
| Report a bug | [New issue → Bug report](https://github.com/bve/OpenOSC/issues/new/choose) |
| Suggest a feature | [New issue → Feature request](https://github.com/bve/OpenOSC/issues/new/choose) |
| Report a security problem | Privately, as described in the [Security policy](SECURITY.md) |

Before opening an issue, search the existing issues and discussions.

## Reporting bugs

A good bug report lets someone else see the same problem. Please include:

- the device model (ZT703S or ZT706S);
- the firmware version from **Settings → About**, or the release you installed;
- the performance profile (200/100, 280/140 or 360/90);
- what you did, what you expected and what happened instead;
- a screenshot if the problem is visible on screen (PNG screenshots are saved on the device in
  `/openosc/SCREENSHOTS/`);
- for USB problems: the operating system, the PC software and whether a USB hub is used.

Do not attach your factory block backup (`FACTORY_BOOT_08000000.bin`). It contains your unit's own
calibration and is not needed for bug reports.

## Building

This fork builds the ZT-702S only. Install [PlatformIO](https://platformio.org/), then run:

```sh
pio run -e zt702s_firmware
```

or, without PlatformIO, `python3 boards/zt702s/build.py` with arm-none-eabi-gcc 12 or newer on the `PATH`.
The result is `build/zt702s/702S-OPENOSC.ZTK`; see [boards/zt702s](boards/zt702s/README.md).

## Running tests

Host unit tests for hardware-independent code (protocol decoders, DMM packets and ranges) live in
`test/`, one folder per suite. They use [Unity](https://github.com/ThrowTheSwitch/Unity) and run
on your computer, without a device:

```sh
pio test -e native
```

A host C++ compiler (GCC or Clang) is needed. `pio run` does not build the tests. To add a suite,
create `test/test_<name>/`, and add the sources it needs to `build_src_filter` in `[env:native]`
in `platformio.ini`.

## Pull requests

1. For anything larger than a small fix, open an issue first so we can agree on the approach.
2. Keep each pull request focused on one change.
3. Make sure `pio run -e zt702s_firmware` builds without new warnings and every part still fits.
4. Test on hardware when the change affects the device behaviour, and say which model you used.
   If you could not test, say so.
5. Follow the style of the surrounding code: C++17, no exceptions, no RTTI and no heap
   allocation outside LVGL.
6. Do not modify the code in `vendor/`, except to update a third-party component as a whole.
7. Do not add code that writes to the factory bootloader (`0x080C0000`–`0x080D1FFF`), the first 4 KiB
   (`0x08000000`–`0x08000FFF`) or the calibration (`0x080FF000` and above).

## Contribution Licensing

OpenOSC is licensed under the [GNU General Public License v3.0](LICENSE) (GPL-3.0).

By submitting a new contribution to this project, you agree to license the original material
in your contribution under the [MIT License](https://opensource.org/license/mit).
This permits its use in both open-source and proprietary software, subject to the terms of the
MIT License.

Check the MIT contribution agreement in the pull request description. GitHub requires this check
before merging into `main`. Editing the description runs the check again.

You retain copyright ownership of your contribution and confirm that you have the necessary
rights to grant this license. Third-party material must be identified and must not be
relicensed without the necessary permissions.

The public OpenOSC project will continue to be distributed under GPL-3.0. These terms apply to
new contributions and do not retroactively change the licensing of previously submitted contributions.
