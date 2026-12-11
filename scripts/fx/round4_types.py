#!/usr/bin/env python3
# ROUND 4: the type-inference emission rules - all the named gaps in one patch.
import re
p = '/home/z/my-project/app_native/reshade_fx.cpp'
s = open(p).read()
n_before = len(s)

# ============ (A) the scalar->vec helpers: the preamble set, full coverage ============
old = '''vec3 mul(vec3 v, mat3 m) { return v * m; }
vec4 mul(vec4 v, mat4 m) { return v * m; }
)";'''
new = '''// (the vec compare -> bool: HLSL's 'if (color > x)' with a vec color - GLSL needs a
//  named compare + any/all; the emitter wraps the EXPRESSION and inserts the op)
bool greaterThanAny(vec3 a, vec3 b) { return any(greaterThan(a, b)); }
bool greaterThanAll(vec3 a, vec3 b) { return all(greaterThan(a, b)); }
bool lessThanAny(vec3 a, vec3 b) { return any(lessThan(a, b)); }
bool lessThanAll(vec3 a, vec3 b) { return all(lessThan(a, b)); }
bool greaterThanAny(vec4 a, vec4 b) { return any(greaterThan(a, b)); }
bool greaterThanAll(vec4 a, vec4 b) { return all(greaterThan(a, b)); }
bool lessThanAny(vec4 a, vec4 b) { return any(lessThan(a, b)); }
bool lessThanAll(vec4 a, vec4 b) { return all(lessThan(a, b)); }
bool greaterThanAny(vec2 a, vec2 b) { return any(greaterThan(a, b)); }
bool greaterThanAll(vec2 a, vec2 b) { return all(greaterThan(a, b)); }
bool lessThanAny(vec2 a, vec2 b) { return any(lessThan(a, b)); }
bool lessThanAll(vec2 a, vec2 b) { return all(lessThan(a, b)); }
// (the int/float used as a bool: 'if (GI ? ...)' - HLSL's nonzero-is-true)
bool fx_truthy(float x) { return x != 0.0; }
bool fx_truthy(int x) { return x != 0; }
bool fx_truthy(vec2 x) { return x.x != 0.0 || x.y != 0.0; }
bool fx_truthy(vec3 x) { return x.x != 0.0 || x.y != 0.0 || x.z != 0.0; }
bool fx_truthy(vec4 x) { return x.x != 0.0 || x.y != 0.0 || x.z != 0.0 || x.w != 0.0; }
)";'''
assert s.count(old) == 1, 'A: preamble helpers anchor'
s = s.replace(old, new)

# ============ (B) the reserved word: 'output' -> 'output_' ==========================
old = '''std::string FxFlat(const std::string& n) {'''
i = s.index(old)
s = s[:i] + '''// the GLSL reserved words the corpus uses as names (Deband's 'output' param)
std::string FxSafeName(const std::string& n) {
    static const std::set<std::string> kReserved = {"output", "input", "sample", "filter",
        "buffer", "common", "active", "asm", "cast", "union", "enum", "layout", "precision"};
    std::string flat = FxFlat(n);
    if (kReserved.count(flat)) return flat + "_";
    return flat;
}

''' + s[i:]
# every FxFlat( call that NAMES a declaration/param becomes FxSafeName - the sampler decl, the
# uniform decl, the function sig, the param names:
s = s.replace('out += "uniform " + type + " " + FxFlat(sv.name) + ";\\n";',
              'out += "uniform " + type + " " + FxSafeName(sv.name) + ";\\n";')
s = s.replace('out += "const " + type + " " + FxFlat(sv.name) + " = " + RewriteInit(init) + ";\\n";',
              'out += "const " + type + " " + FxSafeName(sv.name) + " = " + RewriteInit(init) + ";\\n";')
s = s.replace('out += "uniform bool " + FxFlat(u.name) + ";\\n";',
              'out += "uniform bool " + FxSafeName(u.name) + ";\\n";')
s = s.replace('out += "uniform vec" + std::to_string(u.components) + " " + FxFlat(u.name) + ";\\n";',
              'out += "uniform vec" + std::to_string(u.components) + " " + FxSafeName(u.name) + ";\\n";')
s = s.replace('out += "uniform float " + FxFlat(u.name) + ";\\n";',
              'out += "uniform float " + FxSafeName(u.name) + ";\\n";')
