> Firmware 1.6.0 retains JSON framing v1 and settings schema 2 (992 words).
> [Joystick keyboard modes](profiles.md#profile-words-relative-to-profile-base)
> 3 and 4 require firmware 1.6.0 or later. Check the version in `INFO` before saving.
> See [power.md](power.md) for added fields, motor intensity scaling and the
> larger diagnostic receive buffer. Legacy report fields remain available.

# Firmware 1.4.0 protocol update

The existing diagnostic protocol below remains v1. INFO reports firmware 1.4.0,
settings_schema=1, profile_slots=5 and calibration_persistent=true (capability).
The complete SETTINGS command contract, import/export schema, CRC, errors and
save/recovery semantics are in [profiles.md](profiles.md). Existing TARE/CAL
remain immediate RAM operations; CAPTURE_STRAIN stages them for an explicit SAVE.
Raw ADC/matrix/IMU/PAW telemetry remains unchanged. CDC is exposed only in
diagnostic mode: hold Function during startup, or select a diagnostic slot
(default Y). BLE operation no longer exposes CDC. Saved configuration activates
only after a reset, and settings writes are restricted to CPU2-off diagnostics.

The following describes the compatible legacy diagnostic command/telemetry
contract. Historical claims of no persistent storage are superseded above.

# Controller One diagnostic protocol v1

BLE HID runs alongside this USB protocol. Additive `ble_*` telemetry fields
and HID mappings are documented in [BLE bring-up](ble.md).

## Transport and session

One TinyUSB CDC ACM interface on full-speed USB; Windows inbox `usbser` driver.
Development VID:PID `CAFE:4011`, product "Controller One Bring-up", manufacturer
"EIKONAL.WORKS", serial = three STM32 UID words as 24 uppercase hexadecimal
digits. These IDs are development placeholders; obtain assigned IDs before
distribution. VID/PID are overridable build definitions `EW_USB_VID/EW_USB_PID`.

Open COM using 115200 baud, 8 data bits, no parity, 1 stop bit, no hardware or
software flow control. Assert DTR. Firmware ignores baud for USB throughput.
Keep DTR asserted for the session; deassertion stops motors and clears queued
application frames/partial commands. A USB packet already in flight may still
arrive, so clear the host input/parser on reconnect. Suspend and unmount stop
motors too. A changed COM number is possible; prefer reconnect by USB serial.

Host writes ASCII command lines, device writes UTF-8/ASCII JSON objects, one
per LF. USB packet boundaries have no relation to line boundaries. Commands
accept LF or CRLF; CR anywhere else is invalid. Allow leading/trailing/repeated
spaces, but no tabs or control bytes. Maximum command text length is 95 bytes
excluding CRLF. Invalid/overlong lines are discarded through LF and generate
one `line_invalid` reply. Empty lines generate `syntax`. Device output fits in
1535 bytes including LF; the host should allow 2048 bytes per line and discard
through LF on overflow. Reject malformed JSON without losing later valid lines.

On connect: clear buffers, assert DTR, send `1 INFO`, verify board and `v=1`,
then `2 REPORT 50`. Do not enable actuators before a successful handshake.
Maintain one outstanding request. IDs are decimal uint32 (0..4294967295), echoed
without deduplication; host should use nonzero monotonically incrementing IDs.
Match both message type and id; reports are unsolicited. Use a 1 s reply timeout.
On timeout, report the outcome as unknown. Do not automatically retry HAPTIC,
TARE or CAL, since the action may already have executed. PING/INFO/REPORT/STOP
can be retried with a fresh id. Send STOP before a normal disconnect.

Default reporting interval is 50 ms, configurable to 20..1000 ms, or 0 to stop.
Settings persist across COM reopen but reset on MCU reboot; always set the
interval during handshake. Sampling continues when reports or COM are off.
Telemetry can be dropped under output backpressure; replies and reports never
interleave within a line. Faults/unavailable sensors do not suppress reports.

## Commands

| Command after `<id> ` | Response / effect |
| --- | --- |
| `PING` | Generic success reply |
| `INFO` | `info` object described below |
| `REPORT <ms>` | Set 0 or 20..1000 ms, generic reply |
| `HAPTIC L <ms>` | Left PB14, fixed 10%, duration 1..2000 ms |
| `HAPTIC R <ms>` | Right PB13, fixed 10%, duration 1..2000 ms |
| `HAPTIC L <ms> <percent>` / `HAPTIC R <ms> <percent>` | Explicit 1..100% duty, duration 1..2000 ms; same connection/fault checks |
| `STOP` | Stop both motors immediately when command is processed |
| `STRAIN TARE` | Use current 32-sample mean as zero, clear previous scale |
| `STRAIN CAL <known_mN>` | Known force 1..100000 mN; derive signed scale from tare |

Tokens are case-sensitive. Numeric arguments are unsigned decimal digits only:
no signs, decimal points, exponent syntax or hexadecimal. Extra tokens fail.
Repeated HAPTIC on one side restarts its deadline; other side remains independent.
HAPTIC may fail when disconnected, suspended, faulted, timer unavailable or
duration invalid. No command exposes arbitrary PWM, charger current, memory,
raw register writes, bootloader entry or persistent flash writes.

Examples (every displayed line ends in LF):

```text
10 PING
11 HAPTIC L 250
12 STRAIN TARE
13 STRAIN CAL 1000
```

```json
{"type":"reply","v":1,"id":10,"ok":true,"result":"ok"}
{"type":"reply","v":1,"id":11,"ok":true,"result":"ok"}
```

Generic failure has `ok:false` and one of these `result` strings:

| Result | Meaning |
| --- | --- |
| `line_invalid` | Non-ASCII/control byte, misplaced CR or overlength; id=0 |
| `syntax` | Missing id/verb, invalid/overflowing id, or excessive tokens; id=0 |
| `command_or_range` | Unknown verb/shape, malformed argument or REPORT range; valid id echoed |
| `motor_unavailable_or_range` | HAPTIC parsed but unavailable or duration outside 1..2000 |
| `calibration_unavailable` | Invalid ADC/window/tare/span/rails or force outside 1..100000 |

INFO example:

```json
{"type":"info","v":1,"id":1,"ok":true,"firmware":"1.0.0","board":"EWControllerOne","report_ms":50,"sysclk_hz":64000000,"calibration_persistent":false}
```

## Report schema

Reports contain all fields below. JSON booleans are used for `ok` and
`calibration_persistent`; diagnostic flags in reports are numeric **0 or 1**.
All other report numbers are integers. Unknown additional fields must be ignored
within v1; unknown protocol versions must disable actuation.

| Field | Type / meaning |
| --- | --- |
| `type`, `v` | `"report"`, `1` |
| `seq` | uint32, increments for each generated report, wraps; reset on MCU boot |
| `ms` | uint32 uptime milliseconds at start of loop, wraps after ~49.7 days |
| `dropped` | uint32 reports skipped because an application frame was pending; not a USB packet-loss counter |
| `buttons` | uint16 pressed mask, bit=row*4+column |
| `matrix_ghost` | 0/1, ambiguous rectangle in raw scan |
| `adc_valid` | 0/1, latest entire ADC acquisition succeeded |
| `battery_raw` | uint12 raw battery-divider conversion |
| `battery_mv` | uint16 mean battery millivolts over the last ~15 s |
| `vdda_mv` | uint16 VREFINT-derived ADC reference millivolts |
| `bq` | Five 0/1 values: `[EN1, EN2, nCE, PGOOD_n, CHG_n]` |
| `last_bq` | Last sampled `bq` before the previous PGOOD loss. EN1/EN2 = 0/1 indicates ILIM. |
| `last_supply_ms` | Duration of the previous attachment in ms. Zero before the first detach. History is RAM-only and resets on reboot. |
| `imu_valid` | 0/1, initialized IMU and latest sample healthy |
| `imu_id` | uint8 WHO_AM_I; expected decimal 103 (0x67) |
| `imu_address` | uint8 7-bit detected address: decimal 104 or 105 (0x68/0x69) |
| `imu_errors` | uint32 failed IMU transactions/identification/staleness events |
| `imu_int` | `[INT1, INT2]` raw pin levels sampled before data-ready clear |
| `accel` | Three int16 raw `[x,y,z]`; divide by 16384 for g |
| `gyro` | Three int16 raw `[x,y,z]`; divide by 131.072 for degrees/s |
| `temp_raw` | int16; degrees C = 25 + raw/128 |
| `led_ok` | 0/1, last LED DMA start status, not physical light detection |
| `analog` | Four uint12 raw `[joystick_x, joystick_y, left_analog, right_analog]` |
| `haptic` | Two uint8 current commanded duties percent `[left,right]` (0 or 10) |
| `fault_n` | DRV8833 raw active-low fault level |
| `scroll_valid` | 0/1, latest MT6701 read succeeded |
| `scroll_angle` | uint14; degrees = raw*360/16384, wraps |
| `scroll_push_n` | Raw PC13 level, active low |
| `scroll_pressed` | Debounced 0/1, pressed=1 |
| `scroll_errors` | uint32 failed scroll transactions |
| `strain_raw` | uint12, 32-sample rolling mean (partial mean before ready) |
| `strain_ready` | 0/1, 32 consecutive successful ADC acquisitions collected |
| `strain_tared` | 0/1, a successful RAM tare exists |
| `strain_calibrated` | 0/1, a successful RAM force calibration exists |
| `strain_zero` | int32 tare ADC count |
| `strain_scale_un` | int32 signed micro-newtons per ADC count |
| `strain_mn` | int32 force mN, integer truncation toward zero; 0 before calibration |
| `paw_enabled` | 0/1, compile-time optical driver enable; currently 1 for the assembled PCB |
| `paw_valid` | 0/1, PAW ID verified for the latest read sequence; 0 while disabled |
| `paw_id` | Two uint8 IDs, expected `[48, 208..223]` |
| `paw_motion_n` | Raw PB0 active-low motion signal |
| `paw_status` | uint8 raw status; family-derived bit7 motion, bits4/3 Y/X overflow |
| `paw_quality` | uint8 image quality; no universal pass/fail threshold |
| `paw_delta` | Two int8 values from the most recent ~5 ms sample; not accumulated per report |
| `paw_total` | Two uint32 modulo counters accumulating signed X/Y motion since boot |
| `paw_errors` | uint32 ID verification failures |
| `paw_overflows` | uint32 samples with either overflow flag; underlying motion may have been lost |

Invalid sensor values retain their last numeric data (or boot zero). Display
invalid/stale instead of treating retained values as current. Battery uses `battery_valid` in 1.5.5. Analog
and strain require `adc_valid`; calibrated force additionally requires
`strain_ready && strain_calibrated`. GPIO status remains independently useful.
Report snapshots combine sensors sampled at different moments in the loop.

Compute trackball travel from differences of `paw_total`, not by adding
`paw_delta`. For each axis, `d=(new-old) mod 2^32`; if `d>=2^31`, subtract 2^32.
This supports negative travel and dropped reports. Reset the baseline on
reconnect, detected MCU reboot, or recovery from `paw_valid=0`. Uptime and seq
can wrap, so use modulo arithmetic and host arrival times for freshness.

## Calibration procedure

Allow the bridge to settle, wait for `adc_valid && strain_ready`, remove load,
send TARE, and wait for its successful reply. Tare invalidates the old scale.
Apply a known force, wait for at least one full window (~320 ms), then send CAL
with force in mN. For a known mass in grams the app may calculate
`round(grams * 9.80665)` mN, showing the assumed standard gravity to the user.
Require a new full window after ADC failure. The firmware rejects rail means
and spans smaller than eight counts. Calibration works with increasing or
decreasing raw counts. Display both raw and force so noise/rail problems remain
visible. All calibration is lost at reset; the host may save a record but v1
has no command to restore arbitrary coefficients.

## Prototype modes (firmware 1.2.0)

Hold Y at reset for the original diagnostic mode. BLE modes also expose the
same CDC transport; B/X USB HID modes do not expose CDC. Existing commands,
units, fields and protocol version remain unchanged. INFO reports firmware
1.3.2. Additional report fields are `mode` (ble_combo, ble_gamepad, usb_combo,
usb_gamepad, diagnostic) and `battery_percent` (0..100 voltage estimate; valid
only with adc_valid). BLE status fields remain as documented in ble.md.

Firmware 1.3.0 performs an automatic left/right startup motor test (100%, one
second each). It does not need CDC DTR. STOP cancels both active and pending
startup pulses. A valid explicit motor command cancels the startup sequence
before taking control. Existing four-token HAPTIC commands retain 10% duty.

In 1.3.1, additive `haptic_ccr` and `haptic_pins` arrays report left/right
TIM1 compare registers and GPIO input-level readback on PB14/PB13. At 100% duty
CCR should be 3200 and the pad should read high; at intermediate PWM duties the
pin field is only an instantaneous sample. Pin readback does not establish
driver output voltage, current, or motor function.
