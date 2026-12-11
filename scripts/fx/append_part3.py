#!/usr/bin/env python3
# appends PART 3 (the emitter, the GL runtime, the public API) to reshade_fx.cpp
import sys
p = '/home/z/my-project/app_native/reshade_fx.cpp'
code = r'''

// ==================================================================================================
// PART 3 - THE CODE (the design comment above holds every rule; this is the implementation)

namespace reshade_fx {
namespace {

// ------------------------------------------------------------------ the emission: one shader file

// the file's compiled form: the per-pass programs ready to run
struct PassProgram {
    GLuint program = 0;
    std::vector<std::string> uniforms;      // the uniform names in order (the locations cached)
    std::vector<GLint> locations;
    int rts = 0;                            // the MRT texture count (0: the back buffer)
    std::vector<std::string> rt_names;      // the technique's own textures it draws to
    bool clear_targets = false;
    std::string vs_name, ps_name;
};
struct TechniquePrograms {
    std::string name;
    int model_index = -1;
    std::vector<PassProgram> passes;
    bool ok = false;                          // every pass compiled + linked
    std::string status;
};

// ---- the emitter's own tables (the corpus + reference facts, hard-coded here once)

bool FxIsType(const std::string& w) {
    static const std::set<std::string> kT = {"bool", "int", "uint", "float", "half", "double",
        "float2", "float3", "float4", "int2", "int3", "int4", "bool2", "bool3", "bool4",
        "half2", "half3", "half4", "float2x2", "float3x3", "float4x4", "vector", "matrix"};
    return kT.count(w) > 0;
}

// an identifier's rewritten name: the '::'s -> '_'s (GLSL has no namespaces)
std::string FxFlat(const std::string& n) {
    std::string r;
    for (char c : n) r += (c == ':' ? '_' : c);
    return r;
}

// the HLSL intrinsic -> the GLSL one (the mapping the reference's semantics need)
std::string FxIntrinsic(const std::string& name, const std::vector<std::string>& args,
                        std::string* extra_head) {
    // (extra_head: a helper the emission needs once, up front)
    if (name == "lerp") return "mix";
    if (name == "frac") return "fract";
    if (name == "ddx") return "dFdx";
    if (name == "ddy") return "dFdy";
    if (name == "rcp") return "(1.0 / (" + (args.size() ? args[0] : "1.0") + "))";
    if (name == "rsqrt") return "inversesqrt";
    if (name == "saturate") return "clamp";
    if (name == "atan2") return "atan";   // (the GLSL atan(y, x) is the two-arg one)
    if (name == "tex2D") return "texture";
    if (name == "tex2Dlod") return "textureLod";
    if (name == "tex2Dfetch") return "texelFetch";
    if (name == "tex2Dsize") return "textureSize";
    if (name == "tex2Dgrad") return "textureGrad";
    if (name == "tex2Dgather") return "textureGather";
    if (name == "tex2Dgatheroffset") return "textureGatherOffset";
    if (name == "tex2Doffset") {   // (not a real intrinsic: a ReShade.fxh compat macro - the
        // corpus never calls it raw; the shim maps it to textureOffset)
        return "textureOffset";
    }
    if (name == "mul") {
        // mul(M, v): the HLSL row-major convention - the GLSL matrix is column-major, so
        // the arg order flips (the reference's rule for the port)
        return "__fx_mul";
    }
    if (name == "mad") return "__fx_mad";
    (void)extra_head;
    return "";
}

// the emitter: a function's token range -> GLSL text, with the systematic rewrites
class Emitter {
public:
    Emitter(const std::vector<ParserTok>& toks, const Parser& parser) : t_(toks), p_(parser) {}

    // one whole fragment shader: the preamble + the statics + the needed functions + main
    std::string EmitFragment(const FxFunction& ps, const std::set<std::string>& needed,
                             const std::vector<Uniform>& uniforms,
                             const std::vector<Parser::SourceVar>& sources,
                             const std::vector<FxSampler>& samplers,
                             const std::vector<Parser::StaticVar>& statics,
                             const std::map<std::string, std::string>& samplers_of) {
        std::string out;
        out += "#version 320 es\n";
        out += "precision highp float;\nprecision highp int;\n";
        // the source-semantic uniforms (the runtime feeds them): timer, framecount, random...
        for (const auto& sv : sources) {
            const std::string t = FxTypeToGlsl(sv.type);
            out += "uniform " + t + " " + FxFlat(sv.name) + ";\n";
        }
        // the UI uniforms (the values the panel holds)
        for (const auto& u : uniforms) {
            if (u.type == 'i') out += "uniform int " + FxFlat(u.name) + ";\n";
            else if (u.type == 'b') out += "uniform bool " + FxFlat(u.name) + ";\n";
            else if (u.components > 1) out += "uniform vec" + std::to_string(u.components) + " " + FxFlat(u.name) + ";\n";
            else out += "uniform float " + FxFlat(u.name) + ";\n";
        }
        // the samplers: 'ReShade::BackBuffer' -> unit 0; a texture's own sampler -> its unit
        for (const auto& s : samplers) {
            const std::string tex = s.texture;
            (void)tex;
            out += "uniform mediump sampler2D " + FxFlat(s.name) + ";\n";
        }
        if (samplers_of.count("ReShade::BackBuffer") || true) {
            // (the back buffer always present: a pass with no explicit sampler reads it)
        }
        out += "uniform mediump sampler2D ReShade_BackBuffer;\n";
        // the statics: 'static const' globals re-emitted (their initializers are constants)
        for (const auto& sv : statics) {
            if (sv.init.empty()) continue;
            std::string init = sv.init;
            // a ctor in the init: 'float2 ( a , b )' -> 'vec2(a, b)' (the space killed 2.0.0)
            std::string type = FxTypeToGlsl(sv.type);
            std::string::size_type at = init.find('(');
            if (FxIsType(sv.type) && at != std::string::npos && init.substr(0, at).find_first_not_of(" \t") == std::string::npos) {
                init = "(" + init.substr(at + 1);
                // (the head was the type word - the GLSL ctor is the type word itself)
                init = type + init;
            }
            out += "const " + type + " " + FxFlat(sv.name) + " = " + RewriteInit(init) + ";\n";
        }
        out += "\n";
        // the functions in call order (helpers first): a fixed point over 'needed'
        std::vector<const FxFunction*> order;
        OrderedFunctions(ps, needed, &order);
        for (const FxFunction* f : order) EmitFunction(*f, out);
        // main: the pass's PS with the semantics wired
        out += "\nvoid main() {\n";
        // the args: SV_Position -> gl_FragCoord; TEXCOORD* -> the v_uv; the out param -> the frag out
        std::string call = "    vec4 fx_ret = " + FxFlat(ps.name) + "(";
        bool first = true;
        std::string writes;
        for (const auto& prm : ps.params) {
            if (!first) call += ", ";
            first = false;
            if (prm.semantic == "SV_Position") call += "gl_FragCoord";
            else if (prm.type == "float2" && !prm.out_) call += "v_uv";
            else if (prm.type == "float4" && !prm.out_) call += "vec4(v_uv, 0.0, 1.0)";
            else if (prm.out_) {
                // an out param: a local, assigned to the frag out after the call
                call += "fx_out_" + prm.name;
            } else call += prm.name;
        }
        call += ");\n";
        for (const auto& prm : ps.params)
            if (prm.out_ && prm.semantic == "SV_Target")
                writes += "    ReShade_FragColor = fx_out_" + prm.name + ";\n";
        if (ps.ret_semantic == "SV_Target" || ps.ret.empty() || ps.ret != "void")
            if (writes.empty()) writes = "    ReShade_FragColor = fx_ret;\n";
        out += call;
        out += writes;
        out += "}\n";
        return out;
    }

private:
    const std::vector<ParserTok>& t_;
    const Parser& p_;

    static std::string FxTypeToGlsl(const std::string& t) {
        if (t == "float" || t == "half") return "float";
        if (t == "float2") return "vec2";
        if (t == "float3") return "vec3";
        if (t == "float4") return "vec4";
        if (t == "int" || t == "uint") return "int";
        if (t == "int2") return "ivec2";
        if (t == "int3") return "ivec3";
        if (t == "int4") return "ivec4";
        if (t == "bool") return "bool";
        if (t == "bool2") return "bvec2";
        if (t == "bool3") return "bvec3";
        if (t == "bool4") return "bvec4";
        if (t == "float2x2") return "mat2";
        if (t == "float3x3") return "mat3";
        if (t == "float4x4") return "mat4";
        return FxFlat(t);   // (a struct: its own name, flattened)
    }

    void OrderedFunctions(const FxFunction& root, const std::set<std::string>& needed,
                          std::vector<const FxFunction*>* order) {
        // the call graph: a function's calls = the Ids in its body that are function names.
        // Emit in a DFS post-order from the root (a helper before its caller), the
        // 'needed' set is every function the passes use (a shared helper reaches both).
        std::set<std::string> done;
        std::function<void(const FxFunction&)> visit = [&](const FxFunction& f) {
            if (done.count(f.name)) return;
            done.insert(f.name);
            for (std::size_t i = f.body0; i < f.body1 && i < t_.size(); ++i) {
                if (t_[i].kind != ParserTok::Id) continue;
                const std::string& n = t_[i].text;
                if (!needed.count(n) && !p_.HasFunction(n)) continue;
                const FxFunction* callee = p_.FindFunction(n);
                if (callee && callee->name != f.name) visit(*callee);
                else if (callee && callee->name == f.name) {
                    // (a recursion: a prototype ahead - GLSL allows it)
                    protos_.push_back(f.name);
                }
            }
            order->push_back(&f);
        };
        visit(root);
    }

    std::vector<std::string> protos_;

    // one function: the signature (semantics dropped, out kept) + the body rewritten
    void EmitFunction(const FxFunction& f, std::string& out) {
        std::string sig = (f.ret == "void" ? "void" : FxTypeToGlsl(f.ret)) + " " + FxFlat(f.name) + "(";
        bool first = true;
        for (const auto& prm : f.params) {
            if (!first) sig += ", ";
            first = false;
            std::string q;
            if (prm.out_) q = "out ";
            sig += q + FxTypeToGlsl(prm.type) + " " + prm.name;
        }
        sig += ")";
        // a recursion's prototype (the emitted body follows later in the order)
        for (const auto& proto : protos_)
            if (proto == f.name && !out.empty() &&
                out.find(FxFlat(f.name) + "(") == std::string::npos) { /* declared below */ }
        out += sig + " {\n";
        EmitTokens(f.body0, f.body1, out);
        out += "}\n\n";
    }

    // the body: the systematic per-token rewrites
    void EmitTokens(std::size_t from, std::size_t to, std::string& out) {
        bool need_space = false;
        std::string prev_word;
        for (std::size_t i = from; i < to && i < t_.size(); ++i) {
            const ParserTok& tok = t_[i];
            const std::string& w = tok.text;
            // the type words -> the GLSL type words (a ctor 'float2(' -> 'vec2(')
            if (tok.kind == ParserTok::Id) {
                std::string piece;
                // a namespace-qualified call: ReShade::GetLinearizedDepth
                std::string name = w;
                std::size_t j = i;
                if (j + 2 < to && t_[j + 1].text == "::") {
                    name += "::" + t_[j + 2].text;
                    j += 2;
                    while (j + 2 < to && t_[j + 1].text == "::") { name += "::" + t_[j + 2].text; j += 2; }
                }
                // the ReShade namespace helpers
                if (name == "ReShade::BackBuffer") { piece = "ReShade_BackBuffer"; i = j; }
                else if (name == "ReShade::GetLinearizedDepth") { piece = "__fx_ldepth"; i = j; }
                else if (name == "ReShade::GetCursorPosition") { piece = "__fx_cursor"; i = j; }
                else if (FxIsType(name)) {
                    piece = FxTypeToGlsl(name);
                    i = j;
                    // a ctor: NO space before '(' (2.0.0's death - 'float (k)')
                    if (i + 1 < to && t_[i + 1].text == "(") {
                        out += piece;
                        need_space = false;
                        prev_word = piece;
                        continue;
                    }
                } else if (p_.HasFunction(name)) {
                    piece = FxFlat(name);
                    i = j;
                } else {
                    piece = FxFlat(name);
                    i = j;
                }
                if (need_space) out += " ";
                out += piece;
                need_space = true;
                prev_word = piece;
                continue;
            }
            // numbers: the suffixes dropped (GLSL wants no 0.5f)
            if (tok.kind == ParserTok::Num) {
                std::string n = w;
                while (!n.empty() && (n.back() == 'f' || n.back() == 'F' || n.back() == 'u' || n.back() == 'U' || n.back() == 'l' || n.back() == 'L'))
                    n.pop_back();
                if (need_space) out += " ";
                out += n;
                need_space = true;
                prev_word = n;
                continue;
            }
            // strings: not legal in a body - kept (a compile error the validator reports)
            if (tok.kind == ParserTok::Str) {
                if (need_space) out += " ";
                out += "\"" + w + "\"";
                need_space = true;
                continue;
            }
            // punctuation: no padding around . ( ) [ ] ; , and the ctor rule's paren
            if (w == "(" || w == ")" || w == "[" || w == "]" || w == "." || w == "," || w == ";") {
                out += w;
                need_space = (w == ";" || w == ",");
                prev_word = w;
                continue;
            }
            if (need_space) out += " ";
            out += w;
            need_space = true;
            prev_word = w;
        }
    }

    std::string RewriteInit(const std::string& init) {
        // a constant initializer: 'vec2 ( 0.5 , 0.5 )' -> 'vec2(0.5, 0.5)' - the re-lex
        std::vector<ParserTok> toks = Lex2(init);
        std::string out;
        bool sp = false;
        for (std::size_t i = 0; i < toks.size(); ++i) {
            const ParserTok& tok = toks[i];
            if (tok.kind == ParserTok::Id) {
                std::string piece = FxIsType(tok.text) ? FxTypeToGlsl(tok.text) : FxFlat(tok.text);
                if (sp) out += " ";
                out += piece;
                sp = !(i + 1 < toks.size() && toks[i + 1].text == "(");
                continue;
            }
            if (tok.kind == ParserTok::Num) {
                std::string n = tok.text;
                while (!n.empty() && (n.back() == 'f' || n.back() == 'F' || n.back() == 'u' || n.back() == 'U'))
                    n.pop_back();
                if (sp) out += " ";
                out += n;
                sp = true;
                continue;
            }
            if (tok.text == "(" || tok.text == ")" || tok.text == "[" || tok.text == "]" ||
                tok.text == "." || tok.text == "," || tok.text == ";") {
                out += tok.text;
                sp = tok.text == ";" || tok.text == ",";
                continue;
            }
            if (sp) out += " ";
            out += tok.text;
            sp = true;
        }
        return out;
    }
};

}  // namespace
}  // namespace reshade_fx
'''
with open(p, 'a') as f:
    f.write(code)
print('PART 3 emitter appended:', len(code), 'chars')
