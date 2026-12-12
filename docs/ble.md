# BLE profiles in firmware 1.4.0

The pinned CPU2 full stack remains 1.24.0/FUS 2.2.0. Firmware now builds HOGP
services for each profile's gamepad/mouse/keyboard mask; report IDs 1/2/3 are
18/6/8 bytes and all fit the default ATT MTU. Device name is profile-controlled.
All BLE profiles use a static-random identity derived from MCU UID, slot, name
and layout/revision. See [profiles.md](profiles.md) for exact behaviour.

There is no normal-mode CDC interface in 1.4.0; use Function recovery for edits.
Saved changes apply after reset. Pair the new identity after a name/layout change;
mapping changes preserve it. This addresses descriptor identity, but independent
bond behaviour across profiles still requires hardware tests. No bond database
is silently erased. Earlier pairing limitations below are historical evidence,
not an assertion that 1.4.0 has passed Windows pairing tests.

# BLE HID antenna bring-up

The device advertises as **EW Controller One**, using HID over GATT (0x1812)
with gamepad appearance. Hold A at boot for gamepad-only; see modes.md. USB remains TinyUSB CDC for diagnostics. BLE runs
whether or not a COM session is open. This is a generic HID device, not XInput.

## Reports and pairing

Pair using the host's Bluetooth device settings. Just Works pairing uses no
PIN or display, with bonding and 16-byte encryption keys. Input notifications
require encryption and the host enabling each report's notifications. This
bring-up image accepts new pairing/rebonding while connectable; a physical
pairing window and production identity provisioning remain future work.

| Report ID | Contents | Mapping |
| --- | --- | --- |
| 1 | 17 buttons, hat, seven 16-bit axes (0..4095) | Conventional button order and named Start/Select; X/Y left stick, Rx/Ry trackball in A mode, Z/Rz analog controls, Slider scroll angle |
| 2 | Three buttons, signed 16-bit relative X/Y, signed 8-bit wheel | Left/right trigger matrix bits 7/3, scroll press as middle button; PAW totals; MT6701 wheel |

Gamepad reports are sent on changes and at least every 100 ms while subscribed,
limited to one per 10 ms. Mouse reports are sent on changes, at the same limit.
Wheel mapping is 32 steps/revolution using the shortest signed 14-bit angular
delta. Disconnected, suspended or invalid sensor movement is discarded; failed
notification enqueue retains unsent movement. The user reported optical movement
working on 2026-10-22; HID motion acceptance is separate.
Gamepad axes currently expose raw travel without center calibration or dead zone.

This is a Report Protocol HID device, without keyboard or boot-mouse protocol.
HID Information and Control Point, Report Map and per-input Report Reference descriptors
are exposed. Battery Service reads/notifies a voltage-derived 1S Li-ion estimate,
updated once per second when ADC readings are valid. This is not a fuel gauge.
Device Information uses development VID CAFE, PID 4012 (combo) or 4013 (gamepad),
revision 0200; production needs assigned IDs.
BLE provides no motor output reports. Existing bounded USB motor controls remain.

## Firmware dependencies

CPU1 uses the checked-in STM32CubeWB middleware from package **1.24.0**.
`App/Src/ew_ble.c` replaces the generated P2P demo through the top-level CMake
source selection. CubeMX's BLE/IPCC/RTC peripheral configuration stays intact;
the custom HID services and name are application-owned, not generated settings.
`CFG_LPM_SUPPORTED=0` keeps the diagnostic loop awake. CPU2 missing/FUS-only
does not block USB. HCI/SHCI response waits service USB and sensor/motor tasks;
after one second they report an error while continuing to wait for CPU2.
The wait uses `UTIL_SEQ_WaitEvt` with an application `UTIL_SEQ_EvtIdle` hook;
polling `UTIL_SEQ_IsEvtPend` outside an active sequencer wait cannot detect
responses. A host test exercises this against the actual ST sequencer.
CPU1 takes CLK48 semaphore 5 before clock configuration and holds it while
USB is enabled, preventing CPU2's RNG clock management from disabling USB's
shared clock (ST AN5289, shared peripherals). The 1.2.0 startup explicitly restores flash vectors and CPU1 interrupts after
a ROM DFU jump. Cold boot and reset still require hardware acceptance.

CPU2 binaries are pinned to the installed ST package; do not commit downloads:

| File | Version | 1 MiB MCU staging address | SHA-256 |
| --- | --- | --- | --- |
| stm32wb5x_FUS_fw.bin | 2.2.0 | 0x080EE000 | bbab9b42d92c31f8a04e2f04ef9361c3f6f01714c14408cd34fb1583a6edf30d |
| stm32wb5x_BLE_Stack_full_fw.bin | 1.24.0 | 0x080D0000 | b7855d9ce0b012fabff5782a574a3038e6e5b1889c5c9bcdb06c2cab2201c05d |

