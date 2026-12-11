#!/usr/bin/env python3
# ROUND 6: the scalar-first widen restrained, pow's SECOND arg, the const-decl mark, the
# array-of-statics init, the swizzle-of-scalar.
p = '/home/z/my-project/app_native/reshade_fx.cpp'
s = open(p).read()

# ============ (1) the scalar-first widen: only when the second arg is PROVEN vec ============
# The proof set: a .rgb/.xy/.rgba swizzle in the second arg, a texture* call, a
# scope-typed vec name, or a vec-ctor. Otherwise the call stays scalar.
old = '''                        // the FIRST arg a bare Num and the second arg NOT a bare Num:
                        // widen the first. (the first round's 'commas[0] > i+3' rejected
                        // the one-token arg: 'dot(' '0.333' ',' - the comma IS at i+3)
                        if (!commas.empty() &&
                            t_[i + 2].kind == ParserTok::Num &&
                            commas[0] >= i + 3 &&
                            t_[commas[0] + 1].kind != ParserTok::Num) {'''
new = '''                        // the FIRST arg a bare Num and the second arg PROVEN a vector:
                        // a swizzle, a texture read, a scope-typed vec name, or a vec
                        // ctor inside. (the dot/pow/max/min scalar pairs STAY scalar:
                        // 'max(0.000025, saturate(radius))' widened to 'max(vec3,
                        // float)' and a float function returned a vec3 - the
                        # NGLighting proof)
                        bool rhs_vec = false;
                        if (!commas.empty()) {
                            for (std::size_t q2 = commas[0] + 1; q2 + 1 < k2 - 1; ++q2) {
                                const ParserTok& t2 = t_[q2];
                                if (t2.kind == ParserTok::Id) {
                                    if (t2.text == "texture" || t2.text == "textureLod" ||
                                        t2.text == "textureOffset" || t2.text == "__fx_ldepth") { rhs_vec = true; break; }
                                    if (t2.text.size() > 3 && (t2.text[0] == 'v') &&
                                        FxIsType(t2.text)) { rhs_vec = true; break; }
                                    auto it2 = scope_types_.find(t2.text);
                                    if (it2 != scope_types_.end() && it2->second.size() == 4 &&
                                        it2->second[0] == 'v') { rhs_vec = true; break; }
                                }
                                if (t2.text == "." && q2 + 1 < k2 - 1) {
                                    const std::string& sw = t_[q2 + 1].text;
                                    if (sw.size() >= 2 && sw != "x" && sw != "y" &&
                                        sw != "z" && sw != "w" && sw != "r" && sw != "g" &&
                                        sw != "b" && sw != "a") { rhs_vec = true; break; }
                                }
                            }
                        }
                        if (!commas.empty() && rhs_vec &&
                            t_[i + 2].kind == ParserTok::Num &&
                            commas[0] >= i + 3 &&
                            t_[commas[0] + 1].kind != ParserTok::Num) {'''
new = new.replace('                        # NGLighting proof)', '                        // NGLighting proof)')
assert s.count(old) == 1, '1: widen anchor'
s = s.replace(old, new)

# ============ (2) pow's SECOND arg: 'pow(color, sRGBGamma)' with a vec first ============
# the second scalar widened to the first's vec type when the FIRST is scope-typed vec.
# The existing branch handles the vec-FIRST + Num-second shape; sRGBGamma is an Id (a
# static const float). Extend: the second arg an Id typed float (or unknown) and the first
# scope-typed vec -> wrap the second.
old2 = '''                        // the SECOND arg a bare Num and the first NOT: 'step(x, 0.5)' -
                        // the corpus's vec-edge form; only safe when the first arg is a
                        // NAME that the scope types as a vec (Curves' x)
                        if (!commas.empty() &&
                            t_[commas[0] + 1].kind == ParserTok::Num &&
                            commas[0] == i + 3 &&
                            t_[i + 2].kind == ParserTok::Id &&
                            scope_types_.count(t_[i + 2].text) &&
                            scope_types_.at(t_[i + 2].text).size() == 4 &&
                            scope_types_.at(t_[i + 2].text)[0] == 'v') {'''
