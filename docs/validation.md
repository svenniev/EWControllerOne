# Validation record

Validated for the onboarding implementation on 2026-10-04. No PCB was available
and no device was flashed or electrically tested.

## Build evidence

- Arm GNU GCC 14.3.1 (STM32 bundle 14.3.1+st.2), CMake, Ninja.
- Debug and Release compile/link successfully. Application source uses
  `-Wall -Wextra -Werror`; no application compiler warnings.
- Both builds produce ELF, HEX and BIN. CPU1 BIN load address is 0x08000000.
- A separate `build/fetch-verify` configuration fetched the pinned TinyUSB commit
  without the local ThirdParty override and built successfully.
- Image validator checked binary bounds, initial stack/reset vectors, both USB
  IRQ vectors and strong handlers, presence of TinyUSB DCD, and absence of linked
  HAL_PCD_Init/HAL_PCD_IRQHandler/MX_APPE_Init/MX_APPE_Process.
- git diff --check passed; docs/specs and downloaded TinyUSB are ignored.

Linker usage includes the reserved minimum heap/stack in RAM1. Flash capacity
for this CPU1 link layout is 512 KiB; RAM1 is 196600 bytes; shared RAM is 10 KiB.

| Build | Flash/BIN bytes | RAM1 bytes | Shared RAM bytes | BIN SHA-256 |
| --- | --- | --- | --- | --- |
| Debug | 73,192 | 13,552 | 216 | `a38f6e1d87e3d2c55110608eaa1c16bb47c10cae16ab8bf387ac0ede5a908c63` |
| Release | 38,592 | 13,560 | 216 | `68e06fcca9b65e1bf1dc2438f9e70826d5df5d3cbf4d420c76d862300d6b280f` |

## Tests executed

`tools/test.ps1`: three Python configuration tests and three CTest suites passed.
Host C is compiled using MSVC 19.44, warnings as errors, with assertions enabled.

| Suite | Coverage |
| --- | --- |
| Configuration (Python) | HSE PLL/USB frequency relationship and LSE; analog channel/settling setup; motor complementary polarity and IOC agreement |
| ew_core | Stream limits/control bytes, unsigned parsing/overflow, millisecond wrap, matrix debounce/ghosting, battery divider conversion, IMU write sequence/settling/byte order/alternate address/stale and failed reads, GRB rainbow waveform/reset tail, motor duration/fault/disconnect/duty clamp, MT6701 packing/failure, strain averaging/tare/reverse polarity/span/rails, PAW wire direction/bit order/register sequence/IDs/sign extension/modulo totals/overflow/recovery |
| ew_app_transport | Actual command dispatcher with fake USB/HAL: fragmented/coalesced commands, INFO, report control, haptics/STOP/calibration routing and rejection, overflow recovery, byte-at-a-time writes, stalled host without stalled hardware loop, disconnect queue reset, suspend stop |
| ew_report_json | Parse actual emitted JSON with signed and unsigned extremes; verify framing, fields/array lengths and output capacity |

The requested peripheral sequence was followed: clock, USB, matrix, battery,
IMU, LEDs, analog controls, haptics, magnetic scroll, strain, optical sensor.
Each stage was compiled and its new tests run before continuing to the next.
Additional application transport and image checks followed integration.

## Practical limits

Host tests use fake sensor buses and USB functions; they do not emulate the MCU,
USB enumeration or analog/electrical behavior. TinyUSB itself is compiled for
STM32WB and link/vector-checked, but real Windows enumeration awaits hardware.
CubeMX regeneration was not executed; IOC/source consistency and preserved USER
CODE hooks were reviewed and tested where practical. Crystal load/tuning,
I2C pull-ups, ADC accuracy/noise, complementary output polarity, DMA signal
waveforms and trackball optics require the checks in bringup.md.

The PAW3205 excerpt omits detailed serial timing and status fields. The driver
uses the supplied PAW3205 register IDs and the linked PAW3204 family reference;
that compatibility remains an explicitly documented hardware assumption.
Firmware calibration is RAM-only and the diagnostic image is not production
USB suspend-current compliant. BLE/HID/OLED/IR are outside this onboarding scope.


## First hardware flash - 2026-10-14

