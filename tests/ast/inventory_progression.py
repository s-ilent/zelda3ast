#!/usr/bin/env python3
"""Emit private original-ROM destination/room inventory, not a playable-route proof.

Pass the four original Japanese ROMs in episode order. Output is ROM-derived
and must remain private; do not commit it. Door edges use reciprocal positions
from Dungeon_CheckAdjacentRoomsForOpenDoors. Header links are candidates only:
room geometry, one-way paths, switches, items, actors and time are not simulated.
"""
import argparse
import hashlib
import json
from pathlib import Path
from collections import deque

ROOMS = 0x90


def inventory(data, week, hashes):
    if len(data) != 0x100000 or hashlib.sha256(data).hexdigest() != hashes[f'original_w{week}']:
        raise ValueError(f'Week {week}: not the expected original ROM')

    def read(address, count=1):
        i = ((address >> 16) & 127) * 0x8000 + (address & 0x7fff)
        if i + count > len(data):
            raise ValueError('Address outside ROM')
        return int.from_bytes(data[i:i + count], 'little')

    entrances = []
    for i in range(87):
        e = read(0x9bb634+i)
        if e >= 93:
            raise ValueError('Invalid entrance index')
        entrances.append(dict(entrance=e, screen=read(0x9bb4d8+2*i, 2),
                              position=read(0x9bb586+2*i, 2), room=read(0x82c3ce+2*e, 2),
                              palace=read(0x82cc86+e)))
    rooms = []
    header_table = 0x9f0000 | read(0x81b680, 2)
    for r in range(ROOMS):
        h = 0x9f0000 | read(header_table+2*r, 2)
        layout, door = (read(a+3*r, 3) for a in (0x9f8021, 0x9f81d1))
        if layout >> 16 != 0x9f or door >> 16 != 0x9f or not 0x8000 <= (layout & 0xffff) <= (door & 0xffff):
            raise ValueError('Invalid room directory')
        objects, ptr = [], layout+1
        for layer in range(2):
            while ptr+2 <= door and read(ptr, 2) != 0xffff:
                if ptr+4 > door:
                    raise ValueError('Truncated room object')
                objects.append(dict(layer=layer, position=read(ptr, 2), kind=read(ptr+2, 2)))
                ptr += 4
            if ptr+2 > door:
                raise ValueError('Unterminated room objects')
            ptr += 2
        doors = []
        for k in range(17):
            d = read(door+2*k, 2)
            if d == 0xffff:
                break
            doors.append(dict(position=d & 0xff, kind=d >> 8))
        else:
            raise ValueError('Unterminated room doors')
        rooms.append(dict(room=r, tags=[read(h+5),read(h+6)], pit=read(h+9),
                          stair_destinations=[read(h+10+k) for k in range(4)],
                          doors=doors, objects=objects))
    # Door positions are the two halves of a shared physical boundary. This
    # does not assert that the intervening room geometry or a locked door is passable.
    for room in rooms:
        r = room['room']; edges = []
        for delta, valid, pos, rev in ((-16,r>=16,0,0x61),(16,r+16<ROOMS,0x61,0),
                                       (-1,r%16!=0,2,0x63),(1,r%16!=15,0x63,2)):
            if not valid:
                continue
            for k in range(6):
                a = [d['kind'] for d in room['doors'] if d['position']==pos+16*k]
                b = [d['kind'] for d in rooms[r+delta]['doors'] if d['position']==rev+16*k]
                if a and b:
                    edges.append(dict(to=r+delta, kind='reciprocal-door', source_door_types=a, destination_door_types=b))
        # Header indices may be unused or depend on geometry. Only list stair
        # candidates for rooms with an inter-room stair object, not arbitrary headers.
        if any(o['kind'] in (4,6,8,10,24,26,28,30,32,34,36,38) for o in room['objects']):
            for k, dest in enumerate(room['stair_destinations']):
                if dest < ROOMS and dest != r:
                    edges.append(dict(to=dest, kind='candidate-stair', slot=k))
        room['candidate_edges'] = edges
    def path(start, goal):
        queue=deque([(start, [])]); seen={start}
        while queue:
            r, p=queue.popleft()
            if r==goal:
                return p
            for e in rooms[r]['candidate_edges']:
                if e['to'] not in seen:
                    seen.add(e['to']); queue.append((e['to'], p+[dict(source=r,**e)]))
        return None
    # Decode the original cumulative boss-exit lookup from its instruction operands.
    limit, source, dest = (0x800000 | read(a,2) for a in (0x80e166,0x80e16e,0x80e174))
    lo = read(limit+week-2) if week>1 else 0
    hi = read(limit+week-1)
    progression=[]
    for i in range(lo, hi):
        boss, landing = read(source+i), read(dest+i)
        candidates=[dict(e, candidate_path=path(e['room'], boss)) for e in entrances if e['room']==landing]
        progression.append(dict(boss_room=boss, exit_room=landing, entrance_matches=candidates,
                                note='Exit room is not necessarily the entrance; geometry and gameplay still require validation.'))
    return dict(week=week, original_sha256=hashes[f'original_w{week}'],
                start_room=read(0x82cf11+week-1), entrances=entrances, rooms=rooms,
                progression=progression)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('original',type=Path,nargs=4)
    p.add_argument('--output',type=Path,required=True)
    args=p.parse_args()
    hashes=json.loads(Path(__file__).with_name('input-hashes.json').read_text())
    args.output.write_text(json.dumps([inventory(f.read_bytes(),w,hashes) for w,f in enumerate(args.original,1)],indent=2)+'\n')


if __name__=='__main__':
    main()
