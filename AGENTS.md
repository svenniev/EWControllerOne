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
or USB disconnect, and never exceed 100% duty (spec 003, confirmed 2026-12-06).
Legacy bring-up commands use 10%; an optional duty argument allows 1..100%.
An authorized startup self-test runs left then right for 1 second each at 100%,
without requiring a host connection; fault/STOP/disconnect cancels it.
Do not auto-flash hardware. Ignore downloads and build artifacts; pin dependencies.
