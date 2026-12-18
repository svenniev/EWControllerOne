# Hardware contract and bring-up decisions

The source hardware notes are local `docs/specs/AGENTS.md`. This document keeps
the operational mapping under version control. Firmware version 1.6.0, protocol 1, settings schema 2.

## MCU and clocks

STM32WB55RGV6, NX2016SA-32MHZ-EXS00A-CS06654 HSE crystal (32 MHz),
3K32.768XQ LSE crystal (32.768 kHz). Both oscillators are enabled. HSE /8 feeds
the PLL: N=32, R=2 gives 64 MHz CPU1/AHB/APB/timer clocks; CPU2 HCLK remains
32 MHz. PLLSAI1 N=24, Q=2 and R=2 provide 48 MHz USB and ADC clocks.
Voltage scale 1, flash latency 3. CubeMX's medium-high LSE drive and optional
OTP HSE tuning are retained; neither establishes correct PCB crystal loading.

BLE startup/processing is enabled for the gamepad/mouse HID bring-up described
in `ble.md`. IPCC/RTC use the generated configuration. Battery inactivity can enter STOP2. HSE pre-configuration still reads factory OTP when present.
Boot mode selects BLE HID, USB HID or CDC diagnostics; see `modes.md`.
Both USB HID and CDC use the same TinyUSB owner and shared CLK48 semaphore.

## Pin map

| Function | Pins / configuration |
| --- | --- |
| USB HID / CDC | PA11 DM, PA12 DP, TinyUSB STM32 FSDEV, USB_HP + USB_LP interrupts |
| Shared I2C1 | PB8 SCL, PB9 SDA, CubeMX 400 kHz timing `0x00C12166`; external pull-ups required |
| Matrix rows | PA6, PA7, PA8, PA9; active low open drain; other rows released |
| Matrix columns | PC4, PC5, PB2, PB10; internal pull-ups |
| BQ24075 | EN1 PB4, EN2 PD1, nCE PB5, CHG PB6, PGOOD PB7 |
| Battery ADC | PA4 / ADC1 channel 9; BAT--47k--ADC--100k--GND |
| Analog controls | PA0/CH5 X, PA1/CH6 Y, PA2/CH7 left analog, PA3/CH8 right analog |
| Analog enable | PB15 high switches potentiometer ground on; 10 ms settling |
| Strain gauge | PC3 / ADC1 channel 4, single-ended board-conditioned bridge signal |
| ICM-42670-P | I2C 0x68 or 0x69, PC1 INT1, PC2 INT2; FSYNC grounded |
| WS2812B-2020-V6 | PA5 TIM2_CH1 + DMA1 channel 1, eight LEDs |
| DRV8833 left | PB14 TIM1_CH2N, 20 kHz |
| DRV8833 right | PB13 TIM1_CH1N, 20 kHz |
| DRV8833 fault | PC12 active low, pull-up |
| DRV8833 nSLEEP | PC6 push-pull, initially low. Requires jumper rework and a 10 kOhm pull-down |
| MT6701QT-STD | I2C 0x06, angle registers 0x03/0x04, PC13 active-low push with pull-up |
| PAW3205 | PE4 SCLK, PB1 bidirectional SDIO, PB0 active-low MOTION |
| IR transmitter | PD0, normally low, TIM16 DMA carrier |

The TPS63000 is fixed to 3.3 V with PS/SYNC grounded; no firmware interface.
The portrait OLED uses the existing display preset and I2C address, with no
dedicated enable pin. See [power.md](power.md) for supported panels.

## Matrix mapping

Bit number is `row*4+column`, pressed=1. A complete scan takes at least 4 ms;
each input must remain stable for at least 20 ms. The raw rectangular-ambiguity
flag is diagnostic; the mask is not suppressed. Without matrix diodes, some
multiple-button combinations can ghost and cannot be resolved in software.

| Row | Col 0 | Col 1 | Col 2 | Col 3 |
| --- | --- | --- | --- | --- |
| 0 | D-pad up | A | Select/Back | Right trigger button |
| 1 | D-pad right | B | Start | Left trigger button |
| 2 | D-pad down | X | Function | Right side |
| 3 | D-pad left | Y | Left side | Left joystick press |

Assumptions: repeated row-2/column-0 entries in the notes mean columns 0..3 in
listed order; row-3/column-4 means column 3. Report physical bit indices so that
wrong label assumptions never conceal the actual wiring.

## Battery, ADC and calibration

