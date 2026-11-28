#!/usr/bin/env python3
"""Cook the original driver limb enable gates for each supported race bank."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1]


def cook(args):
    source = args.source_root
    garage = source/'build/roster/models/garage.json'
    mii = source/'assets/mii-racers/audit.json'
    choices = json.loads(garage.read_text())['choices']+json.loads(mii.read_text())['choices']
    display_path = source/'assets/common/kartDriverDispParam.bin'
    display = display_path.read_bytes()
    assert struct.unpack_from('>II', display) == (36, 48)
    rows = []
    for choice in choices:
        character, vehicle = choice['character'], choice['vehicle']
        offset = 8+(vehicle*48+character)*56
        vectors = [struct.unpack_from('>3f', display, offset+at) for at in (0x14, 0x2c)]
        enabled = [sum(v*v for v in vector) > 2**-23 for vector in vectors]
        rows.append(dict(name=choice['prefix']+'driver.dskm', character=character,
                         vehicle=vehicle, hands=enabled[0], feet=enabled[1],
                         seatY=choice['seatY'],seatZ=choice['seatZ'],
                         footPosition=struct.unpack_from('>3f',display,offset+0x20),
                         footRotation=struct.unpack_from('>3f',display,offset+0x2c)))
    if len({r['name'] for r in rows}) != len(rows):
        raise ValueError('Duplicate driver bank')
    lines = ['#pragma once', '#include <cstring>', 'namespace mkw {',
             '// Generated from kartDriverDispParam.bin, USA807ba210..807ba318.',
             'struct DriverLimbOptions{const char* name;unsigned char character,vehicle;bool hands,feet;float seatY,seatZ,footPosition[3],footRotation[3];};',
             'inline const DriverLimbOptions* driverLimbOptions(const char* path){',
             '    static constexpr DriverLimbOptions options[]={']
    for row in rows:
        def literal(value):
            text=format(value,'.9g')
            return text+('.0f' if '.' not in text and 'e' not in text else 'f')
        lines.append('        {'+json.dumps(row['name'])+f",{row['character']},{row['vehicle']},"+
                     str(row['hands']).lower()+','+str(row['feet']).lower()+','+
                     literal(row['seatY'])+','+literal(row['seatZ'])+',{'+
                     ','.join(map(literal,row['footPosition']))+'},{'+
                     ','.join(map(literal,row['footRotation']))+'}},')
    lines += ['    };', "    const char* name=std::strrchr(path,'/');name=name?name+1:path;",
              '    for(const auto& option:options)if(!std::strcmp(option.name,name))return &option;',
              '    return nullptr;', '}', '}']
    args.output.write_text('\n'.join(lines)+'\n')
    args.evidence.mkdir(parents=True, exist_ok=True)
    receipt = dict(banks=rows, sources={str(p): hashlib.sha256(p.read_bytes()).hexdigest()
                                      for p in (garage, mii, display_path)})
    (args.evidence/'options.json').write_text(json.dumps(receipt, indent=2)+'\n')
    print(f'Cooked original enable gates for {len(rows)} driver banks')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source-root', type=Path, default=ROOT)
    parser.add_argument('--output', type=Path, default=ROOT/'include/mkw/driver_limb_data.hpp')
    parser.add_argument('--evidence', type=Path, default=ROOT/'build/driver-limb-bindings')
    cook(parser.parse_args())
