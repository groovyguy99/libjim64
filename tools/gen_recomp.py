"""Generate libjim64's copy of the Earthworm Jim 3D recompiled code.

Input : the N64Recomp output of your own EWJ3D ROM (EarthwormJimRe3D/recomp/RecompiledFuncs).
Output: libjim64/gen/  (ROM-derived, never committed / redistributed)

  * strips every Re3D port hook / profiler line, so the code is the pure game
  * renames the functions libjim64 replaces (host collision, I/O) to jim64_orig_<name>;
    libjim64 provides <name> itself, and may still call the original
  * writes gen/jim64_lookup.c (vram -> function table for indirect calls)

usage: python gen_recomp.py <RecompiledFuncs dir> <out dir>
"""
import os, re, sys, glob

# Functions libjim64 overrides (see src/). Keep in sync with src/jim64_hooks.c.
OVERRIDES = [
    'func_8002BFF8',   # floor height query  (f12=x, f14=z, a2=normal out, a3=surface out) -> f0
    'func_8002CF94',   # wall push-out        (a0=contact rec, a1=pos io, ..., radius)       -> v0
    'func_8002F0E0',   # sphere blocked?      (a0=centre, a1=radius, sp+0x10 floor check)   -> v0
    'func_80072088',   # play sound effect    (9th arg sp+0x20 = sound id)
    'func_8007333C',   # play voice line      (a1 = sound id; Jim's grunts/quips/hurt yells)
]

src_dir, out_dir = sys.argv[1], sys.argv[2]
os.makedirs(out_dir, exist_ok=True)
DROP = re.compile(r'/\* re3d-(prof|hook) \*/|^(int|void) re3d_\w+\(uint8_t\* rdram, recomp_context\* ctx\);')
WRAPPED = re.compile(r'^(\s*)re3d_voicevol_begin\(rdram, ctx\); (func_\w+)\(rdram, ctx\); re3d_voicevol_end\(rdram, ctx\); /\* re3d-hook \*/$')

renamed = set()
for path in sorted(glob.glob(os.path.join(src_dir, 'funcs_*.c'))):
    text = open(path, encoding='utf8', newline='').read()
    nl = '\r\n' if '\r\n' in text else '\n'
    out = []
    for line in text.split(nl):
        m = WRAPPED.match(line)
        if m:
            out.append('%s%s(rdram, ctx);' % (m.group(1), m.group(2)))
            continue
        if line.startswith('void re3d_voicevol_begin'):
            continue
        if DROP.search(line):
            continue
        out.append(line)
    text = '\n'.join(out)
    for fn in OVERRIDES:
        sig = 'RECOMP_FUNC void %s(uint8_t* rdram, recomp_context* ctx) {' % fn
        if sig in text:
            text = text.replace(sig, 'RECOMP_FUNC void jim64_orig_%s(uint8_t* rdram, recomp_context* ctx) {' % fn)
            renamed.add(fn)
    assert 're3d_' not in text, path
    open(os.path.join(out_dir, os.path.basename(path)), 'w', encoding='utf8', newline='\n').write(text)

missing = set(OVERRIDES) - renamed
assert not missing, missing

h = open(os.path.join(src_dir, 'funcs.h'), encoding='utf8').read()
h += '\n/* libjim64 overrides: originals renamed by gen_recomp.py */\n'
for fn in OVERRIDES:
    h += 'RECOMP_FUNC void jim64_orig_%s(uint8_t* rdram, recomp_context* ctx);\n' % fn
open(os.path.join(out_dir, 'funcs.h'), 'w', encoding='utf8', newline='\n').write(h)

inl = open(os.path.join(src_dir, 'recomp_overlays.inl'), encoding='utf8').read()
ents = re.findall(r'\{ \.func = (\w+), \.offset = (0x[0-9A-Fa-f]+)', inl)
with open(os.path.join(out_dir, 'jim64_lookup.c'), 'w', newline='\n') as f:
    f.write('#include "recomp.h"\n#include "funcs.h"\n#include "jim64_internal.h"\n\n')
    f.write('const Jim64FuncEntry jim64_func_table[] = {\n')
    for name, off in sorted(ents, key=lambda e: int(e[1], 16)):
        f.write('    { 0x%08XU, %s },\n' % (0x80000400 + int(off, 16), name))
    f.write('};\nconst unsigned jim64_func_count = %d;\n' % len(ents))
print('generated %d files, %d functions, overrides: %s' % (len(glob.glob(os.path.join(out_dir, 'funcs_*.c'))), len(ents), ', '.join(sorted(renamed))))
