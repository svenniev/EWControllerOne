# PCB acceptance checklist

Software build and simulated tests do not validate the PCB. Record board serial,
firmware hash, instruments, actual results and date for each step below.

First flash on 2026-10-14 passed DFU write/readback verification and CDC
INFO/PING/20 Hz telemetry on COM6. The user has since fitted PAW3205 and the
firmware now enables it. After replacing the original sensor (VDDA measured
0.4 V), the user reports live quality changes and adaptive illumination.
Optical alignment and motion acceptance below remain to be completed.
See `validation.md` for the exact image and observations.
On 2026-10-14 the user confirmed buttons, accelerometer, scrollwheel and all
analog inputs work in the test app. Battery and motors are not fitted; battery
reads about 0.45 V and strain reads zero. Measurements/calibration remain open.
The LED DMA direction was corrected and the second flash verified. All 40
post-flash reports showed `led_ok=1`, and the user confirmed visible LED
animation on 2026-10-14. Scoped timing and individual LED order remain unverified.
See `validation.md` for the current image hash and evidence.

1. With outputs unloaded, verify 3.3 V, grounding, battery polarity, USB wiring,
   I2C pull-ups, crystal loading, SWD access and BOOT configuration against the
   schematic. Confirm motor driver opposite inputs are held at their intended
   inactive levels and the bridge has suitable analog conditioning.
2. Flash through ST-LINK/SWD. Confirm reset reaches the main loop with CPU2
   unprogrammed. Check HSE/LSE readiness in debugger and 64 MHz clock variables.
   Scope timer outputs for independent clock evidence; do not probe tiny crystal
   nodes with a high-capacitance probe. Check cold starts as well as resets.
3. Enumerate on Windows, open CDC with DTR and send INFO/PING. Receive complete
   JSON at 20 Hz for ten minutes. Repeat unplug/replug, close/reopen, suspend,
   resume and a host that stops reading. Check UI reconnect behavior and errors.
4. Press all sixteen matrix positions, log bit masks and correct any assumed
   labels. Check press/release bounce and multi-key ghost rectangles. Confirm
   inactive rows are released, not driven high against an active low row.
5. Check nCE starts high, EN1/EN2 low, and configured USB enables charging.
   Compare CHG/PGOOD with pin measurements. Compare reported battery and VDDA
   against a meter at several voltages; do not interpret CHG high as full alone.
6. Check IMU discovery at 0x68/0x69 with ID 0x67, ~1 g on a stationary axis,
   sensible rotation, temperature and both interrupt wires. Disconnect or fault
   the I2C bus and confirm invalid flags/recovery while USB remains responsive.
7. Check all eight LEDs in specified order. Scope 1.25 us bits, high times,
   reset low interval, signal levels and brightness. If 3.3 V data into a higher
   LED supply is marginal, correct the hardware level interface.
8. Check PB15 high, then sweep all four analog controls. Confirm near-rail raw
   ranges, direction, center and no contamination from LED/motor switching.
9. With motors disconnected, scope PB14 left and PB13 right: low at rest,
   20 kHz, 10% high duty on commands, automatic stop after the requested time.
   Check STOP, nFAULT low, COM close, USB removal and suspend. Then attach one
   motor at a time and repeat short pulses while watching supply/current.
10. Rotate MT6701 through one revolution. Check 0..16383 wrap and debounced
    PC13 push. Verify invalid/stale display and retry after sensor loss.
11. With no strain load, wait for strain_ready and tare. Apply a measured force,
    wait >320 ms, calibrate in mN and check several loads and both directions.
    Check saturation and noise; reset must clear calibration. Record any need
    for more analog gain or filtering rather than masking it with software.
12. Confirm PAW IDs [0x30,0xDx], scope PE4/PB1 turnaround and 4 us address hold.
    Move the ball in both axes; verify signed deltas, cumulative motion,
    MOTION polarity, quality and overflow behavior. Check long idle/sleep and
    power-cycle recovery. Confirm the family-derived status/timing assumptions
    against the complete PAW3205 datasheet or measurements.
13. Run all controls together for an extended soak. Log ADC/I2C errors, USB drops,
    PAW overflows, reboot detection and haptic shutdown latency. Verify the
    battery/USB supply budget under simultaneous loads.

BLE HID bring-up is now implemented; follow the additional acceptance checks
in `ble.md` for pairing, input reports, reconnect and RF range.

Known scope exclusions: OLED, IR commands, persistent calibration,
CDC firmware upload and full USB low-power
certification. The diagnostic loop stays awake during suspend; it stops motors
and charging but is not a production USB suspend-current implementation.

## Detailing hardware status reported 2026-10-22

