# BLE HID antenna bring-up

The device advertises as **EW Controller One**, using HID over GATT (0x1812)
with gamepad appearance. USB remains TinyUSB CDC for diagnostics. BLE runs
whether or not a COM session is open. This is a generic HID device, not XInput.

## Reports and pairing

Pair using the host's Bluetooth device settings. Just Works pairing uses no
PIN or display, with bonding and 16-byte encryption keys. Input notifications
require encryption and the host enabling each report's notifications. This
bring-up image accepts new pairing/rebonding while connectable; a physical
pairing window and production identity provisioning remain future work.

| Report ID | Contents | Mapping |
| --- | --- | --- |
| 1 | 16 buttons, four unsigned 16-bit axes (0..4095) | Matrix bits 0..15; analog[0..3] as X, Y, Z, Rz |
| 2 | Three buttons, signed 16-bit relative X/Y, signed 8-bit wheel | Left/right trigger matrix bits 3/7, scroll press as middle button; PAW totals; MT6701 wheel |

Gamepad reports are sent on changes and at least every 100 ms while subscribed,
limited to one per 10 ms. Mouse reports are sent on changes, at the same limit.
Wheel mapping is 32 steps/revolution using the shortest signed 14-bit angular
delta. Disconnected, suspended or invalid sensor movement is discarded; failed
notification enqueue retains unsent movement. Optical alignment is still needed.
Gamepad axes currently expose raw travel without center calibration or dead zone.

This is a Report Protocol HID device, without keyboard or boot-mouse protocol.
HID Information and Control Point, Report Map and two Report Reference descriptors
are exposed. Battery Service currently reports 0 as a bring-up placeholder;
no battery percentage model is implemented. Device Information PnP identity
uses the existing development USB VID/PID CAFE:4011 and must change for production.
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
shared clock (ST AN5289, shared peripherals). A cold normal boot after DFU
is required for acceptance; a bootloader jump alone can retain CPU2 state.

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
