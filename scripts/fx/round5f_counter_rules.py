#!/usr/bin/env python3
# ROUND 5f: the for-counter's body-index rule, '!' on non-bool, the return-type wrap,
# the int-assign truncation, the type-safe vec compare (LHS scope-typed).
p = '/home/z/my-project/app_native/reshade_fx.cpp'
s = open(p).read()

# ============ (1) the for-counter: int ONLY when the body indexes with it ============
old = '''                    for_float_ = !bound_tok.empty() &&
                                 bound_tok.find_first_of("0123456789") == std::string::npos;'''
new = '''                    // the counter's TYPE: int ONLY when the loop's BODY indexes with it
                    # ('offset[i]', 'ref[j]'); the float-math loops ('i * p.x') go float
                    # so the int/float mixes vanish (the bound alone decided before: the
                    # SNSamples loop folds to 'i <= 1' and still needs a float counter)
                    std::string counter_name;
                    for (std::size_t q2 = i + 2; q2 < k2; ++q2) {
                        if (t_[q2].kind == ParserTok::Id && (t_[q2].text == "int" ||
                            t_[q2].text == "uint")) {
                            if (q2 + 1 < k2 && t_[q2 + 1].kind == ParserTok::Id)
                                counter_name = t_[q2 + 1].text;
                            break;
                        }
                    }
                    bool indexes_body = false;
                    if (!counter_name.empty()) {
                        // the body: the '{' after the head, to its match
                        std::size_t b6 = k2;
                        while (b6 < to && t_[b6].text != "{") ++b6;
                        int d6 = 0;
                        std::size_t e6 = b6;
                        while (e6 < to) {
                            const std::string& x6 = t_[e6].text;
                            if (x6 == "{") ++d6;
                            else if (x6 == "}") { --d6; if (d6 == 0) { ++e6; break; } }
                            ++e6;
                        }
                        for (std::size_t q6 = b6 + 1; q6 + 1 < e6 && q6 + 2 < to; ++q6)
                            if (t_[q6].text == "[" && t_[q6 + 1].text == counter_name &&
                                t_[q6 + 2].text == "]") { indexes_body = true; break; }
                    }
                    for_float_ = !indexes_body;'''
new = new.replace('                    # (', '                    //  (').replace("                    # so", "                    //  so")
assert s.count(old) == 1, '1: counter rule anchor'
s = s.replace(old, new)

# ============ (2) '!' on a non-bool: '!fx_truthy(x)' ============
old2 = '''            // the loop ATTRIBUTE:'''
i2 = s.index(old2)
s = s[:i2] + '''            // '!' on a non-bool (HLSL's nonzero-is-true): '!GI' -> '!fx_truthy(GI)'.
            // The operand: a name (with a swizzle) or a number right after.
            if (w == "!" && i + 1 < to &&
                (t_[i + 1].kind == ParserTok::Id || t_[i + 1].kind == ParserTok::Num)) {
                std::size_t e5 = i + 1;
                if (t_[e5].kind == ParserTok::Id) {
                    ++e5;
                    while (e5 < to && t_[e5].text == "." && e5 + 1 < to) e5 += 2;
                }
                out += "!fx_truthy(";
                EmitTokens(i + 1, e5, out);
                out += ")";
                i = e5 - 1;
                need_space = false;
                continue;
            }
''' + s[i2:]

# ============ (3) the RETURN wrap: a scalar return in a vec function ============
# the ret type as a member; EmitFunction sets it; at Id 'return' the expression wrapped.
old3 = '''    bool in_for_head_ = false;   // inside 'for (' ... ')': the counter rules'''
new3 = '''    std::string ret_type_;      // the emitted function's return type ('' = void)
    bool in_for_head_ = false;   // inside 'for (' ... ')': the counter rules'''
assert s.count(old3) == 1, '3: member anchor'
s = s.replace(old3, new3)
# at 'return': the expression to the ';' at depth 0; all-scalar and a vec ret -> wrap
old3c = '''                if (piece == "int") int_decl_ctx_ = true;'''
new3c = '''                if (piece == "int") int_decl_ctx_ = true;
                if (name == "return" && !ret_type_.empty() && ret_type_[0] == 'v' &&
                    ret_type_.size() == 4) {
                    // the scalar RETURN in a vec function (NGLighting's roughness helpers)
                    std::size_t r1 = i + 1;
                    int d5 = 0;
                    while (r1 < to) {
                        const std::string& x5 = t_[r1].text;
                        if (x5 == "(") ++d5;
                        else if (x5 == ")") { if (d5 == 0) break; --d5; }
                        else if (d5 == 0 && x5 == ";") break;
                        ++r1;
                    }
                    bool all_scalar = r1 > i + 1;
                    for (std::size_t q5 = i + 1; q5 < r1; ++q5) {
                        const ParserTok& t5 = t_[q5];
                        if (t5.kind == ParserTok::Id) {
                            if (FxIsType(t5.text) && t5.text != "float" && t5.text != "int" &&
                                t5.text != "uint" && t5.text != "bool") { all_scalar = false; break; }
                            if (t5.text == "texture" || t5.text == "textureLod" ||
                                t5.text == "__fx_ldepth") { all_scalar = false; break; }
                            auto it5 = scope_types_.find(t5.text);
                            if (it5 != scope_types_.end() && it5->second.size() == 4 &&
                                it5->second[0] == 'v') { all_scalar = false; break; }
                        }
                    }
                    if (all_scalar) {
                        out += "return " + ret_type_ + "(";
                        EmitTokens(i + 1, r1, out);
                        out += ");";
                        i = r1;   // the ';'
                        need_space = false;
                        continue;
                    }
                }'''