The user reports assembly acceptance of all matrix buttons, IMU/temperature,
strain input, scrollwheel, analog/battery readings, optical trackball motion,
eight LEDs, battery charging/status and both haptic motors/status. These are
user observations. BLE previously paired as a gamepad but delivered no inputs
and reported a fixed 0% battery. The prototype changes address those firmware
paths; complete the per-mode acceptance checklist in modes.md. Existing physical
acceptance does not establish the new HID transport behavior.

## Prototype adjustment acceptance (2026-12-06, final 1.3.2)

- [x] User confirmed fixed LED colours: purple D-pad/Back/Start/Function,
  yellow Y, blue X, red B, green A.
- [x] Flash verified; normal BLE boot, current HID revision and live Windows
  gamepad reports verified; CDC sensor/LED status remains healthy.
- [x] User confirmed corrected optical and left-stick directions in BLE/Windows.
- [ ] Repeat corrected direction checks in USB modes (shared mapping passes host tests).
- [ ] Confirm physical trigger roles, BLE side-button clicks, Select and Start.
- [x] User confirmed corrected mouse direction and Function-held gyro aiming.
- [x] MCU pad input readback verifies low idle, left-only high during left 100%,
  right-only high during right 100%, and both low after timeout/STOP. Fixed
  inverted TIM1 N-output polarity in main.c and CubeMX.ioc to achieve this.
- [ ] Verify driver outputs and physical startup motor sequence. Neither motor
  visibly spins despite verified MCU pad levels and fault_n=1. Check driver
  supply/sleep/input/output levels, motor connection and motor type. An inactive
  fault input does not establish that the driver is powered and awake.


## 1.4.0 profiles: hardware acceptance results (2026-12-10)

- [ ] Function always enters CDC, even with all five slots changed; ghost recovery.
- [ ] Defaults match prior board directions, trigger roles and LED colours.
- [ ] Each slot selects saved transport, name and enabled HID classes after reset.
- [ ] USB gamepad/mouse/keyboard alone and combined; BLE equivalents and key release.
- [ ] BLE name/layout changes pair as new identities; switching saved profiles,
      multiple bonds, reconnect and cold-boot bond recovery on Windows.
- [x] BLE USB status HID enumerates without COM or Windows device errors (second PCB).
- [ ] No optical/IMU/radio prevents Function diagnostics; gyro works without PAW.
- [ ] Analog calibration/pressure endpoints survive reset and apply to every slot.
- [ ] Modified chord duration, arrow thresholds and 12/24 Hz interpolated taps.
- [ ] Relative ball radius, easing, mouse gain, pressure scrolling/slowdown/button.
- [ ] Gyro bias/always/held modes, four flicks, dwell/rearm/cooldown and sensor loss.
- [x] LED RGB order and custom colours illuminate correctly; temporary B D-pad blue confirmed.
- [ ] Interrupted SAVE, unplug during reply, invalid bank CRC and ECC recovery;
      last valid settings or defaults load without hanging diagnostics.
- [x] No-op SAVE preserves generation; image-page firmware update preserves exact saved settings.
      Host tests additionally verify no erase on no-op SAVE.
- [ ] SAVE stops/cancels startup/manual motors; previous motor electrical issue
      remains open until physical motor operation is confirmed.


Observed on second PCB during 1.4.0 tests: Function recovery on COM5; exact
832-word saved settings survive reset and reflash; invalid ranges/CRC rejected.
USB combined gamepad/mouse/keyboard delivers joystick axes and click, optical
movement, wheel, held F13, and 100 ms Shift+F14 chords. Serial exercise observed
all matrix inputs except joystick click (subsequently observed over HID), valid
IMU/PAW/scroll/analog samples and zero sensor errors. Scroll press remains to be
confirmed. User confirms LEDs and identifies nonspinning motors as a hardware
fault. Pressure calibration, flick recognition and deliberate physical power-loss
recovery remain unverified; host simulation is not electrical acceptance.


Further 1.4.0 BLE acceptance: combined gamepad/mouse/keyboard inputs recorded,
including held F13, timed Shift+F14, joystick and click, trackball and wheel,
left/right mouse clicks, and Function-held motion. Cold boot reconnects and
resumes gamepad reports without re-pairing. Unique private keys allow the second
prototype to pair while the first prototype's Windows pairing remains intact.
Scroll-press middle click still needs confirmation.


The user clarified that the separate PC13 scroll-press switch is not accessible
or fitted. Raw input remains inactive high; middle-click physical acceptance is
deferred until that switch can be operated. This differs from analog pressure.


Final state: original settings restored and verified after reset (generation 4,
CRC 4163089869); persistent private keys retained; default EW Controller One
paired with healthy gamepad/mouse and live reports. Temporary test pairing
removed. Board left in Function diagnostics on COM5 for desktop development.


## 1.5.0 sleep/display/battery/IR acceptance (2026-12-12)

