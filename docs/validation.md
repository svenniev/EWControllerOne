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
