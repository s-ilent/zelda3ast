import csv
import io
import unittest
from restored_title_pages import FIELDS, expected_events, validate


def fixture(policy=1):
    rows=[]
    for i,(page,pc,event,phase,brightness,polls,flag,inp) in enumerate(expected_events(policy),1):
        rows.append([1,policy,i,page,pc,event,phase,brightness,polls,flag,f'{inp or 0:04x}',i,10])
    p1=sum(r[5]=='poll-before' and r[3]==1 for r in rows)
    p2=sum(r[5]=='poll-before' and r[3]==2 for r in rows)
    done=f'DONE,1,{policy},{len(rows)},{rows[-1][3]},{p1},{p2},{len(rows)}\n'.encode()
    return rows,done


def encode(rows):
    f=io.StringIO();w=csv.writer(f);w.writerow(FIELDS);w.writerows(rows);return f.getvalue().encode()


class TitleTests(unittest.TestCase):
    def test_counts(self):
        for p in range(1,17):
            rows,done=fixture(p)
            count=validate(encode(rows),done,1,p)
            self.assertEqual(count['checkpoints'],204 if p in (2,3,9,10,11,12) else 149 if p==4 else 57)
    def test_missing(self):
        rows,done=fixture();self.assertRaises(ValueError,validate,encode(rows[:-1]),done,1,1)
    def test_order(self):
        rows,done=fixture();rows[0],rows[1]=rows[1],rows[0];self.assertRaises(ValueError,validate,encode(rows),done,1,1)
    def test_skip_flag(self):
        rows,done=fixture(3);next(r for r in rows if r[5]=='poll-no-button')[9]=1;self.assertRaises(ValueError,validate,encode(rows),done,1,3)
    def test_fade_last(self):
        rows,done=fixture();[r for r in rows if r[5]=='fade-after'][-1][7]=0;self.assertRaises(ValueError,validate,encode(rows),done,1,1)
    def test_input(self):
        rows,done=fixture(4);[r for r in rows if r[5]=='poll-before'][-1][10]='0000';self.assertRaises(ValueError,validate,encode(rows),done,1,4)
    def test_completion(self):
        rows,done=fixture();self.assertRaises(ValueError,validate,encode(rows),b'',1,1);self.assertRaises(ValueError,validate,encode(rows),done+done,1,1)
    def test_audio_boundary(self):
        rows,done=fixture();next(r for r in rows if r[5]=='bank1-reference-only')[5]='bank-matched';self.assertRaises(ValueError,validate,encode(rows),done,1,1)