- [x] Debug/Release and image checks; nine Python checks and ten host suites pass.
- [x] USB1 device 208F30793831: image-page download and read-back verification.
- [x] Public settings records backed up before upload; private key region untouched.
- [ ] Function CDC startup reports 1.5.0 / schema2 / 992 words; exact original
      calibration/profiles preserved, explicit migration save and reset verified.
- [ ] Observe 50%-capped left 250 ms, off 250 ms, right 250 ms; fault/STOP cancels.
- [ ] Battery-only inactivity sleep: LEDs off, PB15 low, BLE disconnected/no advertising.
- [ ] Button wake and IMU wake separately; USB insertion wake; repeated cycles and
      BLE bond recovery, sensor validity/clock/LED checks after wake.
- [ ] Missing IMU still permits matrix/USB wake; measure actual supply current.
- [ ] Low/critical voltage indication, 2 Hz orange/red D-pad, 50% peak intensity.
- [ ] Charging gauge Y-X-B-A with red/orange/yellow/green (USB HID included since 1.5.5).
- [ ] OLED configured/absent/NACK cases, battery icon and percent, sleep/wake display.
- [ ] Scope PD0 carrier/envelope; Samsung TV response, second custom IR slot,
      full-frame repeats, held-key one-shot, HID suppression and STOP cancellation.
- [ ] Restore any temporary test settings and verify after reset.

Host tests do not establish STOP current, sensor wake interrupts, display
illumination, IR carrier timing/TV response, or actual motor duty at the pads.

## Firmware 1.5.5 acceptance (2026-12-13, prototype #1)

- [x] CPU1 verified on USB1 serial 208D307C3831. Both public settings records
      identical before and after flashing, schema 2 retained.
- [x] Normal boot on USB alone with no battery, upright 32x128 OLED. Five
      consecutive status reports showed 1.5.5, BLE connected, fault inactive.
- [x] BLE running on battery, attach USB, confirm charging bolt and Y-X-B-A gauge.
- [ ] USB HID and charge-only source, CHG inactive, suspend/resume and repeated
      plug/unplug. Check current and 3V3 at startup and when charging.
- [x] Function+Up, release to start 15 s, confirm five timeout pulses.
- [ ] Hold to repeat, decrement to zero, edit a running timer, exercise a timer
      longer than inactivity timeout. Confirm no gamepad direction leaks.
- [ ] Sleep on battery, verify rejection of small vibrations and pickup wake.
      Verify one pulse on button, motion and USB wakes, including repeated cycles.
- [ ] After removing the HIGH jumper and fitting PC6 with a 10 kOhm pull-down,
      scope nSLEEP low during reset, DFU and sleep, then high after zero PWM.
      Check both motors stop on fault, disconnect and STOP.

## 1.5.6 inactivity acceptance (prototype #1)

- [x] Flash verified and both public settings records preserved, timeout 90 s.
- [x] On battery in BLE mode, leave still for 90 s. Check that the display and
      LEDs switch off, BLE disconnects and it stays asleep until pickup or press.
- [ ] Repeat with wheel/trackball movement or a deflected analog stick, keeping
      the controller body still. Check button holds and rotation restart idle.
- [ ] Verify pickup, matrix button, USB and (when fitted) PC13 wake separately.

## 1.5.7 charging acceptance (prototype #2)

- [x] CPU1 download verified and public settings preserved. CDC reports 1.5.7.
- [x] With battery, move from PC to wall charger to PC without a reset.
      Check cyan Function LED, previous ILIM pin levels and USB500 restoration.
- [x] Normal boot, BLE connected and USB status reports version 1.5.7.
- [ ] Measure input and battery currents with a partially discharged cell.
      Check temperature, taper, termination and CHG. Verify weak or unknown
      supplies keep USB100 and real suspend disables charge.
- [ ] Repeat charger insertion after battery sleep and cold boot on a charger.

## 1.5.7 deployment on prototype #1

- [x] CPU1 verified, settings records unchanged and normal reset confirmed
      1.5.7 over USB with BLE connected.
- [ ] Repeat wall charger and battery current checks on this board.

## 1.6.0 joystick keyboard acceptance

- [x] Prototype #2 flashed and verified. Both settings records preserved,
      normal startup and BLE connection confirmed over USB status HID.
- [ ] In Function recovery save Threshold WASD and Interpolated WASD in
      keyboard-enabled USB and BLE slots. Reset and verify each saved choice.
- [ ] Check W/A/S/D individually, W+D and A+S diagonals, centre release,
      simultaneous gamepad movement and a held mapped key.
- [ ] Record HID transitions for half and full deflection. Compare tap rates
      with the corresponding arrow mode and verify release on disconnect.
- [ ] Verify older arrow profiles remain usable, then restore test settings.
