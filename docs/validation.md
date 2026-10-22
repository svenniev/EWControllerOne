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

## PAW3205 enabled after assembly - 2026-10-14

The user fitted the PAW3205 and requested another DFU upload. Changed the
default EW_ENABLE_PAW3205 to 1; retained the switch for unpopulated boards.
Debug (73212-byte BIN) and Release (38616-byte BIN) builds and image checks
passed, along with all four configuration tests and all three CTest suites.

Current Release BIN SHA-256:
`0bccd804459a5b9cee99bad73ec4e215e556b8078093570d8e63c724e6092bba`.
Programmed USB1 serial 208D307C3831 at 0x08000000, corresponding sectors 0..9.
STM32CubeProgrammer reported successful download verification and application
start. This image supersedes the LED-fix image above and retains that fix.

COM6 returned; INFO and PING passed. All 60 reports over 2.95 seconds showed
paw_enabled=1 but paw_valid=0 and paw_id=[255,255]. The error count increased
from 13 to 16 as discovery retried. Sensor communication is not accepted;
the cause of the all-high ID reads remains undetermined. LED status stayed
led_ok=1; IMU and scroll remained valid with zero errors, and haptic=[0,0].
No motor commands were sent. COM6 was closed after the check.

Logs: build/paw-enabled-dfu.log, build/paw-enabled-start.log and
build/paw-enabled-telemetry.ndjson (ignored local artifacts).

## Optical sensor replacement - 2026-10-14

The user measured the original sensor's VDD at 3.3 V and VDDA at 0.4 V;
power cycling did not resolve the issue. After replacing PAW3205, the user
reported status 0x02, quality changing with coverage, and the red illumination
LED dimming at rest and brightening with activity. Movement acceptance awaits
optical alignment. These are user observations, not captured scope evidence.

## BLE HID bring-up - 2026-10-14

At the user's request, added a BLE gamepad and mouse named EW Controller One,
alongside existing TinyUSB CDC diagnostics. Firmware version is 1.1.0; USB
protocol remains v1 with additive BLE telemetry. See ble.md for report mapping,
pairing, CPU2 binary versions/hashes and limitations.

Debug and Release builds passed with application warnings treated as errors.
Image validation covers USB, IPCC RX/TX and RTC wakeup vectors, CPU1 bounds,
TinyUSB ownership and BLE entry points, and excludes the P2P demo service.
Six configuration tests and five CTest suites passed, including new HID
descriptor/report-size, axis range, signed total wrap, wheel wrap, clipping,
retry preservation and reconnect/invalid-sensor baseline tests. The BLE wait
test uses the actual ST sequencer to verify responses arriving before and during
the wait, unrelated events, timeout reporting, continued diagnostics and no
recursive BLE task execution.

Debug BIN: 94192 bytes. Release BIN: 50770 bytes; SHA-256
`6f549c29902b62b39ed144adcabf3d0000420615789735dc96400d7133f6e71c`.

Initial CPU2 inventory on USB1 serial 208D307C3831: FUS 1.2.0, no wireless
stack. The FUS upgrade required manual DFU re-entry after reset into CPU1.
The first CubeProgrammer process crashed on reconnect. A subsequent first-install
upgrade downloaded FUS 2.2.0; despite a CLI failure during reset, reconnecting
confirmed version 0x02020000 and FUS_IDLE/FUS_NO_ERROR. BLE stack 1.24.0 was
then installed successfully through FUS at staging address 0x080D0000.
CubeProgrammer reported Firmware Upgrade Success; the shared firmware table
confirmed wireless version 0x01180003 (1.24.0) and FUS 0x02020000 (2.2.0).

Initial CPU1 uploads exposed leftover onboarding skips of IPCC/RTC initialization;
these were removed. After a cold boot the user confirmed LED animation, but
Windows reported Device Descriptor Request Failed and a BLE scan found no named
advertisement. Review identified two further integration defects: CPU1 had not
reserved the shared CLK48 clock from CPU2's RNG, and the command wait polled
UTIL_SEQ_IsEvtPend outside UTIL_SEQ_WaitEvt, so it could not consume responses.
The new build reserves semaphore 5 before clock setup and uses the sequencer's
wait with a USB-serving idle hook. Programmed the above Release image through
USB1 serial 208D307C3831 at 0x08000000 (sectors 0..12); CubeProgrammer reported
Download verified successfully.

After the user released BOOT0 and power-cycled, Windows enumerated TinyUSB CDC
on COM6. INFO returned firmware 1.1.0 and 64 MHz SYSCLK; PING passed. All 40
reports over 1.95 seconds showed ble_state=2 (advertising), ble_stage=5,
ble_error=0, led_ok=1, paw_valid=1 with IDs [48,209], imu_valid=1 and
scroll_valid=1. PAW, IMU and scroll error counts and dropped reports were zero;
motors remained [0,0]. No motor commands were sent; COM6 was closed afterward.

A ten-second host BLE scan received EW Controller One at public address
00:80:E1:27:58:B3, advertising HID service 0x1812, with a recorded RSSI of
-54 dBm. This confirms over-the-air advertising; pairing, encrypted HID input,
reconnection and antenna range/matching remain unverified. Optical motion still
awaits alignment. The user previously confirmed LED animation after a cold boot.

Logs: build/ble-hid-clock-wait-flash.log, build/ble-hid-telemetry.ndjson and
build/ble-advertising.json (ignored local artifacts).
