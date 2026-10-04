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
