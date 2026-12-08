import signal
import unittest
from restored_matching import validate, validate_failure


class RestoredMatchingTests(unittest.TestCase):
    seed = b'SEED,1,pre-logo,1,808088\n'
    frame = b'AST_MATCH,1,pre-logo,1,1,6,7,808088,00,01,01\n'
    input = b'INPUT_STATE,1,0080,00000000,00000000,00000000,00000000,00000000\n'
    failure = b'AST_MATCH_FAIL,2,1,808088,8,00000002,0,ffffffff,0,ffffffff,0,ffffffff,0,ffffffff\n'
    def test_match(self):
        self.assertEqual(validate(self.seed+self.frame,1,'pre-logo'),1)
    def test_missing_callback(self):
        with self.assertRaises(ValueError): validate(self.seed,1,'pre-logo')
    def test_invalid_boundary(self):
        with self.assertRaises(ValueError): validate(self.seed+self.frame.replace(b'808088',b'a88000'),1,'pre-logo')
    def test_replay_observation(self):
        self.assertEqual(validate(self.seed+self.frame+self.input,1,'pre-logo',True),1)
    def test_missing_replay_observation(self):
        with self.assertRaises(ValueError): validate(self.seed+self.frame,1,'pre-logo',True)
    def test_wrong_input(self):
        with self.assertRaises(ValueError): validate(self.seed+self.frame+self.input.replace(b'0080',b'0040'),1,'pre-logo',True)
    def test_expected_failure(self):
        validate_failure(self.failure,-signal.SIGABRT,1,'pre-logo','corrupt')
    def test_wrong_failure(self):
        with self.assertRaises(ValueError): validate_failure(self.failure.replace(b',8,',b',9,'),-signal.SIGABRT,1,'pre-logo','corrupt')
    def test_wrong_exit(self):
        with self.assertRaises(ValueError): validate_failure(self.failure,1,1,'pre-logo','corrupt')

if __name__ == '__main__': unittest.main()
