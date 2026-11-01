"""Exercise real MIUI Recents returns and reject a persistently black VPN surface.

Requires Pillow, unlocked phone, portrait layout and an existing AmneziaVPN task.
Switches to Android Settings or the browser, opens Recents and taps the VPN card.
Does not force-stop the app between cycles or change its VPN configuration.
"""
import argparse
import io
import json
from pathlib import Path
import re
import subprocess
import time
import xml.etree.ElementTree as ET
from PIL import Image

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--serial', required=True)
p.add_argument('--cycles', type=int, default=10)
p.add_argument('--kill-ui', action='store_true',
               help='Ask Android to reclaim cached package processes before each Recents return')
p.add_argument('--output-dir', type=Path, required=True)
args = p.parse_args()
args.output_dir.mkdir(parents=True, exist_ok=True)
results = []

def adb(*command, binary=False):
    result = subprocess.run(['adb', '-s', args.serial, *command], capture_output=True, timeout=30)
    if result.returncode and b'device offline' in result.stderr and ':' in args.serial:
        subprocess.run(['adb', 'disconnect', args.serial], capture_output=True, timeout=10)
        subprocess.run(['adb', 'connect', args.serial], capture_output=True, timeout=10)
        result = subprocess.run(['adb', '-s', args.serial, *command], capture_output=True, timeout=30)
    if result.returncode:
        raise RuntimeError(result.stderr.decode('utf-8', errors='replace'))
    return result.stdout if binary else result.stdout.decode('utf-8', errors='replace')

def shell(*command):
    return adb('shell', *command)

def content_fraction(data):
    image = Image.open(io.BytesIO(data)).convert('RGB')
    # Ignore the Android status/navigation bars: these remain visible on the bug.
    content = image.crop((0, 80, image.width, image.height - 120))
    pixels = list(content.getdata())
    return sum(max(pixel) > 100 for pixel in pixels) / len(pixels)

for cycle in range(1, args.cycles + 1):
    other = 'settings' if cycle % 2 else 'browser'
    if other == 'settings':
        shell('am', 'start', '-a', 'android.settings.SETTINGS')
    else:
        shell('am', 'start', '-a', 'android.intent.action.VIEW', '-d', 'https://api.ipify.org')
    time.sleep(2)
    previous_pid = shell('pidof', 'org.amnezia.vpn').strip()
    if args.kill_ui:
        if not previous_pid.isdigit():
            raise RuntimeError('Expected exactly one UI PID before killing the background UI')
        # Verify the UI process. am kill reclaims cached processes only; Android
        # keeps a running foreground VPN service. No force-stop or data clearing.
        name = adb('exec-out', 'run-as', 'org.amnezia.vpn', 'cat',
                   f'/proc/{previous_pid}/cmdline', binary=True).split(b'\0')[0]
        assert name == b'org.amnezia.vpn', 'Refusing to kill an unexpected process'
        shell('am', 'kill', 'org.amnezia.vpn')
        time.sleep(1)
    shell('input', 'keyevent', 'KEYCODE_APP_SWITCH')
    time.sleep(1)
    shell('uiautomator', 'dump', '/sdcard/vpn-resume-recents.xml')
    tree = ET.fromstring(adb('exec-out', 'cat', '/sdcard/vpn-resume-recents.xml', binary=True))
    card = None
    for node in tree.iter('node'):
        if (node.get('class') == 'android.widget.FrameLayout' and
                node.get('content-desc', '').startswith('AmneziaVPN,')):
            bounds = list(map(int, re.findall(r'\d+', node.get('bounds', ''))))
            if len(bounds) == 4 and bounds[2] - bounds[0] > 200 and bounds[3] - bounds[1] > 300:
                card = bounds
                break
    if card is None:
        raise RuntimeError('No AmneziaVPN task card found; no guessed tap performed')
    shell('input', 'tap', str((card[0] + card[2]) // 2), str((card[1] + card[3]) // 2))
    time.sleep(2)
    focus = shell('dumpsys', 'window')
    assert re.search(r'mCurrentFocus=.*org\.amnezia\.vpn/', focus), 'VPN did not receive window focus'
    filename = args.output_dir / f'cycle-{cycle:02d}.png'
    for attempt in range(3):
        data = adb('exec-out', 'screencap', '-p', binary=True)
        fraction = content_fraction(data)
        filename.write_bytes(data)
        if fraction >= 0.02:
            break
        time.sleep(1)
    item = {'cycle': cycle, 'other_app': other, 'bright_content_fraction': round(fraction, 5),
            'previous_pid': previous_pid, 'killed_ui': args.kill_ui,
            'pid': shell('pidof', 'org.amnezia.vpn').strip(), 'passed': fraction >= 0.02}
    if args.kill_ui:
        assert item['pid'] != previous_pid, 'UI process was not recreated'
    results.append(item)
    (args.output_dir / 'results.json').write_text(json.dumps(results, indent=2), encoding='utf-8')
    print(json.dumps(item), flush=True)
    assert item['passed'], f'Black or empty VPN surface after cycle {cycle}'
