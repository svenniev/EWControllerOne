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

## Prototype detailing - 2026-10-22

Implemented the five boot-selected modes from local specification
002_detailing.md. The user confirmed centring trackball behavior, existing
mouse-button mappings, IMU/strain/haptics remaining diagnostic, BOOT0 released,
and permission to pair/re-pair on this PC. BLE modes retain CDC monitoring;
Y disables BLE, and B/X enumerate only USB HID. See modes.md for complete
input mapping, identities, battery estimation and acceptance checklist.

Found the original BLE input defect: user_event cast the TL_EvtPacket_t base
(queue-link header) to an HCI UART packet. ST's callback delivers the full
transport packet, so decoding must start at evtserial.evt. Fixed this with a
small accessor and a regression test against the actual vendor TL declarations.
The host stack could pair independently, explaining successful pairing without
application reports. Runtime confirmation of this correction is still pending.

Final local validation passed: Debug 101040-byte BIN, Release 54574-byte BIN,
seven Python configuration tests and eight CTest suites. Tests cover the existing
sensor/motor/protocol behavior, mode selection and release suppression, battery
curve, both HID layouts, all hat directions, centring and timer wrap, optical
overflow/retry, USB report scheduling/backpressure/disconnect/suspend/GET_REPORT,
the actual ST response-wait implementation and BLE transport packet layout.
Image checks validate strong vectors, CPU1 bounds, TinyUSB ownership, linked
HID descriptor sizes, USB endpoint topology and the SystemInit vector build flag.
Application builds retain -Wall -Wextra -Werror. git diff --check passed.

Final Release SHA-256 (flashed and read-back verified):
`df447fb3393b5369a41ffdd132178e5d57a35839ed8d57c6347765c3ffcece43`.

An earlier 54430-byte candidate, SHA-256
`96fa8553a557acef370657b12929c416ca74929ab78bde01709602fcbf335889`,
was programmed at 0x08000000 on USB1 serial 208D307C3831 (sectors 0..13).
CubeProgrammer reported Download verified successfully and Start operation
achieved successfully. After the DFU jump, neither USB CDC nor a named BLE
advertisement appeared. There is no connected ST-LINK. Windows' cached BLE
device entries do not demonstrate a live connection. No pairing was changed.

Source review then found startup relied on boot-selected vectors, with no
explicit flash VTOR after a ROM jump. The final build enables the generated
SystemInit vector relocation on the STM32_Drivers target and restores CPU1
interrupt ownership before HAL starts. This is a concrete DFU-handoff defect;
the exact on-target stop location cannot be established without a debugger.
The final build also contains the BLE packet-offset correction found after
the first candidate was uploaded. It must replace that candidate.

After the user returned the board to DFU, the final image above was programmed
on USB1 serial 208D307C3831 at 0x08000000 (sectors 0..13). CubeProgrammer reported
Download verified successfully, then Start operation achieved successfully.
Unlike the earlier candidate, this image immediately enumerated TinyUSB CDC
on COM6. INFO returned firmware 1.2.0 and 64 MHz SYSCLK; PING passed. The mode
was ble_combo. Initial telemetry reported valid ADC, IMU, PAW and scroll data,
led_ok=1, no sensor errors, no dropped reports, and both motors off.
A second CDC session passed PING and collected 902 reports over 45.05 seconds.
ADC/IMU/PAW/scroll validity and LED DMA status remained good throughout; sensor
error counters and dropped reports remained zero, with motors [0,0]. Uptime
advanced without a reset. COM6 was closed after testing; no motor commands
were sent.

BLE remained at state 5 (CPU2 unavailable), stage 0, error 0; APP_BLE_Init had
not been reached. An eight-second scan and a separate twenty-second scan found
no controller advertisement; the latter saw six other BLE devices. This does
not establish the exact radio failure. A ROM DFU jump is not a cold reset, and
the ST HW_IPCC_Enable implementation documents that setting C2BOOT again cannot
restart an already-started CPU2 without the bootloader reinitialization protocol.
A cold normal boot is the next diagnostic step. No remote reset/DFU command or
connected ST-LINK is available, and the user is away. No pairing was changed.

Battery telemetry currently reads approximately 0.44 V and maps to 0%; this
does not validate the charged-battery percentage path. Compare the battery
connection and voltage with a meter before accepting that path.

