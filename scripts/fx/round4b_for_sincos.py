#!/usr/bin/env python3
# ROUND 4 (b): sincos, the for-head, the use-side reserved renames, the scalar->vec assigns.
p = '/home/z/my-project/app_native/reshade_fx.cpp'
s = open(p).read()

# ============ (1) sincos(a, out y, out x) -> two assignments =======================
# Deband: 'sincos(dir, o.y, o.x);' - HLSL's sincos returns both. GLSL has none. Rewrite:
# 'o.y = sin(dir); o.x = cos(dir);' - at the Id 'sincos', scan the 3 args, emit two stmts.
old = '''                else if (name == "tex2D" || name == "tex2Doffset" ||'''
new = '''                else if (name == "sincos") {
                    // sincos(a, out s, out c) -> 's = sin(a); c = cos(a);' (HLSL's two-out
                    // intrinsic; GLSL has none - the Deband proof)
                    i = j;
                    if (i + 1 < to && t_[i + 1].text == "(") {
                        // the three args at depth 1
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
                        if (commas.size() == 2) {
                            const std::size_t a0 = i + 2, y0 = commas[0] + 1, x0 = commas[1] + 1;
                            EmitTokens(y0, commas[1], out);
                            out += " = sin(";
                            EmitTokens(a0, commas[0], out);
                            out += "); ";
                            EmitTokens(x0, k2 - 1, out);
                            out += " = cos(";
                            EmitTokens(a0, commas[0], out);
                            out += ");";
                            i = k2 - 1;   // the call's ')'
                            need_space = false;
                            continue;
                        }
                    }
                    piece = "sincos";   // (the fallback)
                }
                else if (name == "tex2D" || name == "tex2Doffset" ||'''
assert s.count(old) == 1, '1: sincos anchor'
s = s.replace(old, new)

# ============ (2) the use-side reserved renames ====================================
# FxSafeName renames the DECLS; the USES in bodies must match. The generic Id branch's
# final else uses FxFlat - switch to FxSafeName for bare names.
old = '''                } else if (p_.HasFunction(name)) {
                    piece = FxFlat(name);
                    i = j;
                } else {
                    piece = FxFlat(name);
                    i = j;
                }'''
new = '''                } else if (p_.HasFunction(name)) {
                    piece = FxSafeName(name);   // (a use of a function: the reserved rename too)
                    i = j;
                } else {
                    piece = FxSafeName(name);   // (a plain name: 'output' -> 'output_')
                    i = j;
                }'''
assert s.count(old) == 1, '2: use-side rename anchor'
s = s.replace(old, new)

