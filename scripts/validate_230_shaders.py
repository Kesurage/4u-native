#!/usr/bin/env python3
"""Extract the edited GLSL strings and put each before the REAL compiler
(scripts/fx/glslang_validate.cpp, mh4n's vendored glslang) - the same bar every
shader in this codebase is judged by. The two edited shader families of 2.3.0:
- picture_fx.h: kFSharpBilinear, kFxaa (both #version 300 es)
- shared_screens.cpp's kFilterCode clarity block (a GLSL ES 100 snippet embedded in
  a template; extracted with the uniforms the template declares, validated as 300 es
  so the compiler's judgement is about the arithmetic, not the dialect)
"""
import re, subprocess, sys, os

os.makedirs('/tmp/shadercheck', exist_ok=True)
fails = []

def check(name, source, version_out=None):
    path = '/tmp/shadercheck/%s.frag' % name
    src = source
    if version_out:
        src = src.replace('#version 300 es', '#version 300 es', 1)
    with open(path, 'w') as f:
        f.write(src)
    r = subprocess.run(['/tmp/glslang_validate', path], capture_output=True, text=True)
    ok = r.returncode == 0
    print('%-28s %s%s' % (name, 'PASS' if ok else 'FAIL', '' if ok else '\n' + r.stdout + r.stderr))
    if not ok:
        fails.append(name)

# 1. picture_fx.h: the raw strings
h = open('app_native/picture_fx.h').read()
for const in ['kFSharpBilinear', 'kFxaa']:
    m = re.search(r'constexpr const char\* %s = R"\((.*?)\)";' % const, h, re.S)
    assert m, const + ' not found'
    check(const, m.group(1))

# 2. shared_screens.cpp: the clarity block of kFilterCode. The Filter() function is
# GLSL inside a larger template; pull the whole kFilterCode and validate it as a
# fragment shader with a main() that calls Filter, plus the sampler/uniform preamble
# the template injects elsewhere.
ss = open('app_native/shared_screens.cpp').read()
m = re.search(r'constexpr const char\* kFilterCode = R"\((.*?)\)";', ss, re.S)
assert m, 'kFilterCode not found'
body = m.group(1)
# kFilterCode is GLSL ES 100 by design (texture2D, no version line - the compose
# templates declare the version); validate it as the 100 it is.
preamble = '''precision highp float;
uniform sampler2D u_tex;
'''   # (u_glow_step: kFilterCode declares its own)
# kFilterCode's Filter() has `glow_at` as a parameter - give it a main that calls it.
tail = '''
void main() { gl_FragColor = vec4(Filter(vec3(0.5), vec2(0.5) * u_glow_step), 1.0); }
'''
# The embedded code declares u_tex's absence by design (the template does it); the
# preamble above declares it. Filter() returns vec3 - the wrapper uses it.
check('kFilterCode_clarity', preamble + body + tail)

sys.exit(1 if fails else 0)