Remaining hardware work: cold boot with BOOT0 released, confirm BLE ready and
advertising, re-pair the changed HID descriptor, read the Battery Service and
verify Windows receives reports. Physical B/X/Y/A selection and input acceptance
also remain unchecked; host tests alone cannot establish them.

Ignored local artifacts: build/detailing-flash.log, build/detailing-start.log,
and build/detailing-first-verified.bin (the earlier flashed candidate).
Final-image evidence: build/detailing-final-flash.log,
build/detailing-final-start.log, build/detailing-final-telemetry.ndjson,
build/detailing-final-advertising.json and build/detailing-final-soak*.json
(plus the raw soak NDJSON).

## HID follow-up and A-mode correction - 2026-10-22

The user confirmed a cold boot restored BLE but initially saw the old
"4 axis 16 button" gamepad without working inputs or a mouse. Before changing
firmware, USB telemetry confirmed 1.2.0 connected and encrypted, stage 5/error 0,
but with no input subscriptions. Windows still enumerated the obsolete
CAFE:4011/revision 0100 Bluetooth identity. Removed that specific pairing using
WinRT and re-paired the live device with fresh service discovery. Windows then
enumerated CAFE:4012/revision 0200, a game controller and a mouse; both report
subscriptions became active. Native HID reads received 19-byte gamepad reports
with changing analog values and a B press. The user confirmed BLE inputs work.
This was Windows descriptor caching, not a remaining combo report-path failure.

On the same 1.2.0 image, guided hold-button/reset/release tests confirmed B
enumerates CAFE:4012 USB gamepad plus mouse, and X enumerates only CAFE:4013 USB
gamepad. Native Windows HID reads succeeded in both. The user confirmed X's
trackball right-stick movement and return to centre. Y diagnostics had already
been confirmed by the user and by reading its mode/INFO/telemetry on COM6.

A correctly selected ble_gamepad, but telemetry showed stage 2/error 0x01 and
no advertising. Its extra hci_le_set_random_address command is unsupported by
the installed CPU2 full stack. Version 1.2.1 uses the host-stack
aci_hal_write_config_data API at CONFIG_DATA_RANDOM_ADDRESS_OFFSET, following
ST's installed v1.24.0 BLE_CableReplacement example. No other firmware behavior
or descriptor layout changed; INFO was bumped to 1.2.1.

Debug 100872-byte and Release 54498-byte images passed both image validators;
all seven Python configuration tests and eight CTest suites passed. Release
SHA-256: `7e1be2d0aa2d66c1208dde229b18e2aabdc75621bd5a5a10a113686391f6dc45`.
Programmed 1.2.1 at 0x08000000 on USB1 serial 208D307C3831, sectors 0..13;
CubeProgrammer reported Download verified successfully. CPU2 firmware was not
reinstalled. The board was left in DFU for the user's normal A-held reset.

After that reset, INFO confirmed 1.2.1; A reached advertising stage 5/error 0
at static-random address C0:80:E1:27:58:33. Initial pairing attempts failed while
the combo profile's Windows bond remained. Removing that bond allowed A to
pair successfully. Windows enumerated CAFE:4013/revision 0200 as a gamepad,
with no mouse collection. Native HID reads received five live 19-byte gamepad
reports. Telemetry confirmed mode ble_gamepad, connected/encrypted, subscription
mask 1, and report count increasing from 3523 to 3668 over 1.45 seconds. A retained
last-error 0x64 (insufficient resources) was observed while reports continued;
the report path already retries without consuming unsent mouse motion. Battery
Service read 0%, consistent with the approximately 0.44 V ADC measurement.

The validated switching workflow removes the previous BLE profile's pairing
before pairing the other. Simultaneous saved Windows bonds for both identities
are not established; modes.md now records this limitation instead of promising
one-time pairing of both profiles. USB modes do not need this workaround.

The user confirmed A controls and trackball-to-stick operation, then reset with
no selector held. Removed the A Windows bond and restored combo pairing.
Final INFO returned 1.2.1; Windows again enumerated both the game controller and
mouse, and native HID reads delivered live gamepad reports. Final telemetry
showed ble_combo, state 3/stage 5, encrypted, subscriptions 3, report count
1106..1205 over one second, valid sensors/LED DMA and no dropped CDC reports.
The last-status field retained 0x0C (command disallowed) from connection setup;
it is a historical status, not a current connection-state flag. Both motors
remained off. COM6 was closed after validation. The board is left paired in
normal BLE gamepad-and-mouse mode.

