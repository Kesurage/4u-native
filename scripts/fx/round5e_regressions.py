#!/usr/bin/env python3
# ROUND 5e: fix the 5d regressions - the ternary's leading space, the sweep's scope.
p = '/home/z/my-project/app_native/reshade_fx.cpp'
s = open(p).read()

# (1) 'returnfx_truthy': after the trunc, out ends with 'return' - the space is missing.
old = '''                    if (cut6 != std::string::npos && cut6 <= out.size()) {
                        out.resize(cut6);
                        out += "fx_truthy(";
                        EmitTokens(c0, i, out);
                        out += ")";'''
new = '''                    if (cut6 != std::string::npos && cut6 <= out.size()) {
                        out.resize(cut6);
                        // (the boundary word 'return'/'='/'(' keeps its space: the wrap
                        // glues to it otherwise - 'returnfx_truthy(' in the proofs)
                        if (!out.empty() && (std::isalnum((unsigned char)out.back()) || out.back() == '_'))
                            out += " ";
                        out += "fx_truthy(";
                        EmitTokens(c0, i, out);
                        out += ")";'''
assert s.count(old) == 1, '1: ternary space anchor'
s = s.replace(old, new)

# (2) the DepthBuffer regression: the sweep emitted the ReShade namespace's helper
# functions (GetLinearizedDepth etc. - wait, those are the '#else' branch's statics... the
# sweep visits every function in 'needed' - 'needed' holds ALL the file's function names -
# including ReShade.fxh's namespace helpers whose bodies call tex2D(DepthBuffer,...).
# Before the sweep, those were never emitted (dead code) and their undefined references
# never compiled. THE FIX: the sweep must only add functions the ROOT'S CALL GRAPH reaches.
# Revert the sweep; keep the done-key overload fix (that part was right).
old2 = '''        visit(root);
        // the OVERLOADS and the helpers the root never calls by name-match: NGLighting's
        // UVtoPos x2 - the call resolves by GLSL's own overload rules, but BOTH signatures
        // must be emitted; the sweep visits every remaining parsed function
        for (const auto& fn : p_.functions)
            if (needed.count(fn.name)) visit(fn);
    }'''
new2 = '''        visit(root);
        // (the overload pairs: a call site reaches BOTH by name and the visit dedups by
        // the (name, param-count) key, so each signature emits once; a sweep of ALL
        // 'needed' names was WRONG - it emitted the dead ReShade-namespace helpers whose
        // bodies reference samplers the pass never declared, and every shader broke)
    }'''
assert s.count(old2) == 1, '2: sweep revert anchor'
s = s.replace(old2, new2)

# (3) BUT the overload call inside visit: the callee loop finds by NAME and visits the
# FIRST only. For an overload pair (UVtoPos x2), the call 'UVtoPos(texcoord, normal.a)'
# must emit BOTH signatures. The visit recursion: visit the found callee; then ALSO any
# other parsed function with the same name.
old3 = '''                const FxFunction* callee = p_.FindFunction(n);
                if (callee && callee->name != f.name) visit(*callee);'''
# find its true form
import re
i3 = s.find('const FxFunction* callee = p_.FindFunction(n);')
print('callee line at', i3)
j3 = s.find('}', i3)
print(repr(s[i3-50:j3+2]))
s2 = s
old3 = '''                if (!needed.count(n) && !p_.HasFunction(n)) continue;
                const FxFunction* callee = p_.FindFunction(n);
                if (callee && callee->name != f.name) visit(*callee);
                else if (callee && callee->name == f.name) {
                    // (a recursion: a prototype ahead - GLSL allows it)
                    protos_.push_back(f.name);
                }'''
if s2.count(old3) == 1:
    new3 = '''                if (!needed.count(n) && !p_.HasFunction(n)) continue;
                // (the OVERLOADS: every function of this name is visited - NGLighting's
                // UVtoPos x2 both emit, and GLSL's own rules pick the call's match)
                for (const auto& fn : p_.functions) {
                    if (fn.name != n) continue;
                    if (fn.body0 == f.body0 && fn.body1 == f.body1) {
                        // (a recursion: a prototype ahead - GLSL allows it)
                        protos_.push_back(f.name);
                        continue;
                    }
                    visit(fn);
                }'''
    s2 = s2.replace(old3, new3)
    open(p, 'w').write(s2)
    print('3: overload visit fixed')
else:
    open(p, 'w').write(s2)
    print('3: the callee block text differs - NOT patched (check manually)')
