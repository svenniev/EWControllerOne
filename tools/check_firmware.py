"""Validate CPU1 images, interrupt vectors, and exclusive TinyUSB ownership."""
import argparse
import json
from pathlib import Path
import struct
import subprocess

p = argparse.ArgumentParser()
p.add_argument('build', type=Path)
p.add_argument('--nm', default='arm-none-eabi-nm')
a = p.parse_args()
image = (a.build / 'EWControllerOne.bin').read_bytes()
assert 8 < len(image) <= 480 * 1024
sp, reset = struct.unpack_from('<II', image)
assert sp == 0x20030000 and reset & 1
assert 0x08000000 <= reset - 1 < 0x08000000 + len(image)
symbols = {}
sizes = {}
for line in subprocess.check_output([a.nm, "-S", str(a.build / 'EWControllerOne.elf')], text=True).splitlines():
    parts = line.split()
    if len(parts) == 4:
        symbols[parts[3]] = (int(parts[0],16),parts[2])
        sizes[parts[3]] = int(parts[1],16)
    elif len(parts) == 3:
        symbols[parts[2]] = (int(parts[0], 16), parts[1])
assert 'dcd_int_handler' in symbols
for name in ('HAL_PCD_Init', 'HAL_PCD_IRQHandler', 'P2PS_STM_Init'):
    assert name not in symbols, f'Unexpected active subsystem: {name}'
for name in ('MX_APPE_Init', 'MX_APPE_Process', 'APP_BLE_Init', 'ew_ble_task',
             'HAL_IPCC_Init', 'HAL_RTC_Init', 'ew_boot_prepare', 'ew_usb_task',
             'tud_hid_descriptor_report_cb', 'tud_hid_get_report_cb', 'tud_hid_set_report_cb'):
    assert name in symbols, f'Missing BLE subsystem: {name}'
# STM32WB55 IRQ numbers from CMSIS; check USB and CPU2 transport vectors.
for name, irq in [('USB_HP_IRQHandler', 19), ('USB_LP_IRQHandler', 20),
                  ('IPCC_C1_RX_IRQHandler', 44), ('IPCC_C1_TX_IRQHandler', 45),
                  ('RTC_WKUP_IRQHandler', 3), ('EXTI1_IRQHandler',7), ('EXTI2_IRQHandler',8),
                  ('EXTI4_IRQHandler',10), ('EXTI9_5_IRQHandler',23), ('EXTI15_10_IRQHandler',40),
                  ('TIM1_TRG_COM_TIM17_IRQHandler',26)]:
    address, kind = symbols[name]
    assert kind == 'T', f'{name} must override weak startup handler'
    vector, = struct.unpack_from('<I', image, 4 * (16 + irq))
    assert vector == address | 1, f'Wrong vector for {name}'
# Validate the actual linked descriptors, including both report topologies.
def data(name):
    address=symbols[name][0]
    if address>=0x20000000:
        address=symbols['_sidata'][0]+address-symbols['_sdata'][0]
    start=address-0x08000000
    return image[start:start+sizes[name]]
for name,expected in [('ew_hid_report_map',{1:144,2:48}),('ew_hid_gamepad_map',{1:144}),('ew_hid_keyboard_map',{3:64}),('ew_hid_status_map',{4:64})]:
    descriptor=data(name)
    bits={}; size=count=report=depth=0; index=0
    while index<len(descriptor):
        tag=descriptor[index]; index+=1
        length=tag&3
        if length==3: length=4
        assert index+length<=len(descriptor)
        value=int.from_bytes(descriptor[index:index+length],'little'); index+=length
        kind=tag&0xFC
        if kind==0x84: report=value
        elif kind==0x74: size=value
        elif kind==0x94: count=value
        elif kind==0x80: bits[report]=bits.get(report,0)+size*count
        elif kind==0xA0: depth+=1
        elif kind==0xC0: depth-=1; assert depth>=0
    assert depth==0 and bits==expected, (name,bits)
usb=data('hid_config')
assert len(usb)==34 and usb[:5]==bytes([9,2,34,0,1])
assert usb[8]==250 and data('config')[8]==250, 'Both USB configurations must request 500 mA'
assert usb[9:12]==bytes([9,4,0]) and usb[14]==3
assert usb[18:20]==bytes([9,0x21]) and usb[24]==0x22
assert usb[27:34]==bytes([7,5,0x81,3,32,0,5])
commands=json.loads((a.build/'compile_commands.json').read_text())
startup=[x for x in commands if x['file'].endswith('system_stm32wbxx.c')]
assert len(startup)==1 and '-DUSER_VECT_TAB_ADDRESS' in startup[0]['command']
assert (a.build / 'EWControllerOne.hex').is_file()
print(f'{a.build.name}: {len(image)}-byte image; vectors, load range, HID descriptors and TinyUSB ownership verified')
