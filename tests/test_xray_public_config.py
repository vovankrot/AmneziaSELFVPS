"""Exercise the real binding's configure ABI; never start networking."""
import argparse
import copy
import ctypes
import json
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--dll', type=Path, required=True)
    parser.add_argument('--expect-upstream-rejection', action='store_true')
    args = parser.parse_args()
    lib = ctypes.CDLL(str(args.dll.resolve()))
    lib.amnezia_xray_configure.argtypes = [ctypes.c_char_p]
    lib.amnezia_xray_configure.restype = ctypes.c_void_p
    lib.amnezia_xray_free.argtypes = [ctypes.c_void_p]
    base = {'outbounds': [{'protocol': 'vless', 'settings': {'vnext': [{
        'address': '8.8.8.8', 'port': 443, 'users': [{
            'id': '00000000-0000-4000-8000-000000000001', 'encryption': 'none'}]}]},
        'streamSettings': {'network': 'kcp', 'security': 'none', 'finalmask': {
            'udp': [{'type': 'salamander', 'settings': {'password': 'test-only-secret',
                                                      'packetSize': '100-200'}}]}}}]}
    cases = []
    for address in ('8.8.8.8', '2606:4700:4700::1111', 'vpn.example.com', '127.0.0.1'):
        config = copy.deepcopy(base)
        config['outbounds'][0]['settings']['vnext'][0]['address'] = address
        cases.append((address, config, not args.expect_upstream_rejection or address == '127.0.0.1'))
    for name in ('unmasked-kcp', 'bare-tcp', 'tcp-with-salamander', 'short-password', 'two-masks', 'trojan'):
        config = copy.deepcopy(base)
        outbound = config['outbounds'][0]
        stream = outbound['streamSettings']
        if name in ('unmasked-kcp', 'bare-tcp'):
            del stream['finalmask']
        if name in ('bare-tcp', 'tcp-with-salamander'):
            stream['network'] = 'tcp'
        if name == 'short-password':
            stream['finalmask']['udp'][0]['settings']['password'] = 'x'
        if name == 'two-masks':
            stream['finalmask']['udp'] *= 2
        if name == 'trojan':
            outbound['protocol'] = 'trojan'
            outbound['settings'] = {'servers': [{'address': '8.8.8.8', 'port': 443, 'password': 'test-only'}]}
        cases.append((name, config, False))
    for label, config, expected in cases:
        error = lib.amnezia_xray_configure(json.dumps(config).encode())
        message = ''
        if error:
            message = ctypes.string_at(error).decode(errors='replace')
            lib.amnezia_xray_free(error)
        assert (not error) == expected, f'{label}: expected acceptance={expected}: {message}'
        if error and label not in ('short-password',):
            assert 'prohibited' in message, (label, message)
        print(f'PASS {label}: {"accepted" if not error else "rejected"}')
    print(f'{len(cases)} configure-only cases passed; no connection started')


if __name__ == '__main__':
    main()