Use STM32CubeProgrammer FUS firmware-upgrade commands, not a raw write to
install CPU2 images. Follow the package's STM32WB5x Release_Notes.html incremental
upgrade procedure. The tested starting FUS was 1.2.0; the 1.24.0 full stack
requires FUS v2. CPU1 remains at 0x08000000 with a 512 KiB linker limit.

## USB BLE status

Additive protocol-v1 report fields:

- `ble_state`: 0 waiting for CPU2; 1 initializing/restarting advertising;
  2 advertising; 3 connected; 4 error; 5 CPU2 unavailable after five seconds.
- `ble_stage`: 1 transport/stack init; 2 HCI reset/address/GATT init;
  3 GAP/security; 4 services; 5 service initialization complete.
- `ble_error`: last nonzero ST status, or 255 for a command wait exceeding 1 s.
- `ble_encrypted`: current connection encryption flag.
- `ble_subscribed`: bit 0 gamepad, bit 1 mouse notification subscription.
- `ble_reports`: successful report updates queued to the stack, not proof of
  host reception.

## PCB acceptance

On 2026-10-14, a cold normal boot restored COM6 diagnostics with BLE state 2,
stage 5 and no error. A host scan received the named HID advertisement at
-54 dBm. Pairing and input delivery have not yet been accepted; see validation.md.

Verify discovery, pairing, gamepad buttons/axes, mouse movement/clicks/wheel,
disconnect/reconnect and power-cycle bond recovery on the intended host.
Confirm USB telemetry continues during pairing and with a missing CPU2 stack.
Check range and RSSI at repeatable distances and orientations. Advertising
alone demonstrates some RF operation, not antenna matching or RF compliance;
matching and conducted/radiated performance require suitable instruments.

## Windows input correction in 1.2.0

The original callback treated the base of TL_EvtPacket_t as an HCI UART packet.
That base contains queue links. Decode evtserial.evt instead, matching ST's
transport contract; otherwise connection/encryption/CCCD events never reach the
application despite successful CPU2 pairing. The regression test uses ST's
actual TL packet declarations and nonzero queue-header bytes.

Link security is also queried on connection and every second; restored CCCDs
are re-read after encryption. CCCD changes request database storage outside the
callback. Reports remain gated on encryption and subscription. Gamepad-only
uses a distinct static-random address to isolate its GATT layout from combo's
public-address cache. Following the 1.1-to-1.2 descriptor change, remove the old
Windows pairing and pair again. Pairing was authorized for this development PC.

### Verified Windows cache recovery (2026-10-22)

After a cold boot, firmware 1.2.0 connected and encrypted but had no report
subscriptions. Windows still had the previous CAFE:4011/revision 0100 identity
and the old four-axis, sixteen-button layout. Removing that specific Bluetooth
pairing and pairing again changed discovery to CAFE:4012/revision 0200 and
created both a HID game controller and HID-compliant mouse. Both subscriptions
became active (`ble_subscribed=3`), with no BLE error. Windows HID reads received
19-byte report-ID-1 packets, including changing analog inputs and a B press.
The user confirmed BLE inputs worked. No firmware change was needed for this
recovery. See modes.md for the separate pairing required by A mode.

### A-mode startup correction in 1.2.1

On hardware, A correctly selected `ble_gamepad`, but stopped at stage 2 with
status 0x01 (Unknown HCI Command). The combo initialization had already passed
the common commands; A's additional raw HCI LE Set Random Address command was
unsupported by the installed CPU2 full stack. Configure the static random
identity through `aci_hal_write_config_data(CONFIG_DATA_RANDOM_ADDRESS_OFFSET,
CONFIG_DATA_RANDOM_ADDRESS_LEN, address)` instead. This follows the installed
CubeWB v1.24.0 BLE_CableReplacement static-random-address example and the local
vendor API documentation in ble_hal_aci.h. Address derivation, report layouts
and the already-working combo/USB profiles are unchanged.

## Prototype adjustments (1.3.0)

HID revision is now 0300. Remove/re-pair the old Windows bond to reload the
Start/Select usages. See modes.md for conventional button order, corrected
optical/joystick axes, normal-BLE side-button overrides and Function-held gyro
mouse. USB/Y raw diagnostic units and matrix numbering are unchanged.


## Profiles and independent board identities (1.4.0)

Profiles use a stable static-random address derived from MCU UID, slot, name
and enabled HID classes. Mapping/calibration edits preserve the identity;
name/layout edits require a separate host pairing. Each board also has private
hardware-RNG master keys, with separate AES-derived IR/ER for each identity.
Using default stack roots caused the second PCB to fail Windows pairing while
the first PCB was already paired; unique roots resolved this in hardware tests.

Perform one explicit settings SAVE in Function recovery to provision these keys
on new boards or when upgrading old settings. Check STATUS ble_keys_persisted;
keys are not in exported profiles. See [profiles.md](profiles.md) for storage,
migration and recovery details. The second PCB's combined test profile has
successfully delivered BLE gamepad, mouse and keyboard events on Windows.
