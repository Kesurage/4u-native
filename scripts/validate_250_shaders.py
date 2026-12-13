#!/usr/bin/env python3
"""Extract the merged 2.5.0 shaders and put each before the REAL compiler
(scripts/fx/glslang_validate.cpp, mh4n's vendored glslang). The merge round's
three: upstream's fsr1.cpp scaler family (kEasu, kRcas, kSgsr - #version 300 es,
validated as-is; EASU/RCAS/SGSR's numbers are Qualcomm's/AMD's own and untouched
by the merge), plus the fork's kFilterCode (ES 100, the 2.5.0 glow hold-out block
inside the compose template as the app really compiles it).
"""
import re
import subprocess
import sys

ROOT = '/home/z/my-project'
CPP = f'{ROOT}/app_native/fsr1.cpp'
SS = f'{ROOT}/app_native/shared_screens.cpp'

cases = []

def grab(source, marker, end_marker='")"'):
    m = re.search(re.escape(marker) + r'\s*=\s*R"\((.*?)\)"', source, re.S)
    assert m, marker
    return m.group(1)

fsr1 = open(CPP).read()
for name in ('kEasu', 'kRcas', 'kSgsr'):
    body = grab(fsr1, f'constexpr const char* {name}')
    cases.append((f'fsr1_{name}', body, None))

# kFilterCode: the shared snippet, wrapped as its compose template declares it.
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
cases.append(('kFilterCode_glow_holdout', template, None))

fails = 0
for name, body, _ in cases:
    open('/tmp/shader.frag', 'w').write(body)
    r = subprocess.run(['/tmp/glslang_validate', '/tmp/shader.frag'], capture_output=True, text=True)
    ok = r.returncode == 0
    print(f'{name:28s} {"PASS" if ok else "FAIL"}')
    if not ok:
        print(r.stdout, r.stderr)
        fails += 1
sys.exit(1 if fails else 0)
