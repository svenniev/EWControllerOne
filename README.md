# EIKONAL.WORKS Controller One

![Two Controller One colourways showing the left analog stick and right thumb trackball](docs/img/Hero.jpg)

**Controller One** pairs a left analog stick with a 34 mm thumb trackball.
Use the ball for mouse aiming or as a second analog stick. Five startup
profiles let you combine gamepad, mouse and keyboard controls over Bluetooth
Low Energy (BLE) or USB.

This repository contains the **firmware 1.6.0** for the STM32WB55RGV6 and the
**V1000 mechanical design**. On prototype #2, we verified USB status reports
and a BLE connection after flashing 1.6.0. The WASD modes passed automated
tests and still need a physical play test. See the [validation log](docs/validation.md).

[Build a controller](#build-a-controller) · [Choose a profile](#choose-a-profile) · [Build and flash firmware](#build-and-flash-firmware) · [Diagnostics](#diagnostics)

## Build a controller

![Controller components laid out for assembly, including the shell, chassis, faceplate, circuit boards, controls, motors and four trackball colour options](docs/img/Assy.jpg)

### CAD and 3D printing

Start with the [V1000 design files](CAD/V1000). The
[SolidWorks assembly](CAD/V1000/Solidworks/EW%20Controller%20One.SLDASM)
shows how the parts fit together. Keep the [SolidWorks parts, subassemblies
and PCB STEP models](CAD/V1000/Solidworks) together when opening it.

The [STL folder](CAD/V1000/STL) contains 11 ready-to-slice files for the chassis,
faceplates, controls and scroll wheel. Choose **one faceplate** before printing.
For parts supplied only in SolidWorks, such as the [bottom shell](CAD/V1000/Solidworks/C6%20Bottom.SLDPRT)
and [sensor lens](CAD/V1000/Solidworks/SENSOR%20LENS%20C06.SLDPRT), export
the part to a format your slicer accepts.

### Optional OLED display

![Cream and black controller with the OLED on the left, orange and black controller without it on the right](docs/img/OLED.jpg)

The same firmware supports both builds. The 0.91-inch display fits vertically
between the controls and shows battery level, charging, connection status and
countdown progress.

| Build | Faceplate to print | Display setting |
| --- | --- | --- |
| Without OLED | [Standard faceplate](CAD/V1000/STL/C6%20Faceplate.STL) | Leave **None** selected, the factory default. |
| With OLED | [OLED faceplate](CAD/V1000/STL/C6%20Faceplate%20OLED.STL) | Select **SSD1306** or **SSD1315** at 128 × 32, or use the **GME32128** module preset. |

Set the I²C address to match the module (`0x3C` or `0x3D`). Save and reset
to activate it. The LED battery gauge and haptic countdown also work without
a display. See [display settings and presets](docs/power.md#global-settings).

### Additional parts and estimated costs

Budget **$65 without the OLED** or **$68 with it** for the priced items below.
Each estimate covers the full quantity for one controller. The totals exclude
the optical lens, PCBs and their remaining components, haptic motors, printed
parts, shipping and taxes.

| Component | Qty | Specification and sourcing notes | Est. USD |
| --- | ---: | --- | ---: |
| Trackball | 1 | 34 mm diameter. The prototype uses a Sanwa ball. Brighter colours typically give the optical sensor a stronger signal. | $25 |
| Optical mouse sensor | 1 | PAW3205, available from AliExpress | $3 |
| Sensor lens | 1 | Print the [optics](CAD/V1000/Solidworks/SENSOR%20LENS%20C06.SLDPRT) in clear resin or cut the lens out of a donor optical mouse. | Varies |
| Sensor illumination LED | 1 | 3 mm red LED | $2 |
| Strain gauge | 1 | Prefer a pre-welded sensor from AliExpress. | $3 |
| Analog trigger potentiometers | 2 | Upright PT15, e.g. **PT15NH05503A2020S** | $5 |
| Scroll wheel sensor magnet | 1 | 5 mm diameter, radially magnetized, for the MT6701 sensor | $5 |
| Bearing | 1 | MR85 ZZ | $2 |
| O-ring | 1 | Rubber, 1 × 5 mm | $1 |
| Magnets | 4 | 4 × 4 × 3 mm each | $3 |
| Springs | 2 | 4 mm diameter × 15 mm long | $3 |
| Spring-loaded plungers | 3 | M3 × 6 mm | $3 |
| Countersunk screws | 2 | M3 × 5 mm | $1 |
| Battery holder | 1 | BH-18650-3 | $3 |
| Battery | 1 | 18650 Li-ion cell | $4 |
| IR LED | 1 | 5 mm diameter | $2 |
| OLED display (optional) | 1 | 0.91-inch, 128 × 32 I²C. SSD1306, SSD1315 or GME32128 preset. | $3 |

Check the [hardware pin map](docs/hardware.md#pin-map) and
[PCB acceptance checklist](docs/bringup.md) before first power-up.
On reworked boards, remove any fixed supply or ground strap from DRV8833
`nSLEEP` before connecting it to PC6. Fit a 10 kΩ pull-down so the motors
stay disabled during reset and DFU.

## Choose a profile

Hold the selector while powering on or pressing **RESET**. Keep it held
through the first 80 ms of application startup, then release it.

| Hold at startup | Factory profile | Trackball or diagnostic behaviour |
| --- | --- | --- |
| No button | BLE gamepad + mouse | Mouse aiming. Pair as **EW Controller One**. |
| **A** | BLE gamepad | Right stick returns to centre when the ball stops. |
| **B** | USB gamepad + mouse | Mouse aiming |
| **X** | USB gamepad | Right stick returns to centre when the ball stops. |
| **Y** | USB diagnostics | COM port for testing, calibration and profile editing |
| **Function** | Permanent USB recovery | Opens diagnostics even after all five profiles have been changed. |

The first five rows are editable slots. **Function** always takes priority,
followed by Y, X, B and A. An ambiguous button matrix also opens diagnostics.
Only diagnostics exposes a COM port. In BLE mode, USB carries a read-only
status report while the controller charges.

### Configure controls

Use the desktop app in Function recovery to edit device classes, mappings,
motion settings, device names and the eight LED colours. Calibration applies
to all slots. **Save to the controller, then reset** to activate changes.
On a new board, save once even if you keep the defaults to persist its private
Bluetooth keys. A BLE name or device-class change can require pairing again.

- **Left stick** — Enable Keyboard for threshold or interpolated input using
  arrows or WASD. Threshold holds a key while the axis exceeds its configured
  limit. Interpolated input sends 20 ms taps, about 12 per second at half
  deflection and 24 at full deflection. Diagonals combine two keys. With
  Gamepad enabled, the stick continues to send analog movement.
- **Trackball and gyro** — Adjust mouse gain, pressure actions and right-stick
  behaviour per profile. In the default BLE profile, hold **Function** for
  gyro aiming.
- **IR shortcuts** — Configure up to two commands on **Function + trigger**.
  See [IR settings](docs/power.md#ir-slot-layout).

Firmware 1.6.0 uses **settings schema 2** with 992 words. Joystick modes
`3` (Threshold WASD) and `4` (Interpolated WASD) require 1.6.0 or later.
Before downgrading, change those modes to `0`, `1` or `2` in every affected
slot and save. See [profile fields](docs/profiles.md#profile-words-relative-to-profile-base),
[schema 2 storage and CRC](docs/power.md#transport-and-capability-discovery)
and [HID report layouts](docs/modes.md).

### Power and feedback

| Feature | Behaviour |
| --- | --- |
| Charging | The Y → X → B → A gauge fills from red through orange and yellow to green. A cyan Function LED indicates that the firmware selected the resistor-set input limit on a detected BC1.2 dedicated charger. It does not measure charging current. |
| USB power | Use a data-capable cable for charger detection. Unknown supplies retain the 100 mA input limit. Configured, active USB hosts use 500 mA. |
| Sleep | On battery, the default timeout is 90 seconds. Button presses and sustained gyro movement reset it. Stick, wheel and trackball movement alone do not. Press a button, pick up the controller or connect USB to wake it. |
| Countdown | Hold **Function** and tap **D-pad Up/Down** to add or subtract 15 seconds. Hold a direction to repeat. Release Function to start, or reduce to zero to cancel. Five haptic pulses signal expiry. |
| Haptics | The default motor duty cap is 50%. The startup test runs left for 250 ms, pauses for 250 ms and runs right for 250 ms. |

USB power and an active countdown keep the controller awake. The battery
percentage uses about 15 seconds of voltage samples. See [power, charging
and motor behaviour](docs/power.md) for thresholds, timing and diagnostics.

## Build and flash firmware

Install CMake 3.22+, Ninja, Arm GNU Toolchain, Git and Python 3. The Windows
host tests also use Visual Studio 2022 with **Desktop development with C++**.
The build script can discover the Arm compiler and Ninja in STM32Cube bundles.

```powershell
powershell -ExecutionPolicy Bypass -File tools/build.ps1 -Configuration Debug
powershell -ExecutionPolicy Bypass -File tools/build.ps1 -Configuration Release
powershell -ExecutionPolicy Bypass -File tools/test.ps1
```

The first configure fetches TinyUSB 0.18.0 at commit
`86ad6e56c1700e85f1c5678607a762cfe3aa2f47`. For offline builds, place that
checkout in `ThirdParty/tinyusb` or set `EW_TINYUSB_PATH` in CMake. The
repository includes the CubeMX HAL, CMSIS and ST WPAN libraries.

The build produces `EWControllerOne.elf`, `.hex` and `.bin` in `build/Debug/`
and `build/Release/`. The PAW3205 is enabled by default. For a board without
the sensor, set `EW_ENABLE_PAW3205` to `0` in
[ew_board_config.h](App/Inc/ew_board_config.h) before building.

1. For BLE on a new board, check the [CPU2 radio setup](docs/ble.md#firmware-dependencies).
   The prototypes use the full BLE stack 1.24.0 and FUS 2.2.0. USB diagnostics
   remain available without radio firmware.
2. Connect through USB DFU or ST-LINK/SWD. In STM32CubeProgrammer, confirm
   the target and program the CPU1 image. For a raw `.bin`, use `0x08000000`.
   **Erase only image pages.** The 480 KiB application region ends before
   the two settings banks at `0x08078000..0x0807FFFF`. Mass erase destroys
   saved profiles, calibration and private Bluetooth keys.
3. Verify the download, release BOOT0 and reset with the desired selector.
   Use a normal reset after DFU so the radio starts cleanly. The firmware
   has no CDC command to enter DFU or upload an image.

<details>
<summary>Run host tests with another C compiler</summary>

```sh
cmake -S tests -B build/host-native
cmake --build build/host-native
ctest --test-dir build/host-native --output-on-failure
python -m unittest discover -s tests -p "test_*.py"
```

</details>

## Diagnostics

Hold **Function** during reset. Open the controller COM port at 115200 baud,
8N1 with no flow control and **DTR asserted**. Send one command per line
with LF or CRLF. Start with a handshake and request the default 20 Hz stream.

```text
1 INFO
2 REPORT 50
```

Check `paw_enabled` and `paw_valid` for optical sensor configuration and
communication. Missing sensors report invalid data while diagnostics continue.

After a successful handshake, test each motor individually. Wait for the
first pulse to finish before sending the second command. Send `STOP` before
disconnecting.

```text
3 HAPTIC L 250
4 HAPTIC R 250
5 STOP
```

For strain calibration, send `6 STRAIN TARE` with the sensor unloaded.
Apply a known 1000 mN load before sending `7 STRAIN CAL 1000`. To persist
the calibration, use `SETTINGS BEGIN`, `SETTINGS CAPTURE_STRAIN` and
`SETTINGS SAVE` with the full settings CRC. See [CDC commands and units](docs/protocol.md)
and [profile transactions](docs/profiles.md#transaction-protocol).

## CubeMX regeneration

Keep `ProjectManager.KeepUserCode=true` in [CubeMX.ioc](CubeMX.ioc).
Application code lives in [App/](App/) with hooks in the main and interrupt
`USER CODE` blocks. Top-level CMake adds the application and TinyUSB.
Preserve the HSE PLL configuration, complementary motor polarity, timer and
DMA assignments, and charging pin defaults.

The diagnostic ADC polls individual channels after calibration, including
strain and VREFINT. Generated ADC DMA stays idle. TinyUSB owns the USB
peripheral and both interrupt vectors. Keep the early return in generated
USB PCD initialization and avoid adding a second USB stack or USB_LP handler.
After regeneration, inspect the diff, rebuild Debug and Release, and rerun
the tests. Use the [PCB checklist](docs/bringup.md) for physical validation.
