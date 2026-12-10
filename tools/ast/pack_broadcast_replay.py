#!/usr/bin/env python3
"""Pack explicitly authored AST packet fixtures; never infer archival packets or arrival times."""
import argparse
import json
import struct
from pathlib import Path

KINDS = {'synthetic': 1, 'reconstruction': 2}
MAX_RECORDS = 1048576


def integer(value, maximum, name):
    if type(value) is not int or not 0 <= value <= maximum:
        raise ValueError(f'{name} must be an integer in 0..{maximum}')
    return value


def pack(manifest):
    if not isinstance(manifest, dict) or set(manifest) != {'version', 'kind', 'episode', 'channel', 'provenance', 'arrivals'}:
        raise ValueError('expected version, kind, episode, channel, provenance and arrivals')
    if type(manifest['version']) is not int or manifest['version'] != 1:
        raise ValueError('unsupported version')
    if not isinstance(manifest['kind'], str) or manifest['kind'] not in KINDS:
        raise ValueError('kind must be synthetic or reconstruction; original packet data are unavailable')
    if not isinstance(manifest['provenance'], str) or not manifest['provenance'].strip():
        raise ValueError('explicit source provenance required')
    episode = integer(manifest['episode'], 4, 'episode')
    if not episode:
        raise ValueError('episode must be 1..4')
    channel = integer(manifest['channel'], 65535, 'channel')
    arrivals = manifest['arrivals']
    if not isinstance(arrivals, list) or len(arrivals) > MAX_RECORDS:
        raise ValueError('invalid arrivals list')
    result = bytearray(b'ASTPKT1\n' + struct.pack('<BBH', KINDS[manifest['kind']], episode, channel))
    last = -1
    for row in arrivals:
        if not isinstance(row, dict) or set(row) != {'poll', 'transmission', 'status', 'packet'}:
            raise ValueError('each arrival needs poll, transmission, status and packet')
        poll = integer(row['poll'], 0xffffffff, 'poll')
        if poll <= last:
            raise ValueError('polls must be strictly increasing')
        last = poll
        transmission = integer(row['transmission'], 65535, 'transmission')
        status = integer(row['status'], 255, 'status')
        if not isinstance(row['packet'], str):
            raise ValueError('packet must be a string of 18 hexadecimal bytes')
        packet = bytes.fromhex(row['packet'])
        if len(packet) != 18:
            raise ValueError('packet must contain exactly 18 bytes')
        if transmission == channel and not status & 12 and packet[5:7] == b'\x01\x01' and not any(packet[7:10]):
            if packet[11] >= 60 or packet[12] >= 24:
                raise ValueError('accepted clock packet has invalid minute/hour for native replay')
        result.extend(struct.pack('<IHB', poll, transmission, status) + packet)
    return bytes(result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('manifest', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    data = pack(json.loads(args.manifest.read_text(encoding='utf-8')))
    with args.output.open('xb') as out:
        out.write(data)
    print(f'{(len(data)-12)//25} explicit arrivals; retain the private provenance manifest alongside the replay.')


if __name__ == '__main__':
    main()
