# Configurable profiles (1.4.0)

See [profiles.md](profiles.md) for the current startup, mapping and persistence
contract. Function (physical matrix bit10) always forces diagnostics. Five slots
retain the defaults below but are editable, including Y. CDC is diagnostic-only;
BLE mode has no COM port. Profiles may enable keyboard as well as gamepad/mouse.
Name/layout changes generate a new BLE identity; saved changes need reset.
Magnetic rotation is mouse-only (the gamepad slider is now neutral). The current
gamepad and mouse byte layouts remain those documented below; a standard 8-byte
keyboard input is report ID3. Values now come from the selected profile.

The following records the 1.3.x defaults and hardware validation history, not
restrictions on the new profile editor. 1.4.0 PCB acceptance is still pending.

## Previous controller prototype modes (1.3.2)

One image contains both the assembly/test firmware and HID profiles. Hold the
desired face button first, press and release RESET, keep the face button held
for two seconds, then release it. Alternatively, hold it while applying power
from a fully unpowered state. Unplugging USB does not reset a battery-powered
board. The firmware samples the first 80 ms of application startup; the longer
hold makes the sequence easy to perform reliably. Selection uses the debounced matrix;
the mode cannot change until reset. Held selectors are suppressed from HID
until their first release, while CDC retains the original raw button values.

| Selector | HID transport | Profile | USB identity |
| --- | --- | --- | --- |
| None | BLE | Gamepad and mouse | CDC CAFE:4011 |
| A | BLE | Gamepad, trackball right stick | CDC CAFE:4011 |
| B | USB | Gamepad and mouse | HID CAFE:4012 |
| X | USB | Gamepad, trackball right stick | HID CAFE:4013 |
| Y | None | Original diagnostic commands and telemetry | CDC CAFE:4011 |

Multiple held selectors use Y > X > B > A. A ghosted matrix chooses Y's
diagnostic mode. USB HID and Y modes do not start the CPU2 BLE transport. BLE
modes keep CDC for monitoring and USB charging; no USB HID reports are sent.
The USB PID differences isolate Windows descriptor caches. BLE gamepad-only
uses a distinct static-random address; both BLE profiles use EW Controller One.

## Windows pairing after a firmware update

Version 1.3.2 changes button semantics and uses HID identity revision 0300.
Remove the old EW Controller One Bluetooth pairing and pair again when the
HID report layout changes. Windows can retain the old gamepad layout and show a
connected device without subscribing to the new input reports. In particular,
the old "4 axis 16 button" entry belongs to the earlier firmware. Version 1.2
has 17 buttons; Windows' legacy joystick API exposes six of its seven axes.
Combo mode also creates a separate HID-compliant mouse device.

BLE combo and A/gamepad-only modes have distinct Bluetooth addresses. On this
prototype/Windows host, keeping the combo bond prevented A from pairing; removing
it allowed A to pair and deliver reports. **When switching between these two BLE
profiles, remove the previous EW Controller One pairing and pair the selected
profile again.** Concurrent saved bonds for both profiles are not supported by
this validated workflow. A distinct address isolates the report-descriptor cache,
but does not by itself provide independent saved bonding state. B and X use USB
directly, with no Bluetooth pairing or COM port. Y provides COM6 on this
development PC. Mode selection is latched until the next reset.

In BLE modes, CDC's `mode` field confirms the selected profile. A working
connection reports `ble_state=3`, `ble_stage=5`, `ble_encrypted=1` and
`ble_subscribed=3` for combo or `1` for gamepad-only. `ble_reports` should
increase. A connected/encrypted link with no subscriptions after a descriptor
update calls for removing the old pairing; connection alone is not proof that
Windows loaded the current HID layout.

## Input mapping

Gamepad report ID 1 is 18 bytes, excluding its USB report-ID prefix. BLE report
values exclude that prefix; the Report Reference descriptor carries the ID.

| Bytes | Field | Mapping |
| --- | --- | --- |
| 0..2 | 17 buttons, Select, Start, five padding bits | Conventional button order below; byte 2 bits 1/2 also carry named Generic Desktop Select/Start |
| 3 | Hat plus four padding bits | 0 north, clockwise through 7 northwest; 8 neutral |
| 4..5 | X | 4095 minus ADC channel 6 (raw analog[1]) |
| 6..7 | Y | 4095 minus ADC channel 5 (raw analog[0]) |
| 8..9 | Rx | Trackball right-stick X in A/X; 2048 in combo modes |
| 10..11 | Ry | Trackball right-stick Y in A/X; 2048 in combo modes |
| 12..13 | Z | Left analog control, 0..4095 |
| 14..15 | Rz | Right analog control, 0..4095 |
| 16..17 | Slider | MT6701 angle divided by four, 0..4095 (wraps each revolution) |

Gamepad buttons 1..17 are A, B, X, Y, left side, right side, left trigger,
right trigger, Select/Back, Start, joystick press, scroll press, D-pad up,
D-pad down, D-pad left, D-pad right, Function. Their physical matrix bits are
1,5,9,13,14,11,7,3,2,6,15,(scroll),0,8,12,4,10. Select and Start also carry the
standard Generic Desktop usages 0x3E and 0x3D. Host/game mappings can still
require configuration; this is HID, not XInput emulation.