assert s.count(old3c) == 1, '3c: return wrap anchor'
s = s.replace(old3c, new3c)

# ============ (4) the INT-assign truncation: 'F.x = mod(frame, 8.0)' ============
# LHS scope-typed int/ivec with an RHS whose head is mod/frac/a float expr -> int(...)
old4 = '''            // the TERNARY's condition:'''
i4 = s.index(old4)
s = s[:i4] + '''            // the INT TRUNCATION: an assign to an int-typed local ('F.x = mod(frame,
            // 8.0)' with an ivec2 F - HLSL truncates, GLSL rejects the float).
            if ((w == "=" || w == "*=" || w == "+=" || w == "-=") && i + 1 < to) {
                std::size_t lhs_tok = i;
                std::string lhs_name;
                while (lhs_tok > from) {
                    const std::string& x7 = t_[lhs_tok - 1].text;
                    if (t_[lhs_tok - 1].kind == ParserTok::Id) { lhs_name = x7; break; }
                    if (x7 == "." || x7 == "]" || x7 == "[") { --lhs_tok; continue; }
                    break;
                }
                if (!lhs_name.empty() && scope_types_.count(lhs_name)) {
                    const std::string lt7 = scope_types_.at(lhs_name);
                    if (lt7 == "int" || lt7[0] == 'i') {
                        std::size_t r1 = i + 1;
                        int d7 = 0;
                        while (r1 < to) {
                            const std::string& x7 = t_[r1].text;
                            if (x7 == "(") ++d7;
                            else if (x7 == ")") { if (d7 == 0) break; --d7; }
                            else if (d7 == 0 && (x7 == ";" || x7 == ",")) break;
                            ++r1;
                        }
                        if (r1 > i + 1) {
                            out += w == "=" ? "= int(" : "= int(";
                            EmitTokens(i + 1, r1, out);
                            out += ")";
                            i = r1 - 1;
                            need_space = false;
                            continue;
                        }
                    }
                }
            }
''' + s[i4:]

# ============ (5) the TYPE-SAFE vec compare: the ternary's '(x < 0.5)' ============
# at '<'/'<='/'>'/>=' when the Id before is scope-typed vecN: 'all(lessThan(x, vec3(rhs)))'
# - safe now (the withdraw was because of SCALAR operands; the scope table knows)
old5 = '''            // the INT TRUNCATION: an assign to an int-typed local'''
i5 = s.index(old5)
s = s[:i5] + '''            // the TYPE-SAFE vec compare: 'x < 0.5' with a scope-typed vec x -> 
            // 'all(lessThan(x, vec3(0.5)))'. (the earlier shape-guess withdraw was about
            // SCALAR operands; the scope table proves the vec ones now)
            if (w == "<" || w == "<=" || w == ">" || w == ">=") {
                std::size_t lhs_tok = i;
                std::string lhs_name;
                while (lhs_tok > from) {
                    const std::string& x8 = t_[lhs_tok - 1].text;
                    if (t_[lhs_tok - 1].kind == ParserTok::Id) { lhs_name = x8; break; }
                    if (x8 == "." || x8 == "]" || x8 == "[") { --lhs_tok; continue; }
                    break;
                }
                if (!lhs_name.empty() && scope_types_.count(lhs_name)) {
                    const std::string lt8 = scope_types_.at(lhs_name);
                    if (lt8.size() == 4 && lt8[0] == 'v') {
                        std::size_t r1 = i + 1;
                        int d8 = 0;
                        while (r1 < to) {
                            const std::string& x8 = t_[r1].text;
                            if (x8 == "(") ++d8;
                            else if (x8 == ")") { if (d8 == 0) break; --d8; }
                            else if (d8 == 0 && (x8 == ";" || x8 == "," || x8 == "?" ||
                                     x8 == ")" || x8 == "&" || x8 == "|")) break;
                            ++r1;
                        }
                        const std::string gop8 = (w == "<") ? "lessThan" : (w == "<=") ?
                            "lessThanEqual" : (w == ">") ? "greaterThan" : "greaterThanEqual";
                        const std::size_t cut8 = marks_.count(lhs_tok) ? marks_[lhs_tok] : std::string::npos;
                        if (cut8 != std::string::npos && cut8 <= out.size() && r1 > i + 1) {
                            out.resize(cut8);
                            out += "all(" + gop8 + "(";
                            EmitTokens(lhs_tok, i, out);
                            out += ", " + lt8 + "(";
                            EmitTokens(i + 1, r1, out);
                            out += ")))";
                            i = r1 - 1;
                            need_space = false;
                            continue;
                        }
                    }
                }
            }
''' + s[i5:]

open(p, 'w').write(s)
print('round 5f applied')