# ============ (3) the for-head: 'for ( int i = 1 ; i <= iterations ; ...' ============
# The counter is an INT; the corpus's bounds mix float uniforms ('iterations' now a float
# uniform) and floatified numbers ('1.0'). Two rules:
#   (a) the for-head's OWN init/limit numbers stay int when the counter is int: suppress
#       floatify from 'for (' until its ')' at depth 1 -> simplest: a for_head_ depth flag
#       set at 'for'+'(' and cleared at the head's close.
#   (b) the counter's USES inside the head ('i <= iterations') - the float uniform vs the
#       int i: GLSL rejects. Widen the INT COUNTER to float? Then 'i++' stays legal (GLSL
#       allows float++? NO - GLSL ES has NO ++ on floats... it does: ++ works on floats).
#       DECISION: emit the counter as FLOAT: 'for (float i = 1.0; i <= iterations; i += 1.0)'
#       - floatify the head's numbers, widen 'i++' to 'i += 1.0'. The body's 'i * p.x'
#       then works (float * vec2). The '[' uses of i stay fine (float index is ILLEGAL in
#       ES... a float array index is a compile error). The corpus's for-bodies index with
#       'j' in ONE place ('ref[j]' - Levels' Deband loop) - that j's for-head must stay INT.
#       RULE: if the head's bound is a NAME (a uniform: iterations/HL) -> FLOAT counter;
#       if the bound is a NUMBER (j < 4) -> INT counter (the floatify suppressed).
old = '''            // the C-style cast '(float)x': the tokens '(' TYPE ')' '''
i = s.index('// the C-style cast')
# insert the for-head handling BEFORE the cast block: at the Id 'for'... actually handle in
# the Punct branch is late (the counter's decl already emitted). Handle AT the Id 'for':
# set for_head_ = true; the type word 'int' inside the head -> 'float'; the numbers in the
# head floatify UNLESS for_int_ (a numeric bound). The head ends at the ')' closing 'for('.
# Implementation: in the Id branch, 'for' sets for_head_=true (cleared at depth-0 ')' in
# the Punct branch when the for's paren count returns).
anchor = '''                if (piece == "int") int_decl_ctx_ = true;'''
new2 = '''                if (piece == "int") int_decl_ctx_ = true;
                if (name == "for" && i + 1 < to && t_[i + 1].text == "(") {
                    // the for-head: 'int i = 1; i <= iterations;' - the counter's type
                    // depends on the BOUND: a name (a float uniform) -> a float counter
                    // ('i * p.x' inside the body works); a number ('j < 4') -> int (the
                    // body indexes with it) and the head's numbers stay int
                    std::size_t k2 = i + 2;
                    int d2 = 1;
                    std::string bound;
                    while (k2 < to) {
                        const std::string& x2 = t_[k2].text;
                        if (x2 == "(") ++d2;
                        else if (x2 == ")") { --d2; if (d2 == 0) break; }
                        else if (x2 == ";" && d2 == 1) { bound.clear(); ++k2; continue; }
                        if (bound == "=") {}
                        bound += x2;
                        ++k2;
                    }
                    // the bound: the tokens after the second ';' - a name or a number
                    std::string bound_tok;
                    int semis = 0;
                    for (std::size_t q2 = i + 2; q2 < k2; ++q2) {
                        const std::string& x2 = t_[q2].text;
                        if (x2 == ";") ++semis;
                        else if (semis == 1 && bound_tok.empty() &&
                                 (t_[q2].kind == ParserTok::Id || t_[q2].kind == ParserTok::Num))
                            bound_tok = x2;
                        else if (semis == 1 && !bound_tok.empty() && t_[q2].kind == ParserTok::Id)
                            bound_tok += "+";   // 'i <= HL' style: a name follows - float
                    }
                    for_float_ = !bound_tok.empty() &&
                                 bound_tok.find_first_of("0123456789") == std::string::npos;
                    for_depth_ = 0;   // (the '(' count within the head)
                    in_for_head_ = true;
                }'''
assert s.count(anchor) == 1, '3: for-head anchor'
s = s.replace(anchor, new2)

# the members
old = '''    struct LastDecl { std::string name, type, count; bool array = false;
                      std::size_t tok = 0; } last_decl_;'''
new = '''    struct LastDecl { std::string name, type, count; bool array = false;
                      std::size_t tok = 0; } last_decl_;
    bool in_for_head_ = false;   // inside 'for (' ... ')': the counter rules
    bool for_float_ = false;     // a float counter (a name bound: the uniform feeds)
    int for_depth_ = 0;'''
assert s.count(old) == 1, '3b: members anchor'
s = s.replace(old, new)

# (3c) the Punct branch: the head's '(' ')' tracking; at the head's close, in_for_head_=false
old = '''            // the C-style cast '(float)x': the tokens '(' TYPE ')' - GLSL wants the
            // FUNCTION form 'float(x)'. The ')' is swallowed; the x's group closes it.
            if (w == "(" && i + 2 < to && t_[i + 1].kind == ParserTok::Id &&
                FxIsType(t_[i + 1].text) && t_[i + 2].text == ")") {'''
new = '''            // the for-head's paren bookkeeping: the head ends at its matching close
            if (in_for_head_) {
                if (w == "(") ++for_depth_;
                else if (w == ")") {
                    --for_depth_;
                    if (for_depth_ <= 0) { in_for_head_ = false; for_float_ = false; }
                }
            }
            // the C-style cast '(float)x': the tokens '(' TYPE ')' - GLSL wants the
            // FUNCTION form 'float(x)'. The ')' is swallowed; the x's group closes it.
            if (w == "(" && i + 2 < to && t_[i + 1].kind == ParserTok::Id &&
                FxIsType(t_[i + 1].text) && t_[i + 2].text == ")") {'''
