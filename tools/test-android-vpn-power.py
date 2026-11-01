"""Explicit device test: simulate unplugged power, battery saver, screen-off and forced Doze.

Requires an already connected VPN. Restores real battery reporting and initial saver mode.
Does not change stay_on_while_plugged_in. Forced Doze with ADB is not an overnight field test.
"""
import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import re
import subprocess
import time

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--serial', required=True)
p.add_argument('--run', action='store_true', required=True)
p.add_argument('--phase-seconds', type=int, default=120)
p.add_argument('--output', type=Path, required=True)
args = p.parse_args()

def shell(*command):
    for attempt in range(2):
        try:
            result = subprocess.run(['adb', '-s', args.serial, 'shell', *command],
                                    capture_output=True, text=True, timeout=20,
                                    encoding='utf-8', errors='replace')
            if result.returncode == 0:
                return result.stdout
        except subprocess.TimeoutExpired:
            pass
        if attempt == 0:
            subprocess.run(['adb', 'disconnect', args.serial], capture_output=True, timeout=10)
            subprocess.run(['adb', 'connect', args.serial], capture_output=True, timeout=15)
    raise RuntimeError(f'ADB failed: {command[:3]}')

package = 'org.amnezia.vpn'
package_info = shell('dumpsys', 'package', package)
uid = re.search(r'^\s+(?:appId|userId)=(\d+)', package_info, re.MULTILINE)[1]
initial_mode = shell('settings', 'get', 'global', 'low_power').strip()
result = {'started_utc': datetime.now(timezone.utc).isoformat(), 'samples': []}

def sample(phase):
    services = shell('dumpsys', 'activity', 'services', package)
    connectivity = shell('dumpsys', 'connectivity')
    vpn = any(line.strip().startswith('NetworkAgentInfo{') and
              re.search(r'OwnerUid:\s+' + uid + r'\b', line) and
              (transport := re.search(r'Transports:\s+(.*?)\s+Capabilities:', line)) and
              'VPN' in transport[1].split('|') for line in connectivity.splitlines())
    state = shell('dumpsys', 'deviceidle')
    power = shell('dumpsys', 'power')
    pid = re.search(r'app=ProcessRecord\{\S+\s+(\d+):', services)
    item = {'phase': phase, 'elapsed_seconds': round(time.monotonic() - start),
            'foreground': 'isForeground=true' in services,
            'started': 'startRequested=true' in services, 'vpn_network': vpn,
            'service_pid': int(pid[1]) if pid else None,
            'low_power': shell('settings', 'get', 'global', 'low_power').strip(),
            'idle_state': (re.search(r'mState=(\w+)', state) or [None, None])[1],
            'wakefulness': (re.search(r'mWakefulness=(\w+)', power) or [None, None])[1]}
    result['samples'].append(item)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2), encoding='utf-8')
    print(json.dumps(item), flush=True)
    assert item['foreground'] and item['started'] and item['vpn_network'], 'VPN disappeared during power test'
    return item

start = time.monotonic()
sample('before')
try:
    shell('dumpsys', 'battery', 'unplug')
    shell('cmd', 'power', 'set-mode', '1')
    assert shell('settings', 'get', 'global', 'low_power').strip() == '1', 'Battery saver did not enable'
    shell('input', 'keyevent', 'KEYCODE_HOME')
    shell('input', 'keyevent', 'KEYCODE_SLEEP')
    for phase in ('battery-saver-screen-off', 'forced-doze'):
        if phase == 'forced-doze':
            result['force_idle_response'] = shell('dumpsys', 'deviceidle', 'force-idle', 'deep').strip()
        end = time.monotonic() + args.phase_seconds
        while time.monotonic() < end:
            time.sleep(min(30, max(0, end - time.monotonic())))
            item = sample(phase)
            if phase == 'forced-doze':
                assert item['idle_state'] == 'IDLE', 'Forced deep Doze was not active'
    result['passed'] = True
finally:
    cleanup_errors = []
    for command in [('dumpsys', 'deviceidle', 'unforce'),
                    ('cmd', 'power', 'set-mode', '1' if initial_mode == '1' else '0'),
                    ('dumpsys', 'battery', 'reset'), ('input', 'keyevent', 'KEYCODE_WAKEUP')]:
        try:
            shell(*command)
        except Exception as e:
            cleanup_errors.append(str(e))
    result['cleanup_errors'] = cleanup_errors
    result['finished_utc'] = datetime.now(timezone.utc).isoformat()
    args.output.write_text(json.dumps(result, indent=2), encoding='utf-8')
    print(json.dumps({'passed': result.get('passed', False), 'cleanup_errors': cleanup_errors}), flush=True)
    if cleanup_errors:
        raise RuntimeError('Power-test cleanup incomplete')