## Prototype adjustments - 2026-12-06 (firmware 1.3.0)

Implemented local specification 003_prototype_adjustments.md. The user confirmed
that the two physical triggers should swap roles (matrix bits 3/7, not Start at
bit 6), and that the startup motor test should use 100% duty. For IMU integration,
the user chose Function-held gyro mouse in normal BLE combo mode instead of a
separate HID sensor integration. See modes.md for orientation, calibration and
button details, and protocol.md for the optional HAPTIC duty argument.

Both builds and image checks passed: Debug 102744 bytes; Release 55478 bytes.
All seven Python configuration tests and eight CTest suites passed. Updated
coverage exercises physical-axis corrections, conventional button order and
Select/Start bits, trigger/side-button clicks, gyro bias/enable/invalid-data/time
gap handling, HID retry/overflow, all eight fixed LED colours, 100% PWM bounds,
left/right one-shot timing, timer wrap, fault/STOP cancellation, skipped timer
deadlines and optional-duty command validation. Existing CDC protocol tests pass.

Release SHA-256:
`0b259f52444b3268f3c8f8f20bbfdf0d3a8a5e668466371f09725ed713fcc291`.
Programmed at 0x08000000 on USB1 serial 208D307C3831, sectors 0..13, with
CubeProgrammer read-back verification. CPU2 firmware was unchanged. After the
user's normal reset, INFO reported 1.3.0 and telemetry showed BLE combo connected,
encrypted, subscriptions 3, valid ADC/IMU/PAW/scroll data and LED DMA, with zero
sensor error counts and no dropped CDC reports. Removed/re-paired the old Windows
bond to load HID revision 0300. Windows enumerated both gamepad and mouse, and
native HID reads returned live 19-byte gamepad reports.

The user confirmed the fixed LED colours. Neither startup motor visibly spun.
Two subsequent explicit HAPTIC commands at 100%, 1000 ms, were accepted and
telemetry recorded [100,0], [0,100], then [0,0], with fault_n=1 throughout. STOP
also succeeded; the serial connection was closed. The user observed no motor
spin during these commands either. The inactive fault input and software duty
telemetry do not prove MCU pin voltage, driver output or motor correctness.
Electrical motor verification remains open; do not mark the motor test accepted.

Ignored evidence: build/prototype-130-flash.log, prototype-130-first.ndjson,
prototype-130-haptic.ndjson and prototype-130-hid-reports.json under build/.

The user subsequently confirmed that optical mouse directions now work perfectly
and Function-held gyro aiming works well. They reported the joystick still had
the previous direction problem; clarification of the testing surface is pending.
HID reads show the corrected X/Y fields, while CDC intentionally still exposes
physical ADC channel order. A further telemetry capture was not attempted after
COM6 was found occupied by the user's test app; its connection was left alone.

The user clarified that Windows gamepad vertical motion was correct but horizontal
motion was inverted; the original description had come from a misconfigured
diagnostic app. Version 1.3.1 therefore also inverts HID joystick X. Final left
stick mapping is X=4095-raw ADC[1], Y=4095-raw ADC[0]. Raw CDC channel order is
unchanged. Added haptic_ccr and haptic_pins diagnostic arrays to inspect the timer
compare values and GPIO pad input readback during motor commands.

1.3.1 passed Debug (102932 bytes), Release (55606 bytes), all seven configuration
tests, eight CTest suites and both image checks. Release SHA-256:
`3ee12997a346643daf7648ede830b975ecba92d0ee45414b981352d767a5166a`.
Flashed on the same USB1/serial at 0x08000000; download verified successfully.
HID descriptor revision remains 0300 because only values/diagnostics changed.

The user confirmed joystick directions correct in Windows after 1.3.1. Motor
pin readback exposed an existing polarity error: idle duty/CCR [0,0] produced
pad levels [1,1], left 100% produced [0,1], and right 100% produced [1,0]. This
contradicted the previous hardware.md assumption about complementary outputs.
Changed TIM1 OCN polarity to HIGH for both channels in generated main.c and
CubeMX.ioc, and updated the regeneration check. Only the CHxN outputs are
enabled in this application; polarity is now based on measured pad behaviour.

