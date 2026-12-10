"""ROM-free controls for parallel mandatory world probe execution."""
from pathlib import Path
import subprocess
import sys
import threading
import unittest
from unittest.mock import patch

from track_a_gate import REQUIRED_CASES, probe_specs
from verification_integrity import OrderedCapture, ProbeExecution, execute_probe


class OrderedCaptureTests(unittest.TestCase):
    def setUp(self):
        self.recorded = []

    def capture(self, label, command, _execution=None, **kwargs):
        execution = _execution if _execution is not None else execute_probe(command, **kwargs)
        self.recorded.append(label)
        result = execution.result()
        result.check_returncode()
        return result

    def specs(self, *labels):
        return [(label, [sys.executable, '-c', f'print({label!r})'], dict(capture_output=True, text=True, timeout=5)) for label in labels]

    def test_out_of_order_worker_completion(self):
        finished = threading.Event()
        def worker(command, **kwargs):
            label = command[0]
            if label == 'first':
                if not finished.wait(5):
                    raise RuntimeError('Second worker did not execute concurrently')
            else:
                finished.set()
            return ProbeExecution(subprocess.CompletedProcess(command, 0, label, ''), 0.01)
        with patch('verification_integrity.execute_probe', side_effect=worker):
            with OrderedCapture(self.capture, 2).batch([(x, [x], {}) for x in ('first', 'second')]) as take:
                self.assertEqual(take('first').stdout, 'first')
                self.assertEqual(take('second').stdout, 'second')
        self.assertEqual(self.recorded, ['first', 'second'])

    def test_serial_and_parallel_equivalent(self):
        for jobs in (1, 2):
            self.recorded.clear()
            with OrderedCapture(self.capture, jobs).batch(self.specs('a', 'b', 'c')) as take:
                self.assertEqual([take(x).stdout for x in ('a', 'b', 'c')], ['a\n', 'b\n', 'c\n'])
            self.assertEqual(self.recorded, ['a', 'b', 'c'])

    def test_nonzero_exit_stops_ordered_validation(self):
        specs = self.specs('a', 'b', 'c')
        specs[1][1][-1] = 'import sys; print("failure", file=sys.stderr); sys.exit(9)'
        with self.assertRaises(subprocess.CalledProcessError) as caught:
            with OrderedCapture(self.capture, 2).batch(specs) as take:
                take('a')
                take('b')
        self.assertEqual(caught.exception.returncode, 9)
        self.assertEqual(caught.exception.stderr, 'failure\n')
        self.assertEqual(self.recorded, ['a', 'b'])

    def test_timeout_retains_partial_output(self):
        # Simulate the actual subprocess exception: process startup latency
        # must not decide whether this wrapper preserves the returned bytes.
        command = [sys.executable, '-c', 'print("prefix")']
        exc = subprocess.TimeoutExpired(command, 1, output=b'prefix\n', stderr=b'diagnostic\n')
        with patch('verification_integrity.subprocess.run', side_effect=exc) as run:
            with patch('verification_integrity.time.monotonic', side_effect=[10, 10.25]):
                execution = execute_probe(command, capture_output=True, timeout=1)
        run.assert_called_once_with(command, check=False, capture_output=True, timeout=1)
        with self.assertRaises(subprocess.TimeoutExpired) as caught:
            execution.result()
        self.assertIs(caught.exception, exc)
        self.assertEqual(caught.exception.stdout, b'prefix\n')
        self.assertEqual(caught.exception.stderr, b'diagnostic\n')
        self.assertEqual(execution.seconds, 0.25)

    def test_real_subprocess_timeout(self):
        execution = execute_probe([sys.executable, '-c', 'import time; time.sleep(30)'], capture_output=True, timeout=1)
        with self.assertRaises(subprocess.TimeoutExpired):
            execution.result()
        self.assertGreater(execution.seconds, 0)

    def test_invalid_plan_or_consumption(self):
        with self.assertRaises(ValueError):
            OrderedCapture(self.capture, 0)
        for jobs in (1, 2):
            with self.assertRaisesRegex(ValueError, 'Duplicate probe label'):
                with OrderedCapture(self.capture, jobs).batch(self.specs('a', 'a')):
                    pass
            with self.assertRaisesRegex(ValueError, 'Unexpected probe order'):
                with OrderedCapture(self.capture, jobs).batch(self.specs('a', 'b')) as take:
                    take('b')
            with self.assertRaisesRegex(ValueError, 'Unconsumed probes'):
                with OrderedCapture(self.capture, jobs).batch(self.specs('a', 'b')) as take:
                    take('a')

    def test_world_plan_keeps_all_required_cases(self):
        specs = list(probe_specs(Path('/build'), Path('/assets.dat')))
        self.assertEqual(len(specs), 172)
        self.assertEqual({label for label, _, _ in specs}, REQUIRED_CASES)
        self.assertEqual(specs[0][1], ['/build/original_overworld_loading_reconcile_probe', '/build/original1.bs', '/assets.dat', '1', '/build/supplement1.sfc'])
        self.assertEqual(specs[0][2], dict(capture_output=True, text=True, timeout=480))
        self.assertEqual(specs[1][1][-1], 'direct-opening')
        self.assertEqual(specs[6][1][0], '/build/original_custom_actor_probe')
        self.assertEqual(specs[7][1][0], '/build/original_buzzblob_active_probe')
        self.assertEqual(specs[47][1][-1], 'river-crossing')
        self.assertEqual(specs[48][1][-1], 'land-entry')
        self.assertEqual(specs[49][1][-1], 'potion-roundtrip')
        self.assertEqual(specs[50][1][-1], 'eastern-grounds')
        self.assertEqual(specs[52][1][-1], 'roundtrip')
        self.assertEqual(specs[28][1][0], '/build/original_intraroom_stairs_probe')
        self.assertEqual(specs[29][1][0], '/build/original_spiral_stairs_probe')
        self.assertEqual(specs[31][1][0], '/build/original_interroom_stairs_probe')
        self.assertEqual(specs[32][1][0], '/build/original_falling_transition_probe')
        self.assertEqual(specs[35][1][0], '/build/original_boss_return_probe')
        self.assertEqual(specs[36][1], ['/build/original_floor_hud_probe', '/build/original1.bs', '/assets.dat', '1'])
        self.assertEqual(specs[37][1], ['/build/original_boss_prize_tag_probe', '/build/original1.bs', '/assets.dat', '1', '/build/supplement1.sfc'])
        self.assertEqual(specs[30][1], ['/build/original_locked_door_probe', '/build/original1.bs', '/assets.dat', '1', '/build/supplement1.sfc'])
        self.assertEqual(specs[33][1], ['/build/original_room_puzzle_probe', '/build/original1.bs', '/assets.dat', '1', '/build/supplement1.sfc'])
        self.assertEqual(specs[34][1], ['/build/original_sword_door_probe', '/build/original1.bs', '/assets.dat', '1', '/build/supplement1.sfc'])
        self.assertEqual(specs[-1][1][-1], 'extended')


if __name__ == '__main__':
    unittest.main()