The D-pad also retains button entries. Opposite directions cancel on
the hat. HID joystick X/Y use the corrected board orientation, with 2048 as the invalid-input fallback;
there is no stored centre/dead-zone calibration. The seventh axis is a slider;
older Windows APIs limited to six axes may not display it, while HID/DirectInput
clients can enumerate it.

In A/X, optical displacement accumulated over each approximately 10 ms report
interval is multiplied by 32 and clamped to +/-2047 around 2048. With no further
motion, both axes centre after 60 ms. Invalid optical data immediately centres
them. Gains/timing are prototype defaults in ew_hid.c, not calibrated mechanics.

Mouse report ID 2 exists only in combo modes: three buttons, signed 16-bit
relative X/Y and signed 8-bit wheel (six bytes). Left/right trigger buttons are
left/right click; scroll press is middle click. PAW totals produce X/Y deltas;
MT6701 produces 32 wheel steps per revolution. Report retry preserves pending
mouse motion. Optical HID X is raw PAW Y and HID Y is negative raw PAW X,
including the A/X right stick. CDC raw totals and analog values are unchanged.
Disconnect, suspend and sensor-invalid periods discard movement
to prevent a jump on resume. USB alternates gamepad and mouse every 5 ms;
gamepad-only reports every 10 ms. BLE uses a 10 ms report limit.

In normal BLE combo only, left/right side buttons additionally produce
left/right mouse clicks. Function enables gyro mouse control while held. Keep
the controller still with Function released for about 0.65 seconds after
connection to establish gyro bias. Board Z rotation drives mouse X (negative
sign), board X drives mouse Y (positive sign), at 12 pixels per degree. A
0.5 degree/second dead zone rejects small drift. Invalid IMU data and gaps
over 100 ms do not generate catch-up motion. Optical movement remains active.
Gyro and side-button mouse overrides do not apply to USB combo or A/X.

IMU and strain raw measurements remain available through CDC. There is no
universal gyro field in the ordinary Windows gamepad reading; separate HID
sensor usages are not automatically a gamepad gyro integration. The user chose
Function-held gyro mouse instead. See [Windows gamepad input](https://learn.microsoft.com/en-us/windows/uwp/gaming/gamepad-and-vibration)
and [USB HID usage tables](https://www.usb.org/sites/default/files/hut1_21_0.pdf).

Haptic commands retain legacy 10% defaults and accept an optional 1..100% duty.
At startup, after asynchronous peripheral initialization, a one-shot test runs
left for 1 second then right for 1 second at 100%. Missing sensors time out
after 1 second and absent CPU2 after 5 seconds; they do not prevent the test.
Motors otherwise default off; fault, STOP, suspend or disconnect cancels the
remaining test. No game rumble protocol is advertised.
No XInput compatibility, OLED or IR protocol is introduced by this specification.

## Battery

Battery Service now reads/notifies an interpolated resting 1S Li-ion estimate:
3300/3500/3600/3700/3800/3900/4000/4100/4200 mV maps to
0/5/10/25/50/70/85/95/100 percent. Values clamp to 0..100 and update once per
second from valid ADC data. Charging and load can bias this estimate; 2800 mAh
capacity does not by itself establish remaining charge. A missing battery can
correctly produce 0%. Charger current limiting and suspend behavior are unchanged.

## Acceptance checklist

- [ ] None: BLE pairing, gamepad buttons/hat/all axes and mouse clicks/motion/wheel.
- [ ] A: only gamepad enumerates; trackball deflects and returns to centre.
- [ ] B: Windows enumerates USB gamepad and mouse; no BLE advertising.
- [ ] X: only USB gamepad enumerates; trackball centres; no BLE advertising.
- [ ] Y: existing Windows test app connects, all telemetry/calibration/haptic commands work; BLE off.
- [ ] Repeat each selection on cold boot and reset; selectors do not leak into HID before release.
- [ ] Reconnect, suspend/resume and saved BLE bond recovery; no stale mouse movement.
- [ ] Charged battery no longer reports fixed zero; compare voltage with a meter.
- [ ] Check expected behavior with missing sensors and absent CPU2 firmware.

Host tests cover selection, report descriptors and packing, hat directions,
right-stick centring/wrap, battery conversion, USB scheduling/backpressure,
CDC compatibility and the ST BLE packet-header regression. Physical input and
Windows pairing acceptance still require the board. See validation.md for
exact flashed/build hashes and observed results.

Hardware follow-up on 2026-10-22: Windows HID reads verified live gamepad
reports in both BLE profiles and both USB profiles. Combo profiles enumerated
a mouse as well; gamepad-only profiles did not. The user confirmed BLE combo
inputs and A inputs/trackball behavior, plus X trackball deflection/centring.
Y telemetry was confirmed on COM6. Exhaustive per-control, reconnect and
suspend acceptance above is broader than those checks and remains separate.