new2 = '''                        // the SECOND arg a bare Num OR a scalar Id (a static const
                        // float) and the first a scope-typed vec: 'pow(color, sRGBGamma)'
                        // -> pow(color, vec3(sRGBGamma)) - HLSL broadcasts the scalar
                        // exponent; GLSL rejects the vec/float mix (the NGLighting proof)
                        const bool second_scalar_num = !commas.empty() &&
                            t_[commas[0] + 1].kind == ParserTok::Num &&
                            commas[0] == i + 3;
                        const bool second_scalar_id = !commas.empty() &&
                            t_[commas[0] + 1].kind == ParserTok::Id &&
                            commas[0] + 2 < k2 - 1 && t_[commas[0] + 2].text == ")";
                        if ((second_scalar_num || second_scalar_id) &&
                            t_[i + 2].kind == ParserTok::Id &&
                            scope_types_.count(t_[i + 2].text) &&
                            scope_types_.at(t_[i + 2].text).size() == 4 &&
                            scope_types_.at(t_[i + 2].text)[0] == 'v') {'''
assert s.count(old2) == 1, '2: pow second anchor'
s = s.replace(old2, new2)
# the body of that branch emits vt + '(' + the Num - extend to the Id form: find the body
old2b = '''                            const std::string vt = scope_types_.at(t_[i + 2].text);
                            if (need_space) out += " ";
                            out += name + "(";
                            Nested(i + 2, i + 3, out);
                            out += ", " + vt + "(";
                            std::string num3 = t_[commas[0] + 1].text;
                            while (!num3.empty() && (num3.back() == 'f' || num3.back() == 'F'))
                                num3.pop_back();
                            out += num3 + ")";
                            Nested(commas[0] + 2, k2 - 1, out);
                            out += ")";
                            i = k2 - 1;
                            need_space = false;
                            prev_word = name;
                            continue;'''
new2b = '''                            const std::string vt = scope_types_.at(t_[i + 2].text);
                            if (need_space) out += " ";
                            out += name + "(";
                            Nested(i + 2, i + 3, out);
                            out += ", " + vt + "(";
                            if (second_scalar_num) {
                                std::string num3 = t_[commas[0] + 1].text;
                                while (!num3.empty() && (num3.back() == 'f' || num3.back() == 'F'))
                                    num3.pop_back();
                                out += num3 + ")";
                            } else {
                                // the scalar Id: emitted whole (a static const name)
                                Nested(commas[0] + 1, commas[0] + 2, out);
                                out += ")";
                            }
                            Nested(commas[0] + 2, k2 - 1, out);
                            out += ")";
                            i = k2 - 1;
                            need_space = false;
                            prev_word = name;
                            continue;'''
# the second_scalar_num case emits Nested(commas[0]+2,...) after the ')' - for the Id case
# that re-emits the ')' ... adjust: the Id case consumed through commas[0]+1; the tail
# starts at commas[0]+2 which IS ')' - fine, it emits the ')' once. But for the Num case the
# same tail starts after the Num: also ')'. OK both work.
assert s.count(old2b) == 1, '2b: pow body anchor'
s = s.replace(old2b, new2b)

# ============ (3) the const-decl mark: 'const float X[5] = {...}' ===================
# the '{' init truncation keyed at the TYPE token - 'const' printed before it stayed:
# 'constfloat'. The last_decl_ tracking must ALSO catch the 'const'/'static' qualifiers and
# record the FIRST token of the decl. In the Id branch: the piece is 'const'/'static' -
# the NEXT Id pair is the type+name. Simplest: at the type branch, check back for a
# 'const'/'static' token and use ITS index for last_decl_.tok.
old3 = '''                if (FxIsType(name) &&
                    i + 1 < to && t_[i + 1].kind == ParserTok::Id &&
                    (i + 2 >= to || t_[i + 2].text == ";" || t_[i + 2].text == "=" ||
                     t_[i + 2].text == "[" || t_[i + 2].text == "," || t_[i + 2].text == ")")) {
                    last_decl_.array = false;
                    last_decl_.name = t_[i + 1].text;
                    last_decl_.type = piece;
                    last_decl_.count = "0";
                    last_decl_.tok = i;   // the mark key for the '{' trunc'''
