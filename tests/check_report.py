import json
import subprocess
import sys

raw = subprocess.check_output([sys.argv[1], '--report'])
assert raw.endswith(b'\n') and len(raw) < 2048
report = json.loads(raw)
assert report['type'] == 'report' and report['v'] == 1
assert report['paw_enabled'] in (0, 1)
assert all(key in report for key in ('ble_state', 'ble_error', 'ble_stage', 'ble_encrypted', 'ble_subscribed', 'ble_reports'))
assert report['buttons'] == 65535
assert report['accel'][0] == -32768 and report['gyro'][2] == 32767
assert report['paw_total'][0] == 4294967295
assert report['strain_scale_un'] == -2147483648
assert report['strain_mn'] == 2147483647
assert len(report['last_bq']) == 5 and report['last_supply_ms'] == 0
assert len(report['bq']) == 5 and len(report['analog']) == 4
print(f'Valid report JSON, {len(raw)} bytes')

assert all(k in report for k in ('power_state','sleep_count','wake_count','oled_active','ir_frames'))
