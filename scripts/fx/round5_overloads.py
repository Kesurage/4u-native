#!/usr/bin/env python3
# ROUND 5: the overloads, dot/pow scalar args, the vec compares.
p = '/home/z/my-project/app_native/reshade_fx.cpp'
s = open(p).read()

# ============ (A) the FUNCTION OVERLOADS: done-keyed-by-INDEX, not name ============
old = '''        std::set<std::string> done;
        std::function<void(const FxFunction&)> visit = [&](const FxFunction& f) {
            if (done.count(f.name)) return;
            done.insert(f.name);'''
new = '''        std::set<std::size_t> done;
        std::function<void(const FxFunction&)> visit = [&](const FxFunction& f) {
            // the OVERLOADS: a file may declare two functions of one name (NGLighting's
            # UVtoPos x2) - the visit keys by the FUNCTION'S INDEX, not its name, so both
            # signatures emit and GLSL's own overload resolution takes the call
            if (done.count(f.body0 * 131071 + f.name.size())) return;
            done.insert(f.body0 * 131071 + f.name.size());'''
new = new.replace('            # UVtoPos', '            //  UVtoPos').replace('            # signatures', '            //  signatures').replace('            # resolution', '            //  resolution')
assert s.count(old) == 1, 'A: overload anchor'
s = s.replace(old, new)
# the callee lookup must return the matching overload by param count when called... the
# visit uses FindFunction(name) which returns the FIRST - for the topological order it
# only matters that both get emitted. But the CALL site resolution is GLSL's. ALSO: the
# same-name recursion check - leave.

# ============ (B) dot(scalar, vec): the first arg widened ============
# 'dot(0.333, abs(...))' - dot's args must match. GLSL has no scalar dot. The rewrite:
# at Id 'dot', if the first arg is a NUM or a scalar name and the second is a vec - widen
# the FIRST to vec3. Token-level: args at depth 1; the first arg a bare Num -> wrap.
old2 = '''                else if (name == "sincos") {'''
new2 = '''                else if (name == "dot" || name == "pow" || name == "cross" ||
                         name == "min" || name == "max" || name == "step" ||
                         name == "distance" || name == "mod") {
                    // the SCALAR-FIRST mixes: HLSL broadcasts ('dot(0.333, vec3)' in
                    // NGLighting). The first arg a bare number and the second not -> the
                    // wrap vec3(num). pow(2, X) the same (Deband's bit depth).
                    i = j;
                    if (i + 1 < to && t_[i + 1].text == "(") {
                        std::size_t k2 = i + 1;
                        int d2 = 0;
                        std::vector<std::size_t> commas;
                        while (k2 < to) {
                            const std::string& x2 = t_[k2].text;
                            if (x2 == "(") ++d2;
                            else if (x2 == ")") { --d2; if (d2 == 0) { ++k2; break; } }
                            else if (d2 == 1 && x2 == ",") commas.push_back(k2);
                            ++k2;
                        }
                        // the FIRST arg a bare Num and the second arg NOT a bare Num:
                        // widen the first
                        if (!commas.empty() &&
                            t_[i + 2].kind == ParserTok::Num &&
                            commas[0] > i + 3 &&
                            t_[commas[0] + 1].kind != ParserTok::Num) {
                            if (need_space) out += " ";
                            out += name + "(vec3(";
                            std::string num3 = t_[i + 2].text;
                            while (!num3.empty() && (num3.back() == 'f' || num3.back() == 'F'))
                                num3.pop_back();
                            out += num3 + ")";
                            EmitTokens(i + 3, k2 - 1, out);
                            out += ")";
                            i = k2 - 1;
                            need_space = false;
                            prev_word = name;
                            continue;
                        }
                        // the SECOND arg a bare Num and the first NOT: 'step(x, 0.5)' -
                        // the corpus's vec-edge form; only safe when the first arg is a
                        // NAME that the scope types as a vec (Curves' x)
                        if (!commas.empty() &&
                            t_[commas[0] + 1].kind == ParserTok::Num &&
                            commas[0] == i + 3 &&
                            t_[i + 2].kind == ParserTok::Id &&
                            scope_types_.count(t_[i + 2].text) &&
                            scope_types_.at(t_[i + 2].text).size() == 4 &&
                            scope_types_.at(t_[i + 2].text)[0] == 'v') {
                            const std::string vt = scope_types_.at(t_[i + 2].text);
                            if (need_space) out += " ";
                            out += name + "(";
                            EmitTokens(i + 2, i + 3, out);
                            out += ", " + vt + "(";
                            std::string num3 = t_[commas[0] + 1].text;
                            while (!num3.empty() && (num3.back() == 'f' || num3.back() == 'F'))
                                num3.pop_back();
                            out += num3 + ")";
                            EmitTokens(commas[0] + 2, k2 - 1, out);
                            out += ")";
                            i = k2 - 1;
                            need_space = false;
                            prev_word = name;
                            continue;
                        }
                    }
                    piece = name;
                }
                else if (name == "sincos") {'''
assert s.count(old2) == 1, 'B: dot/pow anchor'
s = s.replace(old2, new2)

# ============ (C) the vec COMPARE: 'any(color > saturate(color))' ============
# Levels: 'clipped_colors = any(color > saturate(color))'. HLSL's 'vec > vec' -> vec<bool>
# and any() takes it; GLSL: any() needs a bvec - 'any(greaterThan(a, b))'. The rewrite at
# the '>'/'<'/'<='/'>=' token when an any(/all( wraps it: the emitter rewrites the compare
# INSIDE any/all: 'greaterThan' + the same ops. Narrow: at Id 'any'/'all', scan its group
# for a bare compare op at depth 1 -> rewrite the whole call as any(greaterThan(lhs, rhs))
# with the operands split at that op.
old3 = '''                else if (name == "dot" || name == "pow" || name == "cross" ||'''
# (already inserted above - the any/all branch goes BEFORE it)
old3 = '''                else if (name == "dot" || name == "pow" || name == "cross" ||'''
new3 = '''                else if (name == "any" || name == "all") {
                    // the vec compare inside: 'any(color > saturate(color))' - GLSL's
                    // any() takes a bvec; the compare becomes greaterThan/lessThan
                    i = j;
                    if (i + 1 < to && t_[i + 1].text == "(") {
                        std::size_t k2 = i + 1;
                        int d2 = 0;
                        std::size_t cmp = 0;
                        std::string cop;
                        while (k2 < to) {
                            const std::string& x2 = t_[k2].text;
                            if (x2 == "(") ++d2;
                            else if (x2 == ")") { --d2; if (d2 == 0) { ++k2; break; } }
                            else if (d2 == 1 && (x2 == ">" || x2 == "<" || x2 == "<=" || x2 == ">=")) {
                                cmp = k2; cop = x2; break;
                            }
                            ++k2;
                        }
                        if (cmp > 0) {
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
                        }
                    }
                    piece = name;
                }
                else if (name == "dot" || name == "pow" || name == "cross" ||'''
assert s.count(old3) == 1, 'C: any/all anchor'
s = s.replace(old3, new3)

open(p, 'w').write(s)
print('round 5 patched')
