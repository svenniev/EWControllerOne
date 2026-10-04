"""Validate CPU1 images, interrupt vectors, and exclusive TinyUSB ownership."""
import argparse
from pathlib import Path
import struct
import subprocess

p = argparse.ArgumentParser()
p.add_argument('build', type=Path)
p.add_argument('--nm', default='arm-none-eabi-nm')
a = p.parse_args()
image = (a.build / 'EWControllerOne.bin').read_bytes()
assert 8 < len(image) <= 512 * 1024
sp, reset = struct.unpack_from('<II', image)
assert sp == 0x20030000 and reset & 1
assert 0x08000000 <= reset - 1 < 0x08000000 + len(image)
symbols = {}
for line in subprocess.check_output([a.nm, str(a.build / 'EWControllerOne.elf')], text=True).splitlines():
    parts = line.split()
    if len(parts) == 3:
        symbols[parts[2]] = (int(parts[0], 16), parts[1])
assert 'dcd_int_handler' in symbols
for name in ('HAL_PCD_Init', 'HAL_PCD_IRQHandler', 'MX_APPE_Init', 'MX_APPE_Process'):
    assert name not in symbols, f'Unexpected active subsystem: {name}'
# STM32WB55 IRQ numbers from CMSIS, USB HP=19 and LP=20.
for name, irq in [('USB_HP_IRQHandler', 19), ('USB_LP_IRQHandler', 20)]:
    address, kind = symbols[name]
    assert kind == 'T', f'{name} must override weak startup handler'
    vector, = struct.unpack_from('<I', image, 4 * (16 + irq))
    assert vector == address | 1, f'Wrong vector for {name}'
assert (a.build / 'EWControllerOne.hex').is_file()
print(f'{a.build.name}: {len(image)}-byte image; vectors, load range and TinyUSB ownership verified')
