#!/usr/bin/env python3
import copy
import sys
import struct
import tempfile
import unittest
import wave
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools' / 'ast'))
import soundlink_align as align


class AlignmentTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.wav = Path(self.tmp.name) / 'fixture.wav'
        with wave.open(str(self.wav), 'wb') as w:
            w.setparams((2, 2, 8000, 0, 'NONE', 'not compressed'))
            w.writeframes(bytes(80000 * 4))
        self.info = align.inspect(self.wav)
        def anchor(ms, frame):
            return dict(ms=ms, frame=frame, uncertainty_ms=10, evidence='synthetic fixture')
        self.m = dict(version=1, episode=1, kind='synthetic', provenance='generated silence',
                      pcm=self.info, segments=[
                          dict(anchors=[anchor(360000, 1000), anchor(362000, 17000)]),
                          dict(anchors=[anchor(363000, 18000), anchor(365000, 34100)])])

    def test_mapping(self):
        m = align.validate(self.m, self.info)
        self.assertEqual(align.locate(m, 360000), 1000)
        self.assertEqual(align.locate(m, 361000), 9000)
        self.assertEqual(align.locate(m, 361999), 16992)
        self.assertEqual(align.locate(m, 364000), 26050)
        for ms in (0, 359999, 362000, 362999, 365000, 3600000):
            self.assertIsNone(align.locate(m, ms))
        self.assertEqual(align.report(m)['covered_ms'], 4000)
        self.assertEqual(align.report(m)['segments'][1]['rate_ratio'], '161/160')

    def test_reject(self):
        for field, value in [('ms', 359999), ('frame', 80001), ('uncertainty_ms', -1), ('evidence', '')]:
            m = copy.deepcopy(self.m)
            m['segments'][1]['anchors'][0][field] = value
            with self.assertRaises(ValueError):
                align.validate(m, self.info)
        m = copy.deepcopy(self.m)
        m['pcm']['sha256'] = '0' * 64
        with self.assertRaises(ValueError):
            align.validate(m, self.info)
        with self.assertRaises(ValueError):
            align.locate(self.m, -1)

    def test_desktop_map(self):
        data = align.pack_map(self.m, self.info)
        self.assertEqual(struct.unpack('<4s7I32s', data[:64]),
                         (b'ASLM', 1, 1, 4, 8000, 2, 80000, 2, bytes.fromhex(self.info['sha256'])))
        self.assertEqual(struct.unpack('<8I', data[64:]), (360000, 362000, 1000, 17000, 363000, 365000, 18000, 34100))
        msu = Path(self.tmp.name) / 'test.pcm'
        msu.write_bytes(b'MSU1' + bytes(4) + bytes(400))
        self.assertEqual(align.inspect(msu)['frames'], 100)
        self.assertEqual(align.inspect(msu)['rate'], 44100)
        msu.write_bytes(b'MSU1' + bytes(5))
        with self.assertRaises(ValueError):
            align.inspect(msu)

    def test_truncated(self):
        self.wav.write_bytes(self.wav.read_bytes()[:-4])
        with self.assertRaises(ValueError):
            align.inspect(self.wav)

    def test_empty_coverage(self):
        self.m['segments'] = []
        self.assertIsNone(align.locate(align.validate(self.m, self.info), 0))
        self.assertEqual(align.report(self.m)['uncovered_ms'], 3600000)


if __name__ == '__main__':
    unittest.main()
