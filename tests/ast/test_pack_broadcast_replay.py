"""Private replay input validation; no historical packet bytes are implied."""
import importlib.util
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location(
    'pack_broadcast_replay', Path(__file__).resolve().parents[2] / 'tools/ast/pack_broadcast_replay.py')
packer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(packer)


class ForeignPacketTest(unittest.TestCase):
    def manifest(self, transmission, minute, hour, status=0x80):
        packet = bytearray(18)
        packet[5:7] = b'\x01\x01'
        packet[11:13] = bytes((minute, hour))
        return dict(version=1, kind='synthetic', episode=1, channel=0x2345,
                    provenance='validation fixture', arrivals=[dict(
                        poll=0, transmission=transmission, status=status, packet=packet.hex())])

    def test_foreign_payload_is_opaque(self):
        for transmission in (0x2344, 0x2245):
            for minute in range(256):
                hour = (minute * 73 + 19) & 255
                manifest = self.manifest(transmission, minute, hour)
                data = packer.pack(manifest)
                self.assertEqual(data[19:], bytes.fromhex(manifest['arrivals'][0]['packet']))

    def test_matching_channel_still_rejects_invalid_clock(self):
        for minute, hour in ((60, 23), (59, 24), (255, 255)):
            with self.assertRaisesRegex(ValueError, 'invalid minute/hour'):
                packer.pack(self.manifest(0x2345, minute, hour))
        self.assertEqual(len(packer.pack(self.manifest(0x2345, 59, 23))), 37)

    def test_rejected_matching_payload_is_opaque(self):
        for status in (4, 8, 12):
            self.assertEqual(len(packer.pack(self.manifest(0x2345, 255, 255, status))), 37)


if __name__ == '__main__':
    unittest.main()