s = s.replace('out += "uniform mediump sampler2D " + flat + ";\\n";',
              'out += "uniform mediump sampler2D " + flat + ";\\n";')  # (samplers can't be reserved)
s = s.replace('std::string sig = (f.ret == "void" ? "void" : FxTypeToGlsl(f.ret)) + " " + FxFlat(f.name) + "(";',
              'std::string sig = (f.ret == "void" ? "void" : FxTypeToGlsl(f.ret)) + " " + FxSafeName(f.name) + "(";')

# ============ (C) the sampler-typed params: 'sampler' -> 'sampler2D' =================
# tex2Dcatrom(sampler tex, ...) - the signature emitter maps the type word
old = '''        if (t == "float4x4") return "mat4";
        return FxFlat(t);   // (a struct: its own name, flattened)'''
new = '''        if (t == "float4x4") return "mat4";
        if (t == "sampler" || t == "sampler2D") return "sampler2D";
        return FxFlat(t);   // (a struct: its own name, flattened)'''
assert s.count(old) == 1, 'C: sampler type anchor'
s = s.replace(old, new)

# ============ (D) __fx_ldepth returns FLOAT (the real semantic) =====================
old = '''vec3 __fx_ldepth(vec2 uv) {                      // the depth STAND-IN: the picture's luma
    vec3 c = texture(ReShade_BackBuffer, uv).rgb;
    return vec3(dot(c, vec3(0.299, 0.587, 0.114)));
}'''
new = '''float __fx_ldepth(vec2 uv) {                     // the depth STAND-IN: the picture's luma
    vec3 c = texture(ReShade_BackBuffer, uv).rgb;
    return dot(c, vec3(0.299, 0.587, 0.114));
}'''
assert s.count(old) == 1, 'D: ldepth anchor'
s = s.replace(old, new)

# ============ (E) (float)x casts -> float(x) ========================================
# at the Punct '(' whose previous emitted word was a TYPE word used as a cast... the
# walk's structure: a cast '(float)' is Id('float') Punct('(') Id(x) Punct(')'). In the Id
# branch, a TYPE word followed by '(' takes the ctor path. A CAST is the same shape! The
# difference: 'float(x)' IS the GLSL cast - LEGAL. The error was 'GL_NV_explicit_typecast'
# - that's the C-style '(float)x' form. So somewhere the emission produced '(float)x'.
# That is the RewriteInit path or a param default... FilmGrain's '(float)SignalToNoiseRatio'
# - in the BODY the tokens are '(' 'float' ')' 'SignalToNoiseRatio'. The Punct branch emits
# '(' raw, then 'float' (a type, NOT followed by '(' - the ctor check sees ')' next) ->
# 'float' plain, then ')' then the name. Result '(float)SignalToNoiseRatio' - the C cast.
# FIX: in the Punct '(' branch, peek: if the tokens are '(' TYPE ')' -> emit 'TYPE(' and
# skip the ')' (the ')' after the name closes it).
old = '''            // the bracket depth: an index inside '[' ... ']' stays int
            if (w == "[") ++bracket_depth_;'''
new = '''            // the C-style cast '(float)x': the tokens '(' TYPE ')' - GLSL wants the
            // FUNCTION form 'float(x)'. The ')' is swallowed; the x's group closes it.
            if (w == "(" && i + 2 < to && t_[i + 1].kind == ParserTok::Id &&
                FxIsType(t_[i + 1].text) && t_[i + 2].text == ")") {
                out += FxTypeToGlsl(t_[i + 1].text) + "(";
                i += 2;
                need_space = false;
                continue;
            }
            // the bracket depth: an index inside '[' ... ']' stays int
            if (w == "[") ++bracket_depth_;'''
assert s.count(old) == 1, 'E: cast anchor'
s = s.replace(old, new)