The 2800 mAh single 18650 uses a BQ24075. Firmware boots with charging disabled
(nCE=1). On each PGOOD attach, the STM32WB USB battery charging detector
checks D+/D- before allowing TinyUSB enumeration. The default EN1/EN2 is 0/0
(USB100). A configured, unsuspended data host uses 1/0 (USB500). Both CDC and
HID request 500 mA. Only a dedicated BC1.2 charger selects 0/1 (ILIM). The
1.18 kOhm ILIM resistor sets about 1.36 A total input and the separate 1.13 kOhm
ISET resistor sets about 788 mA fast charge, both typical. System demand,
input voltage, thermal regulation and charge phase affect actual current.
Charging starts after 150 ms of valid input unless suspended. CHG and PGOOD are read with pull-ups
and reported as raw active-low levels. Firmware cannot infer battery capacity,
charge current, health or percent from these signals. CHG high alone does not
prove a full battery. ISET/ILIM hardware still sets relevant charge limits.

The ADC is calibrated, samples each of seven channels at 640.5 cycles, and
refreshes at approximately 100 Hz. VREFINT factory calibration estimates VDDA.
Battery millivolts = round(raw * VDDA_mV * 147 / (4095 * 100)); reject invalid
VREFINT/VDDA outside 1800..3600 mV. ADC timeout clears the group validity flag.

Strain raw is a rolling mean of 32 successful samples (~320 ms). Tare requires
a full window and a mean within 5..4090. Calibration takes known force 1..100000
mN and requires at least 8 counts from the tare. Signed micro-newtons/count
supports either bridge polarity. Tare clears the old scale; ADC failures clear
the sample window but retain calibration coefficients. Coefficients are RAM
only. The direct MCU ADC cannot replace a differential bridge amplifier; verify
the board's gain, bias, noise and usable span when the PCB arrives.

## IMU and scrollwheel

The hardware note's `0b11011000` (0xD8) is inconsistent with ICM-42670-P.
The driver probes only its legal 7-bit addresses 0x68/0x69 and requires WHO_AM_I
0x67 before writing. It resets, configures 100 Hz low-noise accel/gyro at +/-2 g
and +/-250 degrees/second, routes latched active-high data-ready to both pins,
and waits 50 ms before sampling. Register byte order is big-endian. Readings are
raw signed 16-bit values; g = raw/16384, degrees/s = raw/131.072, degrees C =
25 + raw/128. Interrupt values are sampled before clearing data-ready status.
A failed transaction or no data for >100 ms invalidates the IMU and schedules
reinitialization after 1 s. NACKs never deliberately halt the diagnostic loop.

MT6701 is read as a two-byte burst, `(high<<6)|(low>>2)`, range 0..16383.
The push switch is debounced for 20 ms. Read failures invalidate angle and retry
after 1 s. I2C alone does not provide the SSI magnetic field status bits.

## LEDs and haptics

LED chain order: D-pad, Back, Start, Function, Y, X, B, A. GRB, MSB first,
800 kbit/s, TIM2 period 79 at 64 MHz. Zero/one high times are 20/40 ticks
(312.5/625 ns). A leading low slot and 256 trailing low slots provide >300 us
latch time. DMA runs every 50 ms; fixed channels use 12/255 brightness. D-pad/Back/Start/Function are purple,
Y yellow, X blue, B red, and A green.
DMA direction is memory-to-peripheral, with incrementing waveform source and
fixed TIM2 CCR1 destination. Keep this setting in both the IOC and generated MSP.
The DMA completion callback stops the output after the low tail. `led_ok` means
the last DMA start succeeded; it is not optical confirmation of the LEDs.

The notes' explicit pin assignment takes precedence over the reversed original
CubeMX labels: left=PB14 and right=PB13. These are complementary CHxN outputs,
only CHxN outputs are enabled. `OCNPolarity=HIGH` with PWM1 gives the verified
low idle (CCR=0) and high full-duty (CCR=3200) pad levels. The earlier LOW
polarity was inverted on this configuration; 1.3.2 fixes both generated code
and CubeMX.ioc. Period 3199 gives
20 kHz; 10% uses CCR=320. Spec 003 raises the clamp to 100%; CCR=3200 gives full duty with ARR=3199.
Legacy commands request 10% for 1..2000 ms, optionally 1..100%. All demands
are scaled by the global cap (default 50%). Startup requests left for 250 ms,
pauses for 250 ms, then requests right for 250 ms at the cap.
PC6 goes high only after zero PWM is established. Allow 1 ms to wake the driver.
PC6 goes low in sleep. Remove any hard HIGH or GND strap before wiring PC6
to nSLEEP. A 10 kOhm pull-down holds it low in reset/ROM DFU. A direct HIGH
jumper bypasses this protection even when application PWM is off. Fault, STOP,
CDC-session DTR loss, suspend or USB/BLE disconnect cancels active pulses.
For diagnostic commands, fault, DTR loss, suspend or USB unmount stops
both. Main-loop timing is approximate and includes bus execution time.
Use a scope to prove the complementary polarity and motor-side direction inputs
before connecting motors. Their supply is 3.3 V, not direct battery.

## PAW3205 protocol and known evidence gap

First PCB (2026-10-14): the user has now fitted the PAW3205.
`App/Inc/ew_board_config.h` defaults `EW_ENABLE_PAW3205` to 1, enabling optical
initialization and polling. The switch remains available for unpopulated boards:
setting it to 0 releases PB0, PB1 and PE4 to analog/no-pull mode and compiles out
optical polling/resync. Rebuild and flash after changing this setting.

