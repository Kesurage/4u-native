#!/usr/bin/env python3
# ROUND 5d: the loop attributes dropped, the ternary's truthy wrap, the overload visit.
p = '/home/z/my-project/app_native/reshade_fx.cpp'
s = open(p).read()

# (1) the loop ATTRIBUTE: '[unroll]' before a statement - dropped whole.
old = '''// the bracket depth: an index inside '[' ... ']' stays int
            if (w == "[") ++bracket_depth_;'''
new = '''// the loop ATTRIBUTE: '[unroll]' '[loop]' before a statement (NGLighting) - GLSL
            // has none; the whole bracket group is dropped
            if (w == "[" && i + 1 < to && t_[i + 1].kind == ParserTok::Id &&
                (t_[i + 1].text == "unroll" || t_[i + 1].text == "loop" ||
                 t_[i + 1].text == "branch" || t_[i + 1].text == "flatten") &&
                i + 2 < to && t_[i + 2].text == "]") {
                i += 2;
                need_space = false;
                continue;
            }
            // the bracket depth: an index inside '[' ... ']' stays int
            if (w == "[") ++bracket_depth_;'''
assert s.count(old) == 1, '1: attribute anchor'
s = s.replace(old, new)

# (2) the TERNARY's condition: 'GI ? 1.0 : textureLod(...)' - GI is a float uniform; GLSL's
# ?: needs a bool. Wrap the condition in fx_truthy() when it has no compare op.
old2 = '''            // the loop ATTRIBUTE:'''
# handle at the Punct '?' instead: scan back? No - at the '?' the condition is already
# printed. Do it like the bool wrap: at the Id branch we cannot see the '?'. Instead: the
# '?' Punct - truncate back to the statement/paren start, re-emit with the wrap. The
# condition spans from the last statement boundary - use the marks of a saved position:
# the ternary's condition start = after the previous '=', '(', 'return', 'if', ';' or ','.
# Reuse the marks_ map.
old2 = '''            // the for-head's paren bookkeeping: the head ends at its matching close
            if (in_for_head_) {'''
new2 = '''            // the TERNARY's condition: 'GI ? a : b' with a non-bool condition (HLSL's
            // nonzero-is-true). The condition re-emits wrapped fx_truthy(...) - the span
            // goes back to the last statement boundary at depth 0.
            if (w == "?" && !ternary_handled_) {
                // the condition's start: scan back for the boundary
                std::size_t c0 = i;
                int d6 = 0;
                while (c0 > from) {
                    const std::string& x6 = t_[c0 - 1].text;
                    if (x6 == ")" || x6 == "]") ++d6;
                    else if (x6 == "(" || x6 == "[") { if (d6 == 0) break; --d6; }
                    else if (d6 == 0 && (x6 == ";" || x6 == "{" || x6 == "}" ||
                             x6 == "=" || x6 == "return" || x6 == "," ||
                             x6 == "(")) break;
                    --c0;
                }
                // the condition contains a compare? then it is already a bool
                bool has_cmp6 = false;
                for (std::size_t q6 = c0; q6 < i; ++q6) {
                    const std::string& x6 = t_[q6].text;
                    if (x6 == "==" || x6 == "!=" || x6 == "<" || x6 == ">" ||
                        x6 == "<=" || x6 == ">=" || x6 == "&&" || x6 == "||" || x6 == "?")
                        { if (x6 == "?") break; has_cmp6 = true; break; }
                }
                if (!has_cmp6 && c0 < i) {
                    const std::size_t cut6 = marks_.count(c0) ? marks_[c0] : std::string::npos;
                    if (cut6 != std::string::npos && cut6 <= out.size()) {
                        out.resize(cut6);
                        out += "fx_truthy(";
                        EmitTokens(c0, i, out);
                        out += ")";
                        ternary_handled_ = false;   // (a next '?' on the same line still works)
                        need_space = false;
                        continue;
                    }
                }
            }
            // the for-head's paren bookkeeping: the head ends at its matching close
            if (in_for_head_) {'''
assert s.count(old2) == 1, '2: ternary anchor'
s = s.replace(old2, new2)
# the member
old3 = '''    bool pending_bool_wrap_ = false;   // the if/while group needs the fx_truthy wrap'''
new3 = '''    bool pending_bool_wrap_ = false;   // the if/while group needs the fx_truthy wrap
    bool ternary_handled_ = false;     // (the '?' wrap's reentrancy guard)'''
assert s.count(old3) == 1, '3: member anchor'
s = s.replace(old3, new3)

# (3) the OVERLOADS in the visit: the done-set keys by name -> by (name, param count).
old4 = '''            if (done.count(f.body0 * 131071 + f.name.size())) return;
            done.insert(f.body0 * 131071 + f.name.size());'''
new4 = '''            if (done.count(f.body0 * 131071 + f.params.size() * 7 + f.name.size())) return;
            done.insert(f.body0 * 131071 + f.params.size() * 7 + f.name.size());'''
assert s.count(old4) == 1, '4: done-key anchor'
s = s.replace(old4, new4)
# AND the callee loop: for the same name, visit ALL its overloads' callees... the visit
# recursion keys fine. But the ROOT visit call comes from the caller loop - check that the
# order loop calls visit for EVERY parsed function (not just the root): the order builder
# only visits from the root PS. The un-called overload (UVtoPos's 2-arg form) never enters
# 'order'! The needed set has all names; the order must include every function named in
# 'needed' - fix: after the root DFS, sweep the parser's functions for any not done and
# visit them (they may be dead code OR an overload the root calls).
old5 = '''        visit(root);
    }'''
new5 = '''        visit(root);
        // the OVERLOADS and the helpers the root never calls by name-match: NGLighting's
        // UVtoPos x2 - the call resolves by GLSL's own overload rules, but BOTH signatures
        // must be emitted; the sweep visits every remaining parsed function
        for (const auto& fn : p_.functions)
            if (needed.count(fn.name)) visit(fn);
    }'''
assert s.count(old5) == 1, '5: sweep anchor'
s = s.replace(old5, new5)
# p_ is private? Emitter holds const Parser& p_ - functions is public. OK.

open(p, 'w').write(s)
print('round 5d applied')
