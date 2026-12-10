"""ROM-free tests for the Windows build checker."""
import importlib.util
from pathlib import Path
import struct
import tempfile
import unittest

spec = importlib.util.spec_from_file_location(
    'check_windows_build', Path(__file__).resolve().parents[2] / 'tools/ast/check_windows_build.py')
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)


def pe(machine=0x8664, magic=0x20B, dll=False):
    # Deliberately minimal synthetic headers, not runnable PE images.
    dos = bytearray(64)
    dos[:2] = b'MZ'
    struct.pack_into('<I', dos, 60, 64)
    header = bytearray(26)
    header[:4] = b'PE\0\0'
    struct.pack_into('<H14xHHH', header, 4, machine, 2, 0x2000 if dll else 0, magic)
    return dos + header


class WindowsBuildCheckTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        for name in ('src/a.c', 'snes/b.c'):
            p = self.root / name
            p.parent.mkdir(exist_ok=True)
            p.touch()

    def project(self, paths):
        items = ''.join(f'<ClCompile Include="{p}"/>' for p in paths)
        (self.root / 'zelda3.vcxproj').write_text(
            '<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">'
            f'<ItemGroup>{items}</ItemGroup></Project>', encoding='utf-8')

    def test_sources(self):
        good = [r'src\a.c', r'snes\b.c']
        self.project(good)
        check.check_sources(self.root)
        for paths in (good[:1], good + good[:1], good + [r'src\stale.c']):
            with self.subTest(paths=paths):
                self.project(paths)
                with self.assertRaises(ValueError):
                    check.check_sources(self.root)

    def test_artifacts(self):
        out = self.root / 'bin/x64-Debug'
        sdk = self.root / 'sdk'
        out.mkdir(parents=True)
        (sdk / 'lib/x64').mkdir(parents=True)
        exe, dll, source = out / 'zelda3.exe', out / 'SDL2.dll', sdk / 'lib/x64/SDL2.dll'
        exe.write_bytes(pe())
        dll.write_bytes(pe(dll=True))
        source.write_bytes(dll.read_bytes())
        check.check_artifacts(self.root, sdk)
        for raw in (b'bad', pe(machine=0x14c), pe(magic=0x10b), pe(dll=True)):
            with self.subTest(raw=raw):
                exe.write_bytes(raw)
                with self.assertRaises(ValueError):
                    check.check_artifacts(self.root, sdk)
        exe.write_bytes(pe())
        source.write_bytes(source.read_bytes() + b'x')
        with self.assertRaises(ValueError):
            check.check_artifacts(self.root, sdk)


if __name__ == '__main__':
    unittest.main()
