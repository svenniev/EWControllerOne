# EIKONAL.WORKS Controller One firmware 1.5.0

Prototype firmware for STM32WB55RGV6, with boot-selected BLE HID, USB HID and
TinyUSB CDC diagnostics. Hold a selector while powering on or resetting:

| Held button | Mode |
| --- | --- |
| None | BLE gamepad + mouse (EW Controller One) |
| A | BLE gamepad; trackball drives a centring right stick |
| B | USB gamepad + mouse |
| X | USB gamepad; trackball drives a centring right stick |
| Y | Original USB CDC assembly/calibration/test mode; BLE off |
| Function | Permanent diagnostic recovery, regardless of saved profiles |

These are factory defaults. All five slots are editable; Function always opens
recovery. Hold through the first 80 ms of application startup, then release.
Priority is Function > Y > X > B > A; ghosting also chooses diagnostics. CDC is
now available only in diagnostic mode, not normal BLE mode. Profiles can enable
any combination of gamepad, mouse and keyboard on USB or BLE.

Profiles, LED colours and separate hardware calibration persist only on explicit
SAVE. Changes activate after reset. See [settings protocol and profile schema](docs/profiles.md),
[HID layouts and historical mappings](docs/modes.md), [BLE details](docs/ble.md),
and [validation evidence](docs/validation.md). Firmware 1.4.0 has been flashed and read-back verified on the second prototype.
USB combined HID, profile persistence and BLE pairing have been verified; see
the acceptance checklist for remaining physical tests. New boards need one
explicit settings SAVE in Function recovery to persist private Bluetooth keys.

## Sleep, display, battery and IR (1.5.0)

Schema 2 preserves existing profiles and adds global hardware settings: optional
SSD1306/SSD1315 OLED (None by default), battery-only inactivity sleep (90 s),
low/critical LED warnings (3500/3300 mV), charging gauge, motor cap (50%), and
two Function+trigger IR shortcuts. Startup motors pulse left 250 ms, pause
250 ms, then right 250 ms. Wake uses matrix buttons, IMU motion or USB power.

Read [schema 2 and power behavior](docs/power.md) before updating the desktop
editor. The requested handoff is `docs/specs/DesktopAppDisplayAndBattery.md`.
Version 1.5.0 has been uploaded/read-back verified; physical sleep/display/IR
acceptance is recorded separately in [validation](docs/validation.md).

## Build and test

Prerequisites: CMake 3.22+, Ninja, Arm GNU Toolchain, Git, Python 3, and (for the
Windows host tests) Visual Studio 2022 with Desktop development with C++.
The scripts discover STM32Cube bundle tools if they are not already on PATH.

```powershell
powershell -ExecutionPolicy Bypass -File tools/build.ps1 -Configuration Debug
powershell -ExecutionPolicy Bypass -File tools/build.ps1 -Configuration Release
powershell -ExecutionPolicy Bypass -File tools/test.ps1
```

The first configure fetches TinyUSB 0.18.0 at commit
`86ad6e56c1700e85f1c5678607a762cfe3aa2f47`. Network access is required only for
that initial fetch. For offline builds, provide that checkout at
`ThirdParty/tinyusb` or set `EW_TINYUSB_PATH` in CMake. Existing CubeMX HAL,
CMSIS, and ST WPAN source libraries remain tracked; downloads are ignored.

Outputs: `build/Debug/EWControllerOne.{elf,hex,bin}` and the equivalent Release
directory. Binary load address: `0x08000000`. The generated linker layout
reserves 480 KiB for code and 32 KiB for two recoverable settings banks. BLE requires the matching CPU2 wireless firmware;
USB diagnostics remain available if CPU2 firmware is missing.

Host tests can also run on another C compiler using:

```text
cmake -S tests -B build/host-native
cmake --build build/host-native
ctest --test-dir build/host-native --output-on-failure
python -m unittest discover -s tests -p "test_*.py"
```

## First board

The PAW3205 is now fitted and enabled via `EW_ENABLE_PAW3205=1` in
`App/Inc/ew_board_config.h`. Reports expose `paw_enabled:1`; `paw_valid` reflects
sensor communication. For boards without the sensor, set the switch to 0 to
disable optical reads/resynchronization and release the sensor pads. Rebuild
both configurations, test, and flash after changing this setting.

Flash the ELF/HEX with STM32CubeProgrammer through an ST-LINK/SWD connection.
Select the intended target explicitly. This firmware has no CDC updater or
bootloader command. Open its COM port at 115200, 8N1, no flow control, **DTR on**.
The baud rate is informational for USB; it does not limit the data rate.

```text
1 INFO
2 REPORT 50
3 HAPTIC L 250
4 HAPTIC R 250
5 STOP
6 STRAIN TARE
7 STRAIN CAL 1000
```

Terminate every command with LF (CRLF also accepted). The last command means a
known 1000 mN load, following an unloaded tare. TARE/CAL are RAM-only until
SETTINGS BEGIN, CAPTURE_STRAIN and SAVE persist them. Hold Function during
startup to access the COM port. Ordinary image-page flashing preserves settings;
mass erase does not.
Reports default to 20 Hz. Missing sensors are reported invalid and retried.

- [Protocol and units](docs/protocol.md)
- [Hardware mapping and assumptions](docs/hardware.md)
- [PCB acceptance checklist](docs/bringup.md)
- [Build/test evidence](docs/validation.md)
- Local Windows app specification: `docs/specs/EWControllerOneTestApp.md`
  (intentionally ignored along with the entire specifications directory).

## CubeMX regeneration

Keep `ProjectManager.KeepUserCode=true`. Custom code lives in `App/`, with hooks
in main/interrupt USER CODE blocks; top-level CMake adds it and TinyUSB. The IOC
records the HSE PLL source/divider, 20 kHz motor timer and complementary polarity,
corrected motor labels, and initially disabled charging. Runtime GPIO and ADC
overrides in `ew_hw_init()` are intentional: the diagnostic ADC polls individual
channels, including strain and VREFINT, after calibration. Generated ADC DMA is
not started. USB PCD initialization returns before HAL can claim the peripheral.
Both USB interrupt vectors dispatch to TinyUSB; do not enable a generated ST
USB middleware stack or add a second USB_LP handler.

After regenerating, inspect the diff, rebuild both configurations, and run the
tests. Crystal loading/tuning and real signal timing still need PCB measurement.
