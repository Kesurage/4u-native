#!/usr/bin/env python3
# ROUND 5b: the any/all RHS span fix.
p = '/home/z/my-project/app_native/reshade_fx.cpp'
s = open(p).read()

old = '''                        if (cmp > 0) {
                            const std::string gop = (cop == ">" || cop == ">=") ?
                                (cop == ">" ? "greaterThan" : "greaterThanEqual") :
                                (cop == "<" ? "lessThan" : "lessThanEqual");
                            if (need_space) out += " ";
                            out += name + "(" + gop + "(";
                            EmitTokens(i + 2, cmp, out);
                            out += ", ";
                            EmitTokens(cmp + 1, k2 - 1, out);
                            out += ")))";
                            i = k2 - 1;
                            need_space = false;
                            continue;
                        }'''
new = '''                        if (cmp > 0) {
                            // the compare found at depth 1 - the scan CONTINUES to the
                            // group's close so the RHS span is whole (the first break left
                            // k2 AT the compare and the RHS emitted empty: 'any(greaterThan(
                            // color, )))' in the Levels proof)
                            while (k2 < to) {
                                const std::string& x2 = t_[k2].text;
                                if (x2 == "(") ++d2;
                                else if (x2 == ")") { --d2; if (d2 == 0) { ++k2; break; } }
                                ++k2;
                            }
                            const std::string gop = (cop == ">" || cop == ">=") ?
                                (cop == ">" ? "greaterThan" : "greaterThanEqual") :
                                (cop == "<" ? "lessThan" : "lessThanEqual");
                            if (need_space) out += " ";
                            out += name + "(" + gop + "(";
                            EmitTokens(i + 2, cmp, out);
                            out += ", ";
                            EmitTokens(cmp + 1, k2 - 1, out);
                            out += "))";
                            i = k2 - 1;
                            need_space = false;
                            continue;
                        }'''
assert s.count(old) == 1, 'any/all span anchor'
s = s.replace(old, new)
open(p, 'w').write(s)
print('round 5b applied')
