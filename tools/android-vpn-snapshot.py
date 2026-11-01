"""Read-only Android VPN snapshot. Does not export configs, IPs, SSIDs or notification text."""
import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import re
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--serial', required=True)
parser.add_argument('--adb', default='adb')
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--label', required=True)
parser.add_argument('--expect', choices=['connected', 'disconnected'])
args = parser.parse_args()

def shell(*command):
    result = subprocess.run([args.adb, '-s', args.serial, 'shell', *command],
                            capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=30)
    if result.returncode:
        raise RuntimeError(f'ADB command failed: {command[:2]}: {result.stderr.strip()}')
    return result.stdout

def memory(process):
    output = shell('dumpsys', 'meminfo', process)
    if 'No process found' in output:
        return None
    result = {}
    for key, pattern in {
        'pss_kib': r'TOTAL PSS:\s+(\d+)',
        'rss_kib': r'TOTAL RSS:\s+(\d+)',
        'swap_pss_kib': r'TOTAL SWAP PSS:\s+(\d+)',
        'graphics_kib': r'Graphics:\s+(\d+)',
        'native_heap_kib': r'Native Heap:\s+(\d+)',
        'java_heap_kib': r'Java Heap:\s+(\d+)',
    }.items():
        match = re.search(pattern, output)
        if match:
            result[key] = int(match[1])
    if 'pss_kib' not in result:
        # Some MIUI builds return only the meminfo header for a live process.
        # Keep lifecycle checks usable without presenting missing PSS as zero.
        result['summary_available'] = False
        for line in shell('ps', '-A', '-o', 'PID,RSS,NAME').splitlines():
            fields = line.split()
            if len(fields) >= 3 and fields[-1] == process:
                result['rss_kib'] = int(fields[1])
                break
    return result

package = 'org.amnezia.vpn'
services = shell('dumpsys', 'activity', 'services', package)
notification = shell('dumpsys', 'notification')
connectivity = shell('dumpsys', 'connectivity')
vpn_networks = []
for line in connectivity.splitlines():
    if line.strip().startswith('NetworkAgentInfo{'):
        transports = re.search(r'Transports:\s+(.*?)\s+Capabilities:', line)
        if transports and 'VPN' in transports[1].split('|'):
            vpn_networks.append(line)

processes = {name: memory(name) for name in [package, package + ':amneziaXrayService',
             package + ':amneziaAwgService', package + ':amneziaOpenVpnService']}
package_info = shell('dumpsys', 'package', package)
version = re.search(r'versionName=(\S+)', package_info)
uid = re.search(r'^\s+(?:appId|userId)=(\d+)', package_info, re.MULTILINE)
if not uid:
    raise RuntimeError('Cannot determine VPN application UID')
result = {
    'timestamp_utc': datetime.now(timezone.utc).isoformat(),
    'label': args.label,
    'version': version[1] if version else None,
    'foreground': 'isForeground=true' in services,
    'started': 'startRequested=true' in services,
    'notification_1337': any('NotificationRecord(' in line and f'pkg={package} ' in line
                             and 'id=1337 ' in line for line in notification.splitlines()),
    'active_vpn_networks_for_app': sum(bool(re.search(r'OwnerUid:\s+' + uid[1] + r'\b', line))
                                      for line in vpn_networks),
    'processes': processes,
    'total_pss_complete': all('pss_kib' in p for p in processes.values() if p is not None),
    'total_pss_kib': (sum(p['pss_kib'] for p in processes.values() if p)
                      if all('pss_kib' in p for p in processes.values() if p is not None) else None),
    'total_swap_pss_kib': sum(p.get('swap_pss_kib', 0) for p in processes.values() if p),
}
args.output.parent.mkdir(parents=True, exist_ok=True)
args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding='utf-8')
print(json.dumps(result, ensure_ascii=False))
if args.expect == 'disconnected':
    assert not result['foreground'], 'Disconnected VPN still holds foreground status'
    assert not result['started'], 'Disconnected VPN remains a started service'
    assert not result['notification_1337'], 'Disconnected notification remains visible'
    assert result['active_vpn_networks_for_app'] == 0, 'VPN interface still registered'
elif args.expect == 'connected':
    assert result['foreground'] and result['started'], 'VPN service is not protected in the foreground'
    assert result['active_vpn_networks_for_app'] > 0, 'Android has no active VPN network for the app'
