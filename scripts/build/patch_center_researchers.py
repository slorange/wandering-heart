#!/usr/bin/env python3
"""Replace the three shared Center link attendants with researchers."""
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools'))
from patch_zone_event_r32pc_rod_guru import pack_object, parse_zone_event
sys.path.insert(0,str(ROOT/'scripts/build'))
from patch_r32_outdoor_rod_guru import write_events


def researcher_objects(objects):
    result=[]
    for obj in objects:
        fields=list(struct.unpack('<14HI',obj))
        if fields[0] in (0,1,2):
            fields[1]=338  # SPRITE_GSASSISTANTM: lab-coated researcher.
            fields[5]=9+fields[0]
        result.append(struct.pack('<14HI',*fields))
    return result


def patch_scripts(path):
    data=path.read_bytes()
    assert struct.unpack_from('<H',data,32)[0]==0xFD13,'run after rest/Abra'
    out=bytearray(48)
    for slot in range(8):
        struct.pack_into('<i',out,slot*4,struct.unpack_from('<i',data,slot*4)[0]+16)
    start=len(data)+16
    scripts=[]
    for slot, service in enumerate(('research_advice', 'plates', 'unown'), start=8):
        subprocess.check_call([str(ROOT/'tools/armips'), f'armips/scr_seq/scr_seq_center_{service}.s'], cwd=ROOT)
        body = (ROOT/f'build/center_{service}.bin').read_bytes()
        scripts.append(body)
        struct.pack_into('<i',out,slot*4,start-(slot*4+4))
        start+=len(body)
    subprocess.check_call([str(ROOT/'tools/armips'),'armips/scr_seq/scr_seq_center_fossils.s'],cwd=ROOT)
    scripts.append((ROOT/'build/center_fossils.bin').read_bytes())
    struct.pack_into('<i',out,44,start-48)
    out.extend(data[32:])
    for body in scripts:out.extend(body)
    path.write_bytes(out)


def patch_events(path):
    bg,objects,warps,coords=parse_zone_event(path.read_bytes())
    assert {struct.unpack_from('<H',o)[0] for o in objects}>={0,1,2}
    objects = researcher_objects(objects)
    assert all(struct.unpack_from('<H', obj)[0] != 9 for obj in objects)
    assert all(struct.unpack_from('<HH', obj, 24) != (3, 15) for obj in objects)
    fossil_fan = bytearray(pack_object(9, 12, 1, 3, 15))
    struct.pack_into('<H', fossil_fan, 2, 146)  # SPRITE_GSBOY1, the Schoolboy with glasses.
    objects.append(bytes(fossil_fan))
    write_events(path,bg,objects,warps,coords)


if __name__=='__main__':
    {'scripts':patch_scripts,'events':patch_events}[sys.argv[1]](Path(sys.argv[2]))
