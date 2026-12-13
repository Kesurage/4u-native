#!/usr/bin/env python3
"""Extract the merged 2.6.0 shaders and put each before the REAL compiler
(scripts/fx/glslang_validate.cpp, mh4n's vendored glslang). The 2.6.0 set, after
the removals: upstream's fsr1.cpp scaler family (kEasu, kRcas, kSgsr - #version
300 es, validated as-is; EASU/RCAS/SGSR's numbers are Qualcomm's/AMD's own and
untouched), plus the fork's kFilterCode (ES 100, now the colour matrix alone -
the glow and clarity blocks were removed with their rows at the owner's word) and
kFSharpBilinear (the one kernel left of the fork's chain). kFxaa is GONE with its
row this round; it is no longer extracted or validated.
"""
import re
import subprocess
import sys

ROOT = '/home/z/my-project'
CPP = f'{ROOT}/app_native/fsr1.cpp'
SS = f'{ROOT}/app_native/shared_screens.cpp'
PFX = f'{ROOT}/app_native/picture_fx.h'

cases = []

def grab(source, marker):
    m = re.search(re.escape(marker) + r'\s*=\s*R"\((.*?)\)"', source, re.S)
    assert m, marker
    return m.group(1)

fsr1 = open(CPP).read()
for name in ('kEasu', 'kRcas', 'kSgsr'):
    cases.append((f'fsr1_{name}', grab(fsr1, f'constexpr const char* {name}')))

ss = open(SS).read()
filt = grab(ss, 'constexpr const char* kFilterCode')
template = (
    '#version 100\n'
    'precision mediump float;\n'
    'uniform sampler2D u_tex;\n'
    'varying vec2 v_uv;\n'
    + filt.replace('glow_at', 'v_uv')
    + '\nvoid main() { gl_FragColor = vec4(Filter(texture2D(u_tex, v_uv).rgb, v_uv), 1.0); }\n'
)
cases.append(('kFilterCode_2.6.0', template, None))

pfx = open(PFX).read()
cases.append(('kFSharpBilinear', grab(pfx, 'constexpr const char* kFSharpBilinear'), None))

fails = 0
for name, body, *_ in cases:
    open('/tmp/shader.frag', 'w').write(body)
    r = subprocess.run(['/tmp/glslang_validate', '/tmp/shader.frag'], capture_output=True, text=True)
    ok = r.returncode == 0
    print(f'{name:22s} {"PASS" if ok else "FAIL"}')
    if not ok:
        print(r.stdout, r.stderr)
        fails += 1
sys.exit(1 if fails else 0)