The supplied PAW3205DB-TJ3T PDF is an eight-page excerpt. Page 4 establishes
ID1=0x30, ID2 high nibble=0xD, status=0x02, X=0x03, Y=0x04, quality=0x07,
and signed 8-bit deltas. It does **not** contain the serial timing section.

The user-linked reference repository includes a full PixArt PAW3204 datasheet.
Its sections 6.1-6.3 show idle-high SCLK, MSB first, address bit7=0 for reads,
data changed after falling edges and sampled at rising edges, SDIO released
before the ninth clock, and at least 3 us address hold. This implementation
uses 2 us low/high phases, holds the last address for 4 us, and samples just
before raising SCLK (the final rising edge releases the sensor output).
Each transaction briefly masks interrupts to bound the timing. Resynchronization
pulses SCLK low for 2 us and waits 500 ms without blocking the main loop,
covering the reference's longest sleep watchdog interval with margin.

No reserved or undocumented PAW3205 registers are written; factory defaults
are retained. Read ID1/ID2 before each status-X-Y-quality sequence, every 5 ms.
Product mismatch invalidates readings and triggers delayed resynchronization.
Status bit7=motion and bits4/3=Y/X overflow follow the family reference and
remain assumptions to verify on PAW3205. Totals use modulo-2^32 accumulation;
they preserve motion between USB reports. Quality and overflow must be tested
with the actual optics, trackball surface and mechanical alignment.

## Sources

- Local supplied `../Datasheets/PAW3205/PAW3205DB-TJ3T.PDF`, page 4.
- [User-linked optical mouse reference](https://github.com/boda-akos/Arduino-optical-mouse),
  inspected revision `5717a0bae7f240a84f78f92d67aafef3f8c12b3b`, including PAW3204.PDF.
- [TDK ICM-42670-P datasheet](https://product.tdk.com.cn/system/files/dam/doc/product/sensor/mortion-inertial/imu/data_sheet/ds-000451-icm-42670-p.pdf),
  serial addressing and register descriptions.
- [TI BQ24075 datasheet](https://www.ti.com/lit/ds/symlink/bq24075.pdf), input limit and status pins.
- [MagnTek MT6701 datasheet](https://www.magntek.com.cn/upload/pdf/202407/MT6701_Rev.1.8.pdf), I2C angle read.
- [TinyUSB STM32WB support](https://github.com/hathach/tinyusb/tree/0.18.0/hw/bsp/stm32wb).


## Profile storage (1.4.0, awaiting PCB acceptance)

No pin/timer changes. CPU1 code is limited to 0x08000000..0x08077FFF;
0x08078000..0x0807FFFF holds two 16 KiB settings banks. Radio flash remains
separate. Explicit saves require diagnostic mode with CPU2 unbooted, flash
semaphore ownership and PESD clear. Function recovery is physical bit10,
row2/column2, not the erroneous row2/column0 in the source specification.
Power-loss and ECC recovery are implemented; actual brownout/flash behaviour,
BLE bonds, USB enumeration and peripheral mechanics need bench validation.


## Sleep/display/IR resources (1.5.0)

App-owned runtime configuration reserves TIM16 UP DMA1 channel2 and TIM16 CH1
DMA1 channel3 for constant word transfers to GPIOD BSRR, setting/resetting PD0
at the carrier edges. TIM17 runs at 1 MHz with one-shot envelope interrupts;
its IRQ is TIM1_TRG_COM_TIM17. CubeMX.ioc reserves these timer/DMA resources.
Application code owns their lifecycle and BSRR destinations; generated timer
DMA helpers must not start them independently. Existing TIM1 haptics, TIM2 LED
DMA1 channel1 and ADC DMA1 channel5 assignments remain unchanged.

Sleep GPIO routing is dynamic: all PA6..9 open-drain rows low; PC4/PC5/PB2/PB10
column and PC13 scroll press EXTI falling; IMU PC1 EXTI rising; BQ PGOOD PB7 EXTI falling for USB wake.
These EXTI routes are enabled only during sleep preparation, then restored to
polled inputs. PC2 is not used as a wake EXTI because PB2 needs line2. PB15 low
disconnects potentiometer ground; ADC is deinitialized until wake. Motor pins
PB13/PB14 are forced low outputs in sleep and restored to AF1 with zero CCRs.
ST's power hooks handle RCC/STOP semaphores; USER CODE restores the application's
64 MHz PLL and 48 MHz USB/ADC clock before interrupts resume.

OLED supports configured 7-bit 0x3C/0x3D only; no automatic scan. GME module
presets use SSD1306-compatible commands by user confirmation. Display absence
is optional and cannot block diagnostics. The user reports repairing the motor
hardware on 2026-12-12; the new startup sequence still requires observation.