# ============ (F) {a, b} initializer lists -> the piecewise form ====================
# NGLighting's 'float2 offsets[4] = {float2(...), ...}': ES has no {..} array inits for
# locals. Rewrite at the decl: 'TYPE name[N] = { e0, e1, ... };' -> 'TYPE name[N];' +
# 'name[0]=e0; name[1]=e1; ...' - the walk sees this as Id(type) Id(name) '[' ... ']' '='
# '{' ... - handle in the Punct '{' branch? The DECL rewrite is cleanest in
# ParseGlobalVarOrFunction? No - LOCALS in bodies. Do it in EmitTokens: on '{' whose
# previous tokens were '= ' after a ']': emit ';' + assignments. SIMPLER AND CORRECT for
# the corpus: '{' following '=' - the elements are assignments to the last-declared name.
# Track the last declared local name in the walk (the decl pattern TYPE name [ '[' ... ']'
# ] is visible), then rewrite:
old = '''            // the C-style cast '(float)x': the tokens '(' TYPE ')' '''
# (already replaced above - anchor on the new block)
old = '''            // the bracket depth: an index inside '[' ... ']' stays int
            if (w == "[") ++bracket_depth_;'''
# find the NEW text of the cast block to anchor after it
i = s.index('// the C-style cast')
j = s.index('// the bracket depth', i)
insert = '''            // the '{' INITIALIZER LIST after a local array decl: 'vec2 offsets[4] =
            // {a, b, c, d};' has no ES form. Rewritten: 'vec2 offsets[4];' then each
            // element assigned in order. The elements are split at depth-1 commas.
            if (w == "{" && last_decl_.array) {
                // the list's span
                std::size_t k3 = i + 1;
                int d3 = 1;
                std::vector<std::size_t> commas;
                while (k3 < to) {
                    const std::string& x3 = t_[k3].text;
                    if (x3 == "{") ++d3;
                    else if (x3 == "}") { --d3; if (d3 == 0) break; }
                    else if (d3 == 1 && x3 == ",") commas.push_back(k3);
                    ++k3;
                }
                std::size_t start = i + 1;
                for (std::size_t c3 = 0; c3 <= commas.size(); ++c3) {
                    const std::size_t stop = c3 < commas.size() ? commas[c3] : k3;
                    out += FxSafeName(last_decl_.name) + "[" + std::to_string(c3) + "] = ";
                    EmitTokens(start, stop, out);
                    out += "; ";
                    start = stop + 1;
                }
                i = k3;   // the '}'
                need_space = true;
                continue;
            }
'''
s = s[:j] + insert + s[j:]

# the last_decl_ tracking: the Id branch sets it on the decl shape (TYPE name / TYPE name[..])
old = '''                if (piece == "int") int_decl_ctx_ = true;
                if (need_space) out += " ";
                out += piece;
                need_space = true;
                prev_word = piece;
                continue;'''
new = '''                if (piece == "int") int_decl_ctx_ = true;
                // (a local decl shape: a TYPE word followed by a NAME - the '{' init
                //  rewrite and the swizzle rules need to know the name)
                if (FxIsType(name) && !t_[i + 1 < to ? i + 1 : i].text.empty() &&
                    i + 1 < to && t_[i + 1].kind == ParserTok::Id &&
                    (i + 2 >= to || t_[i + 2].text == ";" || t_[i + 2].text == "=" ||
                     t_[i + 2].text == "[" || t_[i + 2].text == "," || t_[i + 2].text == ")")) {
                    last_decl_.array = false;
                    last_decl_.name = t_[i + 1].text;
                    last_decl_.type = piece;
                }
                if (need_space) out += " ";
                out += piece;
                need_space = true;
                prev_word = piece;
                continue;'''
assert s.count(old) == 1, 'F: last_decl anchor'
s = s.replace(old, new)
# the '[' after the decl name marks the array; the ']' resets array=true
old = '''            else if (w == "]") { if (bracket_depth_ > 0) --bracket_depth_; }'''
new = '''            else if (w == "]") { if (bracket_depth_ > 0) --bracket_depth_;
                last_decl_.array = bracket_depth_ == 0 && !last_decl_.name.empty(); }'''
assert s.count(old) == 1, 'F2: bracket anchor'
s = s.replace(old, new)
# the members
old = '''    int bracket_depth_ = 0;                      // inside '[' ... ']': indices stay int
    bool int_decl_ctx_ = false;                 // after an 'int' decl: its init stays int'''
new = '''    int bracket_depth_ = 0;                      // inside '[' ... ']': indices stay int
    bool int_decl_ctx_ = false;                 // after an 'int' decl: its init stays int
    struct LastDecl { std::string name, type; bool array; } last_decl_;'''
assert s.count(old) == 1, 'F3: member anchor'
s = s.replace(old, new)

open(p, 'w').write(s)
print('patched, bytes', n_before, '->', len(s))
