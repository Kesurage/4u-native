#!/usr/bin/env python3
# ROUND 5c: the dot/pow scalar-first off-by-one + UVtoPos's overload emission check.
p = '/home/z/my-project/app_native/reshade_fx.cpp'
s = open(p).read()

# (1) the dot/pow scalar-first guard: 'commas[0] > i + 3' rejected the ONE-token arg
# ('dot(' '0.333' ','): the comma IS at i+3 - the true test is that the FIRST arg is a
# single Num token at i+2 and the comma follows it at i+3.
old = '''                        // the FIRST arg a bare Num and the second arg NOT a bare Num:
                        // widen the first
                        if (!commas.empty() &&
                            t_[i + 2].kind == ParserTok::Num &&
                            commas[0] > i + 3 &&
                            t_[commas[0] + 1].kind != ParserTok::Num) {'''
new = '''                        // the FIRST arg a bare Num and the second arg NOT a bare Num:
                        // widen the first. (the first round's 'commas[0] > i+3' rejected
                        // the one-token arg: 'dot(' '0.333' ',' - the comma IS at i+3)
                        if (!commas.empty() &&
                            t_[i + 2].kind == ParserTok::Num &&
                            commas[0] >= i + 3 &&
                            t_[commas[0] + 1].kind != ParserTok::Num) {'''
assert s.count(old) == 1, 'dot guard anchor'
s = s.replace(old, new)
open(p, 'w').write(s)
print('round 5c applied')