PAW3205 is not fitted. Added the default-off EW_ENABLE_PAW3205 switch in
App/Inc/ew_board_config.h, guarded initialization/polling, and added the v1
additive report field paw_enabled. The Release ELF contains no ew_paw_read,
ew_paw_task, paw_read or paw_resync symbols. Generated CubeMX configuration
is unchanged; the disabled sensor pads are released in application initialization.

Debug and Release builds and image checks passed, as did all three configuration
tests and all three CTest suites. Release BIN: 38028 bytes, SHA-256
`8b30b7b953c38d10fd7739b4f209b4359af5893b49185286d57cf42a4b6f5265`. These results supersede the original
image hashes above for the current first-PCB configuration.

STM32CubeProgrammer 2.23.0 detected USB1, DFU 1.1, serial 208D307C3831,
device ID 0x495 (STM32WB5x/35xx). The initial application vectors read erased.
Programmed build/Release/EWControllerOne.bin at 0x08000000; the tool erased
only corresponding sectors 0..9 and reported Download verified successfully.
No option bytes, read protection or CPU2 firmware were changed. The subsequent
start command at 0x08000000 succeeded.

Windows enumerated USB VID:PID CAFE:4011 as COM6, USB serial
005400393831500420393043. INFO identified EWControllerOne, firmware 1.0.0,
protocol 1 and 64 MHz. PING succeeded. Six telemetry reports arrived at 50 ms
intervals, with paw_enabled=0, paw_valid=0, paw_errors=0. The COM port was
closed after this read-only smoke check; no motor/calibration commands were sent.

Initial observations, not full hardware acceptance:

- ADC valid; VDDA approximately 3.28 V. Battery reported 447..449 mV; verify
  battery installation and divider against physical measurements.
- IMU valid at 0x68, ID 0x67, zero errors and approximately 1 g on Z.
- MT6701 scroll valid, zero errors; button matrix released.
- Haptics reported off, fault_n=1. Motors were not exercised.
- led_ok=0 in every sample: LED DMA needs follow-up; no optical confirmation.
- Strain raw=0, uncalibrated: inspect assembly/signal before calibration.

Raw logs are ignored local artifacts: build/first-flash-dfu.log,
build/first-flash-start.log and build/first-flash-telemetry.ndjson.

## LED DMA correction and second flash - 2026-10-14

The user confirmed button presses, accelerometer, scrollwheel and all analog
inputs work in the test app. Battery, motors and PAW3205 are not fitted. The
user reported a driver error in the app; its cause has not been established.

TIM2 CH1 DMA was incorrectly configured as peripheral-to-memory in both the
generated MSP and CubeMX.ioc. HAL PWM DMA supplies the waveform as source and
CCR1 as destination, so this direction combined with memory increment advances
the destination through timer registers instead of advancing the waveform.
Corrected both settings to DMA_MEMORY_TO_PERIPH. Added a regression check for
direction, increment modes, transfer widths and normal mode in both files;
it failed on the original direction and passed after correction.

Debug and Release builds and image validation passed. All four configuration
tests and all three CTest suites passed; git diff --check passed. Release BIN:
38032 bytes, SHA-256
`2ca82895b2440f0715c427cbb8ecf6080af92eebd7f43c819f7b4abb75ff94da`.
This is the current flashed image, superseding the first-flash hash.

At the user's request, programmed USB1 serial 208D307C3831 at 0x08000000.
STM32CubeProgrammer erased corresponding sectors 0..9, reported Download
verified successfully, and then started the application successfully. COM6
returned; INFO and PING passed. All 40 reports over 1.95 seconds showed
led_ok=1, paw_enabled=0 and haptic=[0,0]. IMU and scroll remained valid with
zero errors. fault_n=1 in the captured reports (not asserted). The port was
closed after this read-only check. No motor commands were sent.

The user confirmed visible LED animation after this flash on 2026-10-14,
confirming the DMA correction restores illumination. Oscilloscope timing and
individual LED order remain unverified. The app's preview disclaimer is
informational; led_ok alone cannot prove light output.
Logs: build/led-fix-dfu.log, build/led-fix-start.log and
build/led-fix-telemetry.ndjson (ignored local artifacts).