Final firmware 1.3.2 passed both image checks/builds (Debug 102932 bytes,
Release 55606 bytes), seven configuration tests and eight CTest suites.
Release SHA-256:
`f7a692adb0d3ea21be513b0773d6de649d8cd2fab44f60c29746bb45bae0f703`.
Flashed on USB1 serial 208D307C3831 at 0x08000000 with successful read-back
verification. Normal boot INFO confirmed 1.3.2, BLE state 3, encrypted,
subscriptions 3. Idle motor CCR and pads were both [0,0]. Explicit one-second
100% left/right tests verified duty/CCR/pad combinations:

| Duty L/R | CCR L/R | Pad L/R | fault_n |
| --- | --- | --- | --- |
| 0/0 | 0/0 | 0/0 | 1 |
| 100/0 | 3200/0 | 1/0 | 1 |
| 0/100 | 0/3200 | 0/1 | 1 |

STOP and timeout returned both outputs low; COM6 was closed afterward. The user
still observed neither motor spinning. The firmware-to-pad behaviour is now
verified, but physical motor operation remains unaccepted. Next electrical
checks are driver VM/nSLEEP, wiring/other bridge input levels, bridge outputs
and actual motor type. nFAULT high alone is insufficient: the
[DRV8833 datasheet](https://www.ti.com/lit/ds/symlink/drv8833.pdf) lists no fault
report for VM undervoltage and requires nSLEEP high for operation.
Final evidence: build/prototype-132-flash.log, prototype-132-startup.ndjson and
prototype-132-motor-pins.ndjson. No CPU2 firmware change was needed.

## Second prototype upload (2026-12-08)

Second PCB detected as USB1 DFU serial 208F30793831 (STM32WB5x, 1 MiB).
Revalidated Debug and Release builds/image checks without source changes.
Uploaded the same Release 1.3.2 image (55606 bytes, SHA-256
`f7a692adb0d3ea21be513b0773d6de649d8cd2fab44f60c29746bb45bae0f703`)
at 0x08000000; CubeProgrammer reported successful download verification.
Evidence: build/prototype2-132-flash.log.

Initial CPU2 device info showed FUS 1.2.0 and no wireless stack. The pinned
FUS 2.2.0 image was transferred through the FUS upgrade command, but the
programmer lost USB during the update reset and reported command failure.
Awaiting physical DFU re-entry to verify FUS version before proceeding with
BLE stack 1.24.0 installation. Radio setup and normal-boot acceptance on this
PCB are not yet complete. Evidence: build/prototype2-fus-upgrade.log.

Local ignored evidence: build/hid-refine-*.ndjson, build/hid-refine-*.json,
build/hid-refine-121-flash.log. No motor commands were issued.


## Profiles firmware 1.4.0 (2026-12-10; no hardware attached)

Implemented spec 004 and the user's confirmed interpretations: actual Function
matrix bit10 provides permanent recovery, the five factory slots retain their
previous defaults including Y diagnostics, gyro aiming is mouse output and
four directional flick actions provide initial gesture support.

Five profile slots and separate hardware calibration serialize to 832 words /
3328 bytes. The linker reserves 32 KiB at 0x08078000 for two 16 KiB banks; CPU1
code ends below that address. Explicit transactional SAVE validates schema/ranges
and CRC, writes the inactive bank and commits last. Boot falls back to the last
valid bank or defaults. No automatic save or hardware upload was performed.

Validation completed:

- Eight Python configuration/regeneration checks passed.
- Nine CTest suites passed, including existing motor/sensor/HID/transport tests.
- New storage tests inject loss at each erase/program/commit boundary, including
  torn doublewords; verify fallback, corruption detection, no-op save, CRC and
  range rejection, staging cancellation and unchanged live state before reboot.
- New input tests cover all seven descriptor subsets, keyboard held/chord and
  rollover reports, delayed delivery/release, 24 Hz pulse-density arrows,
  relative/easing/legacy ball modes, pressure actions, gyro without optical
  hardware, flick dwell/rearm, recovery and profile identity stability.
- CDC tests exercise GET/SET/VALIDATE/SAVE, bad CRC/fields, export views, reconnect
  and explicit persistence. USB tests also exercise keyboard-only transport.
- Debug/Release image checks verify load range, vectors, TinyUSB ownership and
  all three linked HID report descriptors. git diff --check passed.

| Build | Binary bytes | SHA-256 |
| --- | ---: | --- |
| Debug | 119632 | `dbdac01fca9492dce47cf6d73d1ab6e2a3b3c7594ab28d5d6d29419f8316d722` |
| Release | 63862 | `c7a816b8040f8e04ab67e86edf6897ff6302a4bc2eb50664e82fe000969c6783` |

RAM1 usage is 25568 bytes; shared RAM is 2662 bytes Debug / 2664 bytes Release.
The local Visual Studio post-build helper prints a missing pwsh.exe message;
compilation, CTest and firmware image checks nevertheless complete successfully.
No dependencies were updated. The generated peripheral configuration did not
change; the NMI settings-ECC hook is inside a USER CODE region.

Remaining physical acceptance is enumerated in bringup.md. In particular,
actual flash/ECC recovery, charging-only USB enumeration, BLE identity/bond
switching, keyboard delivery and gesture mechanics cannot be established by
host tests. The earlier PCB motor fault and second-board CPU2 installation
status remain unchanged. The desktop editor itself is outside this firmware
repository; its implementation handoff is docs/specs/DesktopAppUpdatedProtocol.md
(local ignored requirements directory), with canonical tracked schema in
[profiles.md](profiles.md).


## Profiles 1.4.0 hardware validation (2026-12-10)

Second PCB DFU serial 208F30793831: FUS 2.2.0 and BLE full stack 1.24.0
confirmed, followed by CPU1 image-page download with read-back verification.
The final pairing-key candidate uploaded on USB1 is Release 65158 bytes,
SHA-256 `2e1c98353a550918939d276d46940abeb9959fb361676835ac3e14cdb964a388`.
Debug is 121680 bytes, SHA-256
`8906c3f115a8a255507ca4089789322bb280f094b54ecdd351dd2c33c443fb4b`.
Both builds and firmware image checks pass; eight Python checks and nine CTest
suites pass, including old-bank migration, key-record corruption, no-op key
provisioning and all interrupted-save boundaries. git diff --check passes.
Flash evidence: build/profiles-140-keys-flash.log (ignored local artifact).

Hardware results before the key update:

- Function recovery enumerates on COM5; INFO reports 1.4.0.
- Exact 832-word export/CRC survives explicit SAVE, reset and image-page reflash.
  Bad fields and CRC are rejected; identical SAVE keeps the same generation.
- Temporary B profile activates USB gamepad, mouse and keyboard together.
  Raw Input records joystick X 194..3792, Y 756..3959, joystick click, optical
  movement and wheel. F13 follows held A; Shift+F14 pulses last 102..104 ms
  against a configured 100 ms. User confirms the custom blue D-pad LED.
- Diagnostic exercise observes matrix mask 0x7fff (remaining joystick click
  subsequently recorded through HID), auxiliary analog changes, IMU and optical
  motion, with zero sensor errors and dropped reports. Scroll press is pending.
- Initial zero-interface USB in BLE mode caused Windows Code 28. A vendor status
  HID fixes enumeration without creating USB gamepad/mouse/keyboard or CDC.
- The custom BLE name EW BLE Profile Test advertises; direct GATT connection and
  PnP read work. Pairing failed with shared default stack identity roots. The
  uploaded candidate supplies private per-board roots and per-profile derived
  keys; its pairing result is still pending hardware reset and provisioning.
- User confirms LEDs and attributes nonspinning motors to a hardware fault.
  Pressure calibration, physical flick recognition and electrical power-loss/ECC
  recovery remain unverified. Temporary test profiles must be restored before
  completing acceptance.


Pairing-key hardware follow-up: Function recovery generated RNG keys successfully;
explicit SAVE migrated generation 2 to 3 with identical profile payload/CRC.
After reset, EW BLE Profile Test paired successfully and returned PnP value
02feca27400004. Windows reports healthy game controller, mouse and keyboard
interfaces. USB status HID reports connected BLE state 3, with no COM interface.
The first prototype's existing Windows pairing was retained. Evidence:
build/profiles-140-provision.json, profiles-140-ble-pair-keys.log and
profiles-140-ble-pnp.json. Private keys are not included in those logs.


BLE Raw Input exercise received 19,975 events from the test controller's three
HID collections: 11,771 gamepad, 8,162 mouse and 42 keyboard events. Joystick
ranges were X 165..4071 and Y 14..4025, with joystick click. Mouse movement and
18 wheel events arrived. Held F13 down/up spans 1.686 s; Shift+F14 down/up spans
69..70 ms at the Windows observer (firmware duration configured 100 ms; BLE
queueing/host scheduling can alter observed spacing). No stuck keys remained.
This capture did not contain trigger, scroll-press or Function transitions;
those controls are being checked separately. Evidence:
build/profiles-140-raw-ble.json and profiles-140-ble-input-summary.json.


Focused BLE follow-up records left/right mouse down/up and Function (gamepad
button17) with 129 mouse-motion events during the tilt exercise. Scroll press
still did not register middle click. Cold power-cycle then reconnected without
pairing and resumed 19-byte gamepad reports; USB status showed BLE state 3.
Evidence: build/profiles-140-raw-ble-buttons.json, profiles-140-cold-status.json,
profiles-140-cold-hid.json. Thus the provisioned keys survive cold boot and the
bond remains usable, rather than only supporting an initial connection.


Scroll-press limitation resolved: user confirms the separate PC13 switch is not
accessible or fitted. Raw diagnostics recorded 3,060 samples at inactive high,
zero pressed samples; strain ranged 4080..4093. Middle click is therefore not
physically accepted, rather than a demonstrated HID failure. Original 832-word
profiles were restored by explicit SAVE (generation 4), keeping private keys.


### Final delivered state

The restored default EW Controller One identity (F1:5A:8E:38:F1:31) paired and
returned PnP 02feca23400004. Windows reports healthy gamepad/mouse and USB status
interfaces; live gamepad reports were read. The temporary EW BLE Profile Test
Windows pairing was removed; the first prototype's pairing was not altered.
After a final Function reset, LIVE and SAVED both exactly match all 832 original
backup words: generation 4, CRC 4163089869, restart_required false, keys ready
and persisted. COM5 is closed by the test scripts and ready for the desktop app.
Evidence: build/profiles-140-default-pair.log, profiles-140-default-hid.json,
profiles-140-default-pnp.json and profiles-140-verify-restored.json.

Hardware acceptance is partial by design: combined USB/BLE HID and cold bond
recovery are tested; all seven class subsets are covered by host descriptor
checks but not individually exercised on this PCB. Pressure calibration and
all flick gesture mechanics remain for later tuning. The PC13 switch is not
accessible/fitted, motors have the user-reported hardware fault, and electrical
brownout/ECC recovery is not inferred from host fault-injection tests. No further
firmware upload is pending. Debug/Release and host tests passed for the flashed
image; subsequent changes were test evidence and documentation only.


## Sleep/display/battery/IR firmware 1.5.0 (2026-12-12)

Implemented spec005 with confirmed choices: battery-only sleep; GME modules as
SSD1306-compatible 128x64/128x32 presets; default motor cap50%; charging gauge
red/orange/yellow/green, filling Y-X-B-A. New global settings use schema2,
992 words/3968 bytes. Schema1 migrates in RAM with exact legacy field/key
preservation; explicit SAVE commits the new schema without automatic flash writes.

Validation: nine Python configuration/regeneration checks and ten CTest suites
pass. Tests include every interrupted-save boundary through the larger payload,
schema1 migration with/without private keys, invalid new fields, motor startup
pulse/gap timing and cap, inactivity noise/wraparound, battery indication,
OLED framebuffer, Samsung/NEC/raw IR packet construction, and existing sensor,
USB/BLE transport, mapping and command coverage. Both image checks now verify
all wake and IR IRQ vectors in addition to USB/CPU2 vectors and HID descriptors.
The existing optional Visual Studio pwsh post-build warning remains nonfatal.

| Build | Bytes | SHA-256 |
| --- | ---: | --- |
| Debug | 134812 | `417c1393bf1e57bdc480d1f55782f592972bdf2a179dbe96ecc27df4e443bc7b` |
| Release | 72970 | `c367198236a9fe8ee964a352586183c192625d7c876e1f307f0c978fb0444e49` |

Release RAM1 usage29640 bytes; shared RAM2664 bytes. CPU1 image fits below the
480KiB linker limit and preserves the 32KiB settings allocation. USB1 serial
208F30793831 received the Release image and passed read-back verification.
Only image sectors0..17 were erased. Public settings banks were backed up
without reading private keys; the newest valid header/payload is schema1,
generation4. Evidence: build/sleep-pre-bank*.bin, sleep-original-settings.json,
sleep-150-final-flash.log (ignored local artifacts). No CPU2 update was needed.

A review caught stale TinyUSB mounted state as an unsuitable battery-only sleep
guard; the final image uses physical BQ24075 PGOOD for USB presence. Actual
startup/migration, battery sleep/wake, OLED and IR acceptance await the user
returning the board from DFU. The device was last observed in DFU, not running
the application; do not infer those hardware results from flash verification.
Desktop handoff: docs/specs/DesktopAppDisplayAndBattery.md (ignored spec folder),
with tracked reference docs/power.md. git diff --check passes.

## 1.5.5 charging, display and countdown (2026-12-13)

Debug (139920 bytes) and Release (75970 bytes) passed image checks, including
the two USB power descriptors. Release SHA-256
`b1a0f5462b2ee5cad620f6d140e3d49c5e7d43a25132487037047c01e7c5b052`.
Ten Python checks and ten CTest suites passed. Tests include charge-only
attach, suspend/resume, stale mount, threshold colors, battery window rollover,
countdown repeat, cancellation and tick wrap, HID consumption, both portrait
widths, blink and arc changes, and wake/alarm pulse timing and cancellation.
MSBuild reported missing pwsh.exe on a post-build helper. It continued and
all test executables ran.

Programmed CPU1 sectors 0..18 on USB1 serial 208D307C3831, read-back verified.
Compared 3992 bytes at each settings bank before and after the update. Both
records match. The newer record has generation 5, CRC 521754900 and a 128x32
SSD1306 configuration at 0x3C. No SAVE, key reads or CPU2 update. Local evidence
in build/155-208D307C3831-flash.log, build/155-{pre,post}-{0,1}.bin and
build/155-hid.json. Normal USB-only boot was stable with the battery removed,
and the user confirmed upright display orientation. Five consecutive status
packets were 04 01 05 05 00 03 00 01 03 (1.5.5, default slot, BLE connected,
fault inactive). Zero battery level without a cell is not a calibration test.
A follow-up capture (build/155-hid-followup.json) returned five identical
reports with battery level 25%, fault inactive and BLE connected. USB status
does not measure battery current or expose the CHG pin. The user confirmed
the charging indicators after a battery-powered BLE start and USB insertion,
and the 15-second Function+Up timer with its five-pulse alarm.

The 1.5.0 code left EN1 and EN2 low even after enumeration, sharing USB100
between system and charging. It also enabled the OLED before USB initialization
and raised gauge brightness above the default profile. These are plausible
contributors to brownout. No rail waveform was captured and the previous fault
was not reproduced under instrumentation. Firmware now captures RCC reset flags
before ST startup and clears them after ST uses them. BOR includes cold start.
See [bringup.md](bringup.md) for physical checks. PC6 was confirmed free.
The existing nSLEEP HIGH jumper still bypasses GPIO control on this board.

## 1.5.6 battery inactivity fix (2026-12-13)

An earlier 45 s capture (build/detailing-final-soak.ndjson, 901 reports) had
no pressed matrix buttons and peak absolute gyro 122 counts. Wheel position
varied from 13765 to 14021. Replaying the old 64-count reference update on
those samples alone yields 199 resets, with at most 2.1 s between them. This
demonstrates a plausible failure mechanism, not a trace of the reported failure.

The 90 s host regression exercises wheel jitter, continuously changing optical
totals and pressure, held stick deflection, accelerometer changes, gyro spikes
and 32-bit tick rollover. Separate cases cover each gyro axis, duplicate and
invalid samples, held buttons, USB power, disabled sleep, IR, countdown and
alarm gaps. Ten Python checks and ten CTest suites passed. Debug 139668 bytes
and Release 75770 bytes passed linked image checks. Release SHA-256
`9e0f4d3fab85a565e1433e1e1ebf9a5531bae8e408eb36d5b33aadc6c01e097a`.

USB1 serial 208D307C3831, sectors 0..18 only, read-back verified. Both public
3992-byte records matched before and after flashing, generations 5 and 4,
timeout 90 seconds. No settings writes or radio firmware changes.
Local evidence in build/156-208D307C3831-flash.log and build/156-*.bin.

The user confirmed normal battery sleep and wake on prototype #1. Windows
observed the paired controller disconnect and reconnect seven seconds later
(build/156-ble-monitor.log). Monitoring began after startup, so the trace
confirms the transition but does not independently measure the full timeout.

## 1.5.7 dedicated charger detection (2026-12-13, prototype #2)

Ten Python checks and ten host suites passed. Charger coverage includes all
primary, proprietary and secondary flag combinations, millisecond deadlines
across tick wrap, timeout, detach, late host connection, suspend and resume.
The optional pwsh.exe post-build helper was unavailable. CTest ran all suites.
Debug (140568 bytes) and Release (76278 bytes) passed linked image checks.
Release SHA-256
`813ce4810f4fcfe2f94fb88f46a81d3751aea78f82358a11f9d87f09cf2fa35e`.

USB1 serial 208F30793831, CPU1 sectors 0..18 only. CubeProgrammer verified
the download. Both public 3992-byte records matched before and after flashing.
No CPU2 or settings writes. COM5 confirmed 1.5.7 with schema 2, generation 5,
CRC 1567862383, keys ready and persisted. The saved OLED option is disabled.
With battery attached and PC configured, bq = [1,0,0,0,0], USB500 selected
and CHG asserted. IMU, PAW, scroll and LED DMA reported valid. Evidence in
build/157-208F30793831-flash.log, build/157-{pre,post}-*.bin, build/157-baseline.json.

On battery in Function recovery the user moved USB to the original wall
charger and observed a cyan Function LED. After reconnecting to COM5 without
a reset, the last supply duration was 37694 ms. All 100 reports in
build/157-wall.json showed last_bq = [0,1,0,0,0] and live bq = [1,0,0,0,0].
This confirms ILIM and active CHG on the wall charger immediately before
removal, then USB500 and active CHG back on the PC. Battery estimate 3988 mV,
83 percent. Actual battery current, thermal throttling and time to full were
not measured.

After normal reset Windows received five consecutive status HID reports
`04 01 05 07 00 03 54 01 03` (build/157-hid.json). Firmware 1.5.7, slot 0,
gamepad and mouse, 84 percent estimated, motor fault inactive, BLE connected.

## 1.5.7 deployment on prototype #1 (2026-12-13)

USB1 serial 208D307C3831 received the same 76278-byte Release image as
prototype #2. The SHA-256 matched and both linked image checks passed.
CubeProgrammer verified CPU1 sectors 0..18. Both 3992-byte public records
matched their backups (generations 5 and 4). No settings or CPU2 writes.
USB HID reported 1.5.7 after the direct DFU jump, but BLE timed out at
state 5. Evidence in build/157-208D307C3831-flash.log, build/157-p1-*.bin
and build/157-p1-hid*.json.

After a normal hardware reset five status reports showed 04 01 05 07 00 03
00 01 03 (build/157-p1-hid-reset.json), confirming BLE connected on the
default gamepad and mouse slot. The battery estimate was 0%. Cell presence
and charging current were not verified.

## 1.6.0 joystick keyboard modes (2026-12-14)

Debug (140336 bytes) and Release (76322 bytes) passed linked image checks.
Release SHA-256
`e511b99ea419d10c5d7387877ad0632a51106ec709e52b1cf9c3e718aa3d7900`.
All ten Python checks and ten host suites passed. MSBuild reported a missing
pwsh.exe helper during the first build. All test executables ran.

The shared USB/BLE report tests cover the four WASD directions, diagonals,
release, invalid ADC, strict thresholds, concurrent gamepad axes and disabled
Keyboard. Simulated 1 ms ticks verify full and half deflections on independent
axes with 20 ms taps and timestamp wrap for both layouts. The USB scheduler
test checks W+D and release in a keyboard-only slot. CDC tests check the
1.6.0 response, B-slot read-back [7,4,512], invalid mode 5 at word 354,
explicit SAVE and reload of both new values using simulated flash. These
tests do not establish timing or delivery on physical USB or BLE hosts.

### Prototype #2 deployment (2026-12-14)

USB1 serial 208F30793831 received the 1.6.0 Release image above after
SHA-256 and linked image verification. CubeProgrammer verified CPU1 sectors
0..18. Both 3992-byte public settings records matched their backups
(generations 5 and 4). No settings or radio firmware writes. Evidence in
build/160-208F30793831-flash.log and build/160-p2-{pre,post}-*.bin.

After normal reset, five USB status reports returned 04 01 06 00 00 03 00 01 03
(build/160-p2-hid.json). Firmware 1.6.0 was running with BLE connected in
slot 0, gamepad and mouse enabled. No WASD mapping was activated or tested.