new3 = '''                if (FxIsType(name) &&
                    i + 1 < to && t_[i + 1].kind == ParserTok::Id &&
                    (i + 2 >= to || t_[i + 2].text == ";" || t_[i + 2].text == "=" ||
                     t_[i + 2].text == "[" || t_[i + 2].text == "," || t_[i + 2].text == ")")) {
                    last_decl_.array = false;
                    last_decl_.name = t_[i + 1].text;
                    last_decl_.type = piece;
                    last_decl_.count = "0";
                    // the mark key for the '{' trunc: the DECL'S FIRST TOKEN - the
                    // 'const'/'static' qualifier printed before the type must go with the
                    // truncation ('const float X[5]' keyed at 'float' left 'constfloat')
                    last_decl_.tok = i;
                    if (i > from && (t_[i - 1].text == "const" || t_[i - 1].text == "static"))
                        last_decl_.tok = i - 1;'''
assert s.count(old3) == 1, '3: const mark anchor'
s = s.replace(old3, new3)

# ============ (4) the GLOBAL static arrays: 'const float RayIncPreset[5] = {...}' =====
# These are GLOBAL statics - the parser's statics_ list, not body decls. The emitter's
# statics block emits 'uniform float RayIncPreset;' (the symbolic branch) or a const init
# with RewriteInit - the ARRAY statics carry '[5]' in count and the init '{...}'. The
# statics block must emit them element-wise like the body rule. Find the statics emission
# and add the array path.
old4 = '''        for (const auto& sv : statics) {
            if (sv.init.empty()) continue;
            std::string init = sv.init;
            const bool symbolic = init.find("BUFFER_WIDTH") != std::string::npos ||
                                  init.find("BUFFER_HEIGHT") != std::string::npos ||
                                  init.find("BUFFER_RCP_WIDTH") != std::string::npos ||
                                  init.find("BUFFER_RCP_HEIGHT") != std::string::npos;
            const std::string type = FxTypeToGlsl(sv.type);
            if (symbolic) {
                out += "uniform " + type + " " + FxSafeName(sv.name) + ";\\n";
                continue;
            }'''
new4 = '''        for (const auto& sv : statics) {
            if (sv.init.empty()) continue;
            std::string init = sv.init;
            const bool symbolic = init.find("BUFFER_WIDTH") != std::string::npos ||
                                  init.find("BUFFER_HEIGHT") != std::string::npos ||
                                  init.find("BUFFER_RCP_WIDTH") != std::string::npos ||
                                  init.find("BUFFER_RCP_HEIGHT") != std::string::npos;
            const std::string type = FxTypeToGlsl(sv.type);
            // an ARRAY static: 'const float RayIncPreset[5] = {2, 1.14, ...};' - no ES
            // {..} initializer: the elements become individual consts (NGLighting's
            // quality presets - the body indexes them by a #define)
            if (sv.count != "0" && init.size() > 2 && init[0] == '{') {
                std::string body = init.substr(1, init.size() - 2);   // strip { }
                std::vector<std::string> elems;
                std::string cur;
                int d9 = 0;
                for (char c : body) {
                    if (c == '(') ++d9;
                    if (c == ')') --d9;
                    if (c == ',' && d9 == 0) { elems.push_back(cur); cur.clear(); continue; }
                    cur += c;
                }
                if (!cur.empty()) elems.push_back(cur);
                const std::string base = FxSafeName(sv.name);
                for (std::size_t e9 = 0; e9 < elems.size(); ++e9) {
                    std::string elem = elems[e9];
                    // (the element may be an int literal - a float array wants floats)
                    if (elem.find_first_not_of("0123456789. ") == std::string::npos &&
                        elem.find('.') == std::string::npos)
                        elem += ".0";
                    out += "const " + type + " " + base + "_" + std::to_string(e9) + " = " + elem + ";\\n";
                }
                out += "const " + type + " " + base + "[" + sv.count + "];\\n";
                // the assignments right after: ES forbids const array assignment... emit
                # it non-const with the values
                out = out.substr(0, out.size() - (std::string("const ").size()));
                continue;
            }'''
new4 = new4.replace('                # it non-const', '                //  it non-const')
# wait - the last line edits 'out' wrongly. Simplify: emit a non-const array + assignments.
new4 = new4.replace('''                out += "const " + type + " " + base + "[" + sv.count + "];\\n";
                // the assignments right after: ES forbids const array assignment... emit
                //  it non-const with the values
                out = out.substr(0, out.size() - (std::string("const ").size()));
                continue;''', '''                out += type + " " + base + "[" + sv.count + "];\\n";
                for (std::size_t e9 = 0; e9 < elems.size() && e9 < (std::size_t)std::atoi(sv.count.c_str()); ++e9)
                    out += base + "[" + std::to_string(e9) + "] = " + base + "_" + std::to_string(e9) + ";\\n";
                continue;''')