assert s.count(old) == 1, '3c: punct anchor'
s = s.replace(old, new)

# (3d) the counter's TYPE inside the head: 'int' -> 'float' when for_float_
old = '''                else if (FxIsType(name)) {
                    piece = FxTypeToGlsl(name);
                    i = j;'''
new = '''                else if (FxIsType(name)) {
                    piece = FxTypeToGlsl(name);
                    if (in_for_head_ && for_float_ && name == "int") piece = "float";
                    i = j;'''
assert s.count(old) == 1, '3d: int->float anchor'
s = s.replace(old, new)

# (3e) the numbers inside the head: floatify when for_float_, keep int when not
old = '''                const bool bare_int = n.find_first_not_of("0123456789") == std::string::npos;
                bool keep_int = bracket_depth_ > 0 || prev_word == "." ||
                               prev_word == "%" || int_decl_ctx_;'''
new = '''                const bool bare_int = n.find_first_not_of("0123456789") == std::string::npos;
                bool keep_int = bracket_depth_ > 0 || prev_word == "." ||
                               prev_word == "%" || int_decl_ctx_ ||
                               (in_for_head_ && !for_float_);'''
assert s.count(old) == 1, '3e: head numbers anchor'
s = s.replace(old, new)

# (3f) '++'/'--' on a float counter: GLSL ALLOWS ++ on floats in ES 3.20? glslang accepts
# 'i++;' for float i in ES 320 - it does (the inc operator works on floats). Nothing to do.

# ============ (4) the scalar->vec ASSIGN: 'x = luma' ================================
# Curves' 'x = luma' (float -> vec3). TRUE local type inference is one small table: the
# walk already tracks last_decl_ - extend to a SCOPE MAP: name -> glsl type, filled at
# each local decl ('vec3 x;'), params, and the for counter. Then an ASSIGNMENT whose RHS
# is a scalar and whose LHS name is a vec widens: 'x = vec3(luma)'. The RHS forms in the
# corpus: a bare name ('luma'), a ternary head, a call result - only the BARE NAME and
# a plain expression: wrap the whole RHS in the LHS's ctor when the LHS is a vec.
# Implementation: at the Punct '=' (not ==, +=, etc), if the LHS name (scan back one Id)
# is in the scope map with a vec type AND the RHS (up to ; or , at depth 0) contains NO
# vec-typed names and no vec ctors -> emit 'vecN(' rhs ')'. The RHS scalar test: every Id
# in it resolves to float/none, every Num is scalar, no type-ctors.
old = '''            // the for-head's paren bookkeeping: the head ends at its matching close
            if (in_for_head_) {'''
