# EW Controller One firmware

STM32WB55RGV6 bring-up firmware generated from CubeMX. Preserve USER CODE
regions and keep application logic in App/. Keep CubeMX.ioc in sync with
changes to generated configuration. Do not discard user changes.

Hardware and assumptions are recorded in docs/hardware.md. Original local
requirements live in ignored docs/specs/AGENTS.md and 001_onboarding.md.
For onboarding use TinyUSB CDC; BLE and HID belong to the later product phase.
Missing sensors or CPU2 radio firmware must not block the diagnostic USB loop.

Build: powershell -ExecutionPolicy Bypass -File tools/build.ps1 -Configuration Debug
Tests: powershell -ExecutionPolicy Bypass -File tools/test.ps1
Validate both Debug and Release before delivery. Host tests cannot establish
electrical correctness; keep the PCB acceptance checklist current.

Motor outputs default off, have bounded command durations, stop on fault
or USB disconnect, and never exceed 60% duty. Bring-up commands use 10% duty.
Do not auto-flash hardware. Ignore downloads and build artifacts; pin dependencies.