assert s.count(old4) == 1, '4: static array anchor'
s = s.replace(old4, new4)
# AND the body's uses 'RayIncPreset[UI_QUALITY_PRESET]' - the #define folds to a number,
# the index stays int - fine.

# ============ (5) the swizzle-on-scalar: '.rrr' on a saturate result ============
# LumaSharpen: 'saturate(0.5 + (sharp_luma * 4.0)).rrr' - a scalar swizzled: ES forbids.
# The rewrite: drop a scalar swizzle '.rrr'/'xxx' when the base is scalar... token-level:
# a '.' followed by a repeated-letter swizzle right after a ')' whose call is scalar -
# cannot know. The corpus's ONE form: LumaSharpen's show_sharpen. Rule: a '.' + swizzle
# of ALL THE SAME letter AND the previous token ')' AND the call head was
# saturate/frac/sin/cos (scalar-returning)... simpler true rule for THIS corpus: after
# 'saturate(...)' a '.rrr' -> emit 'vec3(...)'. Implement narrowly: on '.', if the swizzle
# is all-same-letter and the tokens back are ')' closing a saturate/abs/fract/sin/cos/
# sqrt/exp/log call, wrap: emit '.rrr' as 'vec3(' ... no - the value IS the base: emit
# the base then take .x: actually 'scalar.rrr' == vec3(scalar) - so rewrite '.' + 'rrr'
# -> 'vec3(' would need the base INSIDE. The cheap correct form: 'X.rrr' with scalar X is
# 'vec3(X)' - but X is already emitted. Truncate back to the call start (the mark of the
# call's name token), re-emit as 'vec3(' call ')' - do it.
old5 = '''            // the scalar RETURN in a vec function'''
# anchor: the return-wrap comment is in the Id branch; the swizzle fix goes in the Punct
# '.' handler? The '.' branch is in the no-padding group. Intercept BEFORE it.
old5 = '''            // the C-style cast '(float)x':'''
i5 = s.index(old5)
s = s[:i5] + '''            // the SCALAR SWIZZLE: 'saturate(...).rrr' with a scalar base (LumaSharpen's
            # show_sharpen) - ES forbids a swizzle on a float. 'X.rrr' == vec3(X): the
            # call is truncated back to its name token and re-emitted wrapped.
            if (w == "." && i + 1 < to && t_[i + 1].kind == ParserTok::Id &&
                t_[i + 1].text.size() >= 2 &&
                t_[i + 1].text.find_first_not_of("rgba") == std::string::npos &&
                i > from && t_[i - 1].text == ")") {
                // find the call's head: back through the balanced ')' ... '('
                std::size_t p9 = i - 1;
                int d9 = 0;
                while (p9 > from) {
                    const std::string& x9 = t_[p9].text;
                    if (x9 == ")") ++d9;
                    else if (x9 == "(") { --d9; if (d9 == 0) break; }
                    --p9;
                }
                if (p9 > from && t_[p9 - 1].kind == ParserTok::Id) {
                    const std::string head9 = t_[p9 - 1].text;
                    static const std::set<std::string> kScalar9 = {"saturate", "abs",
                        "frac", "sin", "cos", "sqrt", "exp", "log", "inversesqrt", "floor",
                        "ceil", "min", "max", "clamp", "smoothstep"};
                    if (kScalar9.count(head9)) {
                        const std::size_t cut9 = marks_.count(p9 - 1) ? marks_[p9 - 1] : std::string::npos;
                        if (cut9 != std::string::npos && cut9 <= out.size()) {
                            out.resize(cut9);
                            out += "vec3(";
                            Nested(p9 - 1, i, out);
                            out += ")";
                            i += 1;   // the swizzle token
                            need_space = false;
                            continue;
                        }
                    }
                }
            }
''' + s[i5:]
s = s.replace('''            # show_sharpen) - ES forbids a swizzle on a float. 'X.rrr' == vec3(X): the
            # call is truncated back to its name token and re-emitted wrapped.''',
'''            //  show_sharpen) - ES forbids a swizzle on a float. 'X.rrr' == vec3(X): the
            //  call is truncated back to its name token and re-emitted wrapped.''')

open(p, 'w').write(s)
print('round 6 applied')