new = '''            // the scalar->vec ASSIGN: 'x = luma' with a vec3 x (HLSL broadcasts; GLSL
            # rejects). The LHS name's declared type drives the wrap; the RHS must be all
            # scalar (names in the scope map as float, scalar numbers, no vec ctors).
            if (w == "=" && i + 1 < to && !scope_types_.empty()) {
                // the LHS: an Id (possibly with swizzles) right before the '='
                std::size_t lhs_tok = i;
                std::string lhs_name;
                while (lhs_tok > from) {
                    const std::string& x5 = t_[lhs_tok - 1].text;
                    if (t_[lhs_tok - 1].kind == ParserTok::Id) { lhs_name = x5; break; }
                    if (x5 == "." || x5 == "]" || x5 == "[") { --lhs_tok; continue; }
                    break;
                }
                (void)lhs_tok;
                if (!lhs_name.empty() && scope_types_.count(lhs_name)) {
                    const std::string lt = scope_types_.at(lhs_name);
                    if (lt.size() == 4 && lt[0] == 'v') {   // vec2/vec3/vec4
                        // the RHS: up to ';' or ',' or ')' at depth 0
                        std::size_t r1 = i + 1;
                        int d5 = 0;
                        while (r1 < to) {
                            const std::string& x5 = t_[r1].text;
                            if (x5 == "(" || x5 == "[") ++d5;
                            else if (x5 == ")" || x5 == "]") { if (d5 == 0) break; --d5; }
                            else if (d5 == 0 && (x5 == ";" || x5 == ",")) break;
                            ++r1;
                        }
                        // the RHS all-scalar test: no vec-typed names, no vec ctors, no
                        // texture*() calls (their .rgb is a vec), no swizzles
                        bool all_scalar = true;
                        for (std::size_t q5 = i + 1; q5 < r1; ++q5) {
                            const ParserTok& t5 = t_[q5];
                            if (t5.kind == ParserTok::Id) {
                                if (FxIsType(t5.text) && t5.text != "float" && t5.text != "int" &&
                                    t5.text != "uint" && t5.text != "bool") { all_scalar = false; break; }
                                if (t5.text == "texture" || t5.text == "textureLod" ||
                                    t5.text == "textureOffset" || t5.text == "__fx_ldepth") { all_scalar = false; break; }
                                if (scope_types_.count(t5.text)) {
                                    const std::string st = scope_types_.at(t5.text);
                                    if (st.size() == 4 && st[0] == 'v') { all_scalar = false; break; }
                                }
                            }
                        }
                        if (all_scalar && r1 > i + 1) {
                            out += "= " + lt + "(";
                            EmitTokens(i + 1, r1, out);
                            out += ")";
                            i = r1 - 1;
                            need_space = false;
                            continue;
                        }
                    }
                }
            }
            // the for-head's paren bookkeeping: the head ends at its matching close
            if (in_for_head_) {'''
# NOTE: the block above contains '#' comment lines accidentally - fix them now:
new = new.replace('            # rejects). The LHS name', '            // rejects). The LHS name')
new = new.replace('            # scalar (names', '            //  scalar (names')
assert s.count(old) == 1, '4: scalar-vec assign anchor'
s = s.replace(old, new)

# (4b) the scope map: filled from the decls (the last_decl_ tracking writes into it), the
# params (the function signature emits them - record at EmitFunction), the for counter.
old = '''                    last_decl_.array = false;
                    last_decl_.name = t_[i + 1].text;
                    last_decl_.type = piece;
                    last_decl_.count = "0";
                    last_decl_.tok = i;   // the mark key for the '{' trunc
                }'''
new = '''                    last_decl_.array = false;
                    last_decl_.name = t_[i + 1].text;
                    last_decl_.type = piece;
                    last_decl_.count = "0";
                    last_decl_.tok = i;   // the mark key for the '{' trunc
                    // the scope's type table (the scalar->vec assign rule reads it)
                    if (piece[0] == 'v' || piece == "float" || piece == "int")
                        scope_types_[t_[i + 1].text] = piece;
                }'''
assert s.count(old) == 1, '4b: scope map fill anchor'
s = s.replace(old, new)
# the member
old = '''    bool in_for_head_ = false;   // inside 'for (' ... ')': the counter rules
    bool for_float_ = false;     // a float counter (a name bound: the uniform feeds)
    int for_depth_ = 0;'''
new = '''    bool in_for_head_ = false;   // inside 'for (' ... ')': the counter rules
    bool for_float_ = false;     // a float counter (a name bound: the uniform feeds)
    int for_depth_ = 0;
    std::map<std::string, std::string> scope_types_;   // name -> the GLSL type (local decls)'''
assert s.count(old) == 1, '4c: member anchor'
s = s.replace(old, new)
# the params: EmitFunction records each param's type
old = '''        std::string sig = (f.ret == "void" ? "void" : FxTypeToGlsl(f.ret)) + " " + FxSafeName(f.name) + "(";'''
i2 = s.index(old)
j2 = s.index('out += sig + " {\\n";', i2)
# insert the param recording just before the body emission
s = s[:j2] + '''scope_types_.clear();
        for (const auto& prm : f.params)
            if (prm.name.size()) scope_types_[prm.name] = FxTypeToGlsl(prm.type);
''' + s[j2:]

open(p, 'w').write(s)
print('round 4b patched')
