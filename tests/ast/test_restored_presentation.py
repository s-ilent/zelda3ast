import csv
import io
import unittest
from restored_presentation import validate


def fixture(week=1,save=False):
    rows=[]
    for i in range(16 if save else 194):
        rows.append(dict(week=week, step=i, pc=('a48382' if i==0 else 'a48398' if i==15 else 'a48394') if save else ('a88117' if i==0 else 'a88125' if i==1 else 'a88138' if i==193 else 'a88134'), hold_count=i if save else max(0,i-1),forced_blank=int(not save and i==0),brightness=i if save else 15 if i else 0,wram_raw=23 if save else 10,stack_raw=12 if save else 8,vram=0,cgram=0,oam=0,sram=0,audio_writes=int(save),audio_value=11 if save else 0))
    if not save:
        for i,pc in enumerate(('c1f125','c1f16b','c1f190'),194):
            rows.append(dict(week=week,step=i,pc=pc,hold_count=192,forced_blank=1,brightness=0,wram_raw=10,stack_raw=8,vram=0,cgram=0,oam=0,sram=0,audio_writes=0,audio_value=0))
    return rows


def encode(rows):
    out=io.StringIO();w=csv.DictWriter(out,fieldnames=rows[0]);w.writeheader();w.writerows(rows);return out.getvalue().encode()


class PresentationTests(unittest.TestCase):
    def test_positive(self):
        self.assertEqual(len(validate(encode(fixture()),1,'logo')),197)
        self.assertEqual(len(validate(encode(fixture(save=True)),1,'save-fade')),16)

    def test_incomplete(self):
        with self.assertRaises(ValueError): validate(encode(fixture()[:-1]),1,'logo')

    def test_incorrect_pc(self):
        rows=fixture();rows[10]['pc']='a88138'
        with self.assertRaises(ValueError): validate(encode(rows),1,'logo')

    def test_incorrect_region(self):
        rows=fixture();rows[20]['vram']=1
        with self.assertRaises(ValueError): validate(encode(rows),1,'logo')

    def test_incorrect_sound(self):
        rows=fixture(save=True);rows[0]['audio_value']=10
        with self.assertRaises(ValueError): validate(encode(rows),1,'save-fade')

    def test_new_difference(self):
        rows=fixture(save=True);rows[2]['wram_raw']+=1
        with self.assertRaises(ValueError): validate(encode(rows),1,'save-fade')

    def test_incorrect_brightness(self):
        rows=fixture(save=True);rows[7]['brightness']=6
        with self.assertRaises(ValueError): validate(encode(rows),1,'save-fade')

    def test_title_upload_required(self):
        rows=fixture(); rows.pop(195)
        with self.assertRaises(ValueError): validate(encode(rows),1,'logo')

    def test_title_boundary_order(self):
        rows=fixture(); rows[194]['pc']='c1f190'
        with self.assertRaises(ValueError): validate(encode(rows),1,'logo')

    def test_title_raw_differences(self):
        rows=fixture(); rows[196]['stack_raw']=9; rows[196]['wram_raw']=11
        with self.assertRaises(ValueError): validate(encode(rows),1,'logo')

    def test_title_forced_blank(self):
        rows=fixture(); rows[194]['forced_blank']=0
        with self.assertRaises(ValueError): validate(encode(rows),1,'logo')
