import json
import tempfile
import unittest
from pathlib import Path
from controller_replay import input_text, parse_inputs, parse_states, load_recording
from replay_scenarios import MOVEMENT, ROOM_EXIT, SCENARIOS, movement_case
from test_controller_replay import state
from perturbation_audit import FIELDS


def sample_rows(week):
    return [dict(week=str(week),**{k:str(v) for k,v in MOVEMENT.decode_case(case).items()},frame=str(f),input='0000')
            for case in MOVEMENT.cases(week) for f in (1,2)]


def state_lines(rows):
    return '\n'.join('PERT_STATE,'+','.join(r[k] for k in FIELDS) for r in rows)


class ReplayScenarios(unittest.TestCase):
    def test_discovery(self):
        self.assertEqual(set(SCENARIOS),{'movement','room-exit'})
        self.assertEqual(MOVEMENT.weeks,(2,3,4));self.assertEqual(ROOM_EXIT.weeks,(1,2,3,4))
    def test_multiple_fixtures_per_identity(self):
        cases=MOVEMENT.cases(4)
        self.assertEqual(len(cases),14);self.assertEqual(len(set(cases)),14)
        self.assertEqual(cases[:2],(3,6))
        for case in cases:self.assertEqual(movement_case(MOVEMENT.decode_case(case)),case)
        self.assertEqual(len(parse_inputs(input_text(sample_rows(4),MOVEMENT),4,MOVEMENT)),28)
    def test_wrong_scenario_episode_and_case(self):
        raw=input_text(sample_rows(4),MOVEMENT)
        for week,scenario in ((1,MOVEMENT),(4,ROOM_EXIT),(2,MOVEMENT)):
            with self.subTest(week=week,scenario=scenario.name),self.assertRaises(ValueError):parse_inputs(raw,week,scenario)
        with self.assertRaises(ValueError):parse_inputs(raw.replace('4,3,1','4,1,1'),4,MOVEMENT)
    def test_missing_case_or_frame(self):
        rows=sample_rows(4)
        for bad in (rows[2:],rows[1:],rows[:2]+rows[4:]):
            with self.assertRaises(ValueError):parse_inputs(input_text(bad,MOVEMENT),4,MOVEMENT)
    def test_checkpoint_contract_without_prefix(self):
        rows=sample_rows(4);states=[]
        for case in MOVEMENT.cases(4):
            states.extend(state(week='4',identity=str(case),frame=str(f),stage='initial' if f==0 else 'frame') for f in range(3))
        self.assertEqual(len(parse_states(state_lines(states),4,rows,True,MOVEMENT)),42)
        with self.assertRaises(AssertionError):parse_states(state_lines(states[1:]),4,rows,True,MOVEMENT)
        with self.assertRaises((AssertionError,KeyError)):parse_states(state_lines(states+[state(week='4',identity='54',stage='properties')]),4,rows,True,MOVEMENT)
    def test_movement_instrumentation_uses_case_key(self):
        source=Path(__file__).with_name(MOVEMENT.probe+'.c').read_text()
        generated=MOVEMENT.instrument(source)
        self.assertIn('replay_input(week,((id-1)*8+f+1),frame,input)',generated)
        self.assertIn('perturb_snapshot(sn,week,((id-1)*8+f+1),0,"initial"',generated)
        self.assertNotIn('perturb_frame,"properties"',generated)
    def test_prefix_contract_owned_by_scenario(self):
        self.assertEqual(MOVEMENT.load_prefixes(''),[])
        with self.assertRaises(ValueError):MOVEMENT.load_prefixes('unexpected')
        with self.assertRaises(ValueError):ROOM_EXIT.load_prefixes('unknown\nfield\n')
        self.assertEqual(ROOM_EXIT.parse_prefixes('OW_FINAL,'+','.join('0' for _ in ROOM_EXIT.prefix_fields)),[dict.fromkeys(ROOM_EXIT.prefix_fields,'0')])
    def test_recording_fixture_mismatch(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);(p/'manifest.json').write_text(json.dumps(dict(version=1,fixture=ROOM_EXIT.fixture)))
            with self.assertRaisesRegex(ValueError,'format/fixture'):load_recording(p,{},MOVEMENT)
    def test_new_scenario_requires_instrumentation_provenance(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);provenance=dict(fixture_files={},roms={},assets_sha256='a',instrumented_probe_sha256='b',case_map={})
            manifest=dict(version=1,fixture=MOVEMENT.fixture,**provenance);manifest.pop('instrumented_probe_sha256')
            (p/'manifest.json').write_text(json.dumps(manifest))
            with self.assertRaisesRegex(ValueError,'instrumented_probe_sha256'):load_recording(p,provenance,MOVEMENT)
            manifest['instrumented_probe_sha256']='b';manifest['case_map']={'unexpected':{}}
            (p/'manifest.json').write_text(json.dumps(manifest))
            with self.assertRaisesRegex(ValueError,'case_map'):load_recording(p,provenance,MOVEMENT)
