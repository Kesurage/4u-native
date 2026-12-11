#!/usr/bin/env python3
# ROUND 4c: fx_truthy(bool) + the cast operand scan fix.
p = '/home/z/my-project/app_native/reshade_fx.cpp'
s = open(p).read()

# (1) fx_truthy(bool): the bool uniform wraps ('if(HighlightClipping)')
old = 'bool fx_truthy(float x) { return x != 0.0; }'
new = '''bool fx_truthy(bool x) { return x; }
bool fx_truthy(float x) { return x != 0.0; }'''
assert s.count(old) == 1, 'overload anchor'
s = s.replace(old, new)

# (2) the cast operand: take the NAME first, then the chains
old2 = '''                } else {
                    // a name; then any .swiz / [idx] chain
                    while (e5 < to && (t_[e5].text == "." || t_[e5].text == "[")) {
                        e5 += 2;   // the '.'/'[' and its member
                        if (e5 - 2 < to && t_[e5 - 2].text == "[") {
                            // the index: through its ']'
                            while (e5 < to && t_[e5].text != "]") ++e5;
                            ++e5;
                        }
                    }
                }'''
new2 = '''                } else if (e5 < to && t_[e5].kind == ParserTok::Id) {
                    ++e5;   // the name itself
                    // then any .swiz / [idx] chain
                    while (e5 < to && (t_[e5].text == "." || t_[e5].text == "[")) {
                        ++e5;   // the '.' or '['
                        if (t_[e5 - 1].text == "[") {
                            while (e5 < to && t_[e5].text != "]") ++e5;
                            ++e5;   // the ']'
                        } else if (e5 < to) {
                            ++e5;   // the member
                        }
                    }
                }'''
assert s.count(old2) == 1, 'cast operand anchor'
s = s.replace(old2, new2)

open(p, 'w').write(s)
print('round 4c applied')
