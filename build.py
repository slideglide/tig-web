#!/usr/bin/env python3
import os, pathlib, re, subprocess, sys

MIN_X = 666
PIT_TILE_WIDTH = 40
GAPS = ((10400, 1170), (15854, 2000), (39100, 500))
SLOTS = {'SLOT_LEVEL1': 'level1', 'SLOT_XBOX': 'xbox', 'SLOT_LEVEL2': 'level2',
         'SLOT_LEVEL3': 'level3', 'SLOT_LEVEL4': 'level4'}
GAPPED = {'level1', 'xbox'}
SYSROOTS = ('/usr/share/wasi-sysroot', '/usr', '/opt/wasi-sdk/share/wasi-sysroot',
            '/opt/homebrew/opt/wasi-libc/share/wasi-sysroot', '/usr/local/opt/wasi-libc/share/wasi-sysroot')

root = pathlib.Path(__file__).parent


def level(name):
    items, last = [], {}
    path = root / f'levels/{name}.txt'
    for number, line in enumerate(path.read_text().splitlines(), 1):
        def fail(reason):
            sys.exit(f'{path}:{number}: {reason}: {line}')

        match = re.fullmatch(r'(block|spike) (\d+)(?: (-?\d+))?|(pit) (\d+) (\d+)', line)
        if not match:
            fail('bad line')
        kind = match[4] or match[1]
        x, y = int(match[5] or match[2]), int(match[6] or match[3] or 0)
        if kind == 'pit' and y < x:
            fail('pit ends before it starts')
        shift = sum(gap for start, gap in GAPS if name in GAPPED and x > start)
        x -= shift
        if kind == 'pit':
            y -= shift
        order = 'pit' if kind == 'pit' else 'solid'
        if x < MIN_X:
            fail(f'x is {x} in game, the minimum is {MIN_X}')
        if x < last.get(order, 0):
            fail(f'x is {x} in game, it must be at least {last[order]}')
        last[order] = x + (y - x) // PIT_TILE_WIDTH * PIT_TILE_WIDTH if kind == 'pit' else x
        items.append(f'    {{ITEM_{kind.upper()}, {x}, {y}}},')
    return '\n'.join([f'static const Item {name}[] = {{', *items, '    {ITEM_END},', '};', ''])


sysroots = [os.environ['WASI_SYSROOT']] if 'WASI_SYSROOT' in os.environ else SYSROOTS
sysroot = next((path for path in sysroots if os.path.isfile(f'{path}/include/wasm32-wasip1/stdlib.h')), None)
if not sysroot:
    sys.exit(f'wasi-libc not found in {", ".join(sysroots)}; set WASI_SYSROOT')

images = sorted(path.stem for path in (root / 'web/assets').glob('*.png'))
(root / 'web/images.txt').write_text('\n'.join(images) + '\n')

table = ', '.join(f'[{slot}] = {name}' for slot, name in SLOTS.items())
(root / 'build').mkdir(exist_ok=True)
(root / 'build/levels.h').write_text(''.join(map(level, SLOTS.values()))
                                     + f'static const Item *const LEVELS[SLOT_COUNT] = {{{table}}};\n')

subprocess.run(['clang', '-I', root / 'build',
                '--target=wasm32-wasip1', f'--sysroot={sysroot}', '-O2', '-Wall',
                '-mexec-model=reactor', '-Wl,--allow-undefined',
                '-o', root / 'web/game.wasm', *sorted((root / 'src').glob('*.c'))], check=True)
